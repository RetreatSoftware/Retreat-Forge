// What the lines of a build or a game say (port of output.rs; the lines are those of the C++ build). Pure.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace retreat::forge_window {

// How far the build is.
struct Progress {
    std::uint32_t done = 0;
    std::uint32_t total = 0;
    // What is being built now.
    std::string what{};
    bool operator==(const Progress&) const = default;
};

// A line without terminal control sequences (`ESC [ ... letter`) and trailing blanks.
[[nodiscard]] std::string plain(std::string_view line);

// The build's progress line: `[12/345] Building CXX object x.obj` (ninja) or `Installing 3/12 zlib:x64...` (vcpkg).
[[nodiscard]] std::optional<Progress> build_progress(std::string_view line);

// Nothing is left to compile: the game is starting (`game: <path>.exe`, from scripts/game.mjs).
[[nodiscard]] bool ends_building(std::string_view line);

// The folder the project's packaging script made: `package: folder: <path>`.
[[nodiscard]] std::optional<std::string> package_folder(std::string_view line);

// What the packaging script says of the sizes once it is done: `package: done: <sizes>`.
[[nodiscard]] std::optional<std::string> package_sizes(std::string_view line);

// The addresses the game's server prints for browsers, as the screen shows them; empty for any other line.
[[nodiscard]] std::vector<std::string> served_addresses(std::string_view line);

}  // namespace retreat::forge_window
