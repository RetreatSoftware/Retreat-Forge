#include "retreat_forge_generator/template_spec.hpp"

#include <format>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace retreat::forge_generator {
namespace {

using Json = nlohmann::json;

// Reads typed values out of the JSON and remembers the first thing wrong ("options[1].default must be a string"); after
// a problem every read gives an empty value, so the code that follows needs no checks. No exceptions.
class Reader {
public:
    [[nodiscard]] const std::optional<std::string>& problem() const {
        return problem_;
    }

    void fail(const std::string& where, const std::string& what) {
        if (!problem_.has_value()) {
            problem_ = where + " " + what;
        }
    }

    [[nodiscard]] const Json* member(const Json& object, const char* key, const std::string& where) {
        if (!object.is_object()) {
            fail(where, "must be an object");
            return nullptr;
        }
        const auto found = object.find(key);
        if (found == object.end()) {
            fail(where, std::format("is missing the key `{}`", key));
            return nullptr;
        }
        return &*found;
    }

    [[nodiscard]] std::string text(const Json& object, const char* key, const std::string& where) {
        const Json* value = member(object, key, where);
        if (value == nullptr) {
            return {};
        }
        if (!value->is_string()) {
            fail(where + "." + key, "must be a string");
            return {};
        }
        return value->get<std::string>();
    }

    // A key that may be left out; a string when there.
    [[nodiscard]] std::string optional_text(const Json& object, const char* key, const std::string& where) {
        return object.is_object() && object.contains(key) ? text(object, key, where) : std::string();
    }

    [[nodiscard]] std::vector<std::string> texts(const Json& object, const char* key, const std::string& where) {
        std::vector<std::string> result;
        const Json* value = member(object, key, where);
        if (value == nullptr) {
            return result;
        }
        if (!value->is_array()) {
            fail(where + "." + key, "must be a list of strings");
            return result;
        }
        for (const Json& item : *value) {
            if (!item.is_string()) {
                fail(where + "." + key, "must be a list of strings");
                return {};
            }
            result.push_back(item.get<std::string>());
        }
        return result;
    }

    // The items of a list, or none (and a problem) when it is not one.
    [[nodiscard]] std::vector<const Json*> items(const Json& object, const char* key, const std::string& where) {
        std::vector<const Json*> result;
        const Json* value = member(object, key, where);
        if (value == nullptr) {
            return result;
        }
        if (!value->is_array()) {
            fail(where + "." + key, "must be a list");
            return result;
        }
        for (const Json& item : *value) {
            result.push_back(&item);
        }
        return result;
    }

private:
    std::optional<std::string> problem_{};
};

void read_options(Reader& reader, const Json& root, TemplateSpec& spec) {
    std::size_t option_index = 0;
    for (const Json* option : reader.items(root, "options", "the file")) {
        const std::string where = std::format("options[{}]", option_index++);
        OptionSpec read_option;
        read_option.id = reader.text(*option, "id", where);
        read_option.title = reader.text(*option, "title", where);
        read_option.default_choice = reader.text(*option, "default", where);
        std::size_t choice_index = 0;
        for (const Json* choice : reader.items(*option, "choices", where)) {
            const std::string choice_where = std::format("{}.choices[{}]", where, choice_index++);
            read_option.choices.push_back(ChoiceSpec{.id = reader.text(*choice, "id", choice_where),
                                                     .title = reader.text(*choice, "title", choice_where),
                                                     .modules = reader.texts(*choice, "modules", choice_where)});
        }
        spec.options.push_back(std::move(read_option));
    }
}

void read_optional_modules(Reader& reader, const Json& root, TemplateSpec& spec) {
    std::size_t module_index = 0;
    for (const Json* module : reader.items(root, "optional_modules", "the file")) {
        const std::string where = std::format("optional_modules[{}]", module_index++);
        OptionalModuleSpec read_module;
        read_module.id = reader.text(*module, "id", where);
        // `cpp_directory` is for a template whose `directory` another builder reads (the Rust one, until cutover).
        read_module.directory = module->is_object() && module->contains("cpp_directory")
                                    ? reader.text(*module, "cpp_directory", where)
                                    : reader.text(*module, "directory", where);
        read_module.requires_modules = reader.texts(*module, "requires", where);
        read_module.setup_function = reader.optional_text(*module, "setup", where);
        read_module.setup_header = reader.optional_text(*module, "setup_header", where);
        if (read_module.setup_function.empty() != read_module.setup_header.empty()) {
            reader.fail(where, "needs `setup` and `setup_header` together, or neither");
        }
        spec.optional_modules.push_back(std::move(read_module));
    }
}

}  // namespace

std::expected<TemplateSpec, GeneratorError> parse_template_spec(std::string_view json_text, std::string_view path) {
    const auto invalid = [&](const std::string& what) {
        return std::unexpected(
            GeneratorError{GeneratorErrorCode::InvalidTemplate,
                           std::format("{} is not a template description this Forge can read: {}", path, what)});
    };
    const Json root = Json::parse(json_text.begin(), json_text.end(), nullptr, false);
    if (root.is_discarded()) {
        return invalid("it is not valid JSON");
    }
    if (!root.is_object()) {
        return invalid("the file must be a JSON object");
    }
    if (!root.contains("modules")) {
        return invalid(
            "it has no `modules` list (the modules every game of the template has). This Forge makes C++ projects; a "
            "template for the Rust Forge (it has `leave_out_a_module`) cannot be used");
    }
    Reader reader;
    TemplateSpec spec;
    spec.template_id = reader.text(root, "template", "the file");
    spec.modules = reader.texts(root, "modules", "the file");
    spec.copy = reader.texts(root, "copy", "the file");
    read_options(reader, root, spec);
    read_optional_modules(reader, root, spec);
    if (const Json* scripts = reader.member(root, "scripts", "the file"); scripts != nullptr) {
        spec.scripts = ScriptRule{.directory = reader.text(*scripts, "directory", "scripts"),
                                  .needs_header = reader.text(*scripts, "needs_header", "scripts"),
                                  .without_header = reader.text(*scripts, "without_header", "scripts"),
                                  .variant_prefix = reader.optional_text(*scripts, "cpp_prefix", "scripts")};
    }
    if (reader.problem().has_value()) {
        return invalid(*reader.problem());
    }
    return spec;
}

}  // namespace retreat::forge_generator
