#include "retreat_forge_window/output.hpp"

#include <charconv>
#include <format>

namespace retreat::forge_window {
namespace {

[[nodiscard]] std::string_view trimmed(std::string_view text) {
    constexpr std::string_view blanks = " \t\r\n";
    const std::size_t first = text.find_first_not_of(blanks);
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(blanks) - first + 1);
}

[[nodiscard]] std::optional<std::uint32_t> number(std::string_view text) {
    std::uint32_t value = 0;
    const char* const end = text.data() + text.size();
    const char* const begin = text.data();  // NOLINT(bugprone-suspicious-stringview-data-usage): `end` bounds it
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc{} || result.ptr != end) {
        return std::nullopt;
    }
    return value;
}

// `<done>/<total>`
[[nodiscard]] std::optional<Progress> counts(std::string_view text, std::string_view what) {
    const std::size_t slash = text.find('/');
    if (slash == std::string_view::npos) {
        return std::nullopt;
    }
    const auto done = number(text.substr(0, slash));
    const auto total = number(text.substr(slash + 1));
    if (!done.has_value() || !total.has_value()) {
        return std::nullopt;
    }
    return Progress{.done = *done, .total = *total, .what = std::string(trimmed(what))};
}

// The value after `prefix` when the line starts with it and something follows.
[[nodiscard]] std::optional<std::string> after(std::string_view line, std::string_view prefix) {
    if (!line.starts_with(prefix)) {
        return std::nullopt;
    }
    const std::string_view rest = trimmed(line.substr(prefix.size()));
    if (rest.empty()) {
        return std::nullopt;
    }
    return std::string(rest);
}

// The first word of `text` when it is a web address.
[[nodiscard]] std::string_view address_at(std::string_view text) {
    const std::string_view word = text.substr(0, text.find_first_of(" )"));
    return word.starts_with("http://") || word.starts_with("https://") ? word : std::string_view{};
}

}  // namespace

std::string plain(std::string_view line) {
    std::string kept;
    kept.reserve(line.size());
    for (std::size_t index = 0; index < line.size(); ++index) {
        if (line[index] == '\x1b') {
            for (++index; index < line.size(); ++index) {
                const char next = line[index];
                if ((next >= 'a' && next <= 'z') || (next >= 'A' && next <= 'Z')) {
                    break;
                }
            }
        } else {
            kept.push_back(line[index]);
        }
    }
    const std::size_t last = kept.find_last_not_of(" \t\r\n");
    kept.resize(last == std::string::npos ? 0 : last + 1);
    return kept;
}

std::optional<Progress> build_progress(std::string_view line) {
    const std::string_view text = trimmed(line);
    if (text.starts_with('[')) {
        const std::size_t end = text.find(']');
        if (end == std::string_view::npos) {
            return std::nullopt;
        }
        return counts(text.substr(1, end - 1), text.substr(end + 1));
    }
    constexpr std::string_view installing = "Installing ";
    if (text.starts_with(installing)) {
        const std::string_view rest = text.substr(installing.size());
        const std::size_t space = rest.find(' ');
        if (space != std::string_view::npos) {
            return counts(rest.substr(0, space), rest.substr(space + 1));
        }
    }
    return std::nullopt;
}

bool ends_building(std::string_view line) {
    const std::string_view text = trimmed(line);
    if (!text.starts_with("game: ")) {
        return false;
    }
    const std::size_t exe = text.find(".exe");
    return exe != std::string_view::npos && (exe + 4 == text.size() || text[exe + 4] == ' ');
}

std::optional<std::string> package_folder(std::string_view line) {
    return after(line, "package: folder: ");
}

std::optional<std::string> package_sizes(std::string_view line) {
    return after(line, "package: done: ");
}

std::vector<std::string> served_addresses(std::string_view line) {
    std::vector<std::string> found;
    constexpr std::string_view marker = "retreat-web: ";
    const std::size_t start = line.find(marker);
    if (start == std::string_view::npos) {
        return found;
    }
    const std::string_view rest = line.substr(start + marker.size());
    constexpr std::string_view players = "players open ";
    constexpr std::string_view here = "on this computer: ";
    if (rest.starts_with(players)) {
        if (const std::string_view url = address_at(rest.substr(players.size())); !url.empty()) {
            found.push_back(std::format("Other devices on your network: {}", url));
        }
    }
    if (const std::size_t at = rest.find(here); at != std::string_view::npos) {
        if (const std::string_view url = address_at(rest.substr(at + here.size())); !url.empty()) {
            found.push_back(std::format("This computer: {}", url));
        }
    }
    return found;
}

}  // namespace retreat::forge_window
