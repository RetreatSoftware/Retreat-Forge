// What the window shows while a build or game runs and after it is stopped, with a stand-in for the processes (the
// fast part of cancel.forge, play_alone.forge and windows/play_local.forge). Ending the real process tree is tested by
// retreat_forge_run's RunTree tests; the real scripts run in scripts/window/check_cpp.mjs.
#include <gtest/gtest.h>

#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

#include "retreat_forge_window/script.hpp"
#include "retreat_forge_window/session.hpp"
#include "scratch.hpp"

namespace retreat::forge_window {
namespace {

using forge_window_test::Scratch;
namespace fs = std::filesystem;

// A step that prints `lines`, then runs until it is stopped, as a build or game that is ended by Stop. `steps` counts
// the steps it ran.
[[nodiscard]] StepRunner runs_until_stopped(std::vector<std::string> lines, std::atomic<int>& steps) {
    return
        [lines = std::move(lines), &steps](const fs::path&, const forge_run::Invocation&, const std::atomic<bool>& stop,
                                           const std::function<void(const std::string&)>& on_line)
            -> std::expected<forge_run::Ending, forge_run::GeneratorError> {
            ++steps;
            for (const std::string& line : lines) {
                on_line(line);
            }
            // The session notifies the flag when it sets it.
            stop.wait(false);
            return forge_run::Ending{.kind = forge_run::Ending::Kind::Stopped};
        };
}

// Runs `text` on a session over copies of the fixture games, with `run_step` standing in for the processes.
void run_with(const std::string& name, const std::string& text, StepRunner run_step) {
    const Scratch scratch;
    const fs::path fixtures = fs::path(RETREAT_FORGE_WINDOW_SCRIPTS) / "fixtures";
    for (const char* game : {"options_template", "slow_game", "tiny_game"}) {
        ASSERT_TRUE(prepare_work(fixtures / game, scratch.path() / game).has_value());
    }
    Session session(scratch.path() / "options_template", std::move(run_step));
    const auto result = run_script(session, name, text, scratch.path());
    session.shutdown();
    EXPECT_TRUE(result.has_value()) << result.error().message;
}

// Rule: while a build runs the window is busy, shows its progress and offers Cancel; the choices may change but nothing
// else starts; Cancel ends it and the window can build again.
TEST(Running, CancelEndsTheBuildAndTheWindowSaysSo) {
    std::atomic<int> steps{0};
    run_with("cancel", R"(template.load {work}/options_template
project.open {work}/slow_game
game.build
wait.progress
assert.task running
assert.busy true
assert.can_stop true
assert.task_hint first build takes
option.set rockets off
assert.choice rockets off
assert.create_hint wait until the build or game ends
game.stop
wait.idle
assert.task stopped
assert.can_stop false
assert.can_build true
)",
             runs_until_stopped({"[1/400] Building CXX object slow.cpp.obj"}, steps));
    EXPECT_EQ(steps.load(), 1);
}

// Rule: a game played alone is shown running once it says so, with Stop and how to release the mouse; Stop ends it and
// Play is offered again.
TEST(Running, StopEndsAGamePlayedAlone) {
    std::atomic<int> steps{0};
    run_with("play_alone", R"(project.open {work}/tiny_game
game.play alone
wait.log tiny game running as game
assert.task running
assert.can_play false
assert.can_stop true
assert.task_hint Escape releases it
game.stop
wait.idle
assert.task stopped
assert.can_play true
)",
             runs_until_stopped({"[1/1] Linking CXX executable app\\tiny_game.exe",
                                 "game: C:/games/tiny_game/tiny_game.exe", "tiny game running as game"},
                                steps));
    EXPECT_EQ(steps.load(), 1);
}

// Rule: two players on this computer are shown running once the batch file says so; Stop ends it.
TEST(Running, StopEndsTwoPlayersOnThisComputer) {
    std::atomic<int> steps{0};
    run_with("play_local", R"(project.open {work}/tiny_game
game.play local
wait.log play: server and two clients started
assert.task running
game.stop
wait.idle
assert.task stopped
)",
             runs_until_stopped({"play: server and two clients started"}, steps));
    EXPECT_EQ(steps.load(), 1);
}

}  // namespace
}  // namespace retreat::forge_window
