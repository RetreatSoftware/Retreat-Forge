// Shared by the generator's source files; not part of the library's interface.
#pragma once

#include <string>

#include "retreat_forge_generator/files.hpp"
#include "retreat_forge_generator/project_plan.hpp"

namespace retreat::forge_generator {

// The files Forge generates from the selection: the module installer library, the optional-module glue list, the verify
// script that proves the load order. Added to `files` (and their paths to `generated`).
void add_selection_files(const PlanInput& input, FileMap& files);

// README.md and CLAUDE.md of the project.
[[nodiscard]] std::string readme_text(const PlanInput& input, const FileMap& files);
[[nodiscard]] std::string agent_guide_text(const PlanInput& input, const FileMap& files);

// `retreat-project.json` for `generated` (path -> fingerprint) and the pins found in `files`.
[[nodiscard]] std::string project_record_text(const PlanInput& input, const FileMap& files, const FileMap& generated);

}  // namespace retreat::forge_generator
