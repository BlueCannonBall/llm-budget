#pragma once

#include "provider.hpp"
#include "providers/deepseek.hpp"
#include "providers/openai.hpp"
#include "providers/opencode_go.hpp"
#include "providers/surplus_intelligence.hpp"
#include <array>
#include <memory>
#include <stddef.h>
#include <string>
#include <string_view>
#include <utility>

namespace providers {
    using ProviderSet = std::array<std::unique_ptr<Provider>, 4>;

    namespace detail {
        template <typename T>
        std::unique_ptr<Provider> make_provider(SJSON::JSObject& keys, std::string_view name) {
            if (auto key_it = keys.find(std::string(name)); key_it != keys.end()) {
                return std::make_unique<T>(std::move(key_it->second));
            }
            return std::make_unique<T>();
        }
    } // namespace detail

    inline ProviderSet init(SJSON::JSObject keys) {
        return {
            detail::make_provider<DeepSeekProvider>(keys, "deepseek"),
            detail::make_provider<OpenCodeGoProvider>(keys, "opencode-go"),
            detail::make_provider<OpenAIProvider>(keys, "openai"),
            detail::make_provider<SurplusIntelligenceProvider>(keys, "surplus-intelligence"),
        };
    }

    inline const Provider* find_provider(const ProviderSet& configured, std::string_view name) {
        for (const auto& provider : configured) {
            if (provider && provider->definition().name == name) {
                return provider.get();
            }
        }
        return nullptr;
    }

    inline const Provider* resolve_provider(const ProviderSet& configured, std::string_view requested, std::string_view& model) {
        std::string_view provider_name = "deepseek";
        model = requested;
        if (size_t slash = requested.find('/'); slash != std::string_view::npos) {
            provider_name = requested.substr(0, slash);
            model = requested.substr(slash + 1);
        }
        return find_provider(configured, provider_name);
    }
} // namespace providers
