// Process control: output, exit codes, and that nothing a run started is left running (fixtures/tree.mjs stands in for
// a game: it writes heartbeat files from itself and from a child).
#include "retreat_forge_run/process.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#include <vector>

#include "scratch.hpp"

namespace retreat::forge_run {
namespace {

using forge_run_test::Scratch;

Invocation tree(const Scratch& scratch, const std::string& mode) {
    Invocation invocation{
        .program = "node",
        .arguments = {std::string(RETREAT_FORGE_RUN_FIXTURES) + "/tree.mjs", scratch.path().string()}};
    if (!mode.empty()) {
        invocation.arguments.push_back(mode);
    }
    return invocation;
}

[[nodiscard]] std::uintmax_t size_of(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    return stream ? static_cast<std::uintmax_t>(stream.tellg()) : 0;
}

// The file keeps growing while a program writes to it.
[[nodiscard]] bool is_still(const std::filesystem::path& path) {
    const auto before = size_of(path);
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    return size_of(path) == before;
}

void wait_for_file(const std::filesystem::path& path) {
    for (int attempt = 0; attempt < 200 && size_of(path) == 0; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    ASSERT_GT(size_of(path), 0U) << path.string();
}

TEST(RunTree, DeliversOutputAndTheExitCode) {
    const Scratch scratch("run_output");
    std::vector<std::string> lines;
    const std::atomic<bool> stop{false};
    const auto ending =
        run_tree(scratch.path(), tree(scratch, "exit"), stop, [&](const std::string& line) { lines.push_back(line); });
    ASSERT_TRUE(ending.has_value()) << ending.error().message;
    EXPECT_EQ(ending->kind, Ending::Kind::Exited);
    EXPECT_EQ(ending->code, 3);
    EXPECT_NE(std::ranges::find(lines, "tree: started"), lines.end());
    EXPECT_NE(std::ranges::find(lines, "tree: an error line"), lines.end());
}

TEST(RunTree, StopEndsTheProgramAndEverythingItStarted) {
    const Scratch scratch("run_stop");
    std::atomic<bool> stop{false};
    std::thread stopper([&] {
        wait_for_file(scratch.path() / "heartbeat_parent.txt");
        wait_for_file(scratch.path() / "heartbeat_child.txt");
        stop = true;
    });
    const auto ending = run_tree(scratch.path(), tree(scratch, ""), stop, [](const std::string&) {});
    stopper.join();
    ASSERT_TRUE(ending.has_value()) << ending.error().message;
    EXPECT_EQ(ending->kind, Ending::Kind::Stopped);
    EXPECT_TRUE(is_still(scratch.path() / "heartbeat_parent.txt"));
    EXPECT_TRUE(is_still(scratch.path() / "heartbeat_child.txt"));
}

TEST(RunTree, WhatAProgramLeavesRunningIsEndedWhenItExits) {
    const Scratch scratch("run_orphan");
    const std::atomic<bool> stop{false};
    // `exit` makes the program end at once; its child would run for ever.
    const auto ending = run_tree(scratch.path(), tree(scratch, "exit"), stop, [](const std::string&) {});
    ASSERT_TRUE(ending.has_value()) << ending.error().message;
    EXPECT_TRUE(is_still(scratch.path() / "heartbeat_child.txt"));
}

TEST(RunTree, AProgramThatIsNotThereSaysWhatToDo) {
    const Scratch scratch("run_missing");
    const std::atomic<bool> stop{false};
    const auto ending = run_tree(scratch.path(), Invocation{.program = "retreat_no_such_program", .arguments = {}},
                                 stop, [](const std::string&) {});
    ASSERT_FALSE(ending.has_value());
    EXPECT_NE(ending.error().message.find("cannot start `retreat_no_such_program`"), std::string::npos);
    EXPECT_NE(ending.error().message.find("Install it"), std::string::npos);
}

TEST(Lossy, InvalidBytesBecomeTheReplacementCharacter) {
    EXPECT_EQ(lossy_utf8("plain"), "plain");
    EXPECT_EQ(lossy_utf8("caf\xC3\xA9"), "caf\xC3\xA9");
    EXPECT_EQ(lossy_utf8("a\xFF"
                         "b"),
              "a\xEF\xBF\xBD"
              "b");
    EXPECT_EQ(lossy_utf8("\xE2\x82"), "\xEF\xBF\xBD\xEF\xBF\xBD");
}

}  // namespace
}  // namespace retreat::forge_run
