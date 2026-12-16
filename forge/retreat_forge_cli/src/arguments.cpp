#include "retreat_forge_cli/arguments.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <initializer_list>

namespace retreat::forge_cli {

const std::string_view usage = R"(Retreat Forge: make a game from a selection of modules.

  retreat_forge options [--template <folder>]
      what can be chosen
  retreat_forge create <folder> [--name <name>] [--set <option>=<choice>]... [--template <folder>]
      make a project in a new or empty folder; options not set take their default
  retreat_forge update <folder> [--name <name>] [--set <option>=<choice>]... [--template <folder>]
      generate the project's Forge files again; your own files are never touched
  retreat_forge build <folder> [--web]
      build the project's game; --web builds the browser version too
  retreat_forge run <folder> [-- <game arguments>]
      play alone, in one window
  retreat_forge run <folder> --local [--port <udp port>]
      a server and two client windows on this computer (Windows)
  retreat_forge run <folder> --lan [--port <udp port>] [--web-port <tcp port>] [--lan-address <ip>]
      serve the browser game to the local network (Windows); Ctrl+C stops it
  retreat_forge package <folder> [--out <folder>]
      build the game for players into one folder (default: dist in the project) that runs on
      another Windows PC: release builds, takes long (Windows)

The template is the Retreat-Arena folder: --template, else the RETREAT_TEMPLATE environment
variable, else the folder next to Retreat-Forge.
)";

namespace {

[[nodiscard]] std::expected<std::uint16_t, std::string> port_of(std::string_view flag, const std::string& text) {
    std::uint16_t port = 0;
    const auto* end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, port);
    if (parsed.ec != std::errc{} || parsed.ptr != end || port == 0) {
        return std::unexpected(std::format("{} needs a port from 1 to 65535, not `{}`", flag, text));
    }
    return port;
}

}  // namespace

std::expected<Arguments, std::string> parse_arguments(const std::vector<std::string>& words) {
    Arguments arguments;
    if (words.empty()) {
        return arguments;
    }
    arguments.command = words.front();
    for (std::size_t index = 1; index < words.size(); ++index) {
        const std::string& word = words[index];
        const auto allowed = [&](std::initializer_list<std::string_view> commands) {
            return std::ranges::find(commands, std::string_view(arguments.command)) != commands.end();
        };
        const auto refused = [&] {
            return std::unexpected(std::format("`{}` does not take `{}`", arguments.command, word));
        };
        const auto value = [&]() -> std::expected<std::string, std::string> {
            if (index + 1 >= words.size()) {
                return std::unexpected(std::format("{} needs a value after it", word));
            }
            return words[++index];
        };
        if (word == "--") {
            if (!allowed({"run"})) {
                return refused();
            }
            arguments.game.assign(words.begin() + static_cast<std::ptrdiff_t>(index) + 1, words.end());
            break;
        }
        if (word == "--local" || word == "--lan") {
            if (!allowed({"run"})) {
                return refused();
            }
            (word == "--local" ? arguments.local : arguments.lan) = true;
        } else if (word == "--web") {
            if (!allowed({"build"})) {
                return refused();
            }
            arguments.web = true;
        } else if (word == "--port" || word == "--web-port") {
            if (!allowed({"run"})) {
                return refused();
            }
            auto text = value();
            if (!text.has_value()) {
                return std::unexpected(text.error());
            }
            const auto port = port_of(word, *text);
            if (!port.has_value()) {
                return std::unexpected(port.error());
            }
            (word == "--port" ? arguments.port : arguments.web_port) = *port;
        } else if (word == "--lan-address" || word == "--template" || word == "--name" || word == "--set" ||
                   word == "--out") {
            const bool fits = word == "--lan-address" ? allowed({"run"})
                              : word == "--template"  ? allowed({"options", "create", "update"})
                              : word == "--out"       ? allowed({"package"})
                                                      : allowed({"create", "update"});
            if (!fits) {
                return refused();
            }
            auto text = value();
            if (!text.has_value()) {
                return std::unexpected(text.error());
            }
            if (word == "--lan-address") {
                arguments.lan_address = *text;
            } else if (word == "--template") {
                arguments.template_folder = *text;
            } else if (word == "--out") {
                arguments.out = *text;
            } else if (word == "--name") {
                arguments.name = *text;
            } else {
                const std::size_t equals = text->find('=');
                if (equals == std::string::npos) {
                    return std::unexpected(std::format("write --set <option>=<choice>, not `{}`", *text));
                }
                arguments.choices.emplace_back(text->substr(0, equals), text->substr(equals + 1));
            }
        } else if (!word.starts_with('-') && !arguments.folder.has_value()) {
            if (!allowed({"create", "update", "build", "run", "package"})) {
                return refused();
            }
            arguments.folder = word;
        } else {
            return std::unexpected(std::format("unexpected `{}`\n\n{}", word, usage));
        }
    }
    return arguments;
}

std::expected<forge_run::PlayMode, std::string> play_mode(const Arguments& arguments) {
    if (arguments.local && arguments.lan) {
        return std::unexpected("choose --local or --lan, not both");
    }
    if (!arguments.lan && (arguments.web_port.has_value() || arguments.lan_address.has_value())) {
        return std::unexpected("--web-port and --lan-address go with --lan");
    }
    if (!arguments.game.empty() && (arguments.local || arguments.lan)) {
        return std::unexpected("arguments after `--` go to a game played alone");
    }
    forge_run::PlayMode mode;
    if (arguments.lan) {
        mode.kind = forge_run::PlayKind::Lan;
        mode.port = arguments.port;
        mode.web_port = arguments.web_port;
        mode.address = arguments.lan_address;
    } else if (arguments.local) {
        mode.kind = forge_run::PlayKind::Local;
        mode.port = arguments.port;
    } else if (arguments.port.has_value()) {
        return std::unexpected("--port goes with --local or --lan");
    } else {
        mode.game_arguments = arguments.game;
    }
    return mode;
}

}  // namespace retreat::forge_cli
