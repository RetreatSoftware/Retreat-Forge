// `create` and `update` end to end against fake checkouts (no network): the template folder, the three pinned checkouts
// and the generated project are all under a scratch folder. Ports the "same files every time" and "nothing overwritten"
// tests of projects.rs and refusals.rs.
#include <gtest/gtest.h>

#include <filesystem>
#include <format>
#include <nlohmann/json.hpp>

#include "native_process.hpp"
#include "retreat_forge_disk/disk.hpp"
#include "scratch.hpp"

namespace retreat::forge_disk {
namespace {
namespace fs = std::filesystem;

std::string manifest_text(const std::string& id) {
    return std::format(
        R"({{ "manifest_version": 1, "id": "{0}", "display_name": "The {0} module", "summary": "Does {0}.",
            "plugin": "retreat::modules_{0}::install_{0}", "commands": ["{0}.run"], "requires": [],
            "engine_api": "0.1", "targets": ["native", "wasm"] }})",
        id);
}

constexpr std::string_view template_json = R"({
  "template": "proof",
  "modules": ["arena", "health"],
  "copy": ["game/retreat_game_rules", "assets", "scripts/verify"],
  "options": [
    { "id": "items", "title": "Items", "default": "none",
      "choices": [
        { "id": "none", "title": "Nothing", "modules": [] },
        { "id": "inventory", "title": "Inventory", "modules": ["inventory"] } ] }
  ],
  "optional_modules": [
    { "id": "inventory", "directory": "game/retreat_game_rules/optional/inventory", "requires": [] }
  ],
  "scripts": { "directory": "scripts/verify", "needs_header": "# needs: ", "without_header": "# without: " }
})";

// Fake template and checkouts; points the three override variables at them.
struct World {
    explicit World(const std::string& name) : scratch(name) {
        const fs::path root = scratch.path();
        tmpl = root / "template";
        write_text(tmpl / "template.json", std::string(template_json));
        for (const char* pin : {"coresdk", "engine", "modules"}) {
            write_text(tmpl / "game" / (std::string(pin) + ".pin"),
                       std::format("url https://example.com/{}.git\ncommit {}\n", pin, std::string(40, 'a')));
        }
        write_text(tmpl / "game/retreat_game_rules/CMakeLists.txt", "# rules\n");
        write_text(tmpl / "game/retreat_game_rules/optional/inventory/setup.cpp", "// inventory\n");
        write_text(tmpl / "assets/README.md", "assets\n");
        write_text(tmpl / "scripts/verify/play.cmds", "# needs: nothing\nwait 1\n");
        write_text(root / "coresdk/cpp/tools/cpp.mjs", "//\n");
        write_text(root / "coresdk/cpp/.clang-format", "BasedOnStyle: LLVM\n");
        write_text(root / "coresdk/cpp/.clang-tidy", "Checks: '-*'\n");
        write_text(root / "engine/engine/CMakeLists.txt", "#\n");
        write_text(root / "engine/engine/vcpkg.json", R"({ "name": "retreat-engine", "dependencies": ["gtest"] })");
        write_text(root / "engine/engine/retreat_engine_api/engine_api_version.txt", "0.1.0\n");
        write_text(root / "modules/modules/retreat_gameplay_api/CMakeLists.txt", "#\n");
        for (const char* id : {"arena", "health", "inventory"}) {
            const fs::path folder = root / "modules/modules" / (std::string("retreat_module_") + id);
            write_text(folder / "module.json", manifest_text(id));
            write_text(folder / "CMakeLists.txt", "#\n");
        }
        set_environment_variable("RETREAT_CORESDK_DIR", (root / "coresdk").generic_string().c_str());
        set_environment_variable("RETREAT_ENGINE_DIR", (root / "engine").generic_string().c_str());
        set_environment_variable("RETREAT_MODULES_DIR", (root / "modules").generic_string().c_str());
    }

    [[nodiscard]] CreateRequest request(const std::string& folder_name) const {
        CreateRequest result;
        result.template_folder = tmpl;
        result.folder = scratch.path() / "out" / folder_name;
        return result;
    }

    Scratch scratch;
    fs::path tmpl;
};

TEST(CreateTest, WritesAProjectWithItsRecordAndModuleInstaller) {
    const World world("create");
    const CreateRequest request = world.request("my_game");
    ASSERT_TRUE(create(request).has_value());
    EXPECT_TRUE(fs::exists(request.folder / "retreat-project.json"));
    EXPECT_TRUE(fs::exists(request.folder / "game/retreat_game_modules/src/install_modules.cpp"));
    EXPECT_TRUE(fs::exists(request.folder / "game/vcpkg.json"));
    EXPECT_TRUE(fs::exists(request.folder / ".clang-format"));
    const std::string installer = read_text(request.folder / "game/retreat_game_modules/src/install_modules.cpp");
    EXPECT_NE(installer.find("install_arena"), std::string::npos);
    EXPECT_EQ(installer.find("install_inventory"), std::string::npos) << "inventory is not chosen";
}

TEST(CreateTest, TheSameRequestMakesTheSameBytes) {
    const World world("same");
    CreateRequest first = world.request("one");
    CreateRequest second = world.request("two");
    first.name = "same_game";
    second.name = "same_game";
    ASSERT_TRUE(create(first).has_value());
    ASSERT_TRUE(create(second).has_value());
    for (const auto& entry : fs::recursive_directory_iterator(first.folder)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        const fs::path other = second.folder / entry.path().lexically_relative(first.folder);
        EXPECT_EQ(read_text(entry.path()), read_text(other)) << entry.path();
    }
}

TEST(CreateTest, ANonEmptyFolderIsNotOverwritten) {
    const World world("keep");
    const CreateRequest request = world.request("mine");
    write_text(request.folder / "notes.txt", "mine");
    const auto created = create(request);
    ASSERT_FALSE(created.has_value());
    EXPECT_EQ(read_text(request.folder / "notes.txt"), "mine");
    EXPECT_FALSE(fs::exists(request.folder / "retreat-project.json"));
}

TEST(CreateTest, ABadChoiceWritesNothing) {
    const World world("bad_choice");
    CreateRequest request = world.request("game_a");
    request.choices = {{"items", "bogus"}};
    EXPECT_FALSE(create(request).has_value());
    EXPECT_FALSE(fs::exists(request.folder));
}

TEST(UpdateTest, KeepsTheUsersFilesAndAddsAChosenModule) {
    const World world("update");
    CreateRequest request = world.request("game_b");
    ASSERT_TRUE(create(request).has_value());
    write_text(request.folder / "game/retreat_game_rules/src/my_rules.cpp", "// mine\n");
    request.choices = {{"items", "inventory"}};
    const auto report = update(request);
    ASSERT_TRUE(report.has_value()) << report.error().message;
    EXPECT_EQ(read_text(request.folder / "game/retreat_game_rules/src/my_rules.cpp"), "// mine\n");
    const std::string installer = read_text(request.folder / "game/retreat_game_modules/src/install_modules.cpp");
    EXPECT_NE(installer.find("install_inventory"), std::string::npos);
}

TEST(UpdateTest, ReportsARemovedModulesCodeAndKeepsIt) {
    const World world("update_removed");
    CreateRequest request = world.request("game_e");
    request.choices = {{"items", "inventory"}};
    ASSERT_TRUE(create(request).has_value());
    const fs::path code = request.folder / "game/retreat_game_rules/optional/inventory/setup.cpp";
    write_text(code, "// changed by me\n");
    request.choices = {{"items", "none"}};
    const auto report = update(request);
    ASSERT_TRUE(report.has_value()) << report.error().message;
    ASSERT_EQ(report->left.size(), 1U);
    EXPECT_EQ(report->left.front().module, "inventory");
    EXPECT_EQ(report->left.front().path, "game/retreat_game_rules/optional/inventory");
    EXPECT_EQ(read_text(code), "// changed by me\n");
}

TEST(UpdateTest, GeneratingAgainWithNothingChangedWritesNothing) {
    const World world("update_same");
    const CreateRequest request = world.request("game_d");
    ASSERT_TRUE(create(request).has_value());
    const auto report = update(request);
    ASSERT_TRUE(report.has_value()) << report.error().message;
    EXPECT_TRUE(report->written.empty());
    EXPECT_TRUE(report->removed.empty());
    EXPECT_TRUE(report->added.empty());
}

TEST(UpdateTest, RefusesToOverwriteAnEditedGeneratedFile) {
    const World world("update_edit");
    const CreateRequest request = world.request("game_c");
    ASSERT_TRUE(create(request).has_value());
    const fs::path edited = request.folder / "game/retreat_game_modules/src/install_modules.cpp";
    write_text(edited, "// my change\n");
    const auto report = update(request);
    ASSERT_FALSE(report.has_value());
    EXPECT_NE(report.error().message.find("install_modules.cpp"), std::string::npos);
    EXPECT_EQ(read_text(edited), "// my change\n");
}

TEST(UpdateTest, ARegularFolderIsNotAForgeProject) {
    const World world("update_none");
    const CreateRequest request = world.request("plain");
    fs::create_directories(request.folder);
    EXPECT_FALSE(update(request).has_value());
}

}  // namespace
}  // namespace retreat::forge_disk
