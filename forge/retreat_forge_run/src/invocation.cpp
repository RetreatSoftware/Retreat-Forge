#include "retreat_forge_run/invocation.hpp"

#include <algorithm>
#include <format>

#include "retreat_forge_generator/project_plan.hpp"

namespace retreat::forge_run {
namespace {

using forge_generator::GeneratorErrorCode;

[[nodiscard]] std::unexpected<GeneratorError> refuse(std::string message) {
    return std::unexpected(GeneratorError{GeneratorErrorCode::InvalidRequest, std::move(message)});
}

[[nodiscard]] bool is_file(const std::filesystem::path& folder, std::string_view relative) {
    std::error_code error;
    return std::filesystem::is_regular_file(folder / relative, error);
}

// cmd.exe would read these as its own syntax.
[[nodiscard]] bool is_unusable_for_cmd(std::string_view value) {
    return value.find_first_of("&|<>^\"% ") != std::string_view::npos;
}

}  // namespace

std::string Invocation::line() const {
    std::string text = program;
    for (const std::string& argument : arguments) {
        text += ' ';
        text += argument;
    }
    return text;
}

std::expected<void, GeneratorError> check_project(const std::filesystem::path& folder) {
    if (is_file(folder, forge_generator::project_file)) {
        return {};
    }
    return refuse(std::format("{} is not a game made with Forge (it has no {}); choose the game's own folder",
                              folder.string(), forge_generator::project_file));
}

std::expected<std::vector<Invocation>, GeneratorError> build_invocations(const std::filesystem::path& folder,
                                                                         bool web) {
    if (auto checked = check_project(folder); !checked.has_value()) {
        return std::unexpected(checked.error());
    }
    if (!is_file(folder, build_script)) {
        return refuse(
            std::format("the project has no {} any more; create the game again with this Forge", build_script));
    }
    std::vector<Invocation> steps;
    steps.push_back(Invocation{.program = "node", .arguments = {std::string(build_script), "build", "native-release"}});
    if (web) {
        steps.push_back(
            Invocation{.program = "node", .arguments = {std::string(build_script), "build", "web-release"}});
    }
    return steps;
}

std::expected<Invocation, GeneratorError> package_invocation(const std::filesystem::path& folder,
                                                             const std::optional<std::filesystem::path>& out,
                                                             bool windows) {
    if (auto checked = check_project(folder); !checked.has_value()) {
        return std::unexpected(checked.error());
    }
    if (!windows) {
        return refuse("packaging makes a server for Windows and runs on Windows only for now");
    }
    if (!is_file(folder, package_script)) {
        return refuse(
            std::format("the project has no {} (it was made before packaging existed, or the file was "
                        "removed); create the game again with this Forge to package it",
                        package_script));
    }
    Invocation invocation{.program = "node", .arguments = {std::string(package_script)}};
    if (out.has_value()) {
        invocation.arguments.emplace_back("--out");
        invocation.arguments.push_back(out->string());
    }
    return invocation;
}

std::expected<Invocation, GeneratorError> play_invocation(const std::filesystem::path& folder, const PlayMode& mode,
                                                          bool windows) {
    if (auto checked = check_project(folder); !checked.has_value()) {
        return std::unexpected(checked.error());
    }
    if (mode.kind == PlayKind::Alone) {
        if (!is_file(folder, game_script)) {
            return refuse(std::format("the project has no {} any more; start its game by hand", game_script));
        }
        Invocation invocation{.program = "node", .arguments = {std::string(game_script), "play"}};
        if (!mode.game_arguments.empty()) {
            invocation.arguments.emplace_back("--");
            invocation.arguments.insert(invocation.arguments.end(), mode.game_arguments.begin(),
                                        mode.game_arguments.end());
        }
        return invocation;
    }
    const std::string_view script = mode.kind == PlayKind::Local ? local_script : lan_script;
    // `(flag, value)`
    std::vector<std::pair<std::string, std::optional<std::string>>> options;
    options.emplace_back("-Port",
                         mode.port.has_value() ? std::optional<std::string>(std::to_string(*mode.port)) : std::nullopt);
    if (mode.kind == PlayKind::Lan) {
        options.emplace_back("-WebPort", mode.web_port.has_value()
                                             ? std::optional<std::string>(std::to_string(*mode.web_port))
                                             : std::nullopt);
        options.emplace_back("-LanAddress", mode.address);
    }
    if (!windows) {
        return refuse(
            std::format("{} runs on Windows only for now; start the server and the clients by hand (the game "
                        "takes --server, --connect and --serve-web)",
                        script));
    }
    if (!is_file(folder, script)) {
        return refuse(std::format("the project has no {} any more; start its game by hand", script));
    }
    // `.\` so that only the project's own file is meant.
    Invocation invocation{.program = "cmd", .arguments = {"/C", std::format(".\\{}", script)}};
    for (const auto& [flag, value] : options) {
        if (!value.has_value()) {
            continue;
        }
        if (is_unusable_for_cmd(*value)) {
            return refuse(std::format("`{}` is not a usable value for {}", *value, flag));
        }
        invocation.arguments.push_back(flag);
        invocation.arguments.push_back(*value);
    }
    return invocation;
}

}  // namespace retreat::forge_run
