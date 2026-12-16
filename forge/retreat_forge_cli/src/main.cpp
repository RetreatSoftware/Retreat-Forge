// `retreat_forge options|create|update|build|run|package` (port of main.rs). The words are read in arguments.cpp.
#include <atomic>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <string>
#include <vector>

#include "retreat_forge_cli/arguments.hpp"
#include "retreat_forge_disk/disk.hpp"
#include "retreat_forge_run/process.hpp"

namespace {

using retreat::forge_cli::Arguments;
using retreat::forge_disk::CreateRequest;
using retreat::forge_run::Invocation;

void say(const std::string& text) {
    std::fputs(text.c_str(), stdout);
    std::fflush(stdout);
}

void complain(const std::string& text) {
    std::fputs(text.c_str(), stderr);
}

int fail(const std::string& problem) {
    complain(std::format("retreat_forge: {}\n", problem));
    return 1;
}

// Runs a tool in the project folder, showing its output. Closing this process (also Ctrl+C) ends all it started.
int run_in(const std::filesystem::path& folder, const Invocation& invocation) {
    const std::atomic<bool> stop{false};
    const auto ending =
        retreat::forge_run::run_tree(folder, invocation, stop, [](const std::string& line) { say(line + "\n"); });
    if (!ending.has_value()) {
        return fail(ending.error().message);
    }
    if (ending->succeeded()) {
        return 0;
    }
    return fail(std::format("`{}` failed in {}; its messages are above", invocation.line(), folder.string()));
}

int print_options(const CreateRequest& request) {
    const auto loaded = retreat::forge_disk::read_template(request.template_folder);
    if (!loaded.has_value()) {
        complain(loaded.error().message + "\n");
        return 1;
    }
    for (const auto& option : loaded->spec.options) {
        say(std::format("{} - {} (default: {})\n", option.id, option.title, option.default_choice));
        for (const auto& choice : option.choices) {
            say(std::format("  {} - {}\n", choice.id, choice.title));
        }
    }
    return 0;
}

int create_or_update(const Arguments& arguments) {
    CreateRequest request;
    request.template_folder = arguments.template_folder.value_or(retreat::forge_disk::default_template_folder());
    request.folder = *arguments.folder;
    request.name = arguments.name;
    request.choices = arguments.choices;
    if (arguments.command == "create") {
        const auto created = retreat::forge_disk::create(request);
        if (!created.has_value()) {
            return fail(created.error().message);
        }
        std::string chosen;
        for (const auto& [option, choice] : created->choices) {
            chosen += std::format("{}{}={}", chosen.empty() ? "" : ", ", option, choice);
        }
        say(std::format("Created {} ({}).\nNext: retreat_forge build {}\n", request.folder.string(), chosen,
                        request.folder.string()));
        return 0;
    }
    const auto updated = retreat::forge_disk::update(request);
    if (!updated.has_value()) {
        return fail(updated.error().message);
    }
    for (const std::string& path : updated->written) {
        say(std::format("wrote {}\n", path));
    }
    for (const std::string& path : updated->removed) {
        say(std::format("removed {}\n", path));
    }
    for (const std::string& path : updated->added) {
        say(std::format("added {}\n", path));
    }
    for (const auto& left : updated->left) {
        say(std::format(
            "kept {}: your code for the module `{}`, which the game no longer has. The build still compiles it and "
            "may fail; move or delete it.\n",
            left.path, left.module));
    }
    return 0;
}

int project_command(const Arguments& arguments) {
    const std::filesystem::path& folder = *arguments.folder;
#ifdef _WIN32
    constexpr bool windows = true;
#else
    constexpr bool windows = false;
#endif
    if (arguments.command == "build") {
        const auto steps = retreat::forge_run::build_invocations(folder, arguments.web);
        if (!steps.has_value()) {
            return fail(steps.error().message);
        }
        for (const Invocation& step : *steps) {
            if (const int code = run_in(folder, step); code != 0) {
                return code;
            }
        }
        say(std::format("Built. To play: retreat_forge run {}\n", folder.string()));
        return 0;
    }
    if (arguments.command == "run") {
        const auto mode = retreat::forge_cli::play_mode(arguments);
        if (!mode.has_value()) {
            return fail(mode.error());
        }
        const auto invocation = retreat::forge_run::play_invocation(folder, *mode, windows);
        return invocation.has_value() ? run_in(folder, *invocation) : fail(invocation.error().message);
    }
    const auto invocation = retreat::forge_run::package_invocation(folder, arguments.out, windows);
    return invocation.has_value() ? run_in(folder, *invocation) : fail(invocation.error().message);
}

int run(int argc, char** argv) {
    const auto arguments = retreat::forge_cli::parse_arguments({argv + 1, argv + argc});
    if (!arguments.has_value()) {
        return fail(arguments.error());
    }
    const std::string& command = arguments->command;
    if (command.empty() || command == "help" || command == "--help" || command == "-h") {
        say(std::string(retreat::forge_cli::usage));
        return 0;
    }
    if (command == "options") {
        CreateRequest request;
        request.template_folder = arguments->template_folder.value_or(retreat::forge_disk::default_template_folder());
        return print_options(request);
    }
    const bool makes = command == "create" || command == "update";
    if (!makes && command != "build" && command != "run" && command != "package") {
        return fail(std::format("there is no command `{}`\n\n{}", command, retreat::forge_cli::usage));
    }
    if (!arguments->folder.has_value()) {
        return fail(std::format("name the project's folder\n\n{}", retreat::forge_cli::usage));
    }
    return makes ? create_or_update(*arguments) : project_command(*arguments);
}

}  // namespace

int main(int argc, char** argv) {
    // Everything expected is an error value; an exception here is out of memory or a broken file system.
    try {
        return run(argc, argv);
    } catch (const std::exception& problem) {
        std::fputs("retreat_forge stopped: ", stderr);
        std::fputs(problem.what(), stderr);
        std::fputs("\n", stderr);
        return 70;
    }
}
