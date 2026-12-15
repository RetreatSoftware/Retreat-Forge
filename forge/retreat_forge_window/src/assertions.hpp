// The `assert.*` commands: what a script expects the screen to show (port of assertions.rs).
#pragma once

#include <expected>

#include "retreat_forge_generator/error.hpp"
#include "retreat_forge_window/command.hpp"
#include "retreat_forge_window/view.hpp"

namespace retreat::forge_window {

// Checks `command` against the screen. Commands that are not assertions pass.
[[nodiscard]] std::expected<void, GeneratorError> check_assertion(const Command& command, const View& view);

}  // namespace retreat::forge_window
