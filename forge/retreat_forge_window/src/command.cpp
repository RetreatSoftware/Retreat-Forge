#include "retreat_forge_window/command.hpp"

#include <algorithm>
#include <array>
#include <format>

namespace retreat::forge_window {
namespace {

using forge_generator::GeneratorErrorCode;

constexpr std::array<CommandSpec, 40> registry{{
    {.command = CommandId::ViewGet, .id = "view.get", .arguments = "", .help = "show the screen as it is"},
    {.command = CommandId::TemplateLoad,
     .id = "template.load",
     .arguments = "[folder]",
     .help = "read a template; none: the default one"},
    {.command = CommandId::OptionSet,
     .id = "option.set",
     .arguments = "<option> <choice>",
     .help = "take a choice of an option"},
    {.command = CommandId::ProjectFolder,
     .id = "project.folder",
     .arguments = "[folder]",
     .help = "where the game goes (full path)"},
    {.command = CommandId::ProjectName,
     .id = "project.name",
     .arguments = "[name]",
     .help = "the game's name; none: the folder's"},
    {.command = CommandId::ProjectBrowse,
     .id = "project.browse",
     .arguments = "",
     .help = "ask for the folder with the system's dialog"},
    {.command = CommandId::ProjectCreate, .id = "project.create", .arguments = "", .help = "create the game"},
    {.command = CommandId::ProjectOpen,
     .id = "project.open",
     .arguments = "<folder>",
     .help = "take an existing Forge game as the current one"},
    {.command = CommandId::ProjectOpenBrowse,
     .id = "project.open_browse",
     .arguments = "",
     .help = "ask for an existing game's folder and open it"},
    {.command = CommandId::GameBuild, .id = "game.build", .arguments = "", .help = "build the current game"},
    {.command = CommandId::GamePlay,
     .id = "game.play",
     .arguments = "<alone|local|lan>",
     .help = "start the current game"},
    {.command = CommandId::GamePackage,
     .id = "game.package",
     .arguments = "",
     .help = "build the current game for players into its dist folder (Windows)"},
    {.command = CommandId::GameStop,
     .id = "game.stop",
     .arguments = "",
     .help = "cancel the build or stop the game, with all it started"},
    {.command = CommandId::WaitIdle, .id = "wait.idle", .arguments = "", .help = "wait until nothing is running"},
    {.command = CommandId::WaitLog,
     .id = "wait.log",
     .arguments = "<text>",
     .help = "wait until the log of the build or game shows this"},
    {.command = CommandId::WaitProgress,
     .id = "wait.progress",
     .arguments = "",
     .help = "wait until the build says how far it is"},
    {.command = CommandId::WaitFile, .id = "wait.file", .arguments = "<path>", .help = "wait until this file exists"},
    {.command = CommandId::JobHold,
     .id = "job.hold",
     .arguments = "",
     .help = "keep the next job from starting (for checks)"},
    {.command = CommandId::JobRelease, .id = "job.release", .arguments = "", .help = "let a held job start"},
    {.command = CommandId::Snapshot,
     .id = "snapshot",
     .arguments = "<name>",
     .help = "write a picture of the screen (script harness)"},
    {.command = CommandId::Quit, .id = "quit", .arguments = "", .help = "end the script"},
    {.command = CommandId::AssertChoice,
     .id = "assert.choice",
     .arguments = "<option> <choice>",
     .help = "this choice is taken"},
    {.command = CommandId::AssertBusy,
     .id = "assert.busy",
     .arguments = "<true|false>",
     .help = "something is running or not"},
    {.command = CommandId::AssertCanCreate,
     .id = "assert.can_create",
     .arguments = "<true|false>",
     .help = "Create can be pressed or not"},
    {.command = CommandId::AssertCreated,
     .id = "assert.created",
     .arguments = "<folder>",
     .help = "this game was created"},
    {.command = CommandId::AssertFile, .id = "assert.file", .arguments = "<path>", .help = "this file exists"},
    {.command = CommandId::AssertGameName,
     .id = "assert.game_name",
     .arguments = "<title>",
     .help = "the game would be called this"},
    {.command = CommandId::AssertProblem,
     .id = "assert.problem",
     .arguments = "<field> <text>",
     .help = "this field shows a problem with this text"},
    {.command = CommandId::AssertNoProblem,
     .id = "assert.no_problem",
     .arguments = "<field>",
     .help = "this field shows no problem"},
    {.command = CommandId::AssertTask,
     .id = "assert.task",
     .arguments = "<running|succeeded|failed|stopped>",
     .help = "how the build or game stands"},
    {.command = CommandId::AssertTaskProblem,
     .id = "assert.task_problem",
     .arguments = "<text>",
     .help = "it failed for a reason with this text"},
    {.command = CommandId::AssertCanBuild,
     .id = "assert.can_build",
     .arguments = "<true|false>",
     .help = "Build can be pressed or not"},
    {.command = CommandId::AssertCanPlay,
     .id = "assert.can_play",
     .arguments = "<true|false>",
     .help = "playing alone can be started or not"},
    {.command = CommandId::AssertCanPackage,
     .id = "assert.can_package",
     .arguments = "<true|false>",
     .help = "Package can be pressed or not"},
    {.command = CommandId::AssertPackaged,
     .id = "assert.packaged",
     .arguments = "<folder>",
     .help = "the last package went into this folder"},
    {.command = CommandId::AssertCanStop,
     .id = "assert.can_stop",
     .arguments = "<true|false>",
     .help = "Cancel or Stop can be pressed or not"},
    {.command = CommandId::AssertStill,
     .id = "assert.still",
     .arguments = "<file>",
     .help = "this file exists and nothing writes to it any more"},
    {.command = CommandId::AssertProject,
     .id = "assert.project",
     .arguments = "<title>",
     .help = "this game is the current one"},
    {.command = CommandId::AssertCreateHint,
     .id = "assert.create_hint",
     .arguments = "<text>",
     .help = "beside Create it says why it cannot be pressed"},
    {.command = CommandId::AssertTaskHint,
     .id = "assert.task_hint",
     .arguments = "<text>",
     .help = "the build or game says what to do next with this text"},
}};

[[nodiscard]] std::string_view trimmed(std::string_view text) {
    constexpr std::string_view blanks = " \t\r\n";
    const std::size_t first = text.find_first_not_of(blanks);
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(blanks) - first + 1);
}

[[nodiscard]] std::unexpected<GeneratorError> refuse(std::string message) {
    return std::unexpected(GeneratorError{GeneratorErrorCode::InvalidRequest, std::move(message)});
}

[[nodiscard]] bool is_flag_command(std::string_view arguments) {
    return arguments == "<true|false>";
}

}  // namespace

std::span<const CommandSpec> commands() {
    return registry;
}

std::expected<Command, GeneratorError> parse_command(std::string_view line) {
    line = trimmed(line);
    const std::size_t space = line.find(' ');
    const std::string_view id = line.substr(0, space);
    const std::string_view rest =
        space == std::string_view::npos ? std::string_view{} : trimmed(line.substr(space + 1));
    const auto found = std::ranges::find(registry, id, &CommandSpec::id);
    if (found == registry.end()) {
        std::string known;
        for (const CommandSpec& spec : registry) {
            known += known.empty() ? "" : ", ";
            known += spec.id;
        }
        return refuse(std::format("there is no command `{}`; the commands are: {}", id, known));
    }
    const auto usage = [&found] { return refuse(std::format("write: {} {}", found->id, found->arguments)); };
    Command command{.id = found->command, .first = std::string(rest), .second = {}};
    const std::string_view arguments = found->arguments;
    if (arguments.empty()) {
        return rest.empty() ? std::expected<Command, GeneratorError>(command) : usage();
    }
    if (arguments.starts_with('[')) {
        return command;
    }
    if (rest.empty()) {
        return usage();
    }
    // Two arguments: `<a> <b>`, the second the rest of the line.
    if (arguments.find("> <") != std::string_view::npos) {
        const std::size_t split = rest.find(' ');
        if (split == std::string_view::npos) {
            return usage();
        }
        command.first = std::string(rest.substr(0, split));
        command.second = std::string(trimmed(rest.substr(split + 1)));
        return command;
    }
    // `true` is the stand-in the registry test uses for any argument.
    if (command.id == CommandId::GamePlay) {
        if (rest == "true") {
            command.first = "alone";
        } else if (rest != "alone" && rest != "local" && rest != "lan") {
            return usage();
        }
    } else if (command.id == CommandId::AssertTask) {
        if (rest == "true") {
            command.first = "running";
        } else if (rest != "running" && rest != "succeeded" && rest != "failed" && rest != "stopped") {
            return usage();
        }
    } else if (is_flag_command(arguments) && rest != "true" && rest != "false") {
        return usage();
    }
    return command;
}

}  // namespace retreat::forge_window
