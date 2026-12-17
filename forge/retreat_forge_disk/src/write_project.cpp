#include <format>
#include <fstream>
#include <set>
#include <string>
#include <system_error>

#include "native_process.hpp"
#include "retreat_forge_disk/disk.hpp"

namespace retreat::forge_disk {
namespace fs = std::filesystem;
using forge_generator::GeneratorErrorCode;

namespace {

[[nodiscard]] std::string utf8(const fs::path& path) {
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

[[nodiscard]] GeneratorError folder_error(std::string message) {
    return GeneratorError{GeneratorErrorCode::UnusableFolder, std::move(message)};
}

}  // namespace

std::expected<void, GeneratorError> check_folder(const fs::path& folder, const fs::path& template_folder) {
    const std::string shown = utf8(folder);
    std::error_code error;
    if (fs::is_regular_file(folder, error)) {
        return std::unexpected(folder_error(std::format("{} is a file; name a folder for the project", shown)));
    }
    if (fs::is_directory(folder, error)) {
        const fs::directory_iterator entries(folder, error);
        if (error) {
            return std::unexpected(folder_error(std::format("cannot look into {}: {}", shown, error.message())));
        }
        if (entries != fs::directory_iterator()) {
            return std::unexpected(
                folder_error(std::format("{} is not empty, and Forge never overwrites; name a new or empty folder (to "
                                         "generate a project made by Forge "
                                         "again: `forge update`)",
                                         shown)));
        }
    }
    const fs::path absolute_folder = fs::absolute(folder).lexically_normal();
    const fs::path absolute_template = fs::absolute(template_folder).lexically_normal();
    const fs::path relative = absolute_folder.lexically_relative(absolute_template);
    if (!relative.empty() && *relative.begin() != "..") {
        return std::unexpected(
            folder_error(std::format("{} is inside the template; create the project somewhere else", shown)));
    }
    return {};
}

std::expected<void, GeneratorError> write_project(const fs::path& folder, const forge_generator::FileMap& files) {
    const fs::path absolute_folder = fs::absolute(folder).lexically_normal();
    const auto failed = [&](const std::string& what) {
        return std::unexpected(GeneratorError{
            GeneratorErrorCode::Io, std::format("cannot write the project to {}: {}", utf8(absolute_folder), what)});
    };
    fs::path staging = absolute_folder;
    staging += ".forge-partial";
    std::error_code error;
    if (fs::exists(staging, error)) {
        return std::unexpected(folder_error(
            std::format("{} is left over from an interrupted create; delete it and try again", utf8(staging))));
    }
    const auto write_all = [&]() -> std::error_code {
        std::error_code problem;
        // Each folder is made once: `create_directories` looks at every folder above it, a few system calls each,
        // which was most of the time of writing a project (about 1 ms a file before 2026-12-17).
        std::set<fs::path> made;
        for (const auto& [path, bytes] : files) {
            const fs::path target = staging / path_from_utf8(path);
            if (made.insert(target.parent_path()).second) {
                fs::create_directories(target.parent_path(), problem);
                if (problem) {
                    return problem;
                }
            }
            std::ofstream stream(target, std::ios::binary);
            stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            stream.close();
            if (!stream) {
                return std::make_error_code(std::errc::io_error);
            }
        }
        if (fs::is_directory(absolute_folder, problem)) {
            // Only succeeds while it is still empty.
            fs::remove(absolute_folder, problem);
            if (problem) {
                return problem;
            }
        }
        fs::create_directories(absolute_folder.parent_path(), problem);
        fs::rename(staging, absolute_folder, problem);
        return problem;
    };
    const std::error_code written = write_all();
    if (written) {
        // Only what this call itself wrote; the error that follows is what matters.
        fs::remove_all(staging, error);
        return failed(written.message());
    }
    return {};
}

}  // namespace retreat::forge_disk
