#include "retreat_forge_generator/catalog.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <vector>

namespace retreat::forge_generator {

std::vector<std::string> game_modules(const TemplateSpec& spec, const Selection& selection) {
    std::vector<std::string> ids = spec.modules;
    for (const std::string& id : selection.modules) {
        if (std::ranges::find(ids, id) == ids.end()) {
            ids.push_back(id);
        }
    }
    return ids;
}

std::expected<modules_resolver::Plan, GeneratorError> check_modules(const TemplateSpec& spec,
                                                                    const Selection& selection,
                                                                    const Catalog& catalog) {
    const std::vector<std::string> ids = game_modules(spec, selection);
    std::vector<std::string> unavailable;
    for (const std::string& id : ids) {
        if (std::ranges::find(catalog.modules_without_library, id) != catalog.modules_without_library.end()) {
            unavailable.push_back(
                std::format("module `{}` has only a module.json in the pinned Retreat-Modules: its C++ library does "
                            "not exist yet, so "
                            "a game cannot build with it; leave it out or pin a Retreat-Modules commit that has it",
                            id));
        }
    }
    auto plan = modules_resolver::resolve(ids, catalog.manifests, catalog.engine_api);
    if (!plan.has_value()) {
        std::string text = "these modules do not fit together:\n" + modules_resolver::to_text(plan.error());
        for (const std::string& line : unavailable) {
            text += "\n" + line;
        }
        return std::unexpected(GeneratorError{GeneratorErrorCode::ModulesDoNotFit, std::move(text)});
    }
    if (!unavailable.empty()) {
        std::string text = "these modules cannot be built yet:";
        for (const std::string& line : unavailable) {
            text += "\n" + line;
        }
        return std::unexpected(GeneratorError{GeneratorErrorCode::ModulesDoNotFit, std::move(text)});
    }
    return std::move(plan).value();
}

}  // namespace retreat::forge_generator
