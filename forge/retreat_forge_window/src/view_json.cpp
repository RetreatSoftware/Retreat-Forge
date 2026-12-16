#include <nlohmann/json.hpp>

#include "retreat_forge_window/view.hpp"

namespace retreat::forge_window {
namespace {

using nlohmann::ordered_json;

[[nodiscard]] ordered_json optional_text(const std::optional<std::string>& text) {
    return text.has_value() ? ordered_json(*text) : ordered_json(nullptr);
}

[[nodiscard]] ordered_json task_json(const TaskView& task) {
    ordered_json json;
    json["status"] = status_name(task.status);
    json["message"] = task.message;
    json["hint"] = optional_text(task.hint);
    json["progress"] = nullptr;
    if (task.progress.has_value()) {
        ordered_json progress;
        progress["done"] = task.progress->done;
        progress["total"] = task.progress->total;
        progress["what"] = task.progress->what;
        json["progress"] = progress;
    }
    json["addresses"] = task.addresses;
    json["problem"] = optional_text(task.problem);
    json["package"] = nullptr;
    if (task.package.has_value()) {
        ordered_json package;
        package["folder"] = task.package->folder;
        package["sizes"] = optional_text(task.package->sizes);
        json["package"] = package;
    }
    json["log"] = task.log;
    return json;
}

[[nodiscard]] ordered_json to_json(const View& view) {
    ordered_json json;
    json["options"] = ordered_json::array();
    for (const OptionView& option : view.options) {
        ordered_json entry;
        entry["id"] = option.id;
        entry["title"] = option.title;
        entry["choices"] = ordered_json::array();
        for (const ChoiceView& choice : option.choices) {
            ordered_json taken;
            taken["id"] = choice.id;
            taken["title"] = choice.title;
            taken["selected"] = choice.selected;
            entry["choices"].push_back(taken);
        }
        json["options"].push_back(entry);
    }
    json["folder"] = view.folder;
    json["name"] = view.name;
    json["game_name"] = optional_text(view.game_name);
    ordered_json problems;
    problems["template"] = optional_text(view.problems.template_problem);
    problems["options"] = optional_text(view.problems.options);
    problems["folder"] = optional_text(view.problems.folder);
    problems["name"] = optional_text(view.problems.name);
    problems["create"] = optional_text(view.problems.create);
    problems["open"] = optional_text(view.problems.open);
    json["problems"] = problems;
    json["can_create"] = view.can_create;
    json["create_hint"] = optional_text(view.create_hint);
    json["busy"] = view.busy;
    json["creating"] = view.creating;
    json["created"] = optional_text(view.created);
    json["can_open"] = view.can_open;
    json["project"] = nullptr;
    if (view.project.has_value()) {
        ordered_json project;
        project["folder"] = view.project->folder;
        project["title"] = view.project->title;
        project["choices"] = view.project->choices;
        json["project"] = project;
    }
    json["can_build"] = view.can_build;
    json["play"] = ordered_json::array();
    for (const PlayView& way : view.play) {
        ordered_json entry;
        entry["id"] = way.id;
        entry["title"] = way.title;
        entry["description"] = way.description;
        entry["can_start"] = way.can_start;
        json["play"].push_back(entry);
    }
    json["can_package"] = view.can_package;
    json["package_note"] = view.package_note;
    json["stop"] = optional_text(view.stop);
    json["task"] = view.task.has_value() ? task_json(*view.task) : ordered_json(nullptr);
    return json;
}

// Paths and program output may hold bytes that are not UTF-8: they are replaced rather than making the answer fail.
[[nodiscard]] std::string text_of(const ordered_json& json) {
    return json.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

}  // namespace

std::string_view status_name(TaskStatus status) {
    switch (status) {
        case TaskStatus::Running:
            return "running";
        case TaskStatus::Succeeded:
            return "succeeded";
        case TaskStatus::Failed:
            return "failed";
        case TaskStatus::Stopped:
            return "stopped";
    }
    return "running";
}

std::vector<std::string> Problems::blocking() const {
    std::vector<std::string> found;
    for (const auto* problem : {&template_problem, &options, &folder, &name}) {
        if (problem->has_value()) {
            found.push_back(**problem);
        }
    }
    return found;
}

const std::optional<std::string>* Problems::field(std::string_view field_name) const {
    if (field_name == "template") {
        return &template_problem;
    }
    if (field_name == "options") {
        return &options;
    }
    if (field_name == "folder") {
        return &folder;
    }
    if (field_name == "name") {
        return &name;
    }
    if (field_name == "create") {
        return &create;
    }
    if (field_name == "open") {
        return &open;
    }
    return nullptr;
}

std::string view_json(const View& view) {
    return text_of(to_json(view));
}

std::string response_json(const Response& response) {
    ordered_json json;
    json["view"] = to_json(response.view);
    json["error"] = optional_text(response.error);
    json["pick_folder"] = optional_text(response.pick_folder);
    return text_of(json);
}

}  // namespace retreat::forge_window
