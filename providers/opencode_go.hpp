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

    public:
        OpenCodeGoProvider():
            Provider(provider_definition) {}

        explicit OpenCodeGoProvider(SJSON::JSValue&& config):
            Provider(provider_definition) {
            if (!config.is_object()) {
                throw std::invalid_argument("opencode-go must contain api_key and plan");
            }

            if (auto api_key_it = config.object().find("api_key"); api_key_it != config.object().end() && api_key_it->second.is_string() && !api_key_it->second.string().empty()) {
                api_key = std::move(api_key_it->second.string());
            } else {
                throw std::invalid_argument("opencode-go requires a nonempty api_key and string plan");
            }

            if (auto plan_it = config.object().find("plan"); plan_it != config.object().end() && plan_it->second.is_string()) {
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

        std::expected<int64_t, CostError> cost_from_usage(const SJSON::JSObject& usage) const override {
            if (auto opencode_it = usage.find("opencode"); opencode_it != usage.end() && opencode_it->second.is_object()) {
                if (auto allowance_it = opencode_it->second.object().find("allowance"); allowance_it != opencode_it->second.object().end()) {
                    if (!allowance_it->second.is_number()) {
                        return std::unexpected("invalid opencode.allowance");
                    }

                    double allowance = allowance_it->second.number();
                    if (!std::isfinite(allowance) || allowance < 0) {
                        return std::unexpected("invalid opencode.allowance");
                    }

                    // OpenCode reports Go usage in $60 meter units. The user's share of the
                    // subscription is allowance * plan price / $60.
                    long double subscription_cost = (long double) allowance * (go_plan == GO_PLAN_GO ? 10 : 40) * 1'000'000'000.0L / 60.0L;
                    if (subscription_cost > (long double) std::numeric_limits<int64_t>::max()) {
                        return std::unexpected("opencode.allowance exceeds range");
                    }
                    return (int64_t) std::llround(subscription_cost);
                }
            }

            if (auto cost_it = usage.find("cost"); cost_it != usage.end()) {
                if (!cost_it->second.is_number()) {
                    return std::unexpected("invalid cost");
                }

                double cost = cost_it->second.number();
                if (!std::isfinite(cost) || cost < 0) {
                    return std::unexpected("invalid cost");
                }
                if ((long double) cost * 1'000'000'000.0L > (long double) std::numeric_limits<int64_t>::max()) {
                    return std::unexpected("cost exceeds range");
                }
                return (int64_t) std::llround((long double) cost * 1'000'000'000.0L);
            }

            return std::unexpected("missing opencode.allowance and cost");
        }

        std::expected<void, std::string_view> prepare_req(Protocol protocol, const pw::Headers& inbound_headers, pw::Headers& outbound_headers, SJSON::JSObject& body) const override {
            if (auto result = Provider::prepare_req(protocol, inbound_headers, outbound_headers, body);
                !result) {
                return result;
            }

            if (auto user_agent_it = inbound_headers.find("User-Agent"); user_agent_it != inbound_headers.end() && !user_agent_it->second.empty()) {
                outbound_headers["User-Agent"] = user_agent_it->second;
            } else {
                outbound_headers["User-Agent"] = {"llm-budget/1.0"};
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
