// check_folder and write_project (port of the folder rules of project.rs).
#include "retreat_forge_disk/disk.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "scratch.hpp"

namespace retreat::forge_disk {
namespace {

TEST(FolderTest, NewAndEmptyFoldersAreUsable) {
    const Scratch scratch("folder_ok");
    EXPECT_TRUE(check_folder(scratch.path() / "new", scratch.path() / "template").has_value());
    std::filesystem::create_directories(scratch.path() / "empty");
    EXPECT_TRUE(check_folder(scratch.path() / "empty", scratch.path() / "template").has_value());
}

TEST(FolderTest, NonEmptyFolderIsRefusedAndNothingIsOverwritten) {
    const Scratch scratch("folder_full");
    write_text(scratch.path() / "full" / "mine.txt", "keep");
    const auto checked = check_folder(scratch.path() / "full", scratch.path() / "template");
    ASSERT_FALSE(checked.has_value());
    EXPECT_EQ(checked.error().code, forge_generator::GeneratorErrorCode::UnusableFolder);
    EXPECT_NE(checked.error().message.find("not empty"), std::string::npos);
    EXPECT_EQ(read_text(scratch.path() / "full" / "mine.txt"), "keep");
}

TEST(FolderTest, AFileAndTheTemplateItselfAreRefused) {
    const Scratch scratch("folder_bad");
    write_text(scratch.path() / "file", "x");
    EXPECT_FALSE(check_folder(scratch.path() / "file", scratch.path() / "template").has_value());
    EXPECT_FALSE(check_folder(scratch.path() / "template" / "inside", scratch.path() / "template").has_value());
}

TEST(WriteProjectTest, WritesEveryFileAndLeavesNoStagingFolder) {
    const Scratch scratch("write");
    forge_generator::FileMap files;
    files["a.txt"] = "one";
    files["deep/b.bin"] = std::string("x\0y", 3);
    ASSERT_TRUE(write_project(scratch.path() / "game", files).has_value());
    EXPECT_EQ(read_text(scratch.path() / "game" / "a.txt"), "one");
    EXPECT_EQ(read_text(scratch.path() / "game" / "deep" / "b.bin").size(), 3U);
    EXPECT_FALSE(std::filesystem::exists(scratch.path() / "game.forge-partial"));
}

TEST(WriteProjectTest, ALeftOverStagingFolderIsReported) {
    const Scratch scratch("write_stale");
    write_text(scratch.path() / "game.forge-partial" / "x", "x");
    const auto written = write_project(scratch.path() / "game", {{"a.txt", "one"}});
    ASSERT_FALSE(written.has_value());
    EXPECT_NE(written.error().message.find("interrupted"), std::string::npos);
}

}  // namespace
}  // namespace retreat::forge_disk
