#include "provider_registry.hpp"
#include <cassert>
#include <chrono>

static std::chrono::system_clock::time_point now() {
    return std::chrono::system_clock::now();
}

int main() {
    auto configured = providers::init({
        {"opencode-go", SJSON::JSObject {{"api_key", "test-go"}, {"plan", "go"}}},
        {"surplus-intelligence", "test-surplus"},
    });

    std::string_view model;
    const auto* go = providers::resolve_provider(configured, "opencode-go/glm-5.3", model);
    assert(go && go->definition().name == "opencode-go" && model == "glm-5.3" && go->configured());

    const auto* unqualified = providers::resolve_provider(configured, "glm-5.3", model);
    assert(unqualified == go && model == "glm-5.3");

    const auto* surplus = providers::resolve_provider(configured, "surplus-intelligence/deepseek-v4.1-flash-1017", model);
    assert(surplus && surplus->definition().name == "surplus-intelligence" && model == "deepseek-v4.1-flash-1017" && surplus->configured());

    assert(!providers::resolve_provider(configured, "unknown/model", model));
    assert(!providers::resolve_provider(configured, "opencode-go/", model));

    pw::Headers inbound_headers {{"anthropic-beta", "test-beta"}};
    pw::Headers outbound_headers;
    SJSON::JSObject body {{"stream", true}, {"service_tier", "flex"}};
    assert(go->prepare_request(PROTOCOL_CHAT_COMPLETIONS, inbound_headers, outbound_headers, body, "alice").empty());
    assert(outbound_headers.at("Authorization") == "Bearer test-go");
    assert(outbound_headers.at("User-Agent") == "llm-budget/1.0");
    assert(body.at("service_tier").string() == "flex");
    assert(body.at("stream_options").object().at("include_usage").boolean());

    outbound_headers.clear();
    SJSON::JSObject messages_body;
    assert(surplus->prepare_request(PROTOCOL_ANTHROPIC_MESSAGES, inbound_headers, outbound_headers, messages_body, "alice").empty());
    assert(outbound_headers.at("x-api-key") == "test-surplus");
    assert(outbound_headers.at("anthropic-beta") == "test-beta");

    SJSON::JSObject go_usage {
        {"cost", 0.0},
        {"opencode", SJSON::JSObject {{"billing_source", "go"}, {"allowance", 6.0}}},
    };
    auto go_cost = go->cost_from_usage("glm-5.3", go_usage, PROTOCOL_CHAT_COMPLETIONS, now());
    assert(go_cost && *go_cost == 1'000'000'000);

    SJSON::JSObject balance_usage {
        {"cost", 0.25},
        {"opencode", SJSON::JSObject {{"billing_source", "balance"}, {"allowance", 0.0}}},
    };
    auto balance_cost = go->cost_from_usage("glm-5.3", balance_usage, PROTOCOL_CHAT_COMPLETIONS, now());
    assert(balance_cost && *balance_cost == 250'000'000);

    auto go_missing = go->cost_from_usage("glm-5.3", SJSON::JSObject {}, PROTOCOL_CHAT_COMPLETIONS, now());
    assert(!go_missing);

    auto plus_configuration = providers::init({
        {"opencode-go", SJSON::JSObject {{"api_key", "test-go"}, {"plan", "go-plus"}}},
    });
    const auto* go_plus = providers::resolve_provider(plus_configuration, "opencode-go/glm-5.3", model);
    auto plus_cost = go_plus->cost_from_usage("glm-5.3", go_usage, PROTOCOL_CHAT_COMPLETIONS, now());
    assert(plus_cost && *plus_cost == 4'000'000'000);

    SJSON::JSObject surplus_usage {{"buyer_cost_micro", 1250.0}};
    auto surplus_cost = surplus->cost_from_usage("deepseek-v4.1-flash-1017", surplus_usage, PROTOCOL_RESPONSES, now());
    assert(surplus_cost && *surplus_cost == 1'250'000);

    for (double bad : {-1.0, 1.5, 9007199254740992.0}) {
        SJSON::JSObject invalid {{"buyer_cost_micro", bad}};
        assert(!surplus->cost_from_usage("model", invalid, PROTOCOL_RESPONSES, now()));
    }
    assert(!surplus->cost_from_usage("model", SJSON::JSObject {}, PROTOCOL_RESPONSES, now()));
    return 0;
}
