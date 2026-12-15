// The words of a `retreat_forge` command line (port of `parse` and `play_mode` of main.rs). Pure.
#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "retreat_forge_disk/disk.hpp"
#include "retreat_forge_run/invocation.hpp"

namespace retreat::forge_cli {

struct Arguments {
    std::string command{};
    std::optional<std::filesystem::path> folder{};
    std::optional<std::string> name{};
    std::vector<forge_disk::Choice> choices{};
    std::optional<std::filesystem::path> template_folder{};
    bool web = false;
    bool local = false;
    bool lan = false;
    std::optional<std::uint16_t> port{};
    std::optional<std::uint16_t> web_port{};
    std::optional<std::string> lan_address{};
    // `package --out`: where the package goes.
    std::optional<std::filesystem::path> out{};
    // What follows `--`, for the game itself.
    std::vector<std::string> game{};
};

extern const std::string_view usage;

// `words`: the command line without the program's name. The error is the text to show. A flag or a folder that the
// command does not take is refused. An unknown command is not refused here.
[[nodiscard]] std::expected<Arguments, std::string> parse_arguments(const std::vector<std::string>& words);

// The way to play that the flags ask for; a flag that does not belong to it is refused.
[[nodiscard]] std::expected<forge_run::PlayMode, std::string> play_mode(const Arguments& arguments);

}  // namespace retreat::forge_cli
