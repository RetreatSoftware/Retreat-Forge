// The command registry: every thing the window can be asked to do, as one line of text `<id> <arguments>`. The last
// argument is the rest of the line, so paths may hold spaces (port of command.rs; same ids). Buttons, choices and
// fields of the page send these lines, and a script sends the same ones.
#pragma once

#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>

#include "retreat_forge_generator/error.hpp"

namespace retreat::forge_window {

using forge_generator::GeneratorError;

enum class CommandId : std::uint8_t {
    ViewGet,
    TemplateLoad,
    OptionSet,
    ProjectFolder,
    ProjectName,
    ProjectBrowse,
    ProjectCreate,
    ProjectOpen,
    ProjectOpenBrowse,
    GameBuild,
    GamePlay,
    GamePackage,
    GameStop,
    WaitIdle,
    WaitLog,
    WaitProgress,
    WaitFile,
    JobHold,
    JobRelease,
    Snapshot,
    Quit,
    AssertChoice,
    AssertBusy,
    AssertCanCreate,
    AssertCreated,
    AssertFile,
    AssertGameName,
    AssertProblem,
    AssertNoProblem,
    AssertTask,
    AssertTaskProblem,
    AssertCanBuild,
    AssertCanPlay,
    AssertCanPackage,
    AssertPackaged,
    AssertCanStop,
    AssertStill,
    AssertProject,
    AssertCreateHint,
    AssertTaskHint,
};

struct CommandSpec {
    CommandId command = CommandId::ViewGet;
    std::string_view id{};
    // The arguments as written after the id: none, `[x]` (optional), `<x>` or `<x> <y>`.
    std::string_view arguments{};
    std::string_view help{};
};

// Every command. `parse_command` knows exactly these.
[[nodiscard]] std::span<const CommandSpec> commands();

struct Command {
    CommandId id = CommandId::ViewGet;
    // The one argument, or the first of two (empty for a command without one).
    std::string first{};
    std::string second{};
};

[[nodiscard]] std::expected<Command, GeneratorError> parse_command(std::string_view line);

}  // namespace retreat::forge_window
