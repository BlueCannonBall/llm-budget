#pragma once

#include "Polyweb/polyweb.hpp"
#include "SJSON/src/value.hpp"
#include <chrono>
#include <expected>
#include <string>
#include <string_view>
#include <utility>

enum Protocol {
    PROTOCOL_CHAT_COMPLETIONS,
    PROTOCOL_ANTHROPIC_MESSAGES,
    PROTOCOL_RESPONSES,
    PROTOCOL_GOOGLE_GENERATIVE_LANGUAGE,
};

namespace providers {
    using ParseError = std::string_view;

    struct ProviderDefinition {
        std::string_view name;
        std::string_view chat_completions_base_url;
        std::string_view anthropic_messages_base_url;
        std::string_view responses_base_url;
        std::string_view google_generative_language_base_url;
    };

    class Provider {
    protected:
        const ProviderDefinition* provider_definition;
        std::string api_key;

        explicit Provider(const ProviderDefinition& provider_definition):
            provider_definition(&provider_definition) {}

        static std::string read_api_key(SJSON::JSValue&& config) {
            if (config.is_string()) {
                return std::move(config.string());
            }
            return {};
        }

    public:
        virtual ~Provider() = default;

        const ProviderDefinition& definition() const {
            return *provider_definition;
        }

        bool configured() const {
            return !api_key.empty();
        }

        virtual std::expected<void, std::string_view> prepare_request(Protocol protocol, const pw::Headers& inbound_headers, pw::Headers& outbound_headers, SJSON::JSObject& body, const std::string&) const;

        virtual std::expected<uint64_t, ParseError> cost_from_usage(std::string_view model, const SJSON::JSObject& usage, Protocol protocol, std::chrono::system_clock::time_point time) const = 0;
    };
} // namespace providers
