#include "retreat_forge_window/script.hpp"

#include <format>
#include <string>

#include "retreat_forge_window/command.hpp"

namespace retreat::forge_window {

using forge_generator::GeneratorError;
using forge_generator::GeneratorErrorCode;

std::expected<void, GeneratorError> prepare_work(const std::filesystem::path& fixtures,
                                                 const std::filesystem::path& work) {
    std::error_code error;
    std::filesystem::create_directories(work, error);
    if (!error) {
        // File by file: std::filesystem::copy trips a clang-analyzer false positive inside the MSVC header.
        for (std::filesystem::recursive_directory_iterator entry(fixtures, error), end; !error && entry != end;
             entry.increment(error)) {
            const std::filesystem::path target = work / entry->path().lexically_relative(fixtures);
            if (entry->is_directory(error)) {
                std::filesystem::create_directories(target, error);
            } else if (!error) {
                std::filesystem::copy_file(entry->path(), target, std::filesystem::copy_options::overwrite_existing,
                                           error);
            }
        }
    }
    if (error) {
        return std::unexpected(
            GeneratorError{GeneratorErrorCode::Io,
                           std::format("cannot copy {} to {}: {}", fixtures.string(), work.string(), error.message())});
    }
    return {};
}

std::expected<void, GeneratorError> run_script(Session& session, std::string_view script, std::string_view text,
                                               const std::filesystem::path& work) {
    const std::string work_text = work.string();
    std::size_t number = 0;
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        std::string line(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        ++number;
        const std::size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') {
            continue;
        }
        line = line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
        for (std::size_t at = line.find("{work}"); at != std::string::npos; at = line.find("{work}", at)) {
            line.replace(at, 6, work_text);
            at += work_text.size();
        }
        const Response response = session.dispatch(line);
        if (response.error.has_value()) {
            return std::unexpected(
                GeneratorError{GeneratorErrorCode::InvalidRequest,
                               std::format("{}:{}: `{}`: {}", script, number, line, *response.error)});
        }
        if (const auto command = parse_command(line); command.has_value() && command->id == CommandId::Quit) {
            break;
        }
    }
    return {};
}

}  // namespace retreat::forge_window
