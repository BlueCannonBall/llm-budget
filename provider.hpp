#pragma once

#include "Polyweb/polyweb.hpp"
#include "SJSON/src/value.hpp"
#include <expected>
#include <stdint.h>
#include <string>
#include <string_view>

enum Protocol {
    PROTOCOL_CHAT_COMPLETIONS,
    PROTOCOL_ANTHROPIC_MESSAGES,
    PROTOCOL_RESPONSES,
    PROTOCOL_GOOGLE_GENERATIVE_LANGUAGE,
};

namespace providers {
    using CostError = std::string_view;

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

    public:
        virtual ~Provider() = default;

        const ProviderDefinition& definition() const {
            return *provider_definition;
        }

        bool configured() const {
            return !api_key.empty();
        }

        virtual std::expected<void, std::string_view> prepare_req(Protocol protocol, const pw::Headers& inbound_headers, pw::Headers& outbound_headers, SJSON::JSObject& body) const;

        virtual std::expected<int64_t, CostError> cost_from_usage(const SJSON::JSObject& usage) const = 0;
    };
} // namespace providers
