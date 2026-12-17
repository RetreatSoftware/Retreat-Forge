#include "native_process.hpp"

#include <atomic>
#include <cstdlib>

#include "retreat_forge_disk/disk.hpp"
#include "retreat_forge_run/process.hpp"

namespace retreat::forge_disk {
namespace {

// Set by tests only (set_program_stand_in); read when a program is started.
std::atomic<ProgramStandIn> program_stand_in{nullptr};

}  // namespace

void set_program_stand_in(ProgramStandIn stand_in) {
    program_stand_in.store(stand_in);
}

std::optional<std::string> environment_variable(const char* name) {
    const char* value = std::getenv(name);  // NOLINT(concurrency-mt-unsafe): read at start-up, before any thread exists
    if (value == nullptr || *value == '\0') {
        return std::nullopt;
    }
    return std::string(value);
}

void set_environment_variable(const char* name, const char* value) {
#if defined(_WIN32)
    _putenv_s(name, value);
#else
    setenv(name, value, 1);  // NOLINT(concurrency-mt-unsafe): tests only, single-threaded
#endif
}

std::expected<std::string, std::string> run_program(const std::string& program,
                                                    const std::vector<std::string>& arguments) {
    if (const ProgramStandIn stand_in = program_stand_in.load(); stand_in != nullptr) {
        return stand_in(program, arguments);
    }
    const forge_run::Invocation invocation{.program = program, .arguments = arguments};
    const std::atomic<bool> stop{false};
    std::string output;
    const auto ending =
        forge_run::run_tree(".", invocation, stop, [&output](const std::string& line) { output += line + "\n"; });
    if (!ending.has_value()) {
        return std::unexpected(ending.error().message);
    }
    if (!ending->succeeded()) {
        return std::unexpected(output.empty() ? "`" + invocation.line() + "` failed" : output);
    }
    return output;
}

}  // namespace retreat::forge_disk
