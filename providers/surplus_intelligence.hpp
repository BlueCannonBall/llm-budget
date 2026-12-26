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

    public:
        explicit SurplusIntelligenceProvider(SJSON::JSValue&& config = {}):
            Provider(provider_definition) {
            api_key = read_api_key(std::move(config));
        }

        std::expected<uint64_t, ParseError> cost_from_usage(std::string_view, const SJSON::JSObject& usage, Protocol, std::chrono::system_clock::time_point) const override {
            auto cost_it = usage.find("buyer_cost_micro");
            if (cost_it == usage.end() || !cost_it->second.is_number()) {
                return std::unexpected("missing usage.buyer_cost_micro");
            }

            double microdollars = cost_it->second.number();
            if (!std::isfinite(microdollars) || microdollars < 0 ||
                microdollars > 9007199254740991.0 ||
                std::trunc(microdollars) != microdollars) {
                return std::unexpected("invalid usage.buyer_cost_micro");
            }

            return (uint64_t) microdollars * 1000;
        }
    };
} // namespace providers
