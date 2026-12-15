// A project's record, `retreat-project.json`: what the window shows of a game that was made before (port of
// `read_project`).
#pragma once

#include <expected>
#include <filesystem>
#include <map>
#include <optional>
#include <string>

#include "retreat_forge_generator/error.hpp"

namespace retreat::forge_run {

struct ProjectInfo {  // NOLINT(bugprone-exception-escape): the implicit constructor allocates; a failure is out of
                      // memory, which ends the program
    // The name it was created with.
    std::optional<std::string> name{};
    // `option -> choice` it was created with.
    std::map<std::string, std::string> options{};
};

// Reads the record of the project in `folder`; refuses a folder that holds none.
[[nodiscard]] std::expected<ProjectInfo, forge_generator::GeneratorError> read_project(
    const std::filesystem::path& folder);

}  // namespace retreat::forge_run
