#include "provider.hpp"

namespace providers {
    std::expected<void, std::string_view> Provider::prepare_req(Protocol protocol, const pw::Headers& inbound_headers, pw::Headers& outbound_headers, SJSON::JSObject& body) const {
        if (protocol == PROTOCOL_CHAT_COMPLETIONS || protocol == PROTOCOL_RESPONSES) {
            outbound_headers["Authorization"] = {"Bearer " + api_key};
        } else if (protocol == PROTOCOL_ANTHROPIC_MESSAGES) {
            outbound_headers["x-api-key"] = {api_key};
            outbound_headers["anthropic-version"] = {"2023-06-01"};
            for (const auto* header : {"anthropic-version", "anthropic-beta"}) {
                if (auto header_it = inbound_headers.find(header); header_it != inbound_headers.end()) {
                    outbound_headers[header] = header_it->second;
                }
            }
        } else if (protocol == PROTOCOL_GOOGLE_GENERATIVE_LANGUAGE) {
            outbound_headers["x-goog-api-key"] = {api_key};
        }

        if (protocol == PROTOCOL_CHAT_COMPLETIONS) {
            if (auto stream_it = body.find("stream"); stream_it != body.end() && stream_it->second.is_boolean() && stream_it->second.boolean()) {
                SJSON::JSValue& stream_options = body["stream_options"];
                if (stream_options.is_null()) {
                    stream_options = SJSON::JSObject {};
                } else if (!stream_options.is_object()) {
                    return std::unexpected("stream_options must be an object");
                }
                stream_options.object()["include_usage"] = true;
            }
        }

        return {};
    }
} // namespace providers
