#pragma once

#include "../provider.hpp"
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

        // Rates and thresholds: https://opencode.ai/inference/go/v1/models
        // Checked December 23, 2026. K means 1,000. A '-' cache-write rate uses input pricing.
        // Permit all proxy protocols; Go decides which combinations it supports.
        inline static constexpr unsigned int permitted_protocols =
            PROTOCOL_CHAT_COMPLETIONS | PROTOCOL_ANTHROPIC_MESSAGES | PROTOCOL_RESPONSES | PROTOCOL_GOOGLE_GENERATIVE_LANGUAGE;

        inline static constexpr Model model_catalog[] {
            {
                .name = "iceman-contributor-free",
                .protocols = permitted_protocols,
                .rates = {.input = 0, .cached_read = 0, .output = 0, .cached_write = 0},
            },

            {
                .name = "glm-5.3-flash",
                .protocols = permitted_protocols,
                .rates = {.input = 150'000, .cached_read = 30'000, .output = 500'000, .cached_write = 150'000},
            },

            {
                .name = "glm-5.3",
                .protocols = permitted_protocols,
                .rates = {.input = 1'400'000, .cached_read = 260'000, .output = 4'400'000, .cached_write = 1'400'000},
            },

            {
                .name = "glm-5.3-fast",
                .protocols = permitted_protocols,
                .rates = {.input = 2'800'000, .cached_read = 520'000, .output = 8'800'000, .cached_write = 2'800'000},
            },

            {
                .name = "glm-5.4",
                .protocols = permitted_protocols,
                .rates = {.input = 1'400'000, .cached_read = 260'000, .output = 4'400'000, .cached_write = 1'400'000},
            },

            {
                .name = "kimi-k3.1-pro",
                .protocols = permitted_protocols,
                .rates = {.input = 2'000'000, .cached_read = 200'000, .output = 10'000'000, .cached_write = 2'000'000},
            },

            {
                .name = "kimi-k3.1-pro-fast",
                .protocols = permitted_protocols,
                .rates = {.input = 4'000'000, .cached_read = 400'000, .output = 20'000'000, .cached_write = 4'000'000},
            },

            {
                .name = "kimi-k3.2-flash",
                .protocols = permitted_protocols,
                .rates = {.input = 300'000, .cached_read = 6'000, .output = 1'200'000, .cached_write = 300'000},
            },

            {
                .name = "kimi-k3",
                .protocols = permitted_protocols,
                .rates = {.input = 3'000'000, .cached_read = 300'000, .output = 15'000'000, .cached_write = 3'000'000},
            },

            {
                .name = "longcat-2.5",
                .protocols = permitted_protocols,
                .rates = {.input = 300'000, .cached_read = 6'000, .output = 1'200'000, .cached_write = 0},
            },

            {
                .name = "hy4-flash",
                .protocols = permitted_protocols,
                .rates = {.input = 70'000, .cached_read = 3'000, .output = 281'000, .cached_write = 70'000},
            },

            {
                .name = "step-5",
                .protocols = permitted_protocols,
                .rates = {.input = 1'000'000, .cached_read = 100'000, .output = 2'700'000, .cached_write = 1'000'000},
            },

            {
                .name = "jev-1.14",
                .protocols = permitted_protocols,
                .rates = {.input = 42'000, .cached_read = 0, .output = 0, .cached_write = 42'000},
            },

            {
                .name = "jev-1.16",
                .protocols = permitted_protocols,
                .rates = {.input = 21'000, .cached_read = 0, .output = 0, .cached_write = 21'000},
            },

            {
                .name = "beam-contributor",
                .protocols = permitted_protocols,
                .rates = {.input = 0, .cached_read = 0, .output = 0, .cached_write = 0},
            },

            {
                .name = "minimax-m3.1-flash",
                .protocols = permitted_protocols,
                .rates = {.input = 150'000, .cached_read = 15'000, .output = 600'000, .cached_write = 150'000},
            },

            {
                .name = "minimax-m4",
                .protocols = permitted_protocols,
                .rates = {.input = 800'000, .cached_read = 50'000, .output = 3'100'000, .cached_write = 800'000},
            },

            {
                .name = "mimo-v2.6-flash",
                .protocols = permitted_protocols,
                .rates = {.input = 140'000, .cached_read = 2'800, .output = 280'000, .cached_write = 140'000},
            },

            {
                .name = "mimo-v2.6-pro",
                .protocols = permitted_protocols,
                .rates = {.input = 435'000, .cached_read = 3'625, .output = 870'000, .cached_write = 435'000},
            },

            {
                .name = "minimax-m3",
                .protocols = permitted_protocols,
                .rates = {.input = 300'000, .cached_read = 60'000, .output = 1'200'000, .cached_write = 300'000},
                .input_token_threshold = 512'000,
                .above_threshold_rates = {.input = 600'000, .cached_read = 120'000, .output = 2'400'000, .cached_write = 600'000},
            },

            {
                .name = "muse-ember-1.1",
                .protocols = permitted_protocols,
                .rates = {.input = 70'000, .cached_read = 2'000, .output = 350'000, .cached_write = 70'000},
            },

            {
                .name = "qwen3.8-max",
                .protocols = permitted_protocols,
                .rates = {.input = 2'000'000, .cached_read = 250'000, .output = 6'000'000, .cached_write = 2'500'000},
            },

            {
                .name = "qwen4-max",
                .protocols = permitted_protocols,
                .rates = {.input = 1'500'000, .cached_read = 75'000, .output = 4'500'000, .cached_write = 1'875'000},
            },

            {
                .name = "qwen3.8-flash",
                .protocols = permitted_protocols,
                .rates = {.input = 150'000, .cached_read = 16'000, .output = 470'000, .cached_write = 200'000},
            },

            {
                .name = "qwen3.7-plus",
                .protocols = permitted_protocols,
                .rates = {.input = 400'000, .cached_read = 40'000, .output = 1'600'000, .cached_write = 500'000},
                .input_token_threshold = 256'000,
                .above_threshold_rates = {.input = 1'200'000, .cached_read = 120'000, .output = 4'800'000, .cached_write = 1'500'000},
            },

            {
                .name = "deepseek-v4.1-flash-fast",
                .protocols = permitted_protocols,
                .rates = {.input = 300'000, .cached_read = 6'000, .output = 1'200'000, .cached_write = 300'000},
                .schedule = SCHEDULE_WEEKDAY_UTC_DOUBLED,
            },

            {
                .name = "deepseek-v4.1-flash",
                .protocols = permitted_protocols,
                .rates = {.input = 150'000, .cached_read = 3'000, .output = 600'000, .cached_write = 150'000},
                .schedule = SCHEDULE_WEEKDAY_UTC_DOUBLED,
            },

            {
                .name = "deepseek-v4-pro",
                .protocols = permitted_protocols,
                .rates = {.input = 660'000, .cached_read = 22'000, .output = 1'980'000, .cached_write = 660'000},
                .schedule = SCHEDULE_WEEKDAY_UTC_DOUBLED,
            },

            {
                .name = "gemini-4-argon",
                .protocols = permitted_protocols,
                .rates = {.input = 4'000'000, .cached_read = 200'000, .output = 20'000'000, .cached_write = 4'000'000},
            },

            {
                .name = "hy4",
                .protocols = permitted_protocols,
                .rates = {.input = 834'000, .cached_read = 42'000, .output = 2'501'000, .cached_write = 834'000},
            },

            {
                .name = "grok-4.7",
                .protocols = permitted_protocols,
                .rates = {.input = 2'000'000, .cached_read = 500'000, .output = 6'000'000, .cached_write = 2'000'000},
                .input_token_threshold = 200'000,
                .above_threshold_rates = {.input = 4'000'000, .cached_read = 1'000'000, .output = 12'000'000, .cached_write = 4'000'000},
            },

            {
                .name = "claude-haiku-5-5",
                .protocols = permitted_protocols,
                .rates = {.input = 100'000, .cached_read = 10'000, .output = 500'000, .cached_write = 125'000},
                .input_token_threshold = 100'000,
                .above_threshold_rates = {.input = 500'000, .cached_read = 50'000, .output = 2'500'000, .cached_write = 625'000},
            },

            {
                .name = "gpt-6-luna",
                .protocols = permitted_protocols,
                .rates = {.input = 100'000, .cached_read = 10'000, .output = 500'000, .cached_write = 125'000},
                .input_token_threshold = 272'000,
                .above_threshold_rates = {.input = 200'000, .cached_read = 20'000, .output = 750'000, .cached_write = 250'000},
            },

            {
                .name = "gpt-6-luna-decision",
                .protocols = permitted_protocols,
                .rates = {.input = 100'000, .cached_read = 10'000, .output = 0, .cached_write = 125'000},
                .input_token_threshold = 272'000,
                .above_threshold_rates = {.input = 200'000, .cached_read = 20'000, .output = 0, .cached_write = 250'000},
            },

            {
                .name = "gpt-5.6-luna",
                .protocols = permitted_protocols,
                .rates = {.input = 200'000, .cached_read = 20'000, .output = 1'200'000, .cached_write = 250'000},
                .input_token_threshold = 272'000,
                .above_threshold_rates = {.input = 400'000, .cached_read = 40'000, .output = 1'800'000, .cached_write = 500'000},
            },

            {
                .name = "gemini-decision-1",
                .protocols = permitted_protocols,
                .rates = {.input = 100'000, .cached_read = 0, .output = 0, .cached_write = 100'000},
            },

            {
                .name = "gemini-decision-2",
                .protocols = permitted_protocols,
                .rates = {.input = 100'000, .cached_read = 0, .output = 0, .cached_write = 100'000},
            },

            {
                .name = "gemini-embedding-2",
                .protocols = permitted_protocols,
                .rates = {.input = 200'000, .cached_read = 0, .output = 0, .cached_write = 200'000},
            },

            {
                .name = "qwen3-embedding-8b",
                .protocols = permitted_protocols,
                .rates = {.input = 10'000, .cached_read = 0, .output = 0, .cached_write = 10'000},
            },

            {
                .name = "text-embedding-3-small",
                .protocols = permitted_protocols,
                .rates = {.input = 20'000, .cached_read = 0, .output = 0, .cached_write = 20'000},
            },

            {
                .name = "subq-savant-1.4-free",
                .protocols = permitted_protocols,
                .rates = {.input = 0, .cached_read = 0, .output = 0, .cached_write = 0},
            },
        };

        enum GoPlan {
            GO_PLAN_GO,
            GO_PLAN_GO_PLUS,
        };

        struct GoAllowance {
            std::string_view model;
            uint16_t go_monthly_usd;
            uint16_t go_plus_monthly_usd;
        };

        // Separate plan allowances from token rates. Free models have no cap.
        // Both columns: https://opencode.ai/docs/console/go
        inline static constexpr GoAllowance go_allowances[] {
            {.model = "iceman-contributor-free", .go_monthly_usd = 0, .go_plus_monthly_usd = 0},
            {.model = "glm-5.3-flash", .go_monthly_usd = 60, .go_plus_monthly_usd = 180},
            {.model = "glm-5.3", .go_monthly_usd = 200, .go_plus_monthly_usd = 400},
            {.model = "glm-5.3-fast", .go_monthly_usd = 20, .go_plus_monthly_usd = 80},
            {.model = "glm-5.4", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "kimi-k3.1-pro", .go_monthly_usd = 60, .go_plus_monthly_usd = 120},
            {.model = "kimi-k3.1-pro-fast", .go_monthly_usd = 20, .go_plus_monthly_usd = 80},
            {.model = "kimi-k3.2-flash", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "kimi-k3", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "longcat-2.5", .go_monthly_usd = 60, .go_plus_monthly_usd = 240},
            {.model = "step-5", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "jev-1.14", .go_monthly_usd = 10, .go_plus_monthly_usd = 40},
            {.model = "jev-1.16", .go_monthly_usd = 10, .go_plus_monthly_usd = 40},
            {.model = "beam-contributor", .go_monthly_usd = 0, .go_plus_monthly_usd = 0},
            {.model = "hy4-flash", .go_monthly_usd = 100, .go_plus_monthly_usd = 200},
            {.model = "minimax-m3.1-flash", .go_monthly_usd = 20, .go_plus_monthly_usd = 80},
            {.model = "minimax-m4", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "mimo-v2.6-flash", .go_monthly_usd = 60, .go_plus_monthly_usd = 120},
            {.model = "mimo-v2.6-pro", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "minimax-m3", .go_monthly_usd = 60, .go_plus_monthly_usd = 180},
            {.model = "muse-ember-1.1", .go_monthly_usd = 60, .go_plus_monthly_usd = 240},
            {.model = "qwen3.8-max", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "qwen4-max", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "qwen3.8-flash", .go_monthly_usd = 30, .go_plus_monthly_usd = 90},
            {.model = "qwen3.7-plus", .go_monthly_usd = 60, .go_plus_monthly_usd = 180},
            {.model = "deepseek-v4.1-flash", .go_monthly_usd = 100, .go_plus_monthly_usd = 200},
            {.model = "deepseek-v4.1-flash-fast", .go_monthly_usd = 20, .go_plus_monthly_usd = 80},
            {.model = "deepseek-v4-pro", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "gemini-4-argon", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "hy4", .go_monthly_usd = 60, .go_plus_monthly_usd = 240},
            {.model = "grok-4.7", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "claude-haiku-5-5", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "gpt-6-luna", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "gpt-6-luna-decision", .go_monthly_usd = 10, .go_plus_monthly_usd = 40},
            {.model = "gpt-5.6-luna", .go_monthly_usd = 15, .go_plus_monthly_usd = 60},
            {.model = "gemini-decision-1", .go_monthly_usd = 10, .go_plus_monthly_usd = 40},
            {.model = "gemini-decision-2", .go_monthly_usd = 10, .go_plus_monthly_usd = 40},
            {.model = "gemini-embedding-2", .go_monthly_usd = 10, .go_plus_monthly_usd = 40},
            {.model = "qwen3-embedding-8b", .go_monthly_usd = 10, .go_plus_monthly_usd = 40},
            {.model = "text-embedding-3-small", .go_monthly_usd = 10, .go_plus_monthly_usd = 40},
            {.model = "subq-savant-1.4-free", .go_monthly_usd = 0, .go_plus_monthly_usd = 0},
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

        std::span<const Model> models() const override {
            return model_catalog;
        }

        std::optional<cost::Multiplier> multiplier(const Model& model) const override {
            if (!configured()) return std::nullopt;

            for (const auto& allowance : go_allowances) {
                if (allowance.model != model.name) continue;

                uint64_t monthly_usd;
                uint64_t plan_usd;
                if (go_plan == GO_PLAN_GO) {
                    monthly_usd = allowance.go_monthly_usd;
                    plan_usd = 10;
                } else {
                    monthly_usd = allowance.go_plus_monthly_usd;
                    plan_usd = 40;
                }
                if (!monthly_usd) return cost::Multiplier {0, 1};

                return cost::Multiplier {plan_usd, monthly_usd};
            }

            return std::nullopt;
        }

        std::string_view prepare_request(Protocol protocol, const pw::Headers& inbound_headers, pw::Headers& outbound_headers, SJSON::JSObject& body, const std::string& user_name) const override {
            if (auto error = Provider::prepare_request(protocol, inbound_headers, outbound_headers, body, user_name);
                !error.empty()) {
                return error;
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
