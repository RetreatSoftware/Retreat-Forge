// Runs a program and everything it starts as one unit, so that it can be ended as one (port of process.rs). On Windows
// a job object: the system also empties it when Forge dies for any reason (JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE). Output
// arrives line by line while it runs. Windows only; only processes Forge itself started are ever touched.
#pragma once

#include <atomic>
#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

#include "retreat_forge_run/invocation.hpp"

namespace retreat::forge_run {

struct Ending {
    enum class Kind : std::uint8_t {
        // The program ended by itself.
        Exited,
        // It was ended because `stop` became true.
        Stopped,
    };
    Kind kind = Kind::Exited;
    // Exited: the exit code.
    std::optional<int> code{};

    [[nodiscard]] bool succeeded() const {
        return kind == Kind::Exited && code == 0;
    }
    bool operator==(const Ending&) const = default;
};

// Runs `invocation` in `folder` until it ends or `stop` becomes true. `on_line` gets each line of output, from the
// calling thread (a line ends with `\n` or, as progress lines do, `\r`; invalid UTF-8 is replaced). Either way, nothing
// it started is left running when this returns; if that cannot be done the result is an error saying so.
[[nodiscard]] std::expected<Ending, GeneratorError> run_tree(const std::filesystem::path& folder,
                                                             const Invocation& invocation,
                                                             const std::atomic<bool>& stop,
                                                             const std::function<void(const std::string&)>& on_line);

// Text with every invalid UTF-8 sequence replaced by U+FFFD, so that it can go into JSON.
[[nodiscard]] std::string lossy_utf8(std::string_view bytes);

}  // namespace retreat::forge_run
