// Process control: output, exit codes, and that nothing a run started is left running. fixtures/tree.cpp stands in for
// a game: it starts a child and each of the two holds a named mutex, which is gone once the process holding it ended.
#include "retreat_forge_run/process.hpp"

#include <gtest/gtest.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <format>
#include <string>
#include <vector>

#include "scratch.hpp"

namespace retreat::forge_run {
namespace {

using forge_run_test::Scratch;

// The names of one test's kernel objects: unique per test and per test process.
[[nodiscard]] std::string token_for(const std::string& test) {
    return std::format("retreat_forge_run_tree_{}_{}", test, GetCurrentProcessId());
}

Invocation tree(const std::string& token, const std::string& mode) {
    Invocation invocation{.program = RETREAT_FORGE_RUN_TREE, .arguments = {token}};
    if (!mode.empty()) {
        invocation.arguments.push_back(mode);
    }
    return invocation;
}

// Some running process still holds the named mutex `<token>_<part>` (tree.cpp holds it until it ends).
[[nodiscard]] bool held(const std::string& token, const std::string& part) {
    const std::string name = std::format("Local\\{}_{}", token, part);
    HANDLE found = OpenMutexA(SYNCHRONIZE, FALSE, name.c_str());
    if (found == nullptr) {
        return false;
    }
    CloseHandle(found);
    return true;
}

// Rule: the program's stdout and stderr lines arrive, and its exit code is the ending.
TEST(RunTree, DeliversOutputAndTheExitCode) {
    const Scratch scratch("run_output");
    std::vector<std::string> lines;
    const std::atomic<bool> stop{false};
    const auto ending = run_tree(scratch.path(), tree(token_for("output"), "exit"), stop,
                                 [&](const std::string& line) { lines.push_back(line); });
    ASSERT_TRUE(ending.has_value()) << ending.error().message;
    EXPECT_EQ(ending->kind, Ending::Kind::Exited);
    EXPECT_EQ(ending->code, 3);
    EXPECT_NE(std::ranges::find(lines, "tree: started"), lines.end());
    EXPECT_NE(std::ranges::find(lines, "tree: an error line"), lines.end());
}

// Rule: `stop` ends the program and the child it started; neither is running when run_tree returns.
TEST(RunTree, StopEndsTheProgramAndEverythingItStarted) {
    const Scratch scratch("run_stop");
    const std::string token = token_for("stop");
    std::atomic<bool> stop{false};
    bool ready = false;
    // `tree: ready` comes once the child holds its mutex; the program then runs until it is ended.
    const auto ending = run_tree(scratch.path(), tree(token, ""), stop, [&](const std::string& line) {
        if (line == "tree: ready") {
            ready = true;
            stop = true;
        }
    });
    ASSERT_TRUE(ending.has_value()) << ending.error().message;
    ASSERT_TRUE(ready);
    EXPECT_EQ(ending->kind, Ending::Kind::Stopped);
    EXPECT_FALSE(held(token, "parent"));
    EXPECT_FALSE(held(token, "child"));
}

// Rule: a child the program leaves running when it exits is ended too.
TEST(RunTree, WhatAProgramLeavesRunningIsEndedWhenItExits) {
    const Scratch scratch("run_orphan");
    const std::string token = token_for("orphan");
    const std::atomic<bool> stop{false};
    bool ready = false;
    // `exit` makes the program end at once, after its child holds its mutex; the child would run for ever.
    const auto ending = run_tree(scratch.path(), tree(token, "exit"), stop,
                                 [&](const std::string& line) { ready = ready || line == "tree: ready"; });
    ASSERT_TRUE(ending.has_value()) << ending.error().message;
    ASSERT_TRUE(ready);
    EXPECT_EQ(ending->code, 3);
    EXPECT_FALSE(held(token, "child"));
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
