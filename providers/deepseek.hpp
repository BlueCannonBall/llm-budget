#pragma once

#include "catalog_provider.hpp"

namespace providers {
    class DeepSeekProvider final : public CatalogProvider {
    protected:
        inline static constexpr ProviderDefinition provider_definition {
            .name = "deepseek",
            .chat_completions_base_url = "https://api.deepseek.com",
            .anthropic_messages_base_url = "https://api.deepseek.com/anthropic",
            .responses_base_url = "https://api.deepseek.com",
        };

        // Rates checked October 8, 2026. Direct Chinese holiday rules are independent of Go.
        // https://api-docs.deepseek.com/quick_start/pricing/
        // https://api-docs.deepseek.com/news/news260910/
        // https://api-docs.deepseek.com/news/news260813/
        // Canonical current IDs; retired Flash aliases are intentionally omitted.
        // https://api-docs.deepseek.com/guides/responses_api
        inline static constexpr Model model_catalog[] {
            {
                .name = "deepseek-flash",
                .rates = {.input = 150'000, .cached_read = 3'000, .output = 600'000, .cached_write = 150'000},
            },

            {
                .name = "deepseek-v4-pro",
                .rates = {.input = 660'000, .cached_read = 22'000, .output = 1'980'000, .cached_write = 660'000},
            },
        };

        // National days off in China's published 2026 holiday calendar. Weekend dates
        // need no separate entry. Make-up working weekends remain off-peak.
        // https://www.gov.cn/zhengce/zhengceku/202511/content_7047091.htm
        static bool is_chinese_public_holiday_2026(std::chrono::year_month_day day) {
            using namespace std::chrono;

            auto holiday = [day](unsigned int month, unsigned int first, unsigned int last) {
                return day.month() == std::chrono::month {month} && (unsigned int) day.day() >= first && (unsigned int) day.day() <= last;
            };

            return holiday(1, 1, 3) || holiday(2, 15, 23) || holiday(4, 4, 6) || holiday(5, 1, 5) || holiday(6, 19, 21) || holiday(9, 25, 27) || holiday(10, 1, 7);
        }

        static std::optional<bool> is_deepseek_peak(std::chrono::sys_seconds time) {
            using namespace std::chrono;
            // Peak hours are Mon-Fri, 01:00-04:00 and 06:00-10:00 UTC,
            // excluding Chinese public holidays (determined in Beijing time).
            sys_days beijing_day = floor<days>(time + 8h);
            year_month_day date {beijing_day};
            if (date.year() != 2026y) return std::nullopt; // No holiday calendar for other years.

            int hour_utc = duration_cast<hours>(time - floor<days>(time)).count();
            return weekday {beijing_day}.iso_encoding() <= 5 && !is_chinese_public_holiday_2026(date) && ((hour_utc >= 1 && hour_utc < 4) || (hour_utc >= 6 && hour_utc < 10));
        }

        std::span<const Model> models() const override {
            return model_catalog;
        }

    public:
        explicit DeepSeekProvider(SJSON::JSValue&& config = {}):
            CatalogProvider(provider_definition) {
            api_key = read_api_key(std::move(config));
        }

        std::optional<uint64_t> cost_from_usage(std::string_view model, const SJSON::JSObject& usage, Protocol protocol, std::chrono::system_clock::time_point time, ParseError* warning = nullptr) const override {
            auto seconds = std::chrono::floor<std::chrono::seconds>(time);
            auto peak = is_deepseek_peak(seconds);
            if (!peak) return std::nullopt;

            return price_usage(model, usage, protocol, *peak ? 2 : 1, 1, warning);
        }

        std::string_view prepare_request(Protocol protocol, const pw::Headers& inbound_headers, pw::Headers& outbound_headers, SJSON::JSObject& body, const std::string& user_name) const override {
            if (auto error = Provider::prepare_request(protocol, inbound_headers, outbound_headers, body, user_name);
                !error.empty()) {
                return error;
            }

            if (protocol == PROTOCOL_CHAT_COMPLETIONS) {
                body["user_id"] = user_name;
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
