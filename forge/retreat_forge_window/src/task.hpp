// A build or a game of the current project: what it runs and how it is going (port of task.rs).
#pragma once

#include <deque>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "retreat_forge_run/process.hpp"
#include "retreat_forge_window/view.hpp"

namespace retreat::forge_window {

// How many of the last lines are kept and shown.
inline constexpr std::size_t log_lines = 400;

enum class TaskKind : std::uint8_t {
    Build,
    PlayAlone,
    PlayLocal,
    PlayLan,
    // The game for players, into the project's `dist` folder.
    Package,
};

// It builds and ends by itself (no game runs): Cancel, not Stop.
[[nodiscard]] bool builds(TaskKind kind);

// A way to play: its `game.play <id>`, title and description.
struct PlayWay {
    TaskKind kind = TaskKind::PlayAlone;
    std::string_view id{};
    std::string_view title{};
    std::string_view description{};
};
[[nodiscard]] std::span<const PlayWay> play_ways();

// What a task runs, copied out so that it runs without holding the state.
struct TaskJob {
    TaskKind kind = TaskKind::Build;
    std::filesystem::path folder{};
    std::vector<forge_run::Invocation> steps{};
};

// Refuses what cannot run here (no project any more, a script that is gone).
[[nodiscard]] std::expected<TaskJob, forge_run::GeneratorError> make_job(TaskKind kind,
                                                                         const std::filesystem::path& folder);

// What a finished package is.
struct Packaged {
    std::string folder{};
    // As the packaging script says them.
    std::optional<std::string> sizes{};
};

struct Task {  // NOLINT(bugprone-exception-escape): the implicit constructor allocates; a failure is out of memory,
               // which ends the program
    TaskKind kind = TaskKind::Build;
    TaskStatus status = TaskStatus::Running;
    // Set while compiling.
    std::optional<Progress> progress{};
    // The game that is played is running (for network play: the server serves).
    bool up = false;
    std::deque<std::string> log{};
    std::optional<std::string> problem{};
    std::vector<std::string> addresses{};
    // Set by the packaging script's last lines.
    std::optional<Packaged> packaged{};

    // Takes in one line of output.
    void take(std::string_view line);
    // The task is over: every step ran (exit code 0), one failed, or it was stopped. `command` is the step that ran
    // last.
    void finish(const std::string& command, const std::expected<forge_run::Ending, forge_run::GeneratorError>& result);
    // One sentence saying where the task stands.
    [[nodiscard]] std::string_view message() const;
    // What to do or expect next.
    [[nodiscard]] std::optional<std::string_view> hint() const;
};

}  // namespace retreat::forge_window
