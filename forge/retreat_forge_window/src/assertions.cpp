#include "assertions.hpp"

#include <algorithm>
#include <filesystem>
#include <format>

namespace retreat::forge_window {
namespace {

using forge_generator::GeneratorErrorCode;

[[nodiscard]] std::unexpected<GeneratorError> refuse(std::string message) {
    return std::unexpected(GeneratorError{GeneratorErrorCode::InvalidRequest, std::move(message)});
}

[[nodiscard]] bool contains(const std::optional<std::string>& text, const std::string& part) {
    return text.has_value() && text->find(part) != std::string::npos;
}

[[nodiscard]] bool same_path(const std::optional<std::string>& shown, const std::string& wanted) {
    return shown.has_value() && std::filesystem::path(*shown) == std::filesystem::path(wanted);
}

}  // namespace

std::expected<void, GeneratorError> check_assertion(const Command& command, const View& view) {
    const std::string& first = command.first;
    const std::string& second = command.second;
    const bool flag = first == "true";
    bool holds = false;
    std::string expected;
    switch (command.id) {
        case CommandId::AssertChoice:
            holds = std::ranges::any_of(view.options, [&](const OptionView& option) {
                return option.id == first && std::ranges::any_of(option.choices, [&](const ChoiceView& choice) {
                           return choice.id == second && choice.selected;
                       });
            });
            expected = std::format("`{}` to be `{}`", first, second);
            break;
        case CommandId::AssertBusy:
            holds = view.busy == flag;
            expected = std::format("busy {}", flag);
            break;
        case CommandId::AssertCanCreate:
            holds = view.can_create == flag;
            expected = std::format("can_create {}", flag);
            break;
        case CommandId::AssertCreated:
            holds = same_path(view.created, first);
            expected = std::format("the game in {} to be created", first);
            break;
        case CommandId::AssertFile: {
            std::error_code error;
            holds = std::filesystem::is_regular_file(first, error);
            expected = std::format("the file {}", first);
            break;
        }
        case CommandId::AssertGameName:
            holds = view.game_name == first;
            expected = std::format("the game to be called `{}`", first);
            break;
        case CommandId::AssertProblem:
        case CommandId::AssertNoProblem: {
            const std::optional<std::string>* problem = view.problems.field(first);
            if (problem == nullptr) {
                return refuse(
                    std::format("there is no field `{}`; use template, options, folder, name, create or open", first));
            }
            if (command.id == CommandId::AssertProblem) {
                holds = contains(*problem, second);
                expected = std::format("a problem at `{}` saying `{}`", first, second);
            } else {
                holds = !problem->has_value();
                expected = std::format("no problem at `{}`", first);
            }
            break;
        }
        case CommandId::AssertTask:
            holds = view.task.has_value() && status_name(view.task->status) == first;
            expected = std::format("the build or game to be {}", first);
            break;
        case CommandId::AssertTaskProblem:
            holds = view.task.has_value() && contains(view.task->problem, first);
            expected = std::format("a failure saying `{}`", first);
            break;
        case CommandId::AssertCanBuild:
            holds = view.can_build == flag;
            expected = std::format("can_build {}", flag);
            break;
        case CommandId::AssertCanPlay:
            holds = std::ranges::any_of(
                view.play, [&](const PlayView& play) { return play.id == "alone" && play.can_start == flag; });
            expected = std::format("playing alone to be possible: {}", flag);
            break;
        case CommandId::AssertCanPackage:
            holds = view.can_package == flag;
            expected = std::format("can_package {}", flag);
            break;
        case CommandId::AssertPackaged:
            holds = view.task.has_value() && view.task->package.has_value() &&
                    std::filesystem::path(view.task->package->folder) == std::filesystem::path(first);
            expected = std::format("a package in {}", first);
            break;
        case CommandId::AssertCanStop:
            holds = view.stop.has_value() == flag;
            expected = std::format("can_stop {}", flag);
            break;
        case CommandId::AssertProject:
            holds = view.project.has_value() && view.project->title == first;
            expected = std::format("the current game to be `{}`", first);
            break;
        case CommandId::AssertCreateHint:
            holds = contains(view.create_hint, first);
            expected = std::format("Create to say `{}`", first);
            break;
        case CommandId::AssertTaskHint:
            holds = view.task.has_value() && contains(view.task->hint, first);
            expected = std::format("the build or game to say `{}`", first);
            break;
        default:
            return {};
    }
    if (holds) {
        return {};
    }
    return refuse(std::format("expected {}; the screen shows: {}", expected, view_json(view)));
}

}  // namespace retreat::forge_window
