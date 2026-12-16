#include "retreat_forge_window/lan_tools.hpp"

#include <atomic>
#include <cstdlib>
#include <format>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>

#include "retreat_forge_generator/project_plan.hpp"
#include "retreat_forge_run/process.hpp"

namespace retreat::forge_window {
namespace {

using forge_generator::GeneratorError;
using forge_generator::GeneratorErrorCode;

[[nodiscard]] std::optional<std::string> variable(const char* name) {
    const char* value = std::getenv(name);  // NOLINT(concurrency-mt-unsafe): Forge never changes its environment
    return value == nullptr || *value == '\0' ? std::nullopt : std::optional<std::string>(value);
}

[[nodiscard]] std::optional<std::string> read_file(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }
    return std::string((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
}

[[nodiscard]] std::string trimmed(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n\"");
    if (first == std::string::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t\r\n\"") - first + 1);
}

// The CoreSDK checkout the game builds against, when a build has already fetched it.
[[nodiscard]] std::optional<std::filesystem::path> coresdk_folder(std::string_view pin_text) {
    if (const auto override_folder = variable("RETREAT_CORESDK_DIR")) {
        return std::filesystem::path(*override_folder);
    }
    const std::string commit = forge_generator::pin_commit(pin_text);
    if (commit.empty()) {
        return std::nullopt;
    }
    const std::filesystem::path cache(variable("RETREAT_CORESDK_CACHE").value_or("C:/retreat-tools/coresdk"));
    return cache / commit.substr(0, 12);
}

[[nodiscard]] bool node_answers() {
    const std::atomic<bool> stop{false};
    const auto ending =
        forge_run::run_tree(std::filesystem::current_path(), {.program = "node", .arguments = {"--version"}}, stop,
                            [](const std::string&) {});
    return ending.has_value() && ending->succeeded();
}

[[nodiscard]] std::optional<std::string> installed_emsdk() {
    const std::filesystem::path root(variable("EMSDK").value_or("C:/emsdk"));
    const auto text = read_file(root / "upstream" / "emscripten" / "emscripten-version.txt");
    if (!text.has_value()) {
        return std::nullopt;
    }
    return trimmed(*text);
}

}  // namespace

std::optional<std::string> pinned_emsdk(std::string_view toolchain_json) {
    const nlohmann::json pins = nlohmann::json::parse(toolchain_json, nullptr, false);
    if (!pins.is_object() || !pins.contains("emsdk") || !pins["emsdk"].is_string()) {
        return std::nullopt;
    }
    return pins["emsdk"].get<std::string>();
}

std::vector<std::string> missing(const Found& found, const std::optional<std::string>& wanted_emsdk) {
    std::vector<std::string> lacking;
    if (!found.node) {
        lacking.emplace_back("Node is missing: install it from https://nodejs.org");
    }
    const bool wrong_version = found.emsdk.has_value() && wanted_emsdk.has_value() && *found.emsdk != *wanted_emsdk;
    if (!found.emsdk.has_value() || wrong_version) {
        const std::string has = found.emsdk.has_value() ? std::format("is version {}", *found.emsdk) : "is missing";
        const std::string version = wanted_emsdk.value_or("latest");
        lacking.push_back(
            std::format("Emscripten, which builds the game for browsers, {}; this game needs {}. In a clone of "
                        "https://github.com/emscripten-core/emsdk (C:\\emsdk, or set the EMSDK variable) run:\n"
                        "emsdk install {}\nemsdk activate {}",
                        has, version, version, version));
    }
    return lacking;
}

std::expected<void, GeneratorError> check_browser_tools(const std::filesystem::path& folder) {
    const std::filesystem::path pin = folder / forge_generator::coresdk_pin_path;
    const auto pin_text = read_file(pin);
    if (!pin_text.has_value()) {
        return std::unexpected(GeneratorError{GeneratorErrorCode::Io, std::format("cannot read {}", pin.string())});
    }
    std::optional<std::string> wanted;
    if (const auto checkout = coresdk_folder(*pin_text)) {
        if (const auto pins = read_file(*checkout / "cpp" / "toolchain.json")) {
            wanted = pinned_emsdk(*pins);
        }
    }
    const std::vector<std::string> lacking = missing(Found{.node = node_answers(), .emsdk = installed_emsdk()}, wanted);
    if (lacking.empty()) {
        return {};
    }
    std::string text = "Playing in browsers needs more tools. Install them in a terminal, then press Play again.\n";
    for (const std::string& thing : lacking) {
        text += "\n" + thing + "\n";
    }
    text.pop_back();
    return std::unexpected(GeneratorError{GeneratorErrorCode::InvalidRequest, text});
}

}  // namespace retreat::forge_window
