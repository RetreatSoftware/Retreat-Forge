// Every window script passes without a window. Port of tests/window/scripts.rs (the scripts are the C++ ones,
// scripts/verify/forge_window/). Scripts that create a game need the pinned checkouts (git and, the first time,
// network).
#include "retreat_forge_window/script.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "scratch.hpp"

namespace retreat::forge_window {
namespace {

using forge_window_test::Scratch;
namespace fs = std::filesystem;

constexpr const char* scripts_folder_name = RETREAT_FORGE_WINDOW_SCRIPTS;

[[nodiscard]] std::string read(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

// Each script on a fresh window with a fresh copy of the fixtures.
void run_all(const fs::path& folder) {
    std::vector<fs::path> found;
    for (const auto& entry : fs::directory_iterator(folder)) {
        if (entry.path().extension() == ".forge") {
            found.push_back(entry.path());
        }
    }
    ASSERT_FALSE(found.empty()) << folder.string();
    for (const fs::path& script : found) {
        const Scratch scratch;
        ASSERT_TRUE(prepare_work(fs::path(scripts_folder_name) / "fixtures", scratch.path()).has_value());
        ASSERT_TRUE(prepare_work(RETREAT_FORGE_TEMPLATE, scratch.path() / "arena_modules").has_value());
        const std::string text = read(script);
        Session session(scratch.path() / "options_template");
        const auto result = run_script(session, script.string(), text, scratch.path());
        session.shutdown();
        EXPECT_TRUE(result.has_value()) << result.error().message;
    }
}

TEST(Scripts, EveryWindowScriptPasses) {
    run_all(fs::path(scripts_folder_name));
}

TEST(Scripts, EveryWindowsWindowScriptPasses) {
    // The network-play script wants a computer without Emscripten.
    _putenv_s("EMSDK", "C:/retreat-forge-no-emsdk");
    run_all(fs::path(scripts_folder_name) / "windows");
    _putenv_s("EMSDK", "");
}

TEST(Scripts, AFailingLineIsNamed) {
    const Scratch scratch;
    Session session(scratch.path());
    const auto result = run_script(session, "wrong.forge", "# comment\nassert.can_create true\n", scratch.path());
    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().message.starts_with("wrong.forge:2:")) << result.error().message;
}

}  // namespace
}  // namespace retreat::forge_window
