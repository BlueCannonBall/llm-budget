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
            if (auto buyer_cost_micro_it = usage.find("buyer_cost_micro"); buyer_cost_micro_it != usage.end() && buyer_cost_micro_it->second.is_number()) {
                if (buyer_cost_micro_it->second.number() >= 0 &&
                    std::isfinite(buyer_cost_micro_it->second.number()) &&
                    buyer_cost_micro_it->second.number() <= 9007199254740991.0 &&
                    std::trunc(buyer_cost_micro_it->second.number()) == buyer_cost_micro_it->second.number()) {
                    return (uint64_t) buyer_cost_micro_it->second.number() * 1000;
                }
            }
            return std::unexpected("invalid buyer_cost_micro");
        }
    };
} // namespace providers
