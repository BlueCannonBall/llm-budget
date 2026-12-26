#include "catalog_provider.hpp"

namespace providers {
    const Model* CatalogProvider::find_model(std::string_view name) const {
        for (const auto& model : models()) {
            if (model.name == name) {
                return &model;
            }
        }
        return nullptr;
    }

    TokenUsage CatalogProvider::parse_usage(Protocol protocol, const SJSON::JSObject& usage, ParseError* warning) {
        switch (protocol) {
        case PROTOCOL_CHAT_COMPLETIONS:
            return TokenUsage::from_chat_completions_usage(usage, warning);

        case PROTOCOL_ANTHROPIC_MESSAGES:
            return TokenUsage::from_anthropic_usage(usage, warning);

        case PROTOCOL_RESPONSES:
            return TokenUsage::from_responses_usage(usage, warning);

        case PROTOCOL_GOOGLE_GENERATIVE_LANGUAGE:
            return TokenUsage::from_google_usage(usage, warning);

        default:
            throw std::invalid_argument("Unknown usage protocol");
        }
    }

    std::optional<uint64_t> CatalogProvider::calculate_rates(const Model& model, const TokenUsage& usage, uint64_t numerator, uint64_t denominator) {
        if (denominator == 0 || usage.cache_creation_tokens > usage.cache_miss_tokens || usage.cache_hit_tokens > std::numeric_limits<uint64_t>::max() - usage.cache_miss_tokens) {
            return std::nullopt;
        }

        uint64_t input = usage.cache_hit_tokens + usage.cache_miss_tokens;
        const Rates* rates = &model.rates;
        if (model.input_token_threshold && input > model.input_token_threshold) {
            rates = &model.above_threshold_rates;
        }

        detail::uint128_t total = 0;
        if (!detail::add_product(total, usage.cache_miss_tokens - usage.cache_creation_tokens, rates->input) || !detail::add_product(total, usage.cache_hit_tokens, rates->cached_read) || !detail::add_product(total, usage.output_tokens, rates->output) || !detail::add_product(total, usage.cache_creation_tokens, rates->cached_write)) {
            return std::nullopt;
        }

        if (numerator == 0) return 0;
        if (numerator != 1 && total > ~(detail::uint128_t) 0 / numerator) return std::nullopt;

        return detail::ceil_ratio(total * numerator, (detail::uint128_t) 1000 * denominator);
    }

    std::optional<uint64_t> CatalogProvider::price_usage(std::string_view model_name, const SJSON::JSObject& usage, Protocol protocol, uint64_t numerator, uint64_t denominator, ParseError* warning) const {
        const Model* model = find_model(model_name);
        if (!model) return std::nullopt;

        TokenUsage token_usage = parse_usage(protocol, usage, warning);
        return calculate_rates(*model, token_usage, numerator, denominator);
    }

    bool CatalogProvider::supports_model(std::string_view model) const {
        return find_model(model) != nullptr;
    }

    bool CatalogProvider::priceable(std::string_view model) const {
        return find_model(model) != nullptr;
    }

    std::optional<uint64_t> CatalogProvider::cost_from_usage(std::string_view model, const SJSON::JSObject& usage, Protocol protocol, std::chrono::system_clock::time_point time, ParseError* warning) const {
        (void) time;
        return price_usage(model, usage, protocol, 1, 1, warning);
    }
} // namespace providers
