// The only place with Windows-specific names: environment variables and running a program. Native only.
#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace retreat::forge_disk {

// The value of an environment variable; nullopt when unset or empty.
[[nodiscard]] std::optional<std::string> environment_variable(const char* name);

// Runs `program` (found on the PATH) without a console window and returns its output (stdout and stderr together) when
// it exits with 0, else the output as the error.
[[nodiscard]] std::expected<std::string, std::string> run_program(const std::string& program,
                                                                  const std::vector<std::string>& arguments);

// Sets a variable for this process (tests point the checkouts at fake folders).
void set_environment_variable(const char* name, const char* value);

// A path from UTF-8 text (`std::filesystem::u8path` is deprecated).
[[nodiscard]] inline std::filesystem::path path_from_utf8(const std::string& text) {
    return {std::u8string(text.begin(), text.end())};
}

}  // namespace retreat::forge_disk
