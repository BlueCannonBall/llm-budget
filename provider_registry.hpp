#pragma once

#include "provider.hpp"
#include "providers/opencode_go.hpp"
#include "providers/surplus_intelligence.hpp"
#include <array>
#include <memory>
#include <stddef.h>
#include <string>
#include <string_view>
#include <utility>

namespace providers {
    using ProviderSet = std::array<std::unique_ptr<Provider>, 2>;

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
            detail::make_provider<OpenCodeGoProvider>(keys, "opencode-go"),
            detail::make_provider<SurplusIntelligenceProvider>(keys, "surplus-intelligence"),
        };
    }

    inline const Provider* resolve_provider(const ProviderSet& provider_set, std::string_view provider_qualified_model, std::string_view& model) {
        size_t offset = 0;

        size_t provider_name_delimiter_pos;
        if ((provider_name_delimiter_pos = provider_qualified_model.find('/', offset)) == std::string_view::npos ||
            provider_name_delimiter_pos == offset) {
            return nullptr;
        }
        std::string_view provider_name = provider_qualified_model.substr(offset, provider_name_delimiter_pos - offset);
        offset = provider_name_delimiter_pos + 1;

        if (offset == provider_qualified_model.size()) {
            return nullptr;
        }
        model = provider_qualified_model.substr(offset);

        for (const auto& provider : provider_set) {
            if (provider && provider->definition().name == provider_name) {
                return provider.get();
            }
        }
        return nullptr;
    }
} // namespace providers
