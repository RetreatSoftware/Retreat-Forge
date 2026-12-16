// What the window knows, and what each command changes (port of model.rs). Nothing here runs a job: a command that
// starts one returns it, and the session runs it.
#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "retreat_forge_disk/disk.hpp"
#include "retreat_forge_run/project_record.hpp"
#include "task.hpp"

namespace retreat::forge_window {

using forge_generator::GeneratorError;
using forge_generator::GeneratorErrorCode;

// A game that was created.
struct Created {
    // As the user wrote it.
    std::string folder{};
};

// The game that Build and Play act on, with what its record says.
struct Project {  // NOLINT(bugprone-exception-escape): the implicit constructor allocates; a failure is out of memory,
                  // which ends the program
    std::filesystem::path folder{};
    forge_run::ProjectInfo info{};
};

// What `create` needs, copied out so that it runs without holding the state.
struct CreateJob {
    std::filesystem::path template_folder{};
    std::string folder{};
    std::optional<std::string> name{};
    std::vector<forge_generator::Choice> choices{};
};

struct Model {
    std::expected<forge_disk::LoadedTemplate, GeneratorError> loaded;
    // `(option, choice)` for every option of the template, in its order.
    std::vector<forge_generator::Choice> choices{};
    std::string folder{};
    // Empty: the game is named after its folder.
    std::string name{};
    // A game is being created.
    bool creating = false;
    std::optional<std::string> create_problem{};
    std::optional<Created> created{};
    // The last game created or opened.
    std::optional<Project> project{};
    // Why the last game could not be opened.
    std::optional<std::string> open_problem{};
    // The running or last build or game of the project.
    std::optional<Task> task{};

    // `template_folder`: none takes the default one.
    explicit Model(const std::optional<std::filesystem::path>& template_folder);

    // A job is running.
    [[nodiscard]] bool busy() const;
    [[nodiscard]] std::expected<void, GeneratorError> idle() const;

    // Reads another template; its options start at their defaults. Folder and name stay.
    [[nodiscard]] std::expected<void, GeneratorError> load_template(
        const std::optional<std::filesystem::path>& folder_of);
    [[nodiscard]] std::expected<void, GeneratorError> set_option(const std::string& option, const std::string& choice);
    [[nodiscard]] std::expected<void, GeneratorError> set_folder(const std::string& text);
    [[nodiscard]] std::expected<void, GeneratorError> set_name(const std::string& text);
    // Marks the window busy and returns the job to run.
    [[nodiscard]] std::expected<CreateJob, GeneratorError> start_create();
    void finish_create(const CreateJob& job, const std::expected<void, GeneratorError>& result);
    // Takes the game in `folder` as the current one. A folder that holds no game is a problem shown on the screen, not
    // a refused command: the person chose it in a dialog.
    [[nodiscard]] std::expected<void, GeneratorError> open_project(const std::string& text);
    // Marks a build or game as running and returns the job to run.
    [[nodiscard]] std::expected<TaskJob, GeneratorError> start_task(TaskKind kind);
    void finish_task(const std::string& command, const std::expected<forge_run::Ending, GeneratorError>& result);

private:
    // Refuses a change to what is being created while it is, and forgets why the last creation failed.
    [[nodiscard]] std::expected<void, GeneratorError> editable();
};

// The screen for `model` (view.rs).
[[nodiscard]] View view_of(const Model& model);

}  // namespace retreat::forge_window
