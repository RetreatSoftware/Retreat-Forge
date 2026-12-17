#include "retreat_forge_window/session.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <format>
#include <fstream>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include "assertions.hpp"
#include "model.hpp"
#include "retreat_forge_window/command.hpp"
#include "retreat_forge_window/lan_tools.hpp"

namespace retreat::forge_window {
namespace {

using std::chrono::milliseconds;
using std::chrono::seconds;

// How long a `wait.*` command waits: a game's first build takes many minutes.
constexpr seconds wait_limit{1800};
// How often a waiting command looks again at what announces no change (a file).
constexpr milliseconds wait_look_every{100};
// How long `assert.still` watches a file.
constexpr milliseconds still_for{1500};
// How long closing the window waits for what it stops. The system ends it anyway.
constexpr seconds shutdown_limit{10};

[[nodiscard]] std::unexpected<GeneratorError> refuse(std::string message) {
    return std::unexpected(GeneratorError{GeneratorErrorCode::InvalidRequest, std::move(message)});
}

[[nodiscard]] std::expected<void, GeneratorError> still(const std::filesystem::path& path) {
    const auto size = [&path]() -> std::expected<std::uintmax_t, GeneratorError> {
        // Not std::filesystem::file_size: clang-analyzer reports a false positive inside the MSVC header it goes
        // through.
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        if (!stream) {
            return refuse(std::format("cannot look at {}: it cannot be opened", path.string()));
        }
        return static_cast<std::uintmax_t>(stream.tellg());
    };
    const auto before = size();
    if (!before.has_value()) {
        return std::unexpected(before.error());
    }
    std::this_thread::sleep_for(still_for);
    const auto after = size();
    if (!after.has_value()) {
        return std::unexpected(after.error());
    }
    if (*before == *after) {
        return {};
    }
    return refuse(std::format("{} is still being written ({} then {} bytes): its program is running", path.string(),
                              *before, *after));
}

}  // namespace

struct Session::Shared {
    std::mutex lock{};
    std::condition_variable changed{};
    Model model;
    // A held job does not start (`job.hold`).
    bool held = false;
    // The window is closing: waits give up and a held creation does not start.
    bool closing = false;
    // Set to end the running build or game.
    std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
    // The thread of the last job (one runs at a time); joined when the next starts or the state goes.
    std::vector<std::jthread> jobs{};
    // Runs each step of a build or game.
    StepRunner run_step;

    Shared(const std::optional<std::filesystem::path>& template_folder, StepRunner runner)
        : model(template_folder), run_step(std::move(runner)) {}
};

namespace {

using Shared = Session::Shared;

// The steps of a task one after the other; the first that does not end well ends the task. `command` is left as the
// step that ran last.
[[nodiscard]] std::expected<forge_run::Ending, GeneratorError> run_task(Shared& shared, const TaskJob& job,
                                                                        const std::atomic<bool>& stop,
                                                                        std::string& command) {
    // Packaging needs no check here: the project's own script lists what it lacks first, and `explain` passes that on.
    if (job.kind == TaskKind::PlayLan) {
        if (auto checked = check_browser_tools(job.folder); !checked.has_value()) {
            return std::unexpected(checked.error());
        }
    }
    forge_run::Ending ending{.kind = forge_run::Ending::Kind::Exited, .code = 0};
    for (const forge_run::Invocation& step : job.steps) {
        command = step.line();
        auto ran = shared.run_step(job.folder, step, stop, [&shared](const std::string& line) {
            {
                const std::scoped_lock held(shared.lock);
                if (shared.model.task.has_value()) {
                    shared.model.task->take(line);
                }
            }
            shared.changed.notify_all();
        });
        if (!ran.has_value()) {
            return ran;
        }
        ending = *ran;
        if (!ending.succeeded()) {
            break;
        }
    }
    return ending;
}

// Called with the lock held.
void spawn_task(Shared& shared, TaskJob job) {
    // Each task has its own flag, so that a late stop cannot reach the next one.
    shared.stop = std::make_shared<std::atomic<bool>>(false);
    shared.jobs.clear();  // the last job has ended: nothing was busy
    shared.jobs.emplace_back([&shared, stop = shared.stop, task = std::move(job)] {
        std::string command;
        std::expected<forge_run::Ending, GeneratorError> result;
        // An exception must not leave the window busy for ever.
        try {
            result = run_task(shared, task, *stop, command);
        } catch (const std::exception& problem) {
            result = refuse(
                std::format("running the game stopped unexpectedly; this is a fault in Forge ({})", problem.what()));
        }
        {
            const std::scoped_lock held(shared.lock);
            shared.model.finish_task(command, result);
        }
        shared.changed.notify_all();
    });
}

// Called with the lock held.
void spawn_create(Shared& shared, CreateJob job) {
    shared.jobs.clear();  // as above
    shared.jobs.emplace_back([&shared, work = std::move(job)](const std::stop_token& ending) {
        {
            std::unique_lock held(shared.lock);
            shared.changed.wait(held, [&] { return !shared.held || shared.closing || ending.stop_requested(); });
            if (shared.held) {
                // Closed while held: nothing was written yet, and nothing is.
                shared.model.finish_create(work, refuse("the window was closed before the game was created"));
                held.unlock();
                shared.changed.notify_all();
                return;
            }
        }
        std::expected<void, GeneratorError> result;
        // An exception must not leave the window busy for ever.
        try {
            const std::size_t first = work.folder.find_first_not_of(" \t\r\n");
            const std::size_t last = work.folder.find_last_not_of(" \t\r\n");
            const std::string folder =
                first == std::string::npos ? std::string() : work.folder.substr(first, last - first + 1);
            auto made = forge_disk::create(forge_disk::CreateRequest{
                .template_folder = work.template_folder, .folder = folder, .name = work.name, .choices = work.choices});
            if (!made.has_value()) {
                result = std::unexpected(made.error());
            }
        } catch (const std::exception& problem) {
            result = refuse(
                std::format("creating the game stopped unexpectedly; this is a fault in Forge ({})", problem.what()));
        }
        {
            const std::scoped_lock held(shared.lock);
            shared.model.finish_create(work, result);
        }
        shared.changed.notify_all();
    });
}

// Waits until `done`. Gives up when nothing is running any more that could bring it about.
[[nodiscard]] std::expected<void, GeneratorError> wait_for(Shared& shared, const std::string& what,
                                                           const std::function<bool(const Model&)>& done) {
    const auto deadline = std::chrono::steady_clock::now() + wait_limit;
    std::unique_lock held(shared.lock);
    for (;;) {
        const bool over = !shared.model.busy();
        if (done(shared.model)) {
            return {};
        }
        if (shared.closing) {
            return refuse(std::format("waited for {} but the window is closing", what));
        }
        if (over || std::chrono::steady_clock::now() > deadline) {
            return refuse(std::format("waited for {} {}; the screen shows: {}", what,
                                      over ? "but nothing is running" : "for too long",
                                      view_json(view_of(shared.model))));
        }
        shared.changed.wait_for(held, wait_look_every);
    }
}

[[nodiscard]] std::expected<void, GeneratorError> wait_idle(Shared& shared) {
    {
        const std::scoped_lock held(shared.lock);
        if (shared.held && shared.model.creating) {
            return refuse("the job is held; send job.release before wait.idle");
        }
    }
    return wait_for(shared, "everything to end", [](const Model& model) { return !model.busy(); });
}

[[nodiscard]] std::expected<void, GeneratorError> run_command(Shared& shared, const Command& command) {
    switch (command.id) {
        case CommandId::WaitIdle:
            return wait_idle(shared);
        case CommandId::WaitLog:
            return wait_for(shared, std::format("the log to show `{}`", command.first), [&](const Model& model) {
                return model.task.has_value() && std::ranges::any_of(model.task->log, [&](const std::string& line) {
                           return line.find(command.first) != std::string::npos;
                       });
            });
        case CommandId::WaitProgress:
            return wait_for(shared, "the build to say how far it is", [](const Model& model) {
                return model.task.has_value() && model.task->progress.has_value();
            });
        case CommandId::WaitFile: {
            const std::filesystem::path path(command.first);
            return wait_for(shared, std::format("the file {}", path.string()), [&path](const Model&) {
                std::error_code error;
                return std::filesystem::is_regular_file(path, error);
            });
        }
        case CommandId::AssertStill:
            return still(command.first);
        default:
            break;
    }
    const std::scoped_lock held(shared.lock);
    Model& model = shared.model;
    switch (command.id) {
        // The host acts on these.
        case CommandId::ViewGet:
        case CommandId::ProjectBrowse:
        case CommandId::Snapshot:
        case CommandId::Quit:
            return {};
        case CommandId::ProjectOpenBrowse:
            return model.idle();
        case CommandId::TemplateLoad:
            return model.load_template(command.first.empty() ? std::nullopt
                                                             : std::optional<std::filesystem::path>(command.first));
        case CommandId::OptionSet:
            return model.set_option(command.first, command.second);
        case CommandId::ProjectFolder:
            return model.set_folder(command.first);
        case CommandId::ProjectName:
            return model.set_name(command.first);
        case CommandId::ProjectCreate: {
            auto job = model.start_create();
            if (!job.has_value()) {
                return std::unexpected(job.error());
            }
            spawn_create(shared, std::move(*job));
            return {};
        }
        case CommandId::ProjectOpen:
            return model.open_project(command.first);
        case CommandId::GameBuild:
        case CommandId::GamePlay:
        case CommandId::GamePackage: {
            TaskKind kind = TaskKind::Build;
            if (command.id == CommandId::GamePackage) {
                kind = TaskKind::Package;
            } else if (command.id == CommandId::GamePlay) {
                kind = command.first == "local" ? TaskKind::PlayLocal
                       : command.first == "lan" ? TaskKind::PlayLan
                                                : TaskKind::PlayAlone;
            }
            auto job = model.start_task(kind);
            if (!job.has_value()) {
                return std::unexpected(job.error());
            }
            spawn_task(shared, std::move(*job));
            return {};
        }
        case CommandId::GameStop:
            if (!model.busy() || model.creating) {
                return refuse("no build or game is running");
            }
            shared.stop->store(true);
            shared.stop->notify_all();
            return {};
        case CommandId::JobHold:
            shared.held = true;
            return {};
        case CommandId::JobRelease:
            shared.held = false;
            shared.changed.notify_all();
            return {};
        default:
            return check_assertion(command, view_of(model));
    }
}

}  // namespace

Session::Session(const std::optional<std::filesystem::path>& template_folder, StepRunner run_step)
    : shared_(std::make_shared<Shared>(template_folder, std::move(run_step))) {}

Session::~Session() {
    shutdown();
    // Every job has ended or is told to; a held creation is released by the thread's stop request.
    std::vector<std::jthread> jobs;
    {
        const std::scoped_lock held(shared_->lock);
        jobs.swap(shared_->jobs);
    }
    for (std::jthread& job : jobs) {
        job.request_stop();
    }
    shared_->changed.notify_all();
    jobs.clear();
}

void Session::shutdown() {
    std::unique_lock held(shared_->lock);
    shared_->stop->store(true);
    shared_->stop->notify_all();
    shared_->closing = true;
    shared_->changed.notify_all();
    // A job being created cannot be stopped; it is short.
    shared_->changed.wait_for(held, shutdown_limit, [this] { return !shared_->model.busy(); });
}

Response Session::dispatch(std::string_view line) {
    Response response;
    std::expected<void, GeneratorError> result;
    const auto command = parse_command(line);
    if (command.has_value()) {
        result = run_command(*shared_, *command);
        // A refused request asks for nothing.
        if (result.has_value()) {
            if (command->id == CommandId::ProjectBrowse) {
                response.pick_folder = "project.folder";
            } else if (command->id == CommandId::ProjectOpenBrowse) {
                response.pick_folder = "project.open";
            }
        }
    } else {
        result = std::unexpected(command.error());
    }
    const std::scoped_lock held(shared_->lock);
    response.view = view_of(shared_->model);
    if (!result.has_value()) {
        response.error = result.error().message;
    }
    return response;
}

}  // namespace retreat::forge_window
