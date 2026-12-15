#include "native_process.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>

namespace retreat::forge_disk {
namespace {

#if defined(_WIN32)
FILE* open_pipe(const char* command) {
    FILE* pipe = _popen(command, "r");  // NOLINT(bugprone-command-processor): git needs a command line
    return pipe;
}
int close_pipe(FILE* pipe) {
    return _pclose(pipe);
}
#else
FILE* open_pipe(const char* command) {
    return popen(command, "r");
}
int close_pipe(FILE* pipe) {
    return pclose(pipe);
}
#endif

}  // namespace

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

std::string shell_quoted(std::string_view text) {
    return "\"" + std::string(text) + "\"";
}

std::expected<std::string, std::string> run_program(const std::string& command_line) {
    const std::string with_errors = command_line + " 2>&1";
    FILE* pipe = open_pipe(with_errors.c_str());
    if (pipe == nullptr) {
        return std::unexpected("cannot start `" + command_line + "`");
    }
    std::string output;
    std::array<char, 4096> buffer{};
    while (std::fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
        output += buffer.data();
    }
    const int status = close_pipe(pipe);
    if (status != 0) {
        return std::unexpected(output.empty() ? "`" + command_line + "` failed" : output);
    }
    return output;
}

}  // namespace retreat::forge_disk
