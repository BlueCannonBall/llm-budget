#include "provider_registry.hpp"
#include <cassert>
#include <type_traits>

int main() {
    auto configured = providers::init({
        {"deepseek", "test-deepseek"},
        {"openai", "test-openai"},
        {"opencode-go", SJSON::JSObject {
            {"api_key", "test-go"},
            {"plan", "go"},
        }},
    });

    std::string_view model;
    const auto* direct = providers::resolve_provider(configured, "deepseek-flash", model);
    assert(direct && direct->definition().name == "deepseek" && model == "deepseek-flash" && direct->supports_model(model));

    for (std::string_view name : {
             "unknown/deepseek-flash",
             "deepseek/unknown-model",
             "opencode-go/",
             "gpt-4.1-mini",
         }) {
        std::string_view unresolved_model;
        const auto* unresolved = providers::resolve_provider(configured, name, unresolved_model);
        assert(!unresolved || !unresolved->supports_model(unresolved_model));
    }

    for (std::string_view name : {
             "deepseek/deepseek-flash",
             "openai/gpt-4.1-mini",
             "opencode-go/gpt-5.6-luna",
         }) {
        std::string_view selected_model;
        const auto* provider = providers::resolve_provider(configured, name, selected_model);
        assert(provider && provider->supports_model(selected_model));

        for (auto protocol : {
                 providers::PROTOCOL_CHAT_COMPLETIONS,
                 providers::PROTOCOL_RESPONSES,
                 providers::PROTOCOL_ANTHROPIC_MESSAGES,
                 providers::PROTOCOL_GOOGLE_GENERATIVE_LANGUAGE,
             }) {
            const auto& definition = provider->definition();
            std::string_view base_url = protocol == providers::PROTOCOL_CHAT_COMPLETIONS ? definition.chat_completions_base_url
                : protocol == providers::PROTOCOL_RESPONSES ? definition.responses_base_url
                : protocol == providers::PROTOCOL_ANTHROPIC_MESSAGES ? definition.anthropic_messages_base_url
                : definition.google_generative_language_base_url;
            if (base_url.empty()) {
                continue;
            }

            pw::Headers inbound_headers;
            pw::Headers outbound_headers;
            SJSON::JSObject body;
            auto error = provider->prepare_request(
                protocol, inbound_headers, outbound_headers, body, "alice");
            static_assert(std::is_same_v<decltype(error), std::string_view>);
            assert(error.empty());
            assert(!body.contains("prompt_cache_options"));

            if (protocol == providers::PROTOCOL_GOOGLE_GENERATIVE_LANGUAGE) {
                assert(outbound_headers.at("x-goog-api-key") == "test-go");

                SJSON::JSObject function_declaration {
                    {"name", "local_function"},
                    {"parameters", SJSON::JSObject {{"type", "object"}}},
                };
                SJSON::JSObject function_tool {
                    {"functionDeclarations", SJSON::JSArray {function_declaration}},
                };
                body["tools"] = SJSON::JSArray {function_tool};
                assert(provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());

                body["tools"] = SJSON::JSArray {
                    SJSON::JSObject {{"googleSearch", SJSON::JSObject {}}},
                };
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());

                body["tools"] = SJSON::JSArray {
                    SJSON::JSObject {
                        {"functionDeclarations", SJSON::JSArray {function_declaration}},
                        {"codeExecution", SJSON::JSObject {}},
                    },
                };
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());

                body["tools"] = SJSON::JSArray {
                    SJSON::JSObject {{"functionDeclarations", "invalid"}},
                };
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());

                body["tools"] = SJSON::JSArray {
                    SJSON::JSObject {{"functionDeclarations", SJSON::JSArray {
                        SJSON::JSObject {{"parameters", SJSON::JSObject {}}},
                    }}},
                };
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());

                body["tools"] = SJSON::JSArray {
                    SJSON::JSObject {{"functionDeclarations", SJSON::JSArray {"invalid"}}},
                };
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());

                body["tools"] = SJSON::JSArray {function_tool};
                body["cachedContent"] = "cachedContents/one";
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());
                body["cachedContent"] = "";
                assert(provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());
                body.erase("cachedContent");

                body["generationConfig"] = SJSON::JSObject {
                    {"responseModalities", SJSON::JSArray {"TEXT"}},
                };
                assert(provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());
                body["generationConfig"] = SJSON::JSObject {
                    {"responseModalities", SJSON::JSArray {"TEXT", "IMAGE"}},
                };
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());
                body["generationConfig"] = SJSON::JSObject {{"responseModalities", "TEXT"}};
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());

                continue;
            }

            body["tools"] = SJSON::JSArray {
                SJSON::JSObject {{"type", "web_search"}},
            };
            error = provider->prepare_request(
                protocol, inbound_headers, outbound_headers, body, "alice");
            assert(!error.empty());

            SJSON::JSObject namespace_tool {
                {"type", "namespace"},
                {"name", "local_group"},
                {"tools", SJSON::JSArray {
                    SJSON::JSObject {
                        {"type", "function"},
                        {"name", "nested_function"},
                        {"parameters", SJSON::JSObject {{"type", "object"}}},
                    },
                    SJSON::JSObject {{"type", "custom"}, {"name", "nested_custom"}},
                }},
            };
            body["tools"] = SJSON::JSArray {namespace_tool};
            error = provider->prepare_request(
                protocol, inbound_headers, outbound_headers, body, "alice");
            if (protocol == providers::PROTOCOL_ANTHROPIC_MESSAGES) {
                assert(!error.empty());
            } else {
                assert(error.empty());

                body["tools"] = SJSON::JSArray {
                    SJSON::JSObject {
                        {"type", "namespace"},
                        {"name", "hosted_group"},
                        {"tools", SJSON::JSArray {SJSON::JSObject {{"type", "web_search"}}}},
                    },
                };
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());

                body["tools"] = SJSON::JSArray {
                    SJSON::JSObject {{"type", "namespace"}, {"name", "missing_tools"}},
                };
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());

                SJSON::JSObject nested_tool {{"type", "function"}, {"name", "leaf"}};
                for (unsigned int depth = 0; depth < 32; ++depth) {
                    nested_tool = SJSON::JSObject {
                        {"type", "namespace"},
                        {"name", "level"},
                        {"tools", SJSON::JSArray {nested_tool}},
                    };
                }
                body["tools"] = SJSON::JSArray {nested_tool};
                assert(!provider->prepare_request(
                    protocol, inbound_headers, outbound_headers, body, "alice").empty());
            }
        }
    }

    for (std::string_view name : {
             "deepseek/deepseek-flash",
             "openai/gpt-6.1-sol",
             "opencode-go/gpt-5.6-luna",
         }) {
        std::string_view selected_model;
        const auto* provider = providers::resolve_provider(configured, name, selected_model);
        assert(provider && provider->supports_model(selected_model));
        pw::Headers inbound_headers;
        pw::Headers outbound_headers;

        SJSON::JSObject default_options {
            {"prompt_cache_options", SJSON::JSObject {{"mode", "implicit"}}},
            {"input", "plain text"},
        };
        assert(provider->prepare_request(
            providers::PROTOCOL_RESPONSES, inbound_headers, outbound_headers, default_options, "alice").empty());
        assert(default_options.at("prompt_cache_options").object().at("ttl").string() == "30m");
        assert(default_options.at("prompt_cache_options").object().at("mode").string() == "implicit");
        assert(default_options.at("input").string() == "plain text");

        SJSON::JSObject legacy {
            {"prompt_cache_retention", "24h"},
            {"messages", SJSON::JSArray {}},
        };
        assert(provider->prepare_request(
            providers::PROTOCOL_CHAT_COMPLETIONS, inbound_headers, outbound_headers, legacy, "alice").empty());
        assert(legacy.at("prompt_cache_retention").string() == "24h");
        assert(!legacy.contains("prompt_cache_options"));

        for (const auto* ttl : {"12h", "30m"}) {
            SJSON::JSObject marker {{"mode", "explicit"}, {"ttl", ttl}};
            SJSON::JSArray content {
                SJSON::JSObject {
                    {"type", "input_text"}, {"text", "stable"},
                    {"prompt_cache_breakpoint", marker},
                },
                SJSON::JSObject {
                    {"type", "input_text"}, {"text", "default lifetime"},
                    {"prompt_cache_breakpoint", SJSON::JSObject {{"mode", "explicit"}}},
                },
                SJSON::JSObject {{"type", "input_text"}, {"text", "dynamic"}},
            };
            SJSON::JSObject body {
                {"prompt_cache_options", SJSON::JSObject {
                    {"mode", "explicit"}, {"ttl", ttl}, {"prewarm", true},
                }},
                {"prompt_cache_retention", "24h"},
                {"input", SJSON::JSArray {
                    SJSON::JSObject {{"role", "developer"}, {"content", content}},
                    SJSON::JSObject {{"role", "user"}, {"content", content}},
                    SJSON::JSObject {
                        {"type", "function_call"}, {"arguments", "{\"ttl\":\"12h\"}"},
                        {"content", content},
                    },
                }},
            };
            auto error = provider->prepare_request(
                providers::PROTOCOL_RESPONSES, inbound_headers, outbound_headers, body, "alice");
            assert(error.empty());
            const auto& options = body.at("prompt_cache_options").object();
            assert(options.at("ttl").string() == "30m");
            assert(options.at("mode").string() == "explicit");
            assert(options.at("prewarm").boolean());
            assert(body.at("prompt_cache_retention").string() == "24h");
            const auto& input = body.at("input").array();
            for (size_t i = 0; i < 2; ++i) {
                const auto& blocks = input[i].object().at("content").array();
                for (size_t j = 0; j < 2; ++j) {
                    const auto& breakpoint_object = blocks[j].object().at("prompt_cache_breakpoint").object();
                    assert(breakpoint_object.at("ttl").string() == "30m");
                    assert(breakpoint_object.at("mode").string() == "explicit");
                }
                assert(!blocks[2].object().contains("prompt_cache_breakpoint"));
            }
            assert(input[2].object().at("arguments").string() == "{\"ttl\":\"12h\"}");
            const auto& untouched = input[2].object().at("content").array();
            assert(untouched[0].object().at("prompt_cache_breakpoint").object().at("ttl").string() == ttl);

            // A breakpoint override must be normalized even without top-level options.
            body.erase("prompt_cache_options");
            body["input"] = SJSON::JSArray {
                SJSON::JSObject {{"role", "user"}, {"content", content}},
            };
            error = provider->prepare_request(
                providers::PROTOCOL_RESPONSES, inbound_headers, outbound_headers, body, "alice");
            assert(error.empty());
            assert(!body.contains("prompt_cache_options"));
            const auto& blocks = body.at("input").array()[0].object().at("content").array();
            assert(blocks[0].object().at("prompt_cache_breakpoint").object().at("ttl").string() == "30m");
        }
    }
}
