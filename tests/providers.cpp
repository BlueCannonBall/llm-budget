#include "provider_registry.hpp"
#include <cassert>
#include <utility>

static int64_t cost_from_allowance(const providers::Provider& provider, double allowance, double cost = 0.0) {
    auto result = provider.cost_from_usage(SJSON::JSObject {
        {"cost", cost},
        {"opencode", SJSON::JSObject {{"allowance", allowance}}},
    });
    assert(result);
    return *result;
}

int main() {
    auto provider_set = providers::init({
        {"opencode-go", SJSON::JSObject {{"api_key", "test-go"}, {"plan", "go"}}},
        {"surplus-intelligence", "test-surplus"},
    });

    std::string model;
    const auto* go = providers::resolve(provider_set, "opencode-go/glm-5.3", model);
    assert(go && go->definition().name == "opencode-go" && model == "glm-5.3" && go->configured());

    assert(!providers::resolve(provider_set, "glm-5.3", model));

    const auto* surplus = providers::resolve(provider_set, "surplus-intelligence/deepseek-v4.1-flash-1017", model);
    assert(surplus && surplus->definition().name == "surplus-intelligence" && model == "deepseek-v4.1-flash-1017" && surplus->configured());

    assert(!providers::resolve(provider_set, "unknown/model", model));
    assert(!providers::resolve(provider_set, "opencode-go/", model));

    pw::Headers inbound_headers {
        {"anthropic-beta", {"test-beta"}},
        {"X-Min-Discount", {"30"}},
        {"X-SI-Route-Objective", {"latency"}},
        {"X-SI-Route-Tolerance-Pct", {"20"}},
    };
    pw::Headers outbound_headers;
    SJSON::JSObject body {{"stream", true}, {"service_tier", "flex"}};
    assert(go->prepare_req(PROTOCOL_CHAT_COMPLETIONS, inbound_headers, outbound_headers, body));
    assert(outbound_headers.at("Authorization").front() == "Bearer test-go");
    assert(outbound_headers.at("User-Agent").front() == "llm-budget/1.0");
    assert(!outbound_headers.count("X-Min-Discount"));
    assert(!outbound_headers.count("X-SI-Route-Objective"));
    assert(!outbound_headers.count("X-SI-Route-Tolerance-Pct"));
    assert(body.at("service_tier").string() == "flex");
    assert(body.at("stream_options").object().at("include_usage").boolean());

    outbound_headers.clear();
    SJSON::JSObject messages_body;
    assert(surplus->prepare_req(PROTOCOL_ANTHROPIC_MESSAGES, inbound_headers, outbound_headers, messages_body));
    assert(outbound_headers.at("x-api-key").front() == "test-surplus");
    assert(outbound_headers.at("anthropic-beta").front() == "test-beta");
    assert(outbound_headers.at("X-Min-Discount").front() == "30");
    assert(outbound_headers.at("X-SI-Route-Objective").front() == "latency");
    assert(outbound_headers.at("X-SI-Route-Tolerance-Pct").front() == "20");

    SJSON::JSObject go_usage {
        {"cost", 0.0},
        {"opencode", SJSON::JSObject {{"billing_source", "go"}, {"allowance", 6.0}}},
    };
    auto go_cost = go->cost_from_usage(go_usage);
    assert(go_cost && *go_cost == 1'000'000'000);

    SJSON::JSObject balance_usage {
        {"cost", 0.25},
        {"opencode", SJSON::JSObject {{"billing_source", "balance"}}},
    };
    auto balance_cost = go->cost_from_usage(balance_usage);
    assert(balance_cost && *balance_cost == 250'000'000);

    auto go_missing = go->cost_from_usage(SJSON::JSObject {});
    assert(!go_missing && go_missing.error() == "missing opencode.allowance and cost");

    assert(cost_from_allowance(*go, 0.0) == 0);
    assert(cost_from_allowance(*go, 60.0) == 10'000'000'000);
    assert(cost_from_allowance(*go, 0.0042) == 700'000);

    // Same values as the removed manual catalog calculation, rounded to the
    // nearest nanodollar.
    assert(cost_from_allowance(*go, 0.00000855) == 1425);
    assert(cost_from_allowance(*go, 0.0000171) == 2850);
    assert(cost_from_allowance(*go, 1.45e-8) == 2);
    assert(cost_from_allowance(*go, 2.8e-9) == 0);

    auto free_cost = go->cost_from_usage(SJSON::JSObject {{"cost", 0.0}});
    assert(free_cost && *free_cost == 0);

    auto bad_allowance = go->cost_from_usage(SJSON::JSObject {{"opencode", SJSON::JSObject {{"allowance", "6"}}}});
    assert(!bad_allowance && bad_allowance.error() == "invalid opencode.allowance");
    auto negative_allowance = go->cost_from_usage(SJSON::JSObject {{"opencode", SJSON::JSObject {{"allowance", -1.0}}}});
    assert(!negative_allowance && negative_allowance.error() == "invalid opencode.allowance");
    auto overflow_allowance = go->cost_from_usage(SJSON::JSObject {{"opencode", SJSON::JSObject {{"allowance", 1e30}}}});
    assert(!overflow_allowance && overflow_allowance.error() == "opencode.allowance exceeds range");

    auto bad_cost = go->cost_from_usage(SJSON::JSObject {{"cost", "0.25"}});
    assert(!bad_cost && bad_cost.error() == "invalid cost");
    auto negative_cost = go->cost_from_usage(SJSON::JSObject {{"cost", -0.01}});
    assert(!negative_cost && negative_cost.error() == "invalid cost");
    auto overflow_cost = go->cost_from_usage(SJSON::JSObject {{"cost", 1e30}});
    assert(!overflow_cost && overflow_cost.error() == "cost exceeds range");

    auto plus_provider_set = providers::init({
        {"opencode-go", SJSON::JSObject {{"api_key", "test-go"}, {"plan", "go-plus"}}},
    });
    const auto* go_plus = providers::resolve(plus_provider_set, "opencode-go/glm-5.3", model);
    auto plus_cost = go_plus->cost_from_usage(go_usage);
    assert(plus_cost && *plus_cost == 4'000'000'000);
    assert(cost_from_allowance(*go_plus, 60.0) == 40'000'000'000);
    assert(cost_from_allowance(*go_plus, 0.000004275) == 2850);
    assert(cost_from_allowance(*go_plus, 0.00000855) == 5700);

    for (auto [buyer_cost_micro, expected] : {
             std::pair {0.0, (int64_t) 0},
             std::pair {1250.0, (int64_t) 1'250'000},
             std::pair {9007199254740991.0, (int64_t) 9'007'199'254'740'991'000},
         }) {
        SJSON::JSObject surplus_usage {{"buyer_cost_micro", buyer_cost_micro}};
        auto surplus_cost = surplus->cost_from_usage(surplus_usage);
        assert(surplus_cost && *surplus_cost == expected);
    }

    for (double bad : {-1.0, 1.5, 9007199254740992.0}) {
        SJSON::JSObject invalid {{"buyer_cost_micro", bad}};
        auto amount = surplus->cost_from_usage(invalid);
        assert(!amount && amount.error() == "invalid buyer_cost_micro");
    }
    SJSON::JSObject invalid_surplus_type {{"buyer_cost_micro", "1250"}};
    auto surplus_invalid_type = surplus->cost_from_usage(invalid_surplus_type);
    assert(!surplus_invalid_type && surplus_invalid_type.error() == "invalid buyer_cost_micro");
    auto surplus_missing = surplus->cost_from_usage(SJSON::JSObject {});
    assert(!surplus_missing && surplus_missing.error() == "missing buyer_cost_micro");
    return 0;
}
