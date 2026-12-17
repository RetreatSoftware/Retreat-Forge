// One window's running state (port of session.rs): takes command lines, runs jobs on their own thread so that the
// window never freezes, and answers with the screen. Thread-safe: `dispatch` may be called from any thread.
#pragma once

#include <atomic>
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "retreat_forge_run/process.hpp"
#include "retreat_forge_window/view.hpp"

namespace retreat::forge_window {

// Runs one step of a build or game: `forge_run::run_tree`, which tests replace with a stand-in that starts no process.
using StepRunner = std::function<std::expected<forge_run::Ending, forge_run::GeneratorError>(
    const std::filesystem::path& folder, const forge_run::Invocation& step, const std::atomic<bool>& stop,
    const std::function<void(const std::string&)>& on_line)>;

class Session {
public:
    // `template_folder`: none takes the default one.
    // Internal state; defined in session.cpp.
    struct Shared;

    // `run_step`: what runs each step of a build or game (the real processes unless a test passes a stand-in).
    explicit Session(const std::optional<std::filesystem::path>& template_folder = std::nullopt,
                     StepRunner run_step = forge_run::run_tree);
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    // Ends whatever is running (as `shutdown`) before it goes.
    ~Session();

    // Ends whatever is running and waits until it is gone: for closing the window.
    void shutdown();

    // Runs one command line. Only the `wait.*` commands and `assert.still` take time.
    [[nodiscard]] Response dispatch(std::string_view line);

private:
    std::shared_ptr<Shared> shared_;
};

}  // namespace retreat::forge_window
