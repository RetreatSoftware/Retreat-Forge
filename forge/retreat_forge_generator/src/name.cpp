#include "retreat_forge_generator/name.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>

namespace retreat::forge_generator {
namespace {

// Names the build or the game's building blocks already use: the Rust list of name.rs, and the folders of a project
// (`game`, `app`, `modules`) which a program of that name would collide with. Anything starting with `retreat_` is
// taken too (the libraries are `retreat_*`).
constexpr std::array<std::string_view, 19> taken_names = {
    "test", "core",    "std",   "alloc", "proc_macro", "bevy", "build", "game", "app", "modules",
    "all",  "install", "clean", "help",  "package",    "con",  "nul",   "aux",  "prn"};

[[nodiscard]] char lower(char character) {
    return (character >= 'A' && character <= 'Z') ? static_cast<char>(character - 'A' + 'a') : character;
}

[[nodiscard]] bool is_lower_letter(char character) {
    return character >= 'a' && character <= 'z';
}

[[nodiscard]] bool is_digit(char character) {
    return character >= '0' && character <= '9';
}

[[nodiscard]] std::string trimmed(std::string_view text) {
    const std::string_view blanks = " \t\r\n";
    const std::size_t first = text.find_first_not_of(blanks);
    if (first == std::string_view::npos) {
        return {};
    }
    const std::size_t last = text.find_last_not_of(blanks);
    return std::string(text.substr(first, last - first + 1));
}

}  // namespace

std::expected<ProjectName, GeneratorError> make_project_name(std::optional<std::string_view> asked,
                                                             std::string_view folder_name) {
    std::string text;
    if (asked.has_value()) {
        text = std::string(*asked);
    } else {
        if (folder_name.empty()) {
            return std::unexpected(GeneratorError{GeneratorErrorCode::InvalidRequest,
                                                  "the folder has no name to call the game by; give the game a name"});
        }
        text = std::string(folder_name);
    }
    std::string package = trimmed(text);
    for (char& character : package) {
        character = lower(character);
        if (character == ' ' || character == '-') {
            character = '_';
        }
    }
    const bool starts_with_letter = !package.empty() && is_lower_letter(package.front());
    const bool plain = std::ranges::all_of(
        package, [](char character) { return is_lower_letter(character) || is_digit(character) || character == '_'; });
    if (!starts_with_letter || !plain || package.size() > 50) {
        return std::unexpected(GeneratorError{
            GeneratorErrorCode::InvalidRequest,
            std::format("`{}` cannot name a game: start with a letter and use only letters a-z, digits, spaces, `-` or "
                        "`_` (at most 50); give the game another name",
                        text)});
    }
    // The name is also the game's vcpkg package name (`_` as `-`), which cannot start or end with `-` or have two in a
    // row, and cannot be a Windows device name or `default`.
    if (package.back() == '_' || package.find("__") != std::string::npos) {
        return std::unexpected(GeneratorError{
            GeneratorErrorCode::InvalidRequest,
            std::format("`{}` cannot name a game: two `_`, `-` or spaces in a row, or one at the end, give a name the "
                        "build tools refuse; give the game another name",
                        text)});
    }
    const bool device_port =
        package.size() == 4 && (package.starts_with("com") || package.starts_with("lpt")) && is_digit(package.back());
    if (std::ranges::find(taken_names, package) != taken_names.end() || package.starts_with("retreat_") ||
        package == "default" || device_port) {
        return std::unexpected(GeneratorError{
            GeneratorErrorCode::InvalidRequest,
            std::format("`{}` is a name the game's own building blocks use; give the game another name", package)});
    }
    std::string title;
    bool word_start = true;
    for (const char character : package) {
        if (character == '_') {
            if (!title.empty() && title.back() != ' ') {
                title.push_back(' ');
            }
            word_start = true;
            continue;
        }
        title.push_back(word_start && is_lower_letter(character) ? static_cast<char>(character - 'a' + 'A')
                                                                 : character);
        word_start = false;
    }
    while (!title.empty() && title.back() == ' ') {
        title.pop_back();
    }
    return ProjectName{std::move(package), std::move(title)};
}

}  // namespace retreat::forge_generator
