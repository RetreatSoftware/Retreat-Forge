// A project's name: its package (and executable) name and its title (port of name.rs).
#pragma once

#include <expected>
#include <optional>
#include <string>
#include <string_view>

#include "retreat_forge_generator/error.hpp"

namespace retreat::forge_generator {

struct ProjectName {
    // Lowercase letters, digits and `_`: `my_game`.
    std::string package{};
    // For the window and the documents: `My Game`.
    std::string title{};

    ProjectName() = default;
    ProjectName(std::string package_name, std::string display_title)
        : package(std::move(package_name)), title(std::move(display_title)) {}
    bool operator==(const ProjectName&) const = default;
};

// From `asked`, or else from `folder_name` (the last part of the project's folder). Spaces and `-` become `_`.
// Refuses what a CMake target or a Retreat name cannot be: see the message.
[[nodiscard]] std::expected<ProjectName, GeneratorError> make_project_name(std::optional<std::string_view> asked,
                                                                           std::string_view folder_name);

}  // namespace retreat::forge_generator
