// What playing in browsers needs besides building the game natively, checked before it starts so that the window can
// say what to install (port of lan_tools.rs; for the C++ game the browser build needs Node and Emscripten). Forge
// installs nothing and changes no system setting.
#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "retreat_forge_generator/error.hpp"

namespace retreat::forge_window {

// What the computer has.
struct Found {
    bool node = false;
    // The version of the Emscripten found (`EMSDK`, else C:/emsdk); none: not installed.
    std::optional<std::string> emsdk{};
};

// The Emscripten version the game's pinned CoreSDK asks for (`"emsdk": "6.0.6"` of its toolchain.json); none when the
// text names none.
[[nodiscard]] std::optional<std::string> pinned_emsdk(std::string_view toolchain_json);

// Each missing thing with the command that adds it. Pure. Without a wanted version, any Emscripten is enough.
[[nodiscard]] std::vector<std::string> missing(const Found& found, const std::optional<std::string>& wanted_emsdk);

// Refuses, with what to do, when the project cannot be built for browsers here.
[[nodiscard]] std::expected<void, forge_generator::GeneratorError> check_browser_tools(
    const std::filesystem::path& folder);

}  // namespace retreat::forge_window
