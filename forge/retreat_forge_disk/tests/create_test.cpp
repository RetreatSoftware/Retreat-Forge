// `create` and `update` end to end against fake checkouts (no network): the template folder, the three pinned checkouts
// and the generated project are all under a scratch folder. Ports the "same files every time" and "nothing overwritten"
// tests of projects.rs and refusals.rs.
#include <gtest/gtest.h>

#include <filesystem>
#include <format>
#include <memory>
#include <nlohmann/json.hpp>

#include "fake_checkouts.hpp"
#include "native_process.hpp"
#include "retreat_forge_disk/disk.hpp"
#include "scratch.hpp"

namespace retreat::forge_disk {
namespace {
namespace fs = std::filesystem;

// Fake template and checkouts; points the three override variables at them.
struct World {
    explicit World(const std::string& name) : scratch(name) {
        const fs::path root = scratch.path();
        tmpl = root / "template";
        forge_disk_fake::write_fake_template(tmpl);
        const forge_disk_fake::FakeCheckouts checkouts = forge_disk_fake::write_fake_checkouts(root);
        set_environment_variable("RETREAT_CORESDK_DIR", checkouts.coresdk.generic_string().c_str());
        set_environment_variable("RETREAT_ENGINE_DIR", checkouts.engine.generic_string().c_str());
        set_environment_variable("RETREAT_MODULES_DIR", checkouts.modules.generic_string().c_str());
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

// One fake template and set of checkouts for every test of a suite, made once (writing them is about 25 ms):
// `create` and `update` only read them, and each test writes its own project folder (a name no other test uses) under
// `out/`, so no test sees what another wrote.
class DiskWorld : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        world_ = std::make_unique<World>("create_update");
    }
    static void TearDownTestSuite() {
        world_.reset();
    }
    [[nodiscard]] static const World& world() {
        return *world_;
    }

private:
    static inline std::unique_ptr<World> world_{};
};
using CreateTest = DiskWorld;
using UpdateTest = DiskWorld;

TEST_F(CreateTest, WritesAProjectWithItsRecordAndModuleInstaller) {
    const CreateRequest request = world().request("my_game");
    ASSERT_TRUE(create(request).has_value());
    EXPECT_TRUE(fs::exists(request.folder / "retreat-project.json"));
    EXPECT_TRUE(fs::exists(request.folder / "game/retreat_game_modules/src/install_modules.cpp"));
    EXPECT_TRUE(fs::exists(request.folder / "game/vcpkg.json"));
    EXPECT_TRUE(fs::exists(request.folder / ".clang-format"));
    const std::string installer = read_text(request.folder / "game/retreat_game_modules/src/install_modules.cpp");
    EXPECT_NE(installer.find("install_arena"), std::string::npos);
    EXPECT_EQ(installer.find("install_inventory"), std::string::npos) << "inventory is not chosen";
}

TEST_F(CreateTest, TheSameRequestMakesTheSameBytes) {
    CreateRequest first = world().request("one");
    CreateRequest second = world().request("two");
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

TEST_F(CreateTest, ANonEmptyFolderIsNotOverwritten) {
    const CreateRequest request = world().request("mine");
    write_text(request.folder / "notes.txt", "mine");
    const auto created = create(request);
    ASSERT_FALSE(created.has_value());
    EXPECT_EQ(read_text(request.folder / "notes.txt"), "mine");
    EXPECT_FALSE(fs::exists(request.folder / "retreat-project.json"));
}

TEST_F(CreateTest, ABadChoiceWritesNothing) {
    CreateRequest request = world().request("game_a");
    request.choices = {{"items", "bogus"}};
    EXPECT_FALSE(create(request).has_value());
    EXPECT_FALSE(fs::exists(request.folder));
}

TEST_F(UpdateTest, KeepsTheUsersFilesAndAddsAChosenModule) {
    CreateRequest request = world().request("game_b");
    ASSERT_TRUE(create(request).has_value());
    write_text(request.folder / "game/retreat_game_rules/src/my_rules.cpp", "// mine\n");
    request.choices = {{"items", "inventory"}};
    const auto report = update(request);
    ASSERT_TRUE(report.has_value()) << report.error().message;
    EXPECT_EQ(read_text(request.folder / "game/retreat_game_rules/src/my_rules.cpp"), "// mine\n");
    const std::string installer = read_text(request.folder / "game/retreat_game_modules/src/install_modules.cpp");
    EXPECT_NE(installer.find("install_inventory"), std::string::npos);
}

TEST_F(UpdateTest, ReportsARemovedModulesCodeAndKeepsIt) {
    CreateRequest request = world().request("game_e");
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

TEST_F(UpdateTest, GeneratingAgainWithNothingChangedWritesNothing) {
    const CreateRequest request = world().request("game_d");
    ASSERT_TRUE(create(request).has_value());
    const auto report = update(request);
    ASSERT_TRUE(report.has_value()) << report.error().message;
    EXPECT_TRUE(report->written.empty());
    EXPECT_TRUE(report->removed.empty());
    EXPECT_TRUE(report->added.empty());
}

TEST_F(UpdateTest, RefusesToOverwriteAnEditedGeneratedFile) {
    const CreateRequest request = world().request("game_c");
    ASSERT_TRUE(create(request).has_value());
    const fs::path edited = request.folder / "game/retreat_game_modules/src/install_modules.cpp";
    write_text(edited, "// my change\n");
    const auto report = update(request);
    ASSERT_FALSE(report.has_value());
    EXPECT_NE(report.error().message.find("install_modules.cpp"), std::string::npos);
    EXPECT_EQ(read_text(edited), "// my change\n");
}

TEST_F(UpdateTest, ARegularFolderIsNotAForgeProject) {
    const CreateRequest request = world().request("plain");
    fs::create_directories(request.folder);
    EXPECT_FALSE(update(request).has_value());
}

}  // namespace
}  // namespace retreat::forge_disk
