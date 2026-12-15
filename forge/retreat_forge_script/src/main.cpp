// The window without a window, for checks (port of bin/forge_window_script.rs):
//   retreat_forge_script --work <folder> [--template <folder>] <script>...   run command scripts, each on a fresh
//   window retreat_forge_script --serve [--template <folder>]                       one command line in, one JSON
//   answer out
// The harness (scripts/window/check_cpp.mjs) prepares the work folders.
#include <cstdio>
#include <exception>
#include <format>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "retreat_forge_window/script.hpp"
#include "retreat_forge_window/session.hpp"

namespace {

using retreat::forge_window::Session;

constexpr const char* usage =
    "usage: retreat_forge_script --serve [--template <folder>] | --work <folder> [--template <folder>] <script>...\n";

void write_line(const std::string& text) {
    std::fputs(text.c_str(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

int serve(const std::optional<std::filesystem::path>& template_folder) {
    Session session(template_folder);
    std::string line;
    while (std::getline(std::cin, line)) {
        write_line(retreat::forge_window::response_json(session.dispatch(line)));
    }
    // The harness went away: nothing this window started may stay.
    session.shutdown();
    return 0;
}

int scripts(const std::filesystem::path& work, const std::optional<std::filesystem::path>& template_folder,
            const std::vector<std::string>& names) {
    for (const std::string& name : names) {
        std::ifstream stream(name, std::ios::binary);
        if (!stream) {
            std::fputs(std::format("retreat_forge_script: cannot read {}\n", name).c_str(), stderr);
            return 1;
        }
        const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        Session session(template_folder);
        const auto ran = retreat::forge_window::run_script(session, name, text, work);
        session.shutdown();
        if (!ran.has_value()) {
            std::fputs(std::format("retreat_forge_script: {}\n", ran.error().message).c_str(), stderr);
            return 1;
        }
        write_line(std::format("retreat_forge_script: PASS {}", name));
    }
    return 0;
}

int run(const std::vector<std::string>& arguments) {
    bool serving = false;
    std::optional<std::filesystem::path> work;
    std::optional<std::filesystem::path> template_folder;
    std::vector<std::string> names;
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const std::string& argument = arguments[index];
        const bool has_value = index + 1 < arguments.size();
        if (argument == "--serve") {
            serving = true;
        } else if (argument == "--work" && has_value) {
            work = arguments[++index];
        } else if (argument == "--template" && has_value) {
            template_folder = arguments[++index];
        } else {
            names.push_back(argument);
        }
    }
    if (serving && !work.has_value() && names.empty()) {
        return serve(template_folder);
    }
    if (!serving && work.has_value() && !names.empty()) {
        return scripts(*work, template_folder, names);
    }
    std::fputs(usage, stderr);
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return run({argv + 1, argv + argc});
    } catch (const std::exception& problem) {
        std::fputs("retreat_forge_script stopped: ", stderr);
        std::fputs(problem.what(), stderr);
        std::fputs("\n", stderr);
        return 70;
    }
}
