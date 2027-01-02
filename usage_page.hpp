#pragma once

#include "Polyweb/polyweb.hpp"
#include "database.hpp"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <format>
#include <fstream>
#include <iomanip>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <stdint.h>
#include <string>
#include <string_view>
#include <vector>

inline constexpr std::string_view usage_details_marker = "<!-- usage-details -->";

struct UsagePageAssets {
    std::string html;
    std::string css;
    std::string js;
    size_t details_offset;
};

inline std::string read_usage_page_asset(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    std::streampos file_size = file.tellg();
    if (file_size < 0) throw std::runtime_error(std::string("Could not read ") + path);
    std::string content((size_t) file_size, '\0');
    file.seekg(0);
    if (!file.read(content.data(), content.size())) {
        throw std::runtime_error(std::string("Could not read ") + path);
    }

    return content;
}

inline UsagePageAssets load_usage_page_assets() {
    UsagePageAssets assets {
        .html = read_usage_page_asset("web/usage.html"),
        .css = read_usage_page_asset("web/usage.css"),
        .js = read_usage_page_asset("web/usage.js"),
        .details_offset = 0,
    };
    assets.details_offset = assets.html.find(usage_details_marker);
    if (assets.details_offset == std::string::npos) {
        throw std::runtime_error("web/usage.html must contain the usage-details marker");
    }

    return assets;
}

inline pw::Response make_usage_asset_resp(pw::Request& req, std::string_view content, std::string_view content_type) {
    if (req.method != "GET") return pw::Response::make_basic(405, {{"Allow", {"GET"}}});

    return pw::Response(
        200,
        std::vector<char>(content.begin(), content.end()),
        {
            {"Content-Type", {std::string(content_type)}},
            {"Cache-Control", {"no-cache"}},
            {"X-Content-Type-Options", {"nosniff"}},
        });
}

inline pw::Response make_usage_page_resp(const UsagePageAssets& assets, uint16_t status_code, std::string_view details = {}) {
    std::vector<char> body;
    body.reserve(assets.html.size() - usage_details_marker.size() + details.size());
    body.insert(body.end(), assets.html.begin(), assets.html.begin() + assets.details_offset);
    body.insert(body.end(), details.begin(), details.end());
    body.insert(body.end(), assets.html.begin() + assets.details_offset + usage_details_marker.size(), assets.html.end());

    return pw::Response(
        status_code,
        std::move(body),
        {
            {"Content-Type", {"text/html; charset=utf-8"}},
            {"Cache-Control", {"no-store"}},
            {"Referrer-Policy", {"no-referrer"}},
            {"Content-Security-Policy", {"default-src 'none'; script-src 'self'; connect-src 'self'; style-src 'self'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'"}},
            {"X-Content-Type-Options", {"nosniff"}},
        });
}

inline std::string build_usage_details(const User& user, const UserUsage& usage, std::chrono::system_clock::time_point time) {
    auto build_row = [time](std::string_view name, int64_t cost, int64_t limit, std::optional<std::chrono::system_clock::time_point> started_at, std::chrono::system_clock::duration duration) {
        std::ostringstream result;
        result << "<tr><th scope=\"row\">" << name << "</th><td data-label=\"Used\">";
        if (limit == 0) {
            result << "n/a</td><td data-label=\"Reset\">No automatic reset";
        } else {
            long double percent = (long double) cost * 100 / limit;
            result << std::fixed << std::setprecision(2) << "<span>" << percent << "%</span>"
                   << "<progress max=\"100\" value=\"" << std::min(percent, 100.0L)
                   << "\" aria-label=\"" << name << " budget used\"></progress></td><td data-label=\"Reset\">";
            if (!started_at || time >= *started_at + duration) {
                result << "Not scheduled";
            } else {
                auto reset_at = std::chrono::ceil<std::chrono::seconds>(*started_at + duration);
                result << std::format("<time datetime=\"{:%FT%TZ}\">{:%F %T} UTC</time>", reset_at, reset_at);
            }
        }

        result << "</td></tr>";

        return result.str();
    };

    std::string result = "<h2>Usage for " + pw::xml_escape(user.name) + "</h2>";
    result += "<div class=\"table-scroll\"><table><thead><tr><th>Window</th><th>Used</th><th id=\"reset-timezone\">Reset (UTC)</th></tr></thead><tbody>";
    result += build_row("Five-hour", usage.five_hour_cost_nanodollars, usage.limits.five_hour_limit_nanodollars, usage.limits.five_hour_window_started_at, std::chrono::hours {5});
    result += build_row("Weekly", usage.weekly_cost_nanodollars, usage.limits.weekly_limit_nanodollars, usage.limits.weekly_window_started_at, std::chrono::weeks {1});
    result += "</tbody></table></div>";

    return result;
}

inline pw::Response handle_usage_req(const UsagePageAssets& assets, pw::Request& req) {
    if (req.method == "GET") return make_usage_page_resp(assets, 200);
    if (req.method != "POST") {
        auto resp = make_usage_page_resp(assets, 405);
        resp.headers["Allow"] = {"GET, POST"};
        return resp;
    }

    if (auto content_type_it = req.headers.find("Content-Type"); content_type_it == req.headers.end() || !pw::string::to_lower_copy(content_type_it->second.front()).starts_with("application/x-www-form-urlencoded")) {
        return make_usage_page_resp(assets, 400, "<p>Expected a form submission.</p>");
    }

    std::string body = req.body_to_string();
    if (body.size() > 256) return make_usage_page_resp(assets, 400, "<p>Invalid form submission.</p>");

    pw::QueryParameters form(body);
    std::optional<User> user;
    if (auto api_key_it = form->find("api_key"); api_key_it == form->end()) {
        return make_usage_page_resp(assets, 400, "<p>API key is required.</p>");
    } else if (!(user = database::get_user_by_api_key(api_key_it->second))) {
        return make_usage_page_resp(assets, 401, "<p>Invalid API key.</p>");
    }

    std::chrono::system_clock::time_point time = std::chrono::system_clock::now();
    std::optional<UserUsage> usage = database::get_user_usage(user->id, time);
    if (!usage) return make_usage_page_resp(assets, 500, "<p>Could not load usage. Please try again.</p>");

    return make_usage_page_resp(assets, 200, build_usage_details(*user, *usage, time));
}
