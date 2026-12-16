// Port of tests/builder/play.rs of the Rust builder: how a project is started.
// `alone_runs_cargo_and_passes_the_game_its_ arguments` became `alone_runs_the_games_script...` (no Cargo); the rest
// are the same.
#include "retreat_forge_run/invocation.hpp"

#include <gtest/gtest.h>

#include <filesystem>

#include "retreat_forge_run/project_record.hpp"
#include "scratch.hpp"

namespace retreat::forge_run {
namespace {

using Scratch = forge_run_test::Scratch;
using forge_run_test::write_text;

Scratch make_project(const std::string& name) {
    Scratch scratch(name);
    for (const char* file :
         {"retreat-project.json", "play-local.bat", "play-lan.bat", "scripts/game.mjs", "scripts/cpp/cpp.mjs"}) {
        write_text(scratch.path() / file, "");
    }
    return scratch;
}

TEST(Invocation, AloneRunsTheGamesScriptAndPassesTheGameItsArguments) {
    const Scratch project = make_project("inv_alone");
    PlayMode mode;
    mode.game_arguments = {"--headless"};
    const auto invocation = play_invocation(project.path(), mode, false);
    ASSERT_TRUE(invocation.has_value());
    EXPECT_EQ(invocation->program, "node");
    EXPECT_EQ(invocation->arguments, (std::vector<std::string>{"scripts/game.mjs", "play", "--", "--headless"}));
}

TEST(Invocation, BuildRunsTheBuildToolAndTheWebBuildOnRequest) {
    const Scratch project = make_project("inv_build");
    const auto native = build_invocations(project.path(), false);
    ASSERT_TRUE(native.has_value());
    ASSERT_EQ(native->size(), 1U);
    EXPECT_EQ(native->front().line(), "node scripts/cpp/cpp.mjs build native-release");
    const auto both = build_invocations(project.path(), true);
    ASSERT_TRUE(both.has_value());
    ASSERT_EQ(both->size(), 2U);
    EXPECT_EQ(both->back().line(), "node scripts/cpp/cpp.mjs build web-release");
}

TEST(Invocation, LocalAndLanStartTheProjectsOwnScripts) {
    const Scratch project = make_project("inv_scripts");
    PlayMode local;
    local.kind = PlayKind::Local;
    const auto started = play_invocation(project.path(), local, true);
    ASSERT_TRUE(started.has_value());
    EXPECT_EQ(started->program, "cmd");
    EXPECT_EQ(started->arguments, (std::vector<std::string>{"/C", ".\\play-local.bat"}));
    PlayMode lan;
    lan.kind = PlayKind::Lan;
    lan.port = 5001;
    lan.web_port = 9443;
    lan.address = "192.168.1.20";
    const auto serving = play_invocation(project.path(), lan, true);
    ASSERT_TRUE(serving.has_value());
    EXPECT_EQ(serving->arguments, (std::vector<std::string>{"/C", ".\\play-lan.bat", "-Port", "5001", "-WebPort",
                                                            "9443", "-LanAddress", "192.168.1.20"}));
}

TEST(Invocation, PackagingRunsTheProjectsOwnScript) {
    const Scratch project = make_project("inv_package");
    EXPECT_FALSE(package_invocation(project.path(), std::nullopt, true).has_value());
    write_text(project.path() / "scripts/package.mjs", "");
    const auto standard = package_invocation(project.path(), std::nullopt, true);
    ASSERT_TRUE(standard.has_value());
    EXPECT_EQ(standard->program, "node");
    EXPECT_EQ(standard->arguments, (std::vector<std::string>{"scripts/package.mjs"}));
    const auto elsewhere = package_invocation(project.path(), std::filesystem::path("D:\\for players"), true);
    ASSERT_TRUE(elsewhere.has_value());
    EXPECT_EQ(elsewhere->arguments, (std::vector<std::string>{"scripts/package.mjs", "--out", "D:\\for players"}));
}

TEST(Invocation, WhatCannotBePackagedIsExplained) {
    const Scratch project = make_project("inv_nopackage");
    auto error = package_invocation(project.path(), std::nullopt, true);
    ASSERT_FALSE(error.has_value());
    EXPECT_NE(error.error().message.find("create the game again"), std::string::npos) << error.error().message;
    write_text(project.path() / "scripts/package.mjs", "");
    error = package_invocation(project.path(), std::nullopt, false);
    ASSERT_FALSE(error.has_value());
    EXPECT_NE(error.error().message.find("Windows only"), std::string::npos);
    const Scratch empty("inv_empty");
    error = package_invocation(empty.path(), std::nullopt, true);
    ASSERT_FALSE(error.has_value());
    EXPECT_NE(error.error().message.find("not a game made with Forge"), std::string::npos);
}

TEST(Invocation, WhatCannotStartIsExplained) {
    const Scratch project = make_project("inv_nostart");
    PlayMode local;
    local.kind = PlayKind::Local;
    auto error = play_invocation(project.path(), local, false);
    ASSERT_FALSE(error.has_value());
    EXPECT_NE(error.error().message.find("Windows only"), std::string::npos);
    PlayMode sly;
    sly.kind = PlayKind::Lan;
    sly.address = "x&del";
    EXPECT_FALSE(play_invocation(project.path(), sly, true).has_value());
    std::filesystem::remove(project.path() / "play-local.bat");
    error = play_invocation(project.path(), local, true);
    ASSERT_FALSE(error.has_value());
    EXPECT_NE(error.error().message.find("play-local.bat"), std::string::npos);
    const Scratch empty("inv_empty2");
    error = play_invocation(empty.path(), local, true);
    ASSERT_FALSE(error.has_value());
    EXPECT_NE(error.error().message.find("not a game made with Forge"), std::string::npos);
}

TEST(ProjectRecord, ReadsTheNameAndTheOptions) {
    const Scratch project("record");
    write_text(project.path() / "retreat-project.json", R"({"name": "fox_duel", "options": {"items": "loot"}})");
    const auto info = read_project(project.path());
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->name, "fox_duel");
    EXPECT_EQ(info->options.at("items"), "loot");
    write_text(project.path() / "retreat-project.json", "not json");
    const auto damaged = read_project(project.path());
    ASSERT_FALSE(damaged.has_value());
    EXPECT_NE(damaged.error().message.find("restore the file"), std::string::npos);
}

}  // namespace
}  // namespace retreat::forge_run
