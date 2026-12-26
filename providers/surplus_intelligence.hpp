#pragma once

#include "../provider.hpp"
#include <cmath>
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
            if (config.is_string()) {
                api_key = std::move(config.string());
            }
        }

        std::expected<int64_t, CostError> cost_from_usage(const SJSON::JSObject& usage) const override {
            if (auto buyer_cost_micro_it = usage.find("buyer_cost_micro"); buyer_cost_micro_it == usage.end()) {
                return std::unexpected("missing buyer_cost_micro");
            } else if (buyer_cost_micro_it->second.is_number() &&
                       buyer_cost_micro_it->second.number() >= 0 &&
                       std::isfinite(buyer_cost_micro_it->second.number()) &&
                       buyer_cost_micro_it->second.number() <= 9007199254740991.0 &&
                       std::trunc(buyer_cost_micro_it->second.number()) == buyer_cost_micro_it->second.number()) {
                return (int64_t) buyer_cost_micro_it->second.number() * 1000;
            }
            return std::unexpected("invalid buyer_cost_micro");
        }
    };
} // namespace providers
