// `retreat_forge options|create|update` (port of the generator commands of main.rs; build/run/package are F2's).
#include <cstdio>
#include <exception>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "retreat_forge_disk/disk.hpp"

namespace {

using retreat::forge_disk::CreateRequest;

constexpr std::string_view usage =
    "usage:\n"
    "  retreat_forge options [--template <folder>]\n"
    "  retreat_forge create <folder> [--name <name>] [--set <option>=<choice>]... [--template <folder>]\n"
    "  retreat_forge update <folder> [--name <name>] [--set <option>=<choice>]... [--template <folder>]\n";

void say(const std::string& text) {
    std::fputs(text.c_str(), stdout);
}

void complain(const std::string& text) {
    std::fputs(text.c_str(), stderr);
}

// Reads the arguments after the command into `request`; returns an error text, empty when fine.
[[nodiscard]] std::string read_arguments(const std::vector<std::string>& arguments, bool wants_folder,
                                         CreateRequest& request) {
    request.template_folder = retreat::forge_disk::default_template_folder();
    bool have_folder = false;
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const std::string& argument = arguments[index];
        const bool has_value = index + 1 < arguments.size();
        if (argument == "--name" || argument == "--template" || argument == "--set") {
            if (!has_value) {
                return std::format("{} needs a value", argument);
            }
            const std::string& value = arguments[++index];
            if (argument == "--name") {
                request.name = value;
            } else if (argument == "--template") {
                request.template_folder = value;
            } else {
                const std::size_t equals = value.find('=');
                if (equals == std::string::npos) {
                    return std::format("--set needs option=choice, got `{}`", value);
                }
                request.choices.emplace_back(value.substr(0, equals), value.substr(equals + 1));
            }
        } else if (wants_folder && !have_folder && !argument.starts_with("--")) {
            request.folder = argument;
            have_folder = true;
        } else {
            return std::format("unexpected argument `{}`", argument);
        }
    }
    if (wants_folder && !have_folder) {
        return "name the project's folder";
    }
    return {};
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

int run(int argc, char** argv) {
    const std::vector<std::string> all(argv + 1, argv + argc);
    if (all.empty()) {
        complain(std::string(usage));
        return 2;
    }
    const std::string& command = all.front();
    const std::vector<std::string> rest(all.begin() + 1, all.end());
    CreateRequest request;
    if (command != "options" && command != "create" && command != "update") {
        complain(std::format("unknown command `{}`\n{}", command, usage));
        return 2;
    }
    if (const std::string problem = read_arguments(rest, command != "options", request); !problem.empty()) {
        complain(std::format("{}\n{}", problem, usage));
        return 2;
    }
    if (command == "options") {
        return print_options(request);
    }
    if (command == "create") {
        const auto created = retreat::forge_disk::create(request);
        if (!created.has_value()) {
            complain(created.error().message + "\n");
            return 1;
        }
        say(std::format("created {}\n", request.folder.generic_string()));
        return 0;
    }
    const auto updated = retreat::forge_disk::update(request);
    if (!updated.has_value()) {
        complain(updated.error().message + "\n");
        return 1;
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
    return 0;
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
