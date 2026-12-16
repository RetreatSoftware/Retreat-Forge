// How a project's game is built and started: what to run in the project folder (port of play.rs). Pure but for looking
// at the project's files. Forge only starts the project's own scripts, so a project builds, plays and packages the same
// way without Forge.
//
// What runs (decided 2026-12-15, task F2; the C++ game has no Cargo):
//   build    `node scripts/cpp/cpp.mjs build native-release` (and `web-release` for the browser version), the builds
//   Play starts alone    `node scripts/game.mjs play [-- <game arguments>]`   (builds first, then starts the window)
//   local    the project's `play-local.bat`   (Windows; a server and two game windows; options -Port)
//   lan      the project's `play-lan.bat`     (Windows; serves the browser game; -Port -WebPort -LanAddress)
//   package  `node scripts/package.mjs [--out <folder>]` (Windows)
// `play.bat` is the generated launcher of the alone mode, so the two server scripts have their own names.
#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "retreat_forge_generator/error.hpp"

namespace retreat::forge_run {

using forge_generator::GeneratorError;

// A program to run in the project folder.
struct Invocation {
    std::string program{};
    std::vector<std::string> arguments{};

    // As one would type it.
    [[nodiscard]] std::string line() const;
    bool operator==(const Invocation&) const = default;
};

enum class PlayKind : std::uint8_t {
    // One window.
    Alone,
    // A server and two client windows.
    Local,
    // A server that serves the browser game to the local network.
    Lan,
};

struct PlayMode {
    PlayKind kind = PlayKind::Alone;
    // Alone: what goes to the game.
    std::vector<std::string> game_arguments{};
    std::optional<std::uint16_t> port{};
    std::optional<std::uint16_t> web_port{};
    std::optional<std::string> address{};
};

inline constexpr std::string_view build_script = "scripts/cpp/cpp.mjs";
inline constexpr std::string_view game_script = "scripts/game.mjs";
inline constexpr std::string_view package_script = "scripts/package.mjs";
inline constexpr std::string_view local_script = "play-local.bat";
inline constexpr std::string_view lan_script = "play-lan.bat";

// Refuses a folder that holds no Forge project.
[[nodiscard]] std::expected<void, GeneratorError> check_project(const std::filesystem::path& folder);

// What to run, one after the other, to build the project's game; `web`: the browser version too.
[[nodiscard]] std::expected<std::vector<Invocation>, GeneratorError> build_invocations(
    const std::filesystem::path& folder, bool web);

// What to run to package the project's game into `out` (none: the script's own default, `dist`). `windows`: whether
// this is Windows; the package's server is a Windows program for now.
[[nodiscard]] std::expected<Invocation, GeneratorError> package_invocation(
    const std::filesystem::path& folder, const std::optional<std::filesystem::path>& out, bool windows);

// What to run for `mode`. `windows`: whether this is Windows, which the project's server scripts need.
[[nodiscard]] std::expected<Invocation, GeneratorError> play_invocation(const std::filesystem::path& folder,
                                                                        const PlayMode& mode, bool windows);

}  // namespace retreat::forge_run
