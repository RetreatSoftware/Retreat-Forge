#include "retreat_forge_run/project_record.hpp"

#include <format>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>

#include "retreat_forge_run/invocation.hpp"

namespace retreat::forge_run {

std::expected<ProjectInfo, forge_generator::GeneratorError> read_project(const std::filesystem::path& folder) {
    if (auto checked = check_project(folder); !checked.has_value()) {
        return std::unexpected(checked.error());
    }
    const std::filesystem::path path = folder / "retreat-project.json";
    const auto damaged = [&path](const std::string& why) {
        return std::unexpected(forge_generator::GeneratorError{
            forge_generator::GeneratorErrorCode::Io,
            std::format("cannot read {} ({}); restore the file the game was created with", path.string(), why)});
    };
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return damaged("the file cannot be opened");
    }
    const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    const nlohmann::json record = nlohmann::json::parse(text, nullptr, false);
    if (!record.is_object()) {
        return damaged("it is not a JSON object");
    }
    ProjectInfo info;
    if (const auto name = record.find("name"); name != record.end() && name->is_string()) {
        info.name = name->get<std::string>();
    }
    if (const auto options = record.find("options"); options != record.end() && options->is_object()) {
        for (const auto& [option, choice] : options->items()) {
            if (choice.is_string()) {
                info.options[option] = choice.get<std::string>();
            }
        }
    }
    return info;
}

}  // namespace retreat::forge_run
