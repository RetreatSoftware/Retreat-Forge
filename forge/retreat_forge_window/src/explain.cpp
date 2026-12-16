#include "retreat_forge_window/explain.hpp"

#include <algorithm>
#include <array>
#include <format>

namespace retreat::forge_window {
namespace {

// A known cause: any of `signs` in a line, and what to tell the person.
struct Cause {
    std::array<std::string_view, 6> signs{};
    std::string_view advice{};
};

// The first that matches wins, so the specific ones come first. Empty signs are not looked for.
constexpr std::array<Cause, 5> causes{{
    {.signs = {"not enough space on the disk", "No space left on device"},
     .advice = "The disk is full. Free some space (a game needs several GB to build) and try again."},
    {.signs = {"failed to fetch", "Could not resolve host", "Failed to download", "failed to download",
               "unable to access", "Couldn't connect to server"},
     .advice = "Downloading the game's building blocks failed. Check the internet connection and try again."},
    {.signs = {"Unable to find a valid Visual Studio instance", "check_toolchain:", "vcvarsall.bat was not found"},
     .advice =
         "A build tool is missing. The lines above name it; install it (Visual Studio C++ build tools, LLVM, CMake, "
         "vcpkg) and try again."},
    {.signs = {"LNK1104: cannot open file", "being used by another process", "failed to remove file",
               "permission denied: cannot open output file"},
     .advice = "A file of the game is in use, usually because the game is still running. Close it and try again."},
    {.signs = {"did not start listening", "is port ", "address already in use",
               "Only one usage of each socket address"},
     .advice = "The game's server could not start. Another server is probably still running on the same port: close it "
               "and try "
               "again."},
}};

// The first line of what the project's packaging script prints when tools are missing; the commands that add them
// follow, one per line. The script is the one place that knows what packaging needs.
constexpr std::string_view package_tools_sign = "package: packaging needs more tools.";

// Missing packaging tools with their commands, when the log says so.
[[nodiscard]] std::optional<std::string> missing_package_tools(std::span<const std::string> log) {
    const auto start =
        std::ranges::find_if(log, [](const std::string& line) { return line.starts_with(package_tools_sign); });
    if (start == log.end()) {
        return std::nullopt;
    }
    std::string commands;
    for (auto line = std::next(start); line != log.end(); ++line) {
        const std::size_t first = line->find_first_not_of(" \t");
        if (first == std::string::npos) {
            continue;
        }
        commands += commands.empty() ? "" : "\n";
        commands += line->substr(first, line->find_last_not_of(" \t") - first + 1);
    }
    return std::format("Packaging needs more tools. Run these in a terminal, then press Package again:\n{}", commands);
}

// Compiler errors, and the line ninja ends with.
constexpr std::array<std::string_view, 3> compile_signs{": error: ", ": error C", "FAILED: "};

[[nodiscard]] bool contains_any(std::string_view line, std::span<const std::string_view> signs) {
    return std::ranges::any_of(
        signs, [line](std::string_view sign) { return !sign.empty() && line.find(sign) != std::string_view::npos; });
}

[[nodiscard]] bool is_error_line(const std::string& line) {
    return line.starts_with("error") || line.starts_with("game: failed") ||
           line.find(": error: ") != std::string::npos || line.find(": error C") != std::string::npos;
}

}  // namespace

std::string explain(std::string_view command, std::optional<int> code, std::span<const std::string> log) {
    if (auto tools = missing_package_tools(log); tools.has_value()) {
        return *tools;
    }
    const auto has = [log](std::span<const std::string_view> signs) {
        return std::ranges::any_of(log, [signs](const std::string& line) { return contains_any(line, signs); });
    };
    for (const Cause& cause : causes) {
        if (has(cause.signs)) {
            return std::string(cause.advice);
        }
    }
    const auto first_error = std::ranges::find_if(log, is_error_line);
    if (has(compile_signs)) {
        return std::format("The game's code does not compile. The first error is:\n{}\nThe log shows where.",
                           first_error == log.end() ? std::string("(see the log)") : *first_error);
    }
    const std::string how = code.has_value() ? std::format("code {}", *code) : std::string("no exit code");
    const std::string first = first_error == log.end() ? std::string() : "\n" + *first_error;
    return std::format("`{}` failed ({}). The log shows what it said.{}", command, how, first);
}

}  // namespace retreat::forge_window
