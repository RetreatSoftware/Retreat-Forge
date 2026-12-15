#include "fixture.hpp"

#include <gtest/gtest.h>

#include <format>
#include <string>
#include <utility>

#include "retreat_forge_generator/name.hpp"
#include "retreat_forge_generator/project_plan.hpp"

namespace retreat::forge_generator::fixture {

TemplateSpec spec() {
    auto parsed = parse_template_spec(template_json, "template.json");
    return parsed.value_or(TemplateSpec{});
}

modules_manifest::Manifest manifest(std::string_view id, const std::vector<std::string>& commands,
                                    std::string_view engine_api) {
    std::string command_list;
    for (const std::string& command : commands) {
        command_list += command_list.empty() ? "" : ", ";
        command_list += std::format("\"{}\"", command);
    }
    const std::string text = std::format(
        R"({{ "manifest_version": 1, "id": "{0}", "display_name": "The {0} module", "summary": "Does {0}.",
            "plugin": "retreat::modules_{0}::install_{0}", "commands": [{1}], "requires": [],
            "engine_api": "{2}", "targets": ["native", "wasm"] }})",
        id, command_list, engine_api);
    auto parsed = modules_manifest::parse_manifest(std::format("retreat_module_{}", id), text);
    return parsed.value_or(modules_manifest::Manifest{});
}

Catalog catalog() {
    Catalog result;
    for (const std::string_view id : {"arena", "health", "inventory", "loot", "projectile_launcher", "rifle"}) {
        result.manifests.push_back(manifest(id, {std::format("{}.run", id)}));
    }
    result.engine_api = modules_manifest::Version{.major = 0, .minor = 1, .patch = 0};
    return result;
}

std::string pin_text(char digit) {
    return "url https://example.com/repo.git\ncommit " + std::string(40, digit) + "\n";
}

PlanInput plan_input(const std::vector<Choice>& choices, std::string_view name) {
    PlanInput input;
    input.spec = spec();
    input.catalog = catalog();
    const auto selection = select(input.spec, choices);
    const auto project_name = make_project_name(name, "unused");
    EXPECT_TRUE(selection.has_value());
    EXPECT_TRUE(project_name.has_value());
    if (!selection.has_value() || !project_name.has_value()) {
        return input;
    }
    input.selection = *selection;
    input.name = *project_name;
    auto plan = check_modules(input.spec, input.selection, input.catalog);
    EXPECT_TRUE(plan.has_value());
    if (plan.has_value()) {
        input.plan = *plan;
    }
    FileMap& files = input.template_files;
    files["game/coresdk.pin"] = pin_text('c');
    files["game/engine.pin"] = pin_text('e');
    files["game/modules.pin"] = pin_text('b');
    files["game/retreat_game_rules/CMakeLists.txt"] = "# rules\n";
    files["game/retreat_game_rules/include/retreat_game_rules/game.hpp"] = "// game @RETREAT_TITLE@\n";
    files["game/retreat_game_rules/src/game.cpp"] = "// game\n";
    files["game/retreat_game_rules/optional/inventory/setup.cpp"] = "// inventory\n";
    files["game/retreat_game_rules/optional/loot/setup.cpp"] = "// loot\n";
    files["game/retreat_game_rules/optional/launcher/setup.cpp"] = "// launcher\n";
    files["assets/model.glb"] = std::string("glTF\0binary", 11);
    files["scripts/verify/match.cmds"] = "# needs: nothing\nwait 1\n";
    files["scripts/verify/rockets.cmds"] = "# needs: projectile_launcher\nwait 1\n";
    files["scripts/verify/plain.cmds"] = "# needs: nothing\n# without: loot\nwait 1\n";
    files["scripts/verify/network/run.mjs"] = "// runner\n";
    files["scripts/verify/network/join.cmds"] = "# needs: inventory loot\nwait 1\n";
    input.checkout_files[".clang-format"] = "BasedOnStyle: LLVM\n";
    input.checkout_files[".clang-tidy"] = "Checks: '-*'\n";
    input.checkout_files["game/vcpkg.json"] = "{\"name\": \"x\"}\n";
    return input;
}

}  // namespace retreat::forge_generator::fixture
