#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

#include "native_process.hpp"
#include "retreat_forge_disk/disk.hpp"
#include "retreat_forge_generator/project_plan.hpp"
#include "retreat_forge_generator/template_spec.hpp"

namespace retreat::forge_disk {
namespace fs = std::filesystem;
using forge_generator::GeneratorErrorCode;

namespace {

[[nodiscard]] GeneratorError io_error(std::string message) {
    return GeneratorError{GeneratorErrorCode::Io, std::move(message)};
}

// UTF-8, because `path::string()` throws on a name the Windows code page cannot hold.
[[nodiscard]] std::string utf8(const fs::path& path) {
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

[[nodiscard]] std::expected<std::string, GeneratorError> read_file(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return std::unexpected(io_error(std::format("cannot read {}", utf8(path))));
    }
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

// `folder` may be inside a git checkout: it or a folder above it has `.git` (a folder, or a file in a worktree), or
// GIT_DIR names one. Git finds a repository the same way, so where this is false `git rev-parse` could only fail; not
// starting it saves a process (about 40 ms) per template read.
[[nodiscard]] bool may_be_in_git(const fs::path& folder) {
    if (environment_variable("GIT_DIR").has_value()) {
        return true;
    }
    std::error_code error;
    for (fs::path at = fs::absolute(folder, error); !error && !at.empty(); at = at.parent_path()) {
        if (fs::exists(at / ".git", error)) {
            return true;
        }
        if (at == at.parent_path()) {
            break;
        }
    }
    return false;
}

// Every file of `relative` (a file or a folder) under the template, into `files` by project path.
[[nodiscard]] std::expected<void, GeneratorError> collect(const fs::path& root, const std::string& relative,
                                                          forge_generator::FileMap& files) {
    const fs::path full = root / path_from_utf8(relative);
    std::error_code error;
    if (fs::is_regular_file(full, error)) {
        auto bytes = read_file(full);
        if (!bytes.has_value()) {
            return std::unexpected(bytes.error());
        }
        files[relative] = std::move(*bytes);
        return {};
    }
    if (!fs::is_directory(full, error)) {
        return std::unexpected(
            GeneratorError{GeneratorErrorCode::InvalidTemplate, std::format("the template lacks {}", utf8(full))});
    }
    std::vector<fs::path> entries;
    for (fs::recursive_directory_iterator entry(full, error), end; !error && entry != end; entry.increment(error)) {
        if (entry->is_regular_file()) {
            entries.push_back(entry->path());
        }
    }
    if (error) {
        return std::unexpected(io_error(std::format("cannot read the template's {}: {}", utf8(full), error.message())));
    }
    for (const fs::path& path : entries) {
        auto bytes = read_file(path);
        if (!bytes.has_value()) {
            return std::unexpected(bytes.error());
        }
        files[utf8(fs::relative(path, root))] = std::move(*bytes);
    }
    return {};
}

}  // namespace

fs::path default_template_folder() {
    if (const auto set = environment_variable("RETREAT_TEMPLATE"); set.has_value()) {
        return path_from_utf8(*set);
    }
    return fs::path("..") / "Retreat-Arena";
}

std::expected<LoadedTemplate, GeneratorError> read_template(const fs::path& folder) {
    const fs::path spec_path = folder / "template.json";
    auto text = read_file(spec_path);
    if (!text.has_value()) {
        return std::unexpected(GeneratorError{
            GeneratorErrorCode::InvalidTemplate,
            std::format(
                "there is no game template at {}: cannot read template.json. Clone Retreat-Arena next to "
                "Retreat-Forge, "
                "or name its folder in the RETREAT_TEMPLATE environment variable (command line: --template <folder>)",
                utf8(folder))});
    }
    auto spec = forge_generator::parse_template_spec(*text, utf8(spec_path));
    if (!spec.has_value()) {
        return std::unexpected(spec.error());
    }
    LoadedTemplate loaded;
    loaded.folder = folder;
    loaded.spec = std::move(*spec);
    std::vector<std::string> wanted = loaded.spec.copy;
    for (const std::string_view pin :
         {forge_generator::coresdk_pin_path, forge_generator::engine_pin_path, forge_generator::modules_pin_path}) {
        wanted.emplace_back(pin);
    }
    for (const std::string& relative : wanted) {
        if (relative.empty() || relative.starts_with("/") || relative.find("..") != std::string::npos ||
            relative.find(':') != std::string::npos || relative.find('\\') != std::string::npos) {
            return std::unexpected(
                GeneratorError{GeneratorErrorCode::InvalidTemplate,
                               std::format("the template copies `{}`: a path must be relative to the "
                                           "template folder and stay inside it",
                                           relative)});
        }
        if (auto collected = collect(folder, relative, loaded.files); !collected.has_value()) {
            return std::unexpected(collected.error());
        }
    }
    if (const auto commit = may_be_in_git(folder) ? run_program("git", {"-C", utf8(folder), "rev-parse", "HEAD"})
                                                  : std::expected<std::string, std::string>(std::unexpected("no git"));
        commit.has_value()) {
        std::string trimmed = *commit;
        while (!trimmed.empty() && (trimmed.back() == '\n' || trimmed.back() == '\r')) {
            trimmed.pop_back();
        }
        if (trimmed.size() == 40) {
            loaded.commit = trimmed;
        }
    }
    return loaded;
}

}  // namespace retreat::forge_disk
