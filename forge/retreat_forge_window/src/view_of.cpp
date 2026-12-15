// What the screen shows, worked out from the model (port of view.rs).
#include <algorithm>

#include "model.hpp"
#include "retreat_forge_generator/name.hpp"

namespace retreat::forge_window {
namespace {

[[nodiscard]] bool is_taken(const std::vector<forge_generator::Choice>& choices, const std::string& option,
                            const std::string& choice) {
    return std::ranges::find(choices, forge_generator::Choice{option, choice}) != choices.end();
}

[[nodiscard]] std::vector<OptionView> options_of(const forge_generator::TemplateSpec& spec,
                                                 const std::vector<forge_generator::Choice>& choices) {
    std::vector<OptionView> views;
    for (const auto& option : spec.options) {
        OptionView view{.id = option.id, .title = option.title, .choices = {}};
        for (const auto& choice : option.choices) {
            view.choices.push_back(ChoiceView{
                .id = choice.id, .title = choice.title, .selected = is_taken(choices, option.id, choice.id)});
        }
        views.push_back(std::move(view));
    }
    return views;
}

// The last part of a folder's path, whether or not the path ends with a separator.
[[nodiscard]] std::string folder_name(const std::filesystem::path& folder) {
    const std::filesystem::path name = folder.filename();
    return (name.empty() ? folder.parent_path().filename() : name).string();
}

[[nodiscard]] std::expected<forge_generator::ProjectName, GeneratorError> name_for(
    const std::optional<std::string>& asked, const std::filesystem::path& folder) {
    std::optional<std::string_view> text;
    if (asked.has_value()) {
        text = *asked;
    }
    return forge_generator::make_project_name(text, folder_name(folder));
}

[[nodiscard]] ProjectView project_view(const forge_generator::TemplateSpec* spec, const Project& project) {
    // The name it was created with; else what its folder would give; else the folder itself.
    const auto name = name_for(project.info.name, project.folder);
    ProjectView view{.folder = project.folder.string(),
                     .title = name.has_value() ? name->title : folder_name(project.folder),
                     .choices = {}};
    if (spec != nullptr) {
        const std::vector<forge_generator::Choice> taken(project.info.options.begin(), project.info.options.end());
        for (const OptionView& option : options_of(*spec, taken)) {
            for (const ChoiceView& choice : option.choices) {
                if (choice.selected) {
                    view.choices.push_back(choice.title);
                }
            }
        }
    }
    return view;
}

// Why Create cannot be pressed although nothing is marked as wrong.
[[nodiscard]] std::optional<std::string> create_hint(const Model& model, bool has_folder, bool taken) {
    if (model.creating) {
        return std::nullopt;
    }
    if (model.busy()) {
        return "To create another game, wait until the build or game ends, or stop it.";
    }
    if (taken) {
        return "To create another game, choose another folder.";
    }
    if (!has_folder) {
        return "First choose a folder for the game.";
    }
    return std::nullopt;
}

[[nodiscard]] TaskView task_view(const Task& task) {
    TaskView view;
    view.status = task.status;
    view.message = task.message();
    if (const auto hint = task.hint()) {
        view.hint = std::string(*hint);
    }
    view.progress = task.progress;
    view.addresses = task.addresses;
    view.problem = task.problem;
    if (task.packaged.has_value() && task.status == TaskStatus::Succeeded) {
        view.package = PackageView{.folder = task.packaged->folder, .sizes = task.packaged->sizes};
    }
    view.log.assign(task.log.begin(), task.log.end());
    return view;
}

[[nodiscard]] std::string trimmed(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

}  // namespace

View view_of(const Model& model) {
    View view;
    const bool busy = model.busy();
    view.problems.create = model.create_problem;
    view.problems.open = model.open_problem;
    const forge_disk::LoadedTemplate* loaded = model.loaded.has_value() ? &*model.loaded : nullptr;
    if (loaded == nullptr) {
        view.problems.template_problem = model.loaded.error().message;
    } else if (auto selected = forge_generator::select(loaded->spec, model.choices); !selected.has_value()) {
        view.problems.options = selected.error().message;
    }
    if (model.created.has_value()) {
        view.created = model.created->folder;
    }

    const std::string typed = trimmed(model.folder);
    const std::filesystem::path folder(typed);
    const bool has_folder = !typed.empty();
    // The typed folder may be the one of the current game, created or opened: it is full, and that is no problem.
    const bool taken = has_folder && model.project.has_value() && model.project->folder == folder;
    // While a job runs the folder is being written, so it is not looked at.
    if (has_folder && !taken) {
        if (!folder.is_absolute()) {
            view.problems.folder = "write the folder's full path, starting at the drive or the root";
        } else if (loaded != nullptr && !model.creating) {
            if (auto checked = forge_disk::check_folder(folder, loaded->folder); !checked.has_value()) {
                view.problems.folder = checked.error().message;
            }
        }
    }
    std::optional<std::string> asked;
    if (!trimmed(model.name).empty()) {
        asked = model.name;
    }
    if (asked.has_value() || has_folder) {
        if (auto name = name_for(asked, folder); !name.has_value()) {
            view.problems.name = name.error().message;
        } else if (!taken) {
            // Said only of a game still to be created.
            view.game_name = name->title;
        }
    }
    const std::optional<std::string> hint = create_hint(model, has_folder, taken);
    const bool clear = view.problems.blocking().empty();
    view.can_create = loaded != nullptr && !busy && !hint.has_value() && clear;
    if (clear) {
        view.create_hint = hint;
    }
    if (loaded != nullptr) {
        view.options = options_of(loaded->spec, model.choices);
    }
    view.folder = model.folder;
    view.name = model.name;
    view.busy = busy;
    view.creating = model.creating;
    view.can_open = !busy;
    if (model.project.has_value()) {
        view.project = project_view(loaded != nullptr ? &loaded->spec : nullptr, *model.project);
    }
    const bool can_run = model.project.has_value() && !busy;
    view.can_build = can_run;
    for (const PlayWay& way : play_ways()) {
        view.play.push_back(PlayView{.id = std::string(way.id),
                                     .title = std::string(way.title),
                                     .description = std::string(way.description),
                                     .can_start = can_run});
    }
    view.can_package = can_run;
    view.package_note =
        "One folder to copy to the Windows PC that hosts the game: a smaller browser game and its server. Release "
        "builds; the first time takes about 30 minutes.";
    if (model.task.has_value()) {
        if (model.task->status == TaskStatus::Running) {
            view.stop = builds(model.task->kind) ? "Cancel" : "Stop";
        }
        view.task = task_view(*model.task);
    }
    return view;
}

}  // namespace retreat::forge_window
