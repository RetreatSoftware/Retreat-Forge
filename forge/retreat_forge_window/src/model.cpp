#include "model.hpp"

namespace retreat::forge_window {
namespace {

[[nodiscard]] std::unexpected<GeneratorError> refuse(std::string message) {
    return std::unexpected(GeneratorError{GeneratorErrorCode::InvalidRequest, std::move(message)});
}

[[nodiscard]] std::string trimmed(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

[[nodiscard]] std::expected<forge_disk::LoadedTemplate, GeneratorError> load(
    const std::optional<std::filesystem::path>& folder) {
    return forge_disk::read_template(folder.has_value() ? *folder : forge_disk::default_template_folder());
}

[[nodiscard]] std::vector<forge_generator::Choice> default_choices(
    const std::expected<forge_disk::LoadedTemplate, GeneratorError>& loaded) {
    std::vector<forge_generator::Choice> choices;
    if (loaded.has_value()) {
        for (const auto& option : loaded->spec.options) {
            choices.emplace_back(option.id, option.default_choice);
        }
    }
    return choices;
}

}  // namespace

Model::Model(const std::optional<std::filesystem::path>& template_folder)
    : loaded(load(template_folder)), choices(default_choices(loaded)) {}

bool Model::busy() const {
    return creating || (task.has_value() && task->status == TaskStatus::Running);
}

std::expected<void, GeneratorError> Model::idle() const {
    if (creating) {
        return refuse("wait until the game is created");
    }
    if (busy()) {
        return refuse("something is still running: wait for it to end, or stop it");
    }
    return {};
}

std::expected<void, GeneratorError> Model::editable() {
    if (creating) {
        return refuse("wait until the game is created");
    }
    create_problem.reset();
    return {};
}

std::expected<void, GeneratorError> Model::load_template(const std::optional<std::filesystem::path>& folder_of) {
    if (auto ready = editable(); !ready.has_value()) {
        return ready;
    }
    loaded = load(folder_of);
    choices = default_choices(loaded);
    return {};
}

std::expected<void, GeneratorError> Model::set_option(const std::string& option, const std::string& choice) {
    if (auto ready = editable(); !ready.has_value()) {
        return ready;
    }
    if (!loaded.has_value()) {
        return std::unexpected(loaded.error());
    }
    // The builder's own words for an unknown option or choice.
    if (auto checked = forge_generator::select(loaded->spec, {{option, choice}}); !checked.has_value()) {
        return std::unexpected(checked.error());
    }
    for (auto& [found, taken] : choices) {
        if (found == option) {
            taken = choice;
        }
    }
    return {};
}

std::expected<void, GeneratorError> Model::set_folder(const std::string& text) {
    if (auto ready = editable(); !ready.has_value()) {
        return ready;
    }
    if (folder != text) {
        folder = text;
        created.reset();
    }
    return {};
}

std::expected<void, GeneratorError> Model::set_name(const std::string& text) {
    if (auto ready = editable(); !ready.has_value()) {
        return ready;
    }
    name = text;
    return {};
}

std::expected<CreateJob, GeneratorError> Model::start_create() {
    if (auto ready = idle(); !ready.has_value()) {
        return std::unexpected(ready.error());
    }
    if (auto ready = editable(); !ready.has_value()) {
        return std::unexpected(ready.error());
    }
    open_problem.reset();
    const View shown = view_of(*this);
    if (!shown.can_create) {
        const std::vector<std::string> problems = shown.problems.blocking();
        if (problems.empty()) {
            return refuse(shown.create_hint.value_or("the game cannot be created yet"));
        }
        std::string text;
        for (const std::string& problem : problems) {
            text += text.empty() ? "" : "\n";
            text += problem;
        }
        return refuse(text);
    }
    if (!loaded.has_value()) {
        return std::unexpected(loaded.error());
    }
    CreateJob job{.template_folder = loaded->folder, .folder = folder, .name = std::nullopt, .choices = choices};
    if (!trimmed(name).empty()) {
        job.name = name;
    }
    creating = true;
    created.reset();
    return job;
}

void Model::finish_create(const CreateJob& job, const std::expected<void, GeneratorError>& result) {
    creating = false;
    if (!result.has_value()) {
        create_problem = result.error().message;
        return;
    }
    const std::filesystem::path made(trimmed(job.folder));
    // A record that cannot be read leaves the game usable; only its title is missed.
    project = Project{.folder = made, .info = forge_run::read_project(made).value_or(forge_run::ProjectInfo{})};
    task.reset();
    created = Created{job.folder};
}

std::expected<void, GeneratorError> Model::open_project(const std::string& text) {
    if (auto ready = idle(); !ready.has_value()) {
        return ready;
    }
    const std::filesystem::path opened(text);
    std::expected<forge_run::ProjectInfo, GeneratorError> info =
        opened.is_absolute()
            ? forge_run::read_project(opened)
            : std::expected<forge_run::ProjectInfo, GeneratorError>(refuse("write the game's full folder path"));
    if (!info.has_value()) {
        open_problem = info.error().message;
        return {};
    }
    // The "created" message is about another game, or says what is now shown below.
    created.reset();
    project = Project{.folder = opened, .info = std::move(*info)};
    open_problem.reset();
    task.reset();
    return {};
}

std::expected<TaskJob, GeneratorError> Model::start_task(TaskKind kind) {
    if (auto ready = idle(); !ready.has_value()) {
        return std::unexpected(ready.error());
    }
    if (!project.has_value()) {
        return refuse("there is no game yet: create or open one first");
    }
    open_problem.reset();
    auto job = make_job(kind, project->folder);
    task = Task{};
    task->kind = kind;
    if (!job.has_value()) {
        // Shown where a failed build or game shows its reason.
        task->finish("", std::unexpected(job.error()));
    }
    return job;
}

void Model::finish_task(const std::string& command, const std::expected<forge_run::Ending, GeneratorError>& result) {
    if (task.has_value()) {
        task->finish(command, result);
    }
}

}  // namespace retreat::forge_window
