// The files of a project, prepared in memory from a template (port of `project_files` in project.rs). Pure: the
// template's files, the pinned checkouts' files and the catalog come in as values; `retreat_forge_disk` reads and
// writes them.
//
// Who owns what (decided 2026-12-15, task F1; the record is CLAUDE.md "C++ generator"):
//  - GENERATED files (`ProjectPlan::generated`) are Forge's: the build files, scripts, documents, the module installer.
//  Their
//    fingerprints go into `retreat-project.json`, so generating again can tell an untouched file from an edited one.
//  - Everything else comes from the template once and is the project's own, never rewritten.
#pragma once

#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "retreat_forge_generator/catalog.hpp"
#include "retreat_forge_generator/error.hpp"
#include "retreat_forge_generator/files.hpp"
#include "retreat_forge_generator/name.hpp"
#include "retreat_forge_generator/selection.hpp"
#include "retreat_forge_generator/template_spec.hpp"

namespace retreat::forge_generator {

// The project's record, at the project's root: what it was made from and which files are Forge's.
inline constexpr std::string_view project_file = "retreat-project.json";

// Where the pins live in a project (and in the template): `url <git url>` and `commit <40 hex>` lines.
inline constexpr std::string_view coresdk_pin_path = "game/coresdk.pin";
inline constexpr std::string_view engine_pin_path = "game/engine.pin";
inline constexpr std::string_view modules_pin_path = "game/modules.pin";

struct PlanInput {  // NOLINT(bugprone-exception-escape): the implicit constructor allocates; a failure is out of
                    // memory, which ends the program
    TemplateSpec spec{};
    Selection selection{};
    ProjectName name{};
    // The resolver's plan for the game's modules (install order).
    modules_resolver::Plan plan{};
    Catalog catalog{};
    // What the template contributes, by project path: its `copy` folders and the pins (the disk layer reads them).
    FileMap template_files{};
    // From the pinned checkouts, by project path: `.clang-format`, `.clang-tidy` (CoreSDK's canonical copies) and
    // `game/vcpkg.json` (the pinned engine's dependency list).
    FileMap checkout_files{};
    // The template's own commit, when it is a git checkout.
    std::optional<std::string> template_commit{};
};

struct ProjectPlan {  // NOLINT(bugprone-exception-escape): the implicit constructor allocates; a failure is out of
                      // memory, which ends the program
    // Every file of the project.
    FileMap files{};
    // The paths of the files Forge owns (all but the template's), sorted.
    std::vector<std::string> generated{};
};

[[nodiscard]] std::expected<ProjectPlan, GeneratorError> plan_project(const PlanInput& input);

// The commit line of a `.pin` file's text; empty when it has none that is 40 hex characters.
[[nodiscard]] std::string pin_commit(std::string_view pin_text);

}  // namespace retreat::forge_generator
