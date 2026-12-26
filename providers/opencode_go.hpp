#pragma once

#include "../provider.hpp"
#include <cmath>
#include <limits>
#include <stdexcept>
#include <stdint.h>

namespace providers {
    class OpenCodeGoProvider final : public Provider {
    protected:
        inline static constexpr ProviderDefinition provider_definition {
            .name = "opencode-go",
            .chat_completions_base_url = "https://opencode.ai/zen/go/v1",
            .anthropic_messages_base_url = "https://opencode.ai/zen/go",
            .responses_base_url = "https://opencode.ai/zen/go/v1",
            .google_generative_language_base_url = "https://opencode.ai/inference/go/google",
        };

        enum GoPlan {
            GO_PLAN_GO,
            GO_PLAN_GO_PLUS,
        };

        GoPlan go_plan = GO_PLAN_GO;

        uint64_t plan_monthly_usd() const {
            return go_plan == GO_PLAN_GO ? 10 : 40;
        }

    public:
        OpenCodeGoProvider():
            Provider(provider_definition) {}

        explicit OpenCodeGoProvider(SJSON::JSValue&& config):
            Provider(provider_definition) {
            if (!config.is_object()) {
                throw std::invalid_argument("opencode-go must contain api_key and plan");
            }

            auto& object = config.object();
            if (auto api_key_it = object.find("api_key"); api_key_it != object.end() && api_key_it->second.is_string() && !api_key_it->second.string().empty()) {
                api_key = std::move(api_key_it->second.string());
            } else {
                throw std::invalid_argument("opencode-go requires a nonempty api_key and string plan");
            }

            if (auto plan_it = object.find("plan"); plan_it != object.end() && plan_it->second.is_string()) {
                if (plan_it->second.string() == "go") {
                    go_plan = GO_PLAN_GO;
                } else if (plan_it->second.string() == "go-plus") {
                    go_plan = GO_PLAN_GO_PLUS;
                } else {
                    throw std::invalid_argument("opencode-go plan must be go or go-plus");
                }
            } else {
                throw std::invalid_argument("opencode-go requires a nonempty api_key and string plan");
            }
        }

        std::expected<uint64_t, ParseError> cost_from_usage(std::string_view, const SJSON::JSObject& usage, Protocol, std::chrono::system_clock::time_point) const override {
            auto cost_it = usage.find("cost");
            if (cost_it != usage.end() && cost_it->second.is_number()) {
                double cost_dollars = cost_it->second.number();
                if (!std::isfinite(cost_dollars) || cost_dollars < 0) {
                    return std::unexpected("invalid usage.cost");
                }
                if (cost_dollars > 0) {
                    long double nanodollars = (long double) cost_dollars * 1'000'000'000.0L;
                    if (nanodollars > (long double) std::numeric_limits<int64_t>::max()) {
                        return std::unexpected("usage.cost exceeds range");
                    }
                    return (uint64_t) std::llround(nanodollars);
                }
            }

            auto opencode_it = usage.find("opencode");
            if (opencode_it == usage.end() || !opencode_it->second.is_object()) {
                return std::unexpected("missing usage.opencode.allowance");
            }
            const auto& opencode = opencode_it->second.object();
            auto allowance_it = opencode.find("allowance");
            if (allowance_it != opencode.end() && allowance_it->second.is_number()) {
                double allowance = allowance_it->second.number();
                if (!std::isfinite(allowance) || allowance < 0) {
                    return std::unexpected("invalid usage.opencode.allowance");
                }
                // Go reports allowance in meter units: list_cost * $60 / model allowance.
                // Actual subscription share is allowance * plan price / $60.
                long double nanodollars = (long double) allowance * plan_monthly_usd() * 1'000'000'000.0L / 60.0L;
                if (nanodollars > (long double) std::numeric_limits<int64_t>::max()) {
                    return std::unexpected("usage.opencode.allowance exceeds range");
                }
                return (uint64_t) std::llround(nanodollars);
            }

            if (cost_it != usage.end() && cost_it->second.is_number() && cost_it->second.number() == 0) {
                return 0;
            }
            return std::unexpected("missing usage.opencode.allowance");
        }

        std::expected<void, std::string_view> prepare_request(Protocol protocol, const pw::Headers& inbound_headers, pw::Headers& outbound_headers, SJSON::JSObject& body, const std::string& user_name) const override {
            if (auto result = Provider::prepare_request(protocol, inbound_headers, outbound_headers, body, user_name);
                !result) {
                return result;
            }

            if (auto user_agent_it = inbound_headers.find("User-Agent"); user_agent_it != inbound_headers.end() && !user_agent_it->second.empty()) {
                outbound_headers["User-Agent"] = user_agent_it->second;
            } else {
                outbound_headers["User-Agent"] = "llm-budget/1.0";
            }

            for (const auto* header : {"x-opencode-session", "X-Claude-Code-Session-Id", "session-id", "thread-id"}) {
                if (auto session_it = inbound_headers.find(header); session_it != inbound_headers.end()) {
                    outbound_headers[session_it->first] = session_it->second;
                }
            }

            return {};
        }
    };
} // namespace providers
