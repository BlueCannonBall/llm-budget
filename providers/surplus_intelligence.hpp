#pragma once

#include "../provider.hpp"
#include <cmath>
#include <limits>
#include <stdint.h>

namespace providers {
    class SurplusIntelligenceProvider final : public Provider {
    protected:
        inline static constexpr ProviderDefinition provider_definition {
            .name = "surplus-intelligence",
            .chat_completions_base_url = "https://api.surplusintelligence.ai/v1",
            .anthropic_messages_base_url = "https://api.surplusintelligence.ai/anthropic",
            .responses_base_url = "https://api.surplusintelligence.ai/v1",
        };

        static void set_warning(ParseError* warning, std::string_view field, std::string_view reason) {
            if (warning && warning->field.empty()) *warning = {field, reason};
        }

    public:
        explicit SurplusIntelligenceProvider(SJSON::JSValue&& config = {}):
            Provider(provider_definition) {
            api_key = read_api_key(std::move(config));
        }

        bool supports_model(std::string_view model) const override {
            return !model.empty() && model.find('/') == std::string_view::npos;
        }

        bool priceable(std::string_view) const override {
            return true;
        }

        std::optional<uint64_t> cost_from_usage(std::string_view, const SJSON::JSObject& usage, Protocol, std::chrono::system_clock::time_point, ParseError* warning = nullptr) const override {
            auto cost_it = usage.find("buyer_cost_micro");
            if (cost_it == usage.end()) {
                set_warning(warning, "usage.buyer_cost_micro", "missing");
                return std::nullopt;
            }
            if (!cost_it->second.is_number()) {
                set_warning(warning, "usage.buyer_cost_micro", "expected_number");
                return std::nullopt;
            }

            double micro_value = cost_it->second.number();
            if (!std::isfinite(micro_value)) {
                set_warning(warning, "usage.buyer_cost_micro", "nonfinite_cost");
                return std::nullopt;
            }
            if (micro_value < 0) {
                set_warning(warning, "usage.buyer_cost_micro", "negative_cost");
                return std::nullopt;
            }
            if (micro_value > 9007199254740991.0) {
                set_warning(warning, "usage.buyer_cost_micro", "cost_exceeds_exact_integer_range");
                return std::nullopt;
            }
            if (std::trunc(micro_value) != micro_value) {
                set_warning(warning, "usage.buyer_cost_micro", "fractional_cost");
                return std::nullopt;
            }

            uint64_t micro = (uint64_t) micro_value;
            constexpr uint64_t nanodollars_per_microdollar = 1000;
            constexpr uint64_t max_microdollars = (uint64_t) std::numeric_limits<int64_t>::max() / nanodollars_per_microdollar;
            if (micro > max_microdollars) {
                set_warning(warning, "usage.buyer_cost_micro", "cost_exceeds_range");
                return std::nullopt;
            }
            return micro * nanodollars_per_microdollar;
        }

        // Surplus bills per request via buyer_cost_micro across heterogeneous sellers,
        // so do not inject service_tier or rewrite cache-control TTLs.
        std::string_view prepare_request(Protocol protocol, const pw::Headers& inbound_headers, pw::Headers& outbound_headers, SJSON::JSObject& body, const std::string& user_name) const override {
            if (auto error = validate_request_tools(protocol, body); !error.empty()) {
                return error;
            }
            if (protocol == PROTOCOL_RESPONSES) {
                if (auto error = validate_responses_background(body); !error.empty()) {
                    return error;
                }
            }

            prepare_headers(protocol, inbound_headers, outbound_headers);
            if (protocol == PROTOCOL_CHAT_COMPLETIONS) {
                if (auto error = normalize_chat_stream_options(body); !error.empty()) {
                    return error;
                }
                body["user"] = user_name;
            } else if (protocol == PROTOCOL_RESPONSES) {
                body["user"] = user_name;
            } else if (protocol == PROTOCOL_ANTHROPIC_MESSAGES) {
                auto& metadata = body["metadata"];
                if (metadata.is_null()) metadata = SJSON::JSObject {};
                if (!metadata.is_object()) return "Invalid metadata specified";
                metadata.object()["user_id"] = user_name;
            }

            return {};
        }
    };
} // namespace providers
