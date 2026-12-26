#pragma once

#include "Polyweb/polyweb.hpp"
#include "SJSON/src/value.hpp"
#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace providers {
    enum Protocol : unsigned int {
        PROTOCOL_CHAT_COMPLETIONS = 1,
        PROTOCOL_ANTHROPIC_MESSAGES = 2,
        PROTOCOL_RESPONSES = 4,
        PROTOCOL_GOOGLE_GENERATIVE_LANGUAGE = 8,
    };

    struct ParseError {
        std::string_view field;
        std::string_view reason;
    };

    struct ProviderDefinition {
        std::string_view name;
        std::string_view chat_completions_base_url;
        std::string_view anthropic_messages_base_url;
        std::string_view responses_base_url;
        std::string_view google_generative_language_base_url;
    };

    class Provider {
    protected:
        // Request validation.
        static std::string_view validate_openai_tool(const SJSON::JSValue& tool, unsigned int namespace_depth);
        static std::string_view validate_google_tool(const SJSON::JSValue& tool);
        static std::string_view validate_tools(Protocol protocol, const SJSON::JSValue& tools);
        static std::string_view validate_request_tools(Protocol protocol, const SJSON::JSObject& body);
        static std::string_view validate_google_request(const SJSON::JSObject& body);
        static std::string_view validate_responses_background(const SJSON::JSObject& body);

        // Request normalization.
        static std::string_view normalize_service_tier(SJSON::JSObject& body);
        static void normalize_messages_cache_control(SJSON::JSObject& object);
        static void normalize_messages_content_cache_controls(SJSON::JSValue& content);
        static void normalize_messages_cache_controls(SJSON::JSObject& body);
        static void normalize_responses_cache_controls(SJSON::JSObject& body);
        static std::string_view normalize_chat_stream_options(SJSON::JSObject& body);

        // Outbound request preparation.
        void prepare_headers(Protocol protocol, const pw::Headers& inbound_headers, pw::Headers& outbound_headers) const;

        const ProviderDefinition* provider;
        std::string api_key;

        explicit Provider(const ProviderDefinition& provider):
            provider(&provider) {}

        static std::string read_api_key(SJSON::JSValue&& config) {
            if (config.is_string()) {
                return std::move(config.string());
            }
            return {};
        }

    public:
        virtual ~Provider() = default;

        const ProviderDefinition& definition() const {
            return *provider;
        }

        bool configured() const {
            return !api_key.empty();
        }

        virtual bool supports_model(std::string_view model) const = 0;

        virtual bool priceable(std::string_view model) const = 0;

        // An empty view indicates success; otherwise the view contains an error message.
        virtual std::string_view prepare_request(Protocol protocol, const pw::Headers& inbound_headers, pw::Headers& outbound_headers, SJSON::JSObject& body, const std::string&) const;

        virtual std::optional<uint64_t> cost_from_usage(std::string_view model, const SJSON::JSObject& usage, Protocol protocol, std::chrono::system_clock::time_point time, ParseError* warning = nullptr) const = 0;
    };
} // namespace providers
