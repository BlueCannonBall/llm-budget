#include "cli.hpp"
#include "database.hpp"
#include <charconv>
#include <getopt.h>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <stdint.h>
#include <string>
#include <string_view>
#include <time.h>

constexpr int64_t nanos_per_dollar = 1'000'000'000;

static int64_t parse_nanodollars(std::string_view amount_text) {
    size_t decimal_pos = amount_text.find('.');
    std::string_view whole_text = amount_text.substr(0, decimal_pos);
    std::string_view fraction_text;
    if (decimal_pos != std::string_view::npos) fraction_text = amount_text.substr(decimal_pos + 1);
    if (whole_text.empty() || (decimal_pos != std::string_view::npos && fraction_text.empty()) || fraction_text.size() > 9 ||
        whole_text.front() == '-' || (!fraction_text.empty() && fraction_text.front() == '-')) {
        throw std::invalid_argument("Dollar amount must be nonnegative with at most nine decimal places");
    }

    int64_t whole = 0;
    int64_t fraction = 0;
    auto [whole_end, whole_error] = std::from_chars(whole_text.data(), whole_text.data() + whole_text.size(), whole);
    if (whole_error != std::errc {} || whole_end != whole_text.data() + whole_text.size()) {
        throw std::invalid_argument("Invalid dollar amount");
    }

    if (!fraction_text.empty()) {
        auto [fraction_end, fraction_error] = std::from_chars(fraction_text.data(), fraction_text.data() + fraction_text.size(), fraction);
        if (fraction_error != std::errc {} || fraction_end != fraction_text.data() + fraction_text.size()) {
            throw std::invalid_argument("Invalid dollar amount");
        }
    }

    for (size_t i = fraction_text.size(); i < 9; ++i) fraction *= 10;

    if (whole > (std::numeric_limits<int64_t>::max() - fraction) / nanos_per_dollar) {
        throw std::out_of_range("Dollar amount is too large");
    }

    return whole * nanos_per_dollar + fraction;
}

static void print_usage(std::ostream& out, const char* program) {
    out << "Usage:\n"
        << "  " << program << "                         Start the server\n"
        << "  " << program << " user add NAME --five-hour-limit DOLLARS --weekly-limit DOLLARS\n"
        << "  " << program << " user list\n"
        << "  " << program << " user show NAME\n"
        << "  " << program << " user usage NAME\n"
        << "  " << program << " user set-limits NAME --five-hour-limit DOLLARS --weekly-limit DOLLARS\n"
        << "  " << program << " key rotate NAME\n";
}

static std::string format_dollars(int64_t amount) {
    std::ostringstream out;
    out << amount / nanos_per_dollar << '.' << std::setfill('0') << std::setw(9) << amount % nanos_per_dollar;
    return out.str();
}

static void print_user(const User& user) {
    std::cout << user.id << '\t' << user.name << '\t'
              << format_dollars(user.usage_limits.five_hour_limit_nanodollars) << '\t'
              << format_dollars(user.usage_limits.weekly_limit_nanodollars) << '\n';
}

static void print_window_usage(std::string_view name, int64_t cost_nanodollars, int64_t limit_nanodollars, std::optional<std::chrono::system_clock::time_point> started_at, std::chrono::system_clock::duration duration, std::chrono::system_clock::time_point time) {
    std::cout << name << ": $" << format_dollars(cost_nanodollars) << " / $" << format_dollars(limit_nanodollars) << " (";
    if (limit_nanodollars == 0) {
        std::cout << "n/a: zero limit); no automatic reset (zero limit)\n";
        return;
    }

    std::cout << std::fixed << std::setprecision(2)
              << (long double) cost_nanodollars * 100 / limit_nanodollars << "%)";

    if (!started_at || time >= *started_at + duration) {
        std::cout << "; reset not scheduled\n";
        return;
    }

    auto reset_at = *started_at + duration;
    auto reset_seconds = std::chrono::floor<std::chrono::seconds>(reset_at);
    time_t timestamp = std::chrono::system_clock::to_time_t(reset_seconds);
    tm calendar_time {};
    if (!localtime_r(&timestamp, &calendar_time)) throw std::runtime_error("Cannot format reset time");
    std::cout << "; resets at " << std::put_time(&calendar_time, "%Y-%m-%d %H:%M:%S") << '.'
              << std::setfill('0') << std::setw(3)
              << std::chrono::duration_cast<std::chrono::milliseconds>(reset_at - reset_seconds).count()
              << ' ' << std::put_time(&calendar_time, "%Z %z") << '\n';
}

static User find_user(std::string_view name) {
    auto user = database::get_user_by_name(name);
    if (!user) throw std::invalid_argument("User not found: " + std::string(name));

    return *user;
}

static int run_command(int argc, char** argv) {
    if (argc < 3) {
        print_usage(std::cerr, argv[0]);
        return 2;
    }

    std::string_view group_name = argv[1];
    std::string_view command_name = argv[2];

    if (group_name == "user" && command_name == "list" && argc == 3) {
        database::init();
        for (const User& user : database::list_users()) print_user(user);
        return 0;
    }

    if (group_name == "user" && (command_name == "add" || command_name == "set-limits")) {
        if (argc < 4 || !*argv[3]) throw std::invalid_argument("Name must not be empty");

        static option options[] = {
            {"five-hour-limit", required_argument, nullptr, 'f'},
            {"weekly-limit", required_argument, nullptr, 'w'},
            {nullptr, 0, nullptr, 0},
        };
        std::optional<int64_t> five_hour;
        std::optional<int64_t> weekly;
        optind = 4;
        opterr = 0;
        int option;
        while ((option = getopt_long(argc, argv, "", options, nullptr)) != -1) {
            switch (option) {
            case 'f':
                if (five_hour) throw std::invalid_argument("Duplicate five-hour limit");
                five_hour = parse_nanodollars(optarg);
                break;

            case 'w':
                if (weekly) throw std::invalid_argument("Duplicate weekly limit");
                weekly = parse_nanodollars(optarg);
                break;

            default:
                throw std::invalid_argument("Unknown or incomplete limit option");
            }
        }
        if (optind != argc || !five_hour || !weekly) throw std::invalid_argument("Both limits are required");

        database::init();
        if (command_name == "add") {
            std::string key;
            user_id_t id = database::make_user(argv[3], *five_hour, *weekly, key);
            std::cout << "User ID: " << id << "\nAPI key: " << key << '\n';
        } else {
            User user = find_user(argv[3]);
            if (!database::set_usage_limits(user.id, *five_hour, *weekly)) throw std::runtime_error("User no longer exists");

            print_user(database::get_user(user.id).value());
        }

        return 0;
    }

    if (group_name == "user" && (command_name == "show" || command_name == "usage") && argc == 4) {
        if (!*argv[3]) throw std::invalid_argument("Name must not be empty");

        database::init();
        User user = find_user(argv[3]);
        if (command_name == "show") {
            print_user(user);
        } else {
            std::chrono::system_clock::time_point time = std::chrono::system_clock::now();
            std::optional<UserUsage> usage = database::get_user_usage(user.id, time);
            if (!usage) throw std::runtime_error("User no longer exists");

            std::cout << user.name << '\n';
            print_window_usage("Five-hour", usage->five_hour_cost_nanodollars, usage->limits.five_hour_limit_nanodollars, usage->limits.five_hour_window_started_at, std::chrono::hours {5}, time);
            print_window_usage("Weekly", usage->weekly_cost_nanodollars, usage->limits.weekly_limit_nanodollars, usage->limits.weekly_window_started_at, std::chrono::weeks {1}, time);
        }

        return 0;
    }

    if (group_name == "key" && command_name == "rotate" && argc == 4) {
        if (!*argv[3]) throw std::invalid_argument("Name must not be empty");

        database::init();
        User user = find_user(argv[3]);
        std::string key;
        if (!database::rotate_api_key(user.id, key)) throw std::runtime_error("User no longer exists");

        std::cout << "API key: " << key << '\n';
        return 0;
    }

    print_usage(std::cerr, argv[0]);
    return 2;
}

int run_cli(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        print_usage(std::cout, argv[0]);
        return 0;
    }

    try {
        return run_command(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}
