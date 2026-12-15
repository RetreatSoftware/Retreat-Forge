// One window's running state (port of session.rs): takes command lines, runs jobs on their own thread so that the
// window never freezes, and answers with the screen. Thread-safe: `dispatch` may be called from any thread.
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "retreat_forge_window/view.hpp"

namespace retreat::forge_window {

class Session {
public:
    // `template_folder`: none takes the default one.
    // Internal state; defined in session.cpp.
    struct Shared;

    explicit Session(const std::optional<std::filesystem::path>& template_folder = std::nullopt);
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
