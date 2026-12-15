// A command script (port of script.rs): one command per line, `#` starts a comment line, `{work}` stands for a folder
// the script may write in. It stops at the first refused command or failed assertion.
#pragma once

#include <expected>
#include <filesystem>
#include <string_view>

#include "retreat_forge_generator/error.hpp"
#include "retreat_forge_window/session.hpp"

namespace retreat::forge_window {

// Copies the fixture games into a script's work folder, which builds them and writes beside them.
[[nodiscard]] std::expected<void, forge_generator::GeneratorError> prepare_work(const std::filesystem::path& fixtures,
                                                                                const std::filesystem::path& work);

// Runs `text` (named `script` in errors) on `session`. `snapshot` writes nothing here; the browser harness takes the
// pictures.
[[nodiscard]] std::expected<void, forge_generator::GeneratorError> run_script(Session& session, std::string_view script,
                                                                              std::string_view text,
                                                                              const std::filesystem::path& work);

}  // namespace retreat::forge_window
