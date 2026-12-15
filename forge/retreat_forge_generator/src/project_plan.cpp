#include "retreat_forge_generator/project_plan.hpp"

#include <algorithm>
#include <format>
#include <set>
#include <string>
#include <vector>

#include "internal.hpp"
#include "retreat_forge_generator/boilerplate.hpp"

namespace retreat::forge_generator {
namespace {

[[nodiscard]] GeneratorError template_problem(std::string message) {
    return GeneratorError{GeneratorErrorCode::InvalidTemplate, std::move(message)};
}

[[nodiscard]] std::string folder_of(const std::string& path) {
    const std::size_t slash = path.rfind('/');
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

[[nodiscard]] bool is_text(std::string_view bytes) {
    return bytes.find('\0') == std::string_view::npos;
}

// Every project must name the three commits it builds against.
[[nodiscard]] std::expected<void, GeneratorError> check_pins(const FileMap& files) {
    for (const std::string_view path : {coresdk_pin_path, engine_pin_path, modules_pin_path}) {
        const auto found = files.find(path);
        if (found == files.end()) {
            return std::unexpected(
                template_problem(std::format("the template lacks {}: a game is built against pinned commits, one `url "
                                             "<git url>` and one `commit <40 hex "
                                             "characters>` line (see Retreat-Forge CLAUDE.md, \"C++ generator\")",
                                             path)));
        }
        if (pin_commit(found->second).empty()) {
            return std::unexpected(template_problem(std::format(
                "the template's {} has no `commit <40 hex characters>` line; pin the commit the game builds against",
                path)));
        }
    }
    return {};
}

// Leaves out every optional module the selection does not have: its code (the template's `directory`, a folder or one
// file).
[[nodiscard]] std::expected<void, GeneratorError> leave_out_modules(const PlanInput& input, FileMap& files) {
    for (const OptionalModuleSpec& module : input.spec.optional_modules) {
        if (input.selection.has(module.id)) {
            continue;
        }
        const std::string folder = module.directory + "/";
        const std::size_t before = files.size();
        std::erase_if(files, [&](const auto& entry) {
            return entry.first == module.directory || entry.first.starts_with(folder);
        });
        if (files.size() == before) {
            return std::unexpected(template_problem(
                std::format("the template and its template.json disagree: the template has no files in {} (the code of "
                            "the optional module `{}`)",
                            module.directory, module.id)));
        }
    }
    return {};
}

// The ids on the first line of `script` that starts with `header` (`nothing` means none); nullopt when no line does.
[[nodiscard]] std::optional<std::vector<std::string>> listed(std::string_view script, std::string_view header) {
    std::size_t start = 0;
    while (start <= script.size()) {
        std::size_t end = script.find('\n', start);
        if (end == std::string_view::npos) {
            end = script.size();
        }
        std::string_view line = script.substr(start, end - start);
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        if (line.starts_with(header)) {
            std::vector<std::string> ids;
            std::string_view rest = line.substr(header.size());
            while (!rest.empty()) {
                const std::size_t blank = rest.find_first_of(" \t");
                const std::string_view word = rest.substr(0, blank);
                if (!word.empty() && word != "nothing") {
                    ids.emplace_back(word);
                }
                rest = blank == std::string_view::npos ? std::string_view() : rest.substr(blank + 1);
            }
            return ids;
        }
        start = end + 1;
    }
    return std::nullopt;
}

// With a variant prefix, the scripts directory gives the project only its `.cmds` files, variants taking the name of
// what they replace (ScriptRule).
void apply_variants(const ScriptRule& rule, FileMap& files) {
    if (rule.variant_prefix.empty()) {
        return;
    }
    const std::string inside = rule.directory + "/";
    FileMap variants;
    for (auto entry = files.begin(); entry != files.end();) {
        const std::string& path = entry->first;
        if (!path.starts_with(inside)) {
            ++entry;
            continue;
        }
        std::string plain = path;
        const std::string marked = "/" + rule.variant_prefix;
        for (std::size_t at = plain.find(marked, inside.size() - 1); at != std::string::npos;
             at = plain.find(marked, at)) {
            plain.erase(at + 1, rule.variant_prefix.size());
        }
        if (path.ends_with(".cmds") && plain == path) {
            ++entry;
            continue;
        }
        if (path.ends_with(".cmds")) {
            variants.insert_or_assign(std::move(plain), std::move(entry->second));
        }
        entry = files.erase(entry);
    }
    for (auto& [path, bytes] : variants) {
        files.insert_or_assign(path, std::move(bytes));
    }
}

// Keeps the verify scripts this selection can run. A folder of scripts left without any loses its other files too (a
// runner without its scripts).
[[nodiscard]] std::expected<void, GeneratorError> keep_scripts(const PlanInput& input, FileMap& files) {
    const ScriptRule& rule = input.spec.scripts;
    const std::string inside = rule.directory + "/";
    std::vector<std::string> dropped;
    for (const auto& [path, bytes] : files) {
        if (!path.starts_with(inside) || !path.ends_with(".cmds")) {
            continue;
        }
        const auto needs = listed(bytes, rule.needs_header);
        if (!needs.has_value()) {
            return std::unexpected(template_problem(
                std::format("the template's {} does not say what it needs (`{}...`)", path, rule.needs_header)));
        }
        const std::vector<std::string> without =
            listed(bytes, rule.without_header).value_or(std::vector<std::string>());
        const bool has_needed =
            std::ranges::all_of(*needs, [&](const std::string& id) { return input.selection.has(id); });
        const bool has_excluded =
            std::ranges::any_of(without, [&](const std::string& id) { return input.selection.has(id); });
        if (!has_needed || has_excluded) {
            dropped.push_back(path);
        }
    }
    for (const std::string& path : dropped) {
        files.erase(path);
    }
    for (const std::string& path : dropped) {
        const std::string folder = folder_of(path);
        const std::string prefix = folder + "/";
        const bool has_scripts = std::ranges::any_of(files, [&](const auto& entry) {
            return entry.first.starts_with(prefix) && entry.first.ends_with(".cmds");
        });
        if (!has_scripts) {
            std::erase_if(files, [&](const auto& entry) { return folder_of(entry.first) == folder; });
        }
    }
    return {};
}

}  // namespace

std::string pin_commit(std::string_view pin_text) {
    std::size_t start = 0;
    while (start < pin_text.size()) {
        std::size_t end = pin_text.find('\n', start);
        if (end == std::string_view::npos) {
            end = pin_text.size();
        }
        std::string_view line = pin_text.substr(start, end - start);
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        if (line.starts_with("commit")) {
            std::string_view value = line.substr(6);
            value.remove_prefix(std::min(value.find_first_not_of(" \t"), value.size()));
            const bool hex =
                std::ranges::all_of(value, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
            if (value.size() == 40 && hex) {
                return std::string(value);
            }
        }
        start = end + 1;
    }
    return {};
}

std::expected<ProjectPlan, GeneratorError> plan_project(const PlanInput& input) {
    FileMap files = input.template_files;
    if (files.contains(project_file)) {
        return std::unexpected(template_problem(std::format(
            "the template contains {}, which only a created project has; remove it from the template", project_file)));
    }
    if (auto pins = check_pins(files); !pins.has_value()) {
        return std::unexpected(pins.error());
    }
    if (auto left_out = leave_out_modules(input, files); !left_out.has_value()) {
        return std::unexpected(left_out.error());
    }
    apply_variants(input.spec.scripts, files);
    if (auto scripts = keep_scripts(input, files); !scripts.has_value()) {
        return std::unexpected(scripts.error());
    }
    for (auto& [path, bytes] : files) {
        if (is_text(bytes) && (bytes.contains("@RETREAT_PACKAGE@") || bytes.contains("@RETREAT_TITLE@"))) {
            bytes = with_tokens(bytes, input.name.package, input.name.title);
        }
    }

    FileMap generated;
    for (const BoilerplateFile& file : boilerplate_files()) {
        std::string content = with_tokens(file.content, input.name.package, input.name.title);
        if (needs_crlf(file.path)) {
            std::string crlf;
            for (const char character : content) {
                if (character == '\n') {
                    crlf += '\r';
                }
                crlf += character;
            }
            content = std::move(crlf);
        }
        generated[std::string(file.path)] = std::move(content);
    }
    for (const std::string_view path : {".clang-format", ".clang-tidy", "game/vcpkg.json"}) {
        const auto found = input.checkout_files.find(path);
        if (found == input.checkout_files.end()) {
            return std::unexpected(GeneratorError{
                GeneratorErrorCode::Io,
                std::format("the pinned checkouts did not provide {}; this is a bug in Forge's disk layer", path)});
        }
        generated[std::string(path)] = found->second;
    }
    add_selection_files(input, generated);
    // Forge writes its C++ in its own layout: the project's `format-check` must not ask to change a file that `update`
    // would then refuse to overwrite (it is Forge's, fingerprinted).
    for (auto& [path, bytes] : generated) {
        if (path.ends_with(".cpp") || path.ends_with(".hpp")) {
            bytes.insert(0, "// clang-format off\n");
        }
    }

    // Forge's files win over a template file of the same name.
    for (const auto& entry : generated) {
        files.erase(entry.first);
    }
    // The app copies `assets/` beside the executable, so the folder must exist.
    const bool has_assets =
        std::ranges::any_of(files, [](const auto& entry) { return entry.first.starts_with("assets/"); });
    if (!has_assets) {
        files["assets/README.md"] =
            "The game's models, sounds and fonts. The app copies this folder beside the executable.\n";
    }
    files["README.md"] = readme_text(input, [&] {
        FileMap all = files;
        all.insert(generated.begin(), generated.end());
        return all;
    }());
    {
        FileMap all = files;
        all.insert(generated.begin(), generated.end());
        files["CLAUDE.md"] = agent_guide_text(input, all);
    }
    files[std::string(project_file)] = project_record_text(input, files, generated);

    ProjectPlan plan;
    for (auto& [path, bytes] : generated) {
        plan.generated.push_back(path);
        files[path] = std::move(bytes);
    }
    plan.files = std::move(files);
    return plan;
}

}  // namespace retreat::forge_generator
