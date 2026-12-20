// The files of a project. Rust tests replaced (tests/builder/projects.rs, refusals.rs):
// every_selection_has_only_its_modules_and_the_same_files_every_time (every choice of every option, the same files
// twice, a module's code and nothing of a left-out one, scripts dropped by their `# needs:` header),
// modules_that_do_not_fit_the_engine_are_explained, a_template_that_disagrees_with_its_description_writes_nothing.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "fixture.hpp"
#include "retreat_forge_generator/project_plan.hpp"

namespace {

using retreat::forge_generator::check_modules;
using retreat::forge_generator::Choice;
using retreat::forge_generator::FileMap;
using retreat::forge_generator::plan_project;
using retreat::forge_generator::ProjectPlan;
namespace fixture = retreat::forge_generator::fixture;

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

ProjectPlan planned(const std::vector<Choice>& choices) {
    const auto plan = plan_project(fixture::plan_input(choices));
    EXPECT_TRUE(plan.has_value()) << (plan.has_value() ? "" : plan.error().message);
    return plan.value_or(ProjectPlan{});
}

// Every choice of every option of the fixture template (2 x 3).
std::vector<std::vector<Choice>> every_selection() {
    std::vector<std::vector<Choice>> all;
    for (const char* rockets : {"on", "off"}) {
        for (const char* items : {"none", "inventory", "loot"}) {
            all.push_back({{"rockets", rockets}, {"items", items}});
        }
    }
    return all;
}

TEST(ProjectPlan, every_selection_has_only_its_modules_and_the_same_files_every_time) {
    for (const auto& choices : every_selection()) {
        const ProjectPlan plan = planned(choices);
        EXPECT_EQ(plan.files, planned(choices).files);
        const auto selection =
            retreat::forge_generator::select(fixture::spec(), choices).value_or(retreat::forge_generator::Selection{});
        for (const auto& module : fixture::spec().optional_modules) {
            const bool has_code = plan.files.contains(module.directory + "/setup.cpp");
            EXPECT_EQ(has_code, selection.has(module.id)) << module.id;
        }
        const std::string& install = plan.files.at("game/retreat_game_modules/src/install_modules.cpp");
        for (const auto& module : fixture::spec().optional_modules) {
            EXPECT_EQ(contains(install, "retreat_module_" + module.id + "/module.hpp"), selection.has(module.id))
                << module.id;
        }
        // The Forge-owned files are always there.
        for (const char* path : {".gitattributes",
                                 ".gitignore",
                                 ".clang-format",
                                 ".clang-tidy",
                                 "play.bat",
                                 "scripts/cpp/cpp.mjs",
                                 "scripts/game.mjs",
                                 "scripts/game_lib.mjs",
                                 "scripts/package.mjs",
                                 "play-local.bat",
                                 "play-lan.bat",
                                 "game/CMakeLists.txt",
                                 "game/CMakePresets.json",
                                 "game/retreat_deps.cmake",
                                 "game/vcpkg.json",
                                 "game/app/main.cpp",
                                 "game/app/CMakeLists.txt",
                                 "game/retreat_game_modules/CMakeLists.txt",
                                 "scripts/verify/modules_loaded.cmds",
                                 "README.md",
                                 "CLAUDE.md",
                                 "retreat-project.json"}) {
            EXPECT_TRUE(plan.files.contains(path)) << path;
        }
    }
}

// Cutover (task X1b, 2026-12-20): a generated game is C++ only. No Cargo files, no Rust sources or toolchain files, and
// no generated text that sends the reader to Cargo or Rust.
TEST(ProjectPlan, a_generated_game_has_no_rust_files_and_no_cargo_launchers) {
    for (const auto& choices : every_selection()) {
        const ProjectPlan plan = planned(choices);
        for (const auto& [path, text] : plan.files) {
            for (const char* banned : {"Cargo.toml", "Cargo.lock", "rust-toolchain", ".cargo/"}) {
                EXPECT_FALSE(contains(path, banned)) << path;
            }
            EXPECT_FALSE(path.ends_with(".rs")) << path;
            if (std::ranges::find(plan.generated, path) != plan.generated.end()) {
                for (const char* banned : {"cargo ", "rustup", "rustc", "Cargo.toml"}) {
                    EXPECT_FALSE(contains(text, banned)) << path << " mentions " << banned;
                }
            }
        }
    }
}

TEST(ProjectPlan, forges_c_plus_plus_files_are_left_out_of_the_projects_format_check) {
    const ProjectPlan plan = planned({});
    for (const std::string& path : plan.generated) {
        if (path.ends_with(".cpp") || path.ends_with(".hpp")) {
            EXPECT_TRUE(plan.files.at(path).starts_with("// clang-format off\n")) << path;
        }
    }
}

TEST(ProjectPlan, scripts_the_selection_cannot_run_are_left_out_with_a_runner_that_lost_its_scripts) {
    const ProjectPlan full = planned({});
    EXPECT_TRUE(full.files.contains("scripts/verify/match.cmds"));
    EXPECT_TRUE(full.files.contains("scripts/verify/rockets.cmds"));
    EXPECT_FALSE(full.files.contains("scripts/verify/plain.cmds"));  // `# without: loot`
    EXPECT_TRUE(full.files.contains("scripts/verify/network/join.cmds"));
    EXPECT_TRUE(full.files.contains("scripts/verify/network/run.mjs"));
    const ProjectPlan small = planned({{"rockets", "off"}, {"items", "none"}});
    EXPECT_FALSE(small.files.contains("scripts/verify/rockets.cmds"));
    EXPECT_TRUE(small.files.contains("scripts/verify/plain.cmds"));
    // join.cmds needs inventory and loot: the folder had no other script, so its runner goes too.
    EXPECT_FALSE(small.files.contains("scripts/verify/network/join.cmds"));
    EXPECT_FALSE(small.files.contains("scripts/verify/network/run.mjs"));
}

TEST(ProjectPlan, a_variant_script_replaces_the_shared_one_and_only_scripts_are_copied) {
    auto input = fixture::plan_input();
    input.spec.scripts.variant_prefix = "cpp_";
    input.template_files["scripts/verify/cpp_match.cmds"] = "# needs: nothing\nwait 2\n";
    input.template_files["scripts/verify/cpp_simulation/rules.cmds"] = "# needs: nothing\nwait 3\n";
    input.template_files["scripts/verify/cpp_lists.mjs"] = "// lists\n";
    const auto plan = plan_project(input);
    ASSERT_TRUE(plan.has_value());
    EXPECT_EQ(plan->files.at("scripts/verify/match.cmds"), "# needs: nothing\nwait 2\n");
    EXPECT_EQ(plan->files.at("scripts/verify/simulation/rules.cmds"), "# needs: nothing\nwait 3\n");
    EXPECT_FALSE(plan->files.contains("scripts/verify/cpp_match.cmds"));
    EXPECT_FALSE(plan->files.contains("scripts/verify/cpp_lists.mjs"));
    EXPECT_FALSE(plan->files.contains("scripts/verify/network/run.mjs"));
}

TEST(ProjectPlan, the_modules_are_installed_in_the_resolved_order_and_the_script_asserts_it) {
    const ProjectPlan plan = planned({});
    const std::string& install = plan.files.at("game/retreat_game_modules/src/install_modules.cpp");
    const std::string order = R"("arena", "health", "rifle", "projectile_launcher", "inventory", "loot")";
    // Base modules in the template's order, then the chosen ones in the template's optional order.
    const std::string expected = R"("arena", "health", "rifle", "inventory", "loot", "projectile_launcher")";
    EXPECT_TRUE(contains(install, expected)) << install;
    EXPECT_FALSE(contains(install, order));
    const std::size_t arena = install.find("retreat::modules_arena::install_arena(app);");
    const std::size_t loot = install.find("retreat::modules_loot::install_loot(app);");
    ASSERT_NE(arena, std::string::npos);
    ASSERT_NE(loot, std::string::npos);
    EXPECT_LT(arena, loot);
    EXPECT_TRUE(contains(plan.files.at("scripts/verify/modules_loaded.cmds"),
                         "game.assert_modules arena health rifle inventory loot projectile_launcher\n"));
    EXPECT_TRUE(contains(plan.files.at("game/retreat_game_modules/CMakeLists.txt"), "retreat_module_loot"));
}

TEST(ProjectPlan, the_optional_glue_calls_only_the_chosen_modules_setup) {
    const ProjectPlan plan = planned({});
    const std::string& glue = plan.files.at("game/retreat_game_rules/src/optional_glue.cpp");
    EXPECT_TRUE(contains(glue, "#include \"retreat_game_rules/inventory_setup.hpp\""));
    EXPECT_TRUE(contains(glue, "retreat::game_rules::configure_inventory(app);"));
    const ProjectPlan none = planned({{"items", "none"}});
    EXPECT_FALSE(contains(none.files.at("game/retreat_game_rules/src/optional_glue.cpp"), "configure_inventory"));
}

TEST(ProjectPlan, the_record_names_the_pins_the_selection_and_fingerprints_of_exactly_the_generated_files) {
    const ProjectPlan plan = planned({{"rockets", "off"}});
    const std::string& record = plan.files.at("retreat-project.json");
    EXPECT_TRUE(contains(record, "\"name\": \"my_game\""));
    EXPECT_TRUE(contains(record, "\"title\": \"My Game\""));
    EXPECT_TRUE(contains(record, "\"engine_commit\": \"" + std::string(40, 'e') + "\""));
    EXPECT_TRUE(contains(record, "\"modules_commit\": \"" + std::string(40, 'b') + "\""));
    EXPECT_TRUE(contains(record, "\"rockets\": \"off\""));
    EXPECT_TRUE(contains(record, "\"engine_api\": \"0.1.0\""));
    for (const std::string& path : plan.generated) {
        EXPECT_TRUE(contains(record, "\"" + path + "\": \"fnv1a64:")) << path;
    }
    EXPECT_FALSE(contains(record, "\"README.md\": \"fnv1a64"));
    EXPECT_FALSE(contains(record, "\"game/coresdk.pin\": \"fnv1a64"));
}

TEST(ProjectPlan, the_name_replaces_the_tokens_and_binary_files_stay_as_they_are) {
    const ProjectPlan plan = planned({});
    EXPECT_EQ(plan.files.at("game/retreat_game_rules/include/retreat_game_rules/game.hpp"), "// game My Game\n");
    EXPECT_TRUE(contains(plan.files.at("game/app/main.cpp"), "\"My Game\""));
    EXPECT_TRUE(contains(plan.files.at("game/app/CMakeLists.txt"), "add_executable(my_game main.cpp)"));
    EXPECT_TRUE(contains(plan.files.at("game/CMakeLists.txt"), "project(my_game LANGUAGES CXX)"));
    EXPECT_EQ(plan.files.at("assets/model.glb"), std::string("glTF\0binary", 11));
}

TEST(ProjectPlan, batch_files_have_crlf_and_the_rest_lf) {
    const ProjectPlan plan = planned({});
    for (const char* launcher : {"play.bat", "play-local.bat", "play-lan.bat"}) {
        EXPECT_TRUE(contains(plan.files.at(launcher), "\r\n")) << launcher;
    }
    EXPECT_FALSE(contains(plan.files.at("scripts/game.mjs"), "\r"));
    EXPECT_FALSE(contains(plan.files.at("game/app/main.cpp"), "\r"));
}

TEST(ProjectPlan, a_template_without_assets_still_gets_the_folder_the_app_copies) {
    auto input = fixture::plan_input();
    input.template_files.erase("assets/model.glb");
    const auto plan = plan_project(input);
    ASSERT_TRUE(plan.has_value());
    EXPECT_TRUE(plan->files.contains("assets/README.md"));
}

TEST(ProjectPlan, a_template_that_disagrees_with_its_description_is_refused) {
    auto input = fixture::plan_input({{"items", "none"}});
    // loot is left out, but the template has no code for it any more.
    input.template_files.erase("game/retreat_game_rules/optional/loot/setup.cpp");
    const auto plan = plan_project(input);
    ASSERT_FALSE(plan.has_value());
    EXPECT_TRUE(contains(plan.error().message, "disagree")) << plan.error().message;
}

TEST(ProjectPlan, a_template_without_a_pin_or_with_a_bad_one_is_refused) {
    auto input = fixture::plan_input();
    input.template_files.erase("game/engine.pin");
    auto plan = plan_project(input);
    ASSERT_FALSE(plan.has_value());
    EXPECT_TRUE(contains(plan.error().message, "the template lacks game/engine.pin"));
    input = fixture::plan_input();
    input.template_files["game/modules.pin"] = "url https://x\ncommit abc\n";
    plan = plan_project(input);
    ASSERT_FALSE(plan.has_value());
    EXPECT_TRUE(contains(plan.error().message, "game/modules.pin has no `commit <40 hex characters>` line"));
}

TEST(ProjectPlan, a_script_that_does_not_say_what_it_needs_is_refused) {
    auto input = fixture::plan_input();
    input.template_files["scripts/verify/odd.cmds"] = "wait 1\n";
    const auto plan = plan_project(input);
    ASSERT_FALSE(plan.has_value());
    EXPECT_TRUE(contains(plan.error().message, "scripts/verify/odd.cmds does not say what it needs"));
}

TEST(CheckModules, modules_that_do_not_fit_the_engine_are_explained) {
    auto catalog = fixture::catalog();
    catalog.engine_api = retreat::modules_manifest::Version{.major = 9, .minor = 0, .patch = 0};
    const auto selection =
        retreat::forge_generator::select(fixture::spec(), {}).value_or(retreat::forge_generator::Selection{});
    const auto plan = check_modules(fixture::spec(), selection, catalog);
    ASSERT_FALSE(plan.has_value());
    EXPECT_TRUE(contains(plan.error().message, "these modules do not fit together:")) << plan.error().message;
    EXPECT_TRUE(contains(plan.error().message, "needs engine_api")) << plan.error().message;
}

TEST(CheckModules, a_module_without_a_cpp_library_is_refused_with_what_to_do) {
    auto catalog = fixture::catalog();
    catalog.modules_without_library = {"inventory"};
    const auto selection =
        retreat::forge_generator::select(fixture::spec(), {}).value_or(retreat::forge_generator::Selection{});
    const auto plan = check_modules(fixture::spec(), selection, catalog);
    ASSERT_FALSE(plan.has_value());
    EXPECT_TRUE(contains(plan.error().message, "module `inventory` has only a module.json")) << plan.error().message;
    // Left out, the game is fine.
    const auto without = retreat::forge_generator::select(fixture::spec(), {{"items", "none"}})
                             .value_or(retreat::forge_generator::Selection{});
    EXPECT_TRUE(check_modules(fixture::spec(), without, catalog).has_value());
}

TEST(CheckModules, an_unknown_module_is_reported_by_the_resolver) {
    auto spec = fixture::spec();
    spec.modules.emplace_back("ghost");
    const auto selection = retreat::forge_generator::select(spec, {}).value_or(retreat::forge_generator::Selection{});
    const auto plan = check_modules(spec, selection, fixture::catalog());
    ASSERT_FALSE(plan.has_value());
    EXPECT_TRUE(contains(plan.error().message, "no module with this id is available")) << plan.error().message;
}

}  // namespace
