#include "task.hpp"

#include <algorithm>
#include <array>

#include "retreat_forge_window/explain.hpp"

namespace retreat::forge_window {
namespace {

constexpr std::array<PlayWay, 3> ways{{
    {.kind = TaskKind::PlayAlone, .id = "alone", .title = "Play alone", .description = "One window, to look around."},
    {.kind = TaskKind::PlayLocal,
     .id = "local",
     .title = "Two players on this computer",
     .description = "A server and two game windows."},
    {.kind = TaskKind::PlayLan,
     .id = "lan",
     .title = "Network play in browsers",
     .description = "A server that other devices on your network open in Chrome or Edge."},
}};

[[nodiscard]] forge_run::PlayMode mode_of(TaskKind kind) {
    forge_run::PlayMode mode;
    mode.kind = kind == TaskKind::PlayLocal ? forge_run::PlayKind::Local
                : kind == TaskKind::PlayLan ? forge_run::PlayKind::Lan
                                            : forge_run::PlayKind::Alone;
    return mode;
}

}  // namespace

bool builds(TaskKind kind) {
    return kind == TaskKind::Build || kind == TaskKind::Package;
}

std::span<const PlayWay> play_ways() {
    return ways;
}

std::expected<TaskJob, forge_run::GeneratorError> make_job(TaskKind kind, const std::filesystem::path& folder) {
    TaskJob job{.kind = kind, .folder = folder, .steps = {}};
    if (kind == TaskKind::Build) {
        auto steps = forge_run::build_invocations(folder, false);
        if (!steps.has_value()) {
            return std::unexpected(steps.error());
        }
        job.steps = std::move(*steps);
        return job;
    }
    auto step = kind == TaskKind::Package ? forge_run::package_invocation(folder, std::nullopt, true)
                                          : forge_run::play_invocation(folder, mode_of(kind), true);
    if (!step.has_value()) {
        return std::unexpected(step.error());
    }
    job.steps.push_back(std::move(*step));
    return job;
}

void Task::take(std::string_view raw) {
    const std::string line = plain(raw);
    if (auto found = build_progress(line); found.has_value()) {
        progress = std::move(*found);
        up = false;
        return;
    }
    if (line.empty()) {
        return;
    }
    if (ends_building(line)) {
        progress.reset();
        // Network play compiles more than once; its server prints addresses when it serves.
        up = kind != TaskKind::PlayLan;
    }
    if (auto folder = package_folder(line); folder.has_value()) {
        packaged = Packaged{.folder = std::move(*folder), .sizes = std::nullopt};
    }
    if (auto sizes = package_sizes(line); sizes.has_value() && packaged.has_value()) {
        packaged->sizes = std::move(*sizes);
    }
    for (std::string& address : served_addresses(line)) {
        if (std::ranges::find(addresses, address) == addresses.end()) {
            addresses.push_back(std::move(address));
            progress.reset();
            up = true;
        }
    }
    if (log.size() == log_lines) {
        log.pop_front();
    }
    log.push_back(line);
}

void Task::finish(const std::string& command,
                  const std::expected<forge_run::Ending, forge_run::GeneratorError>& result) {
    progress.reset();
    addresses.clear();
    if (result.has_value() && result->succeeded()) {
        status = TaskStatus::Succeeded;
        return;
    }
    // A failed or stopped package left no finished folder.
    packaged.reset();
    if (!result.has_value()) {
        status = TaskStatus::Failed;
        problem = result.error().message;
    } else if (result->kind == forge_run::Ending::Kind::Stopped) {
        status = TaskStatus::Stopped;
    } else {
        status = TaskStatus::Failed;
        const std::vector<std::string> lines(log.begin(), log.end());
        problem = explain(command, result->code, lines);
    }
}

std::string_view Task::message() const {
    const bool build = kind == TaskKind::Build;
    if (kind == TaskKind::Package) {
        switch (status) {
            case TaskStatus::Running:
                return "Packaging the game for players\xE2\x80\xA6";
            case TaskStatus::Succeeded:
                return "The game was packaged.";
            case TaskStatus::Failed:
                return "Packaging failed.";
            case TaskStatus::Stopped:
                return "Packaging was cancelled.";
        }
    }
    switch (status) {
        case TaskStatus::Running:
            if (build) {
                return "Building the game\xE2\x80\xA6";
            }
            return up ? "The game is running." : "Getting the game ready\xE2\x80\xA6";
        case TaskStatus::Succeeded:
            return build ? "The game was built." : "The game was closed.";
        case TaskStatus::Failed:
            if (build) {
                return "The build failed.";
            }
            return up ? "The game stopped with a problem." : "The game could not start.";
        case TaskStatus::Stopped:
            return build ? "The build was cancelled." : "The game was stopped.";
    }
    return "";
}

std::optional<std::string_view> Task::hint() const {
    if (status == TaskStatus::Running) {
        constexpr std::string_view getting_ready =
            "The game is built first if needed; the first time takes about 10 minutes.";
        switch (kind) {
            case TaskKind::Build:
                return "The first build takes about 10 minutes; later ones are much faster.";
            case TaskKind::Package:
                return "Release builds of the browser game and of the server: the first time takes about 30 minutes.";
            case TaskKind::PlayLan:
                return up ? "Open an address below in Chrome or Edge. Press Stop to end the server."
                          : "The game is built for this computer and for browsers first; the first time takes about "
                            "20 minutes.";
            case TaskKind::PlayAlone:
                return up ? "Click in the game to take the mouse; Escape releases it. Close the game window or press "
                            "Stop to end."
                          : getting_ready;
            case TaskKind::PlayLocal:
                return up ? "Click in a game window to take the mouse; Escape releases it. Close both windows or press "
                            "Stop to end."
                          : getting_ready;
        }
    }
    if (status == TaskStatus::Succeeded && kind == TaskKind::Build) {
        return "Now choose a way to play above.";
    }
    if (status == TaskStatus::Succeeded && kind == TaskKind::Package) {
        return "Copy this folder to the Windows PC that hosts the game and run start-server.bat there. Players open "
               "the "
               "address it prints in Chrome or Edge; its README says more.";
    }
    return std::nullopt;
}

}  // namespace retreat::forge_window
