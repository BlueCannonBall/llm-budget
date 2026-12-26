#pragma once

#include "provider.hpp"
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <stdint.h>
#include <stdexcept>
#include <string_view>

namespace providers {
    namespace detail {
        // Reads one token counter. An absent counter, or a malformed one, yields
        // nothing and records the first malformed field; the caller keeps the
        // counters it could read.
        inline std::optional<uint64_t> token_count(const SJSON::JSObject& usage, std::string_view field, ParseError* warning = nullptr, std::string_view path = {}) {
            if (path.empty()) path = field;

            if (auto field_it = usage.find(std::string(field)); field_it != usage.end()) {
                // Optional cache-write metadata can explicitly report no count.
                if (field_it->second.is_null() && field == "cache_write_tokens") return 0;

                std::string_view defect;
                if (field_it->second.is_number()) {
                    double count = field_it->second.number();
                    if (!std::isfinite(count)) {
                        defect = "nonfinite_count";
                    } else if (count < 0) {
                        defect = "negative_count";
                    } else if (count > 9007199254740991.0) {
                        defect = "count_exceeds_exact_integer_range";
                    } else if (std::trunc(count) != count) {
                        defect = "fractional_count";
                    } else {
                        return (uint64_t) count;
                    }
                } else {
                    defect = "expected_number";
                }

                if (warning && warning->field.empty()) *warning = {path, defect};
            }
            return std::nullopt;
        }

        typedef unsigned __int128 uint128_t;

        inline bool add_product(uint128_t& total, uint64_t tokens, uint64_t rate) {
            uint128_t product = (uint128_t) tokens * rate;
            if (product > ~(uint128_t) 0 - total) return false;

            total += product;
            return true;
        }

        inline std::optional<uint64_t> ceil_ratio(uint128_t numerator, uint128_t denominator) {
            if (denominator == 0) return std::nullopt;

            uint128_t result = numerator / denominator + (numerator % denominator != 0);
            if (result > std::numeric_limits<uint64_t>::max()) return std::nullopt;

            return (uint64_t) result;
        }
    } // namespace detail

    // Output includes reasoning tokens; do not count them separately.
    struct TokenUsage {
        uint64_t cache_hit_tokens;
        uint64_t cache_miss_tokens;
        uint64_t output_tokens;
        // Cache writes are included in cache_miss_tokens, not added to total input.
        uint64_t cache_creation_tokens;

        // prompt_tokens is the inclusive input total. DeepSeek reports explicit hit
        // and miss counts; OpenAI nests the same counts under prompt_tokens_details.
        static TokenUsage from_chat_completions_usage(const SJSON::JSObject& usage, ParseError* warning = nullptr) {
            auto input = detail::token_count(usage, "prompt_tokens", warning);
            auto reads = detail::token_count(usage, "prompt_cache_hit_tokens", warning);
            auto misses = detail::token_count(usage, "prompt_cache_miss_tokens", warning);
            uint64_t output = detail::token_count(usage, "completion_tokens", warning).value_or(0);
            uint64_t writes = 0;

            if (auto details_it = usage.find("prompt_tokens_details"); details_it != usage.end() && details_it->second.is_object()) {
                const SJSON::JSObject& fields = details_it->second.object();
                if (!reads) reads = detail::token_count(fields, "cached_tokens", warning, "prompt_tokens_details.cached_tokens");
                writes = detail::token_count(fields, "cache_write_tokens", warning, "prompt_tokens_details.cache_write_tokens").value_or(0);
            }

            uint64_t reads_value = reads.value_or(0);
            uint64_t misses_value = misses.value_or(0);
            if (input) {
                // The inclusive total decides the uncached remainder.
                if (misses) {
                    misses_value = *misses;
                    reads_value = *input > misses_value ? *input - misses_value : 0;
                } else {
                    if (reads_value > *input) reads_value = 0;
                    misses_value = *input - reads_value;
                }
            }

            if (writes > misses_value) writes = misses_value;
            return TokenUsage {reads_value, misses_value, output, writes};
        }

        // input_tokens is the inclusive input total, and input_tokens_details holds
        // cache reads and writes that are subsets of it.
        static TokenUsage from_responses_usage(const SJSON::JSObject& usage, ParseError* warning = nullptr) {
            auto input = detail::token_count(usage, "input_tokens", warning);
            uint64_t output = detail::token_count(usage, "output_tokens", warning).value_or(0);
            uint64_t reads = 0;
            uint64_t writes = 0;

            if (auto details_it = usage.find("input_tokens_details"); details_it != usage.end() && details_it->second.is_object()) {
                const SJSON::JSObject& fields = details_it->second.object();
                reads = detail::token_count(fields, "cached_tokens", warning, "input_tokens_details.cached_tokens").value_or(0);
                writes = detail::token_count(fields, "cache_write_tokens", warning, "input_tokens_details.cache_write_tokens").value_or(0);
            }

            uint64_t uncached = writes;
            if (input) {
                if (reads > *input) reads = 0;
                uncached = *input - reads;
            }

            if (writes > uncached) writes = uncached;
            return TokenUsage {reads, uncached, output, writes};
        }

        // Gemini's promptTokenCount is the inclusive prompt total including cached
        // content. Tool-use prompts are a separate input counter, and thoughts are
        // output tokens billed alongside the visible candidates.
        static TokenUsage from_google_usage(const SJSON::JSObject& usage, ParseError* warning = nullptr) {
            auto input = detail::token_count(usage, "promptTokenCount", warning);
            uint64_t tool_use = detail::token_count(usage, "toolUsePromptTokenCount", warning).value_or(0);
            auto reads = detail::token_count(usage, "cachedContentTokenCount", warning);
            uint64_t output = detail::token_count(usage, "candidatesTokenCount", warning).value_or(0);
            uint64_t thoughts = detail::token_count(usage, "thoughtsTokenCount", warning).value_or(0);
            output += thoughts;

            uint64_t reads_value = reads.value_or(0);
            uint64_t misses_value = tool_use;
            if (input) {
                uint64_t total_input = *input + tool_use;
                if (reads_value > total_input) reads_value = 0;
                misses_value = total_input - reads_value;
            }

            return TokenUsage {reads_value, misses_value, output, 0};
        }

        // Messages reports disjoint counters: input_tokens excludes the cache counts,
        // while cache_creation_input_tokens is the cache-write count. An unreadable
        // field removes only its own charge.
        static TokenUsage from_anthropic_usage(const SJSON::JSObject& usage, ParseError* warning = nullptr) {
            uint64_t input = detail::token_count(usage, "input_tokens", warning).value_or(0);
            uint64_t reads = detail::token_count(usage, "cache_read_input_tokens", warning).value_or(0);
            uint64_t writes = detail::token_count(usage, "cache_creation_input_tokens", warning).value_or(0);
            uint64_t output = detail::token_count(usage, "output_tokens", warning).value_or(0);
            return TokenUsage {reads, input + writes, output, writes};
        }
    };

    // Integer picodollars per token preserve fractional nanodollar prices, e.g.
    // MiMo's $0.003625 / million cache reads = 3.625 nanodollars / token.
    struct Rates {
        uint64_t input;
        uint64_t cached_read;
        uint64_t output;
        uint64_t cached_write;
    };

    struct Model {
        std::string_view name;
        Rates rates;

        uint32_t input_token_threshold = 0;
        Rates above_threshold_rates {};
    };

    class CatalogProvider : public Provider {
    protected:
        explicit CatalogProvider(const ProviderDefinition& provider):
            Provider(provider) {}

        virtual std::span<const Model> models() const = 0;

        const Model* find_model(std::string_view name) const;

        static TokenUsage parse_usage(Protocol protocol, const SJSON::JSObject& usage, ParseError* warning = nullptr);

        static std::optional<uint64_t> calculate_rates(const Model& model, const TokenUsage& usage, uint64_t numerator = 1, uint64_t denominator = 1);

        std::optional<uint64_t> price_usage(std::string_view model_name, const SJSON::JSObject& usage, Protocol protocol, uint64_t numerator = 1, uint64_t denominator = 1, ParseError* warning = nullptr) const;

    public:
        bool supports_model(std::string_view model) const override;

        bool priceable(std::string_view model) const override;

        std::optional<uint64_t> cost_from_usage(std::string_view model, const SJSON::JSObject& usage, Protocol protocol, std::chrono::system_clock::time_point time, ParseError* warning = nullptr) const override;
    };
} // namespace providers
