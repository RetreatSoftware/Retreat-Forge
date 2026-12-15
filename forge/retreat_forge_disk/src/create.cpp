#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <system_error>

#include "native_process.hpp"
#include "retreat_forge_disk/disk.hpp"
#include "retreat_forge_generator/name.hpp"

namespace retreat::forge_disk {
namespace fs = std::filesystem;
using forge_generator::GeneratorErrorCode;

namespace {

[[nodiscard]] std::string utf8(const fs::path& path) {
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

[[nodiscard]] std::string folder_name_of(const fs::path& folder) {
    const fs::path absolute = fs::absolute(folder).lexically_normal();
    fs::path last = absolute.filename();
    if (last.empty()) {
        last = absolute.parent_path().filename();
    }
    return utf8(last);
}

[[nodiscard]] std::optional<std::string> read_text(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

// Resolves the modules and plans every file of the project: what `create` writes and `update` compares.
[[nodiscard]] std::expected<forge_generator::ProjectPlan, GeneratorError> make_plan(
    const LoadedTemplate& loaded, const forge_generator::Selection& selection,
    const forge_generator::ProjectName& name) {
    auto checkouts = load_checkouts(loaded, name.package);
    if (!checkouts.has_value()) {
        return std::unexpected(checkouts.error());
    }
    auto modules = forge_generator::check_modules(loaded.spec, selection, checkouts->catalog);
    if (!modules.has_value()) {
        return std::unexpected(modules.error());
    }
    forge_generator::PlanInput input;
    input.spec = loaded.spec;
    input.selection = selection;
    input.name = name;
    input.plan = std::move(*modules);
    input.catalog = std::move(checkouts->catalog);
    input.template_files = loaded.files;
    input.checkout_files = std::move(checkouts->files);
    input.template_commit = loaded.commit;
    return forge_generator::plan_project(input);
}

[[nodiscard]] std::expected<forge_generator::ProjectName, GeneratorError> name_for(const CreateRequest& request) {
    std::optional<std::string_view> asked;
    if (request.name.has_value()) {
        asked = *request.name;
    }
    return forge_generator::make_project_name(asked, folder_name_of(request.folder));
}

}  // namespace

std::expected<forge_generator::Selection, GeneratorError> create(const CreateRequest& request) {
    auto loaded = read_template(request.template_folder);
    if (!loaded.has_value()) {
        return std::unexpected(loaded.error());
    }
    auto selection = forge_generator::select(loaded->spec, request.choices);
    if (!selection.has_value()) {
        return std::unexpected(selection.error());
    }
    auto name = name_for(request);
    if (!name.has_value()) {
        return std::unexpected(name.error());
    }
    if (auto folder = check_folder(request.folder, request.template_folder); !folder.has_value()) {
        return std::unexpected(folder.error());
    }
    auto plan = make_plan(*loaded, *selection, *name);
    if (!plan.has_value()) {
        return std::unexpected(plan.error());
    }
    if (auto written = write_project(request.folder, plan->files); !written.has_value()) {
        return std::unexpected(written.error());
    }
    return selection;
}

std::expected<UpdateReport, GeneratorError> update(const CreateRequest& request) {
    const auto unusable = [](std::string message) {
        return std::unexpected(GeneratorError{GeneratorErrorCode::UnusableFolder, std::move(message)});
    };
    const std::string shown = utf8(request.folder);
    const auto record_text = read_text(request.folder / std::string(forge_generator::project_file));
    if (!record_text.has_value()) {
        return unusable(std::format("{} is not a game made with Forge (it has no {}); choose the game's own folder",
                                    shown, forge_generator::project_file));
    }
    const nlohmann::json record = nlohmann::json::parse(*record_text, nullptr, false);
    if (record.is_discarded() || !record.is_object() || !record.contains("name") || !record.contains("options") ||
        !record.contains("generated") || !record["name"].is_string() || !record["options"].is_object() ||
        !record["generated"].is_object()) {
        return unusable(std::format("cannot read {} in {}; restore the file the game was created with",
                                    forge_generator::project_file, shown));
    }
    // The project's own choices, except where the request names another.
    std::vector<Choice> choices = request.choices;
    for (const auto& [option, choice] : record["options"].items()) {
        const bool asked =
            std::ranges::any_of(request.choices, [&](const Choice& pair) { return pair.first == option; });
        if (!asked && choice.is_string()) {
            choices.emplace_back(option, choice.get<std::string>());
        }
    }
    CreateRequest named = request;
    if (!named.name.has_value()) {
        named.name = record["name"].get<std::string>();
    }
    auto loaded = read_template(request.template_folder);
    if (!loaded.has_value()) {
        return std::unexpected(loaded.error());
    }
    // The pins belong to the project (a template bump is the project's own decision): they override the template's.
    for (const std::string_view pin :
         {forge_generator::coresdk_pin_path, forge_generator::engine_pin_path, forge_generator::modules_pin_path}) {
        if (const auto text = read_text(request.folder / path_from_utf8(std::string(pin))); text.has_value()) {
            loaded->files[std::string(pin)] = *text;
        }
    }
    auto selection = forge_generator::select(loaded->spec, choices);
    if (!selection.has_value()) {
        return std::unexpected(selection.error());
    }
    auto name = name_for(named);
    if (!name.has_value()) {
        return std::unexpected(name.error());
    }
    auto plan = make_plan(*loaded, *selection, *name);
    if (!plan.has_value()) {
        return std::unexpected(plan.error());
    }

    // A generated file the user edited is theirs now: say so before touching anything.
    std::map<std::string, std::string> recorded;
    for (const auto& [path, fingerprint] : record["generated"].items()) {
        const bool inside = !path.empty() && path.find("..") == std::string::npos &&
                            path.find(':') == std::string::npos && !path.starts_with('/') &&
                            path.find('\\') == std::string::npos;
        if (!inside) {
            return unusable(std::format("{} lists the path `{}`, which is not inside the project; restore the file",
                                        forge_generator::project_file, path));
        }
        if (fingerprint.is_string()) {
            recorded[path] = fingerprint.get<std::string>();
        }
    }
    std::vector<std::string> edited;
    for (const auto& [path, fingerprint] : recorded) {
        const auto current = read_text(request.folder / path_from_utf8(path));
        if (current.has_value() && forge_generator::fingerprint_of(*current) != fingerprint) {
            edited.push_back(path);
        }
    }
    // A file Forge now generates where the project has one of its own that Forge never wrote.
    for (const std::string& path : plan->generated) {
        const auto current = read_text(request.folder / path_from_utf8(path));
        if (current.has_value() && !recorded.contains(path) && *current != plan->files.at(path)) {
            edited.push_back(path);
        }
    }
    if (!edited.empty()) {
        std::string list;
        for (const std::string& path : edited) {
            list += "\n  " + path;
        }
        return unusable(
            std::format("these files are Forge's (generated), but they have been edited or are your own files at a "
                        "path Forge generates:{}\nForge will not overwrite "
                        "them. Put your change "
                        "where Forge does not own the file (see CLAUDE.md in the project), or delete the file to have "
                        "Forge write it "
                        "again",
                        list));
    }

    UpdateReport report;
    std::error_code error;
    const auto write_file = [&](const std::string& path,
                                const std::string& bytes) -> std::expected<void, GeneratorError> {
        const fs::path target = request.folder / path_from_utf8(path);
        fs::create_directories(target.parent_path(), error);
        std::ofstream stream(target, std::ios::binary);
        stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        stream.close();
        if (!stream) {
            return std::unexpected(
                GeneratorError{GeneratorErrorCode::Io, std::format("cannot write {}", utf8(target))});
        }
        return {};
    };
    for (const std::string& path : plan->generated) {
        if (read_text(request.folder / path_from_utf8(path)) == plan->files.at(path)) {
            continue;  // already what Forge would write
        }
        if (auto written = write_file(path, plan->files.at(path)); !written.has_value()) {
            return std::unexpected(written.error());
        }
        report.written.push_back(path);
    }
    const std::string record_path(forge_generator::project_file);
    if (auto written = write_file(record_path, plan->files.at(record_path)); !written.has_value()) {
        return std::unexpected(written.error());
    }
    for (const auto& [path, fingerprint] : recorded) {
        if (!std::ranges::binary_search(plan->generated, path) &&
            fs::remove(request.folder / path_from_utf8(path), error)) {
            report.removed.push_back(path);
        }
    }
    // The project's own files are never rewritten; a file the selection newly needs (a module added) is.
    for (const auto& [path, bytes] : plan->files) {
        const bool generated = std::ranges::binary_search(plan->generated, path);
        if (!generated && path != record_path && !fs::exists(request.folder / path_from_utf8(path), error)) {
            if (auto written = write_file(path, bytes); !written.has_value()) {
                return std::unexpected(written.error());
            }
            report.added.push_back(path);
        }
    }
    // A removed module's own code stays: name it, so the user decides what happens to it.
    if (record.contains("modules") && record["modules"].is_array()) {
        const nlohmann::json next = nlohmann::json::parse(plan->files.at(record_path), nullptr, false);
        for (const auto& module : loaded->spec.optional_modules) {
            const bool had = std::ranges::any_of(record["modules"], [&](const auto& id) { return id == module.id; });
            const bool has = std::ranges::any_of(next["modules"], [&](const auto& id) { return id == module.id; });
            if (had && !has && !module.directory.empty() &&
                fs::exists(request.folder / path_from_utf8(module.directory), error)) {
                report.left.push_back({.module = module.id, .path = module.directory});
            }
        }
    }
    return report;
}

}  // namespace retreat::forge_disk
