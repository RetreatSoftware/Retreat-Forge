#include "retreat_forge_generator/selection.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <string_view>

namespace retreat::forge_generator {
namespace {

[[nodiscard]] std::string joined(const std::vector<std::string>& words, std::string_view separator) {
    std::string text;
    for (const std::string& word : words) {
        if (!text.empty()) {
            text += separator;
        }
        text += word;
    }
    return text;
}

}  // namespace

bool Selection::has(std::string_view module) const {
    return std::ranges::find(modules, module) != modules.end();
}

std::expected<Selection, GeneratorError> select(const TemplateSpec& spec, const std::vector<Choice>& asked) {
    std::vector<std::string> problems;
    for (std::size_t index = 0; index < asked.size(); ++index) {
        const std::string& option = asked[index].first;
        const bool known =
            std::ranges::any_of(spec.options, [&](const OptionSpec& found) { return found.id == option; });
        if (!known) {
            std::vector<std::string> ids(spec.options.size());
            std::ranges::transform(spec.options, ids.begin(), &OptionSpec::id);
            problems.push_back(std::format("there is no option `{}`; the options are: {}", option, joined(ids, ", ")));
        } else if (std::any_of(asked.begin(), asked.begin() + static_cast<std::ptrdiff_t>(index),
                               [&](const Choice& earlier) { return earlier.first == option; })) {
            problems.push_back(std::format("the option `{}` is set twice; set it once", option));
        }
    }
    Selection selection;
    std::vector<std::string> wanted;
    for (const OptionSpec& option : spec.options) {
        const auto given = std::ranges::find_if(asked, [&](const Choice& pair) { return pair.first == option.id; });
        const std::string& id = given == asked.end() ? option.default_choice : given->second;
        const auto choice =
            std::ranges::find_if(option.choices, [&](const ChoiceSpec& found) { return found.id == id; });
        if (choice == option.choices.end()) {
            std::vector<std::string> ids(option.choices.size());
            std::ranges::transform(option.choices, ids.begin(), &ChoiceSpec::id);
            problems.push_back(
                std::format("`{}` is not a choice of `{}`; choose one of: {}", id, option.id, joined(ids, ", ")));
            continue;
        }
        selection.choices.emplace_back(option.id, choice->id);
        wanted.insert(wanted.end(), choice->modules.begin(), choice->modules.end());
    }
    for (const std::string& id : wanted) {
        const auto module = std::ranges::find_if(spec.optional_modules,
                                                 [&](const OptionalModuleSpec& found) { return found.id == id; });
        if (module == spec.optional_modules.end()) {
            problems.push_back(
                std::format("the template offers the module `{}` but does not describe it in optional_modules", id));
            continue;
        }
        for (const std::string& needed : module->requires_modules) {
            if (std::ranges::find(wanted, needed) == wanted.end()) {
                problems.push_back(std::format(
                    "`{}` needs `{}`, which this selection leaves out; choose an option that includes it, or leave out "
                    "`{}`",
                    id, needed, id));
            }
        }
    }
    if (!problems.empty()) {
        return std::unexpected(GeneratorError{GeneratorErrorCode::InvalidRequest, joined(problems, "\n")});
    }
    for (const OptionalModuleSpec& module : spec.optional_modules) {
        if (std::ranges::find(wanted, module.id) != wanted.end()) {
            selection.modules.push_back(module.id);
        }
    }
    return selection;
}

}  // namespace retreat::forge_generator
