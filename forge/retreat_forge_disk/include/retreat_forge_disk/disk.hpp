// Forge's contact with the machine: reading a template folder, fetching the pinned checkouts with git, writing a
// project (port of the disk parts of project.rs, template.rs and catalog.rs). Native only: the rules are in
// retreat_forge_generator.
//
// Steps of `create`: read the template -> select -> name -> check the folder -> fetch the checkouts the template pins
// and read the module catalog -> resolve the modules -> plan the files -> write them. Everything is checked before the
// first file is written, so a refused request leaves the disk untouched.
#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "retreat_forge_generator/catalog.hpp"
#include "retreat_forge_generator/error.hpp"
#include "retreat_forge_generator/files.hpp"
#include "retreat_forge_generator/project_plan.hpp"
#include "retreat_forge_generator/selection.hpp"

namespace retreat::forge_disk {

using forge_generator::Choice;
using forge_generator::GeneratorError;

// A template folder read from disk.
struct LoadedTemplate {  // NOLINT(bugprone-exception-escape): the implicit constructor allocates; a failure is out of
                         // memory, which ends the program
    std::filesystem::path folder{};
    forge_generator::TemplateSpec spec{};
    // What a project takes from it (`copy` of template.json and the pins), by project path.
    forge_generator::FileMap files{};
    // Its git commit, when it is a checkout and git is installed.
    std::optional<std::string> commit{};
};

struct CreateRequest {
    std::filesystem::path template_folder{};
    // Where the project goes: a folder that does not exist yet, or an empty one (`update`: a project made by Forge).
    std::filesystem::path folder{};
    // Empty: the folder's name.
    std::optional<std::string> name{};
    // `(option, choice)`; an option left out takes the template's default (`update`: the project's current choice).
    std::vector<Choice> choices{};
};

// The game's own code of a module the project no longer has. Forge never deletes it.
struct LeftCode {  // NOLINT(bugprone-exception-escape): the implicit constructor allocates; a failure is out of memory,
                   // which ends the program
    std::string module{};
    // Path in the project (the `directory` of the optional module in template.json).
    std::string path{};
};

// What `update` did.
struct UpdateReport {
    std::vector<std::string> written{};
    std::vector<std::string> removed{};
    std::vector<std::string> added{};
    std::vector<LeftCode> left{};
};

// Where the template is when nobody names one: the `RETREAT_TEMPLATE` environment variable, else the Retreat-Arena
// folder next to Retreat-Forge's repository.
[[nodiscard]] std::filesystem::path default_template_folder();

[[nodiscard]] std::expected<LoadedTemplate, GeneratorError> read_template(const std::filesystem::path& folder);

// The folder must be new or empty, and outside the template.
[[nodiscard]] std::expected<void, GeneratorError> check_folder(const std::filesystem::path& folder,
                                                               const std::filesystem::path& template_folder);

// Everything `plan_project` needs from the machine for `loaded`: the pinned checkouts (fetched once per PC), the module
// catalog and the tool files. Refuses pins that disagree (CoreSDK of the engine, engine of the modules).
struct Checkouts {  // NOLINT(bugprone-exception-escape): the implicit constructor allocates; a failure is out of
                    // memory, which ends the program
    forge_generator::Catalog catalog{};
    forge_generator::FileMap files{};
};
[[nodiscard]] std::expected<Checkouts, GeneratorError> load_checkouts(const LoadedTemplate& loaded,
                                                                      std::string_view package);

// Creates the project and returns what was chosen. On an error nothing was written.
[[nodiscard]] std::expected<forge_generator::Selection, GeneratorError> create(const CreateRequest& request);

// Generates a project made by Forge again (after a selection change, a pin bump in the template or a newer Forge):
// writes the generated files again, removes the generated files that no longer exist, adds template files that are
// missing and never touches any other file. Refuses, naming them, when the user edited a generated file.
[[nodiscard]] std::expected<UpdateReport, GeneratorError> update(const CreateRequest& request);

// What the disk side runs instead of a program (git) it would start, for tests that must not wait for git or the
// network; null, the default, starts the real program. It gets the program and its arguments and returns the output, or
// the output as the error when the program failed.
using ProgramStandIn = std::expected<std::string, std::string> (*)(const std::string& program,
                                                                   const std::vector<std::string>& arguments);
void set_program_stand_in(ProgramStandIn stand_in);

// `.git` aside, writes `files` into `folder` (new or empty) through a sibling staging folder, so a failure part way
// leaves no half project.
[[nodiscard]] std::expected<void, GeneratorError> write_project(const std::filesystem::path& folder,
                                                                const forge_generator::FileMap& files);

}  // namespace retreat::forge_disk
