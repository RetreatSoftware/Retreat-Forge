// `template.json`: what a game template offers (port of template.rs, schema changed for C++ projects: the module list
// is generated, so the Rust `crate` and `leave_out_a_module` keys are gone and `modules` is new). The schema and what
// the generator does with each key are in Retreat-Forge's CLAUDE.md, "C++ generator".
#pragma once

#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include "retreat_forge_generator/error.hpp"

namespace retreat::forge_generator {

struct ChoiceSpec {
    std::string id{};
    std::string title{};
    // The optional modules this choice includes.
    std::vector<std::string> modules{};
};

struct OptionSpec {
    std::string id{};
    std::string title{};
    // The choice taken when the user names none.
    std::string default_choice{};
    std::vector<ChoiceSpec> choices{};
};

struct OptionalModuleSpec {
    std::string id{};
    // The game's own code for this module: a folder or a file, as a path in the project
    // (`game/retreat_game_rules/optional/ inventory`). It is left out of a project that does not have the module.
    std::string directory{};
    // Optional modules it cannot be in a game without.
    std::vector<std::string> requires_modules{};
    // Empty, or the qualified function (`retreat::game_rules::configure_inventory`) that the generated
    // `configure_optional_modules` calls, with the header declaring it (an include path of the game).
    std::string setup_function{};
    std::string setup_header{};
};

// How a verify script says which modules it needs: the first line starting with a header lists module ids.
struct ScriptRule {
    std::string directory{};
    std::string needs_header{};
    std::string without_header{};
    // Empty: the whole directory is copied. Set, for a template whose scripts are shared with another build of the
    // game: only `.cmds` files are copied, and `<prefix><name>` (a file or folder) replaces `<name>`, without the
    // prefix.
    std::string variant_prefix{};
};

struct TemplateSpec {
    // The template's id (`arena`).
    std::string template_id{};
    // The modules every game of the template has, in install order. Chosen optional modules are installed after them.
    std::vector<std::string> modules{};
    // What a project takes from the template, as paths under the template folder (a folder or a file), besides the
    // three pins `game/{coresdk,engine,modules}.pin` which every project takes. Everything else in the template (its
    // own checks, `template.json`, the files Forge generates) describes the template itself and is not copied.
    std::vector<std::string> copy{};
    std::vector<OptionSpec> options{};
    std::vector<OptionalModuleSpec> optional_modules{};
    ScriptRule scripts{};
};

// Parses the text of `template.json`. `path` only appears in the messages.
[[nodiscard]] std::expected<TemplateSpec, GeneratorError> parse_template_spec(std::string_view json_text,
                                                                              std::string_view path);

}  // namespace retreat::forge_generator
