// The checkouts a template pins (CoreSDK, the engine, Retreat-Modules) and what Forge reads in them. They are fetched
// the way `game/retreat_deps.cmake` fetches them, into the same per-PC folders, so a project's first configure finds
// them there.
#include <algorithm>
#include <chrono>
#include <format>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "native_process.hpp"
#include "retreat_forge_disk/disk.hpp"
#include "retreat_manifest/manifest.hpp"

namespace retreat::forge_disk {
namespace fs = std::filesystem;
using forge_generator::GeneratorErrorCode;

namespace {

struct Pin {
    std::string url;
    std::string commit;
};

struct Source {
    std::string label;              // "the engine"
    std::string override_variable;  // RETREAT_ENGINE_DIR
    std::string cache_variable;     // RETREAT_ENGINE_CACHE
    std::string default_cache;      // C:/retreat-tools/engine
    std::string probe;              // a file that proves the checkout is whole
    std::string pin_path;           // game/engine.pin
};

[[nodiscard]] GeneratorError io_error(std::string message) {
    return GeneratorError{GeneratorErrorCode::Io, std::move(message)};
}

[[nodiscard]] std::string utf8(const fs::path& path) {
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

[[nodiscard]] std::optional<std::string> read_text(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

[[nodiscard]] std::string line_value(std::string_view text, std::string_view key) {
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        std::string_view line = text.substr(start, end - start);
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        if (line.starts_with(key) && line.size() > key.size() &&
            (line[key.size()] == ' ' || line[key.size()] == '\t')) {
            std::string_view value = line.substr(key.size());
            value.remove_prefix(std::min(value.find_first_not_of(" \t"), value.size()));
            return std::string(value);
        }
        start = end + 1;
    }
    return {};
}

[[nodiscard]] std::expected<Pin, GeneratorError> read_pin(const forge_generator::FileMap& files,
                                                          const std::string& path) {
    const auto found = files.find(path);
    if (found == files.end()) {
        return std::unexpected(
            GeneratorError{GeneratorErrorCode::InvalidTemplate, std::format("the template lacks {}", path)});
    }
    Pin pin{.url = line_value(found->second, "url"), .commit = forge_generator::pin_commit(found->second)};
    // The url goes into a git command line: only the characters of a plain URL.
    const bool plain_url = !pin.url.empty() && std::ranges::all_of(pin.url, [](char character) {
        return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
               (character >= '0' && character <= '9') ||
               std::string_view(":/._@~+-").find(character) != std::string_view::npos;
    });
    if (!plain_url || pin.commit.empty()) {
        return std::unexpected(GeneratorError{
            GeneratorErrorCode::InvalidTemplate,
            std::format("the template's {} needs the lines `url <git url>` and `commit <40 hex characters>`", path)});
    }
    return pin;
}

// The checkout of `pin`: the development override, else the per-PC cache (fetched when missing).
[[nodiscard]] std::expected<fs::path, GeneratorError> ensure_checkout(const Source& source, const Pin& pin) {
    if (const auto override_folder = environment_variable(source.override_variable.c_str());
        override_folder.has_value()) {
        fs::path folder = path_from_utf8(*override_folder);
        if (!fs::exists(folder / path_from_utf8(source.probe))) {
            return std::unexpected(
                io_error(std::format("{} is set to {} but it has no {}: point it at {} checkout",
                                     source.override_variable, *override_folder, source.probe, source.label)));
        }
        return folder;
    }
    const fs::path cache =
        path_from_utf8(environment_variable(source.cache_variable.c_str()).value_or(source.default_cache));
    fs::path target = cache / pin.commit.substr(0, 12);
    if (fs::exists(target / path_from_utf8(source.probe))) {
        return target;
    }
    std::error_code error;
    fs::create_directories(cache, error);
    const fs::path temporary =
        cache / std::format(".fetch-forge-{}", std::chrono::steady_clock::now().time_since_epoch().count());
    fs::create_directories(temporary, error);
    const std::string into = utf8(temporary);
    for (const std::vector<std::string>& step :
         {std::vector<std::string>{"-C", into, "init", "--quiet"},
          std::vector<std::string>{"-C", into, "fetch", "--quiet", "--depth", "1", pin.url, pin.commit},
          std::vector<std::string>{"-C", into, "checkout", "--quiet", "FETCH_HEAD"}}) {
        if (const auto done = run_program("git", step); !done.has_value()) {
            fs::remove_all(temporary, error);
            return std::unexpected(io_error(
                std::format("cannot fetch {} {} from {} (the first time needs a network connection and git):\n{}",
                            source.label, pin.commit.substr(0, 12), pin.url, done.error())));
        }
    }
    fs::rename(temporary, target, error);
    if (error) {
        fs::remove_all(temporary, error);
        if (!fs::exists(target / path_from_utf8(source.probe))) {
            return std::unexpected(io_error(std::format("cannot place {} in {}", source.label, utf8(target))));
        }
    }
    return target;
}

[[nodiscard]] std::expected<std::string, GeneratorError> text_in(const fs::path& checkout,
                                                                 const std::string& relative) {
    const auto text = read_text(checkout / path_from_utf8(relative));
    if (!text.has_value()) {
        return std::unexpected(io_error(std::format("cannot read {} in {}", relative, utf8(checkout))));
    }
    return *text;
}

// The manifests of every module of the Retreat-Modules checkout, and the ids that have no C++ library yet.
[[nodiscard]] std::expected<forge_generator::Catalog, GeneratorError> read_catalog(const fs::path& modules_checkout,
                                                                                   const fs::path& engine_checkout) {
    forge_generator::Catalog catalog;
    const auto version_text = text_in(engine_checkout, "engine/retreat_engine_api/engine_api_version.txt");
    if (!version_text.has_value()) {
        return std::unexpected(
            GeneratorError{GeneratorErrorCode::InvalidTemplate,
                           version_text.error().message +
                               "; the pinned engine is too old for this Forge: pin an engine commit that has "
                               "engine/retreat_engine_api/engine_api_version.txt"});
    }
    std::string trimmed = *version_text;
    while (!trimmed.empty() && (trimmed.back() == '\n' || trimmed.back() == '\r' || trimmed.back() == ' ')) {
        trimmed.pop_back();
    }
    const auto version = modules_manifest::Version::parse(trimmed);
    if (!version.has_value()) {
        return std::unexpected(GeneratorError{
            GeneratorErrorCode::InvalidTemplate,
            std::format("the engine's engine_api_version.txt holds `{}`: {}", trimmed, version.error().message)});
    }
    catalog.engine_api = *version;
    std::vector<fs::path> folders;
    std::error_code error;
    for (fs::directory_iterator entry(modules_checkout / "modules", error), end; !error && entry != end;
         entry.increment(error)) {
        const std::string name = utf8(entry->path().filename());
        if (entry->is_directory() && name.starts_with("retreat_module_")) {
            folders.push_back(entry->path());
        }
    }
    if (error) {
        return std::unexpected(
            io_error(std::format("cannot list the modules in {}: {}", utf8(modules_checkout), error.message())));
    }
    std::ranges::sort(folders);
    for (const fs::path& folder : folders) {
        const std::string folder_name = utf8(folder.filename());
        const auto text = read_text(folder / "module.json");
        if (!text.has_value()) {
            continue;  // a folder without a manifest is not a module of this Retreat-Modules
        }
        auto manifest = modules_manifest::parse_manifest(folder_name, *text);
        if (!manifest.has_value()) {
            std::string lines;
            for (const modules_manifest::Problem& problem : manifest.error()) {
                lines += (lines.empty() ? "" : "\n") + modules_manifest::to_text(problem);
            }
            return std::unexpected(GeneratorError{GeneratorErrorCode::ModulesDoNotFit, lines});
        }
        if (!fs::exists(folder / "CMakeLists.txt")) {
            catalog.modules_without_library.push_back(manifest->id);
        }
        catalog.manifests.push_back(std::move(*manifest));
    }
    std::ranges::sort(catalog.manifests, {}, &modules_manifest::Manifest::id);
    return catalog;
}

}  // namespace

std::expected<Checkouts, GeneratorError> load_checkouts(const LoadedTemplate& loaded, std::string_view package) {
    const forge_generator::FileMap& files = loaded.files;
    const auto coresdk_pin = read_pin(files, std::string(forge_generator::coresdk_pin_path));
    const auto engine_pin = read_pin(files, std::string(forge_generator::engine_pin_path));
    const auto modules_pin = read_pin(files, std::string(forge_generator::modules_pin_path));
    for (const auto* pin : {&coresdk_pin, &engine_pin, &modules_pin}) {
        if (!pin->has_value()) {
            return std::unexpected(pin->error());
        }
    }
    const Source coresdk_source{.label = "CoreSDK",
                                .override_variable = "RETREAT_CORESDK_DIR",
                                .cache_variable = "RETREAT_CORESDK_CACHE",
                                .default_cache = "C:/retreat-tools/coresdk",
                                .probe = "cpp/tools/cpp.mjs",
                                .pin_path = std::string(forge_generator::coresdk_pin_path)};
    const Source engine_source{.label = "the engine",
                               .override_variable = "RETREAT_ENGINE_DIR",
                               .cache_variable = "RETREAT_ENGINE_CACHE",
                               .default_cache = "C:/retreat-tools/engine",
                               .probe = "engine/CMakeLists.txt",
                               .pin_path = std::string(forge_generator::engine_pin_path)};
    const Source modules_source{.label = "Retreat-Modules",
                                .override_variable = "RETREAT_MODULES_DIR",
                                .cache_variable = "RETREAT_MODULES_CACHE",
                                .default_cache = "C:/retreat-tools/modules",
                                .probe = "modules/retreat_gameplay_api/CMakeLists.txt",
                                .pin_path = std::string(forge_generator::modules_pin_path)};
    const auto coresdk = ensure_checkout(coresdk_source, *coresdk_pin);
    if (!coresdk.has_value()) {
        return std::unexpected(coresdk.error());
    }
    const auto engine = ensure_checkout(engine_source, *engine_pin);
    if (!engine.has_value()) {
        return std::unexpected(engine.error());
    }
    const auto modules = ensure_checkout(modules_source, *modules_pin);
    if (!modules.has_value()) {
        return std::unexpected(modules.error());
    }

    // The same consistency `game/retreat_deps.cmake` enforces at configure time, said here before anything is written.
    const bool overridden = environment_variable("RETREAT_CORESDK_DIR").has_value() ||
                            environment_variable("RETREAT_ENGINE_DIR").has_value() ||
                            environment_variable("RETREAT_MODULES_DIR").has_value();
    if (!overridden) {
        const auto engines_coresdk = text_in(*engine, "engine/coresdk.pin");
        if (!engines_coresdk.has_value()) {
            return std::unexpected(engines_coresdk.error());
        }
        if (forge_generator::pin_commit(*engines_coresdk) != coresdk_pin->commit) {
            return std::unexpected(
                GeneratorError{GeneratorErrorCode::InvalidTemplate,
                               std::format("the template's game/coresdk.pin ({}) differs from the pinned engine's "
                                           "({}): set it to the engine's "
                                           "commit, or pin another engine",
                                           coresdk_pin->commit, forge_generator::pin_commit(*engines_coresdk))});
        }
        const auto modules_engine = text_in(*modules, "modules/engine.pin");
        if (!modules_engine.has_value()) {
            return std::unexpected(modules_engine.error());
        }
        if (forge_generator::pin_commit(*modules_engine) != engine_pin->commit) {
            return std::unexpected(GeneratorError{
                GeneratorErrorCode::InvalidTemplate,
                std::format(
                    "the template's game/engine.pin ({}) differs from the pinned Retreat-Modules' ({}): its modules "
                    "were "
                    "tested with that engine. Set the engine pin to it, or pin a Retreat-Modules commit that has the "
                    "engine you want",
                    engine_pin->commit, forge_generator::pin_commit(*modules_engine))});
        }
    }

    Checkouts checkouts;
    auto catalog = read_catalog(*modules, *engine);
    if (!catalog.has_value()) {
        return std::unexpected(catalog.error());
    }
    checkouts.catalog = std::move(*catalog);
    for (const std::string_view name : {".clang-format", ".clang-tidy"}) {
        auto text = text_in(*coresdk, "cpp/" + std::string(name));
        if (!text.has_value()) {
            return std::unexpected(text.error());
        }
        checkouts.files[std::string(name)] = std::move(*text);
    }
    // The game lists what the pinned engine lists (the engine's dependencies are the game's), under its own name.
    auto vcpkg_text = text_in(*engine, "engine/vcpkg.json");
    if (!vcpkg_text.has_value()) {
        return std::unexpected(vcpkg_text.error());
    }
    nlohmann::ordered_json vcpkg = nlohmann::ordered_json::parse(*vcpkg_text, nullptr, false);
    if (vcpkg.is_discarded() || !vcpkg.is_object()) {
        return std::unexpected(io_error("the pinned engine's engine/vcpkg.json is not a JSON object"));
    }
    std::string vcpkg_name(package);
    std::ranges::replace(vcpkg_name, '_', '-');
    vcpkg["name"] = vcpkg_name;
    checkouts.files["game/vcpkg.json"] = vcpkg.dump(2) + "\n";
    return checkouts;
}

}  // namespace retreat::forge_disk
