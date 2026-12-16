// Why a build or a game failed, in plain words, from what it printed (port of explain.rs; the causes are those of the
// C++ build). Pure. The full log is on the screen beside it, so this says what to do and quotes at most one line.
#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace retreat::forge_window {

[[nodiscard]] std::string explain(std::string_view command, std::optional<int> code, std::span<const std::string> log);

}  // namespace retreat::forge_window
