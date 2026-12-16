// What output means: progress, addresses, why something failed, and which browser tools lack. Port of
// tests/window/words.rs (same names; the build output is ninja's and vcpkg's, the browser tools are Node and
// Emscripten).
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "retreat_forge_window/explain.hpp"
#include "retreat_forge_window/lan_tools.hpp"
#include "retreat_forge_window/output.hpp"

namespace retreat::forge_window {
namespace {

[[nodiscard]] bool has(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

TEST(Words, ProgressIsReadFromTheBuildsLine) {
    const std::string line = plain("[12/345] Building CXX object a\\b.cpp.obj\x1b[K");
    const auto progress = build_progress(line);
    ASSERT_TRUE(progress.has_value());
    EXPECT_EQ(progress.value_or(Progress{}).done, 12U);
    EXPECT_EQ(progress.value_or(Progress{}).total, 345U);
    EXPECT_EQ(progress.value_or(Progress{}).what, "Building CXX object a\\b.cpp.obj");
    const auto installing = build_progress("Installing 3/12 zlib:x64-windows-static-release@1.3.1...");
    ASSERT_TRUE(installing.has_value());
    EXPECT_EQ(installing.value_or(Progress{}).done, 3U);
    EXPECT_FALSE(build_progress("cpp: configuring native-debug").has_value());
    EXPECT_FALSE(build_progress("[fetch] something").has_value());
}

TEST(Words, TheGameIsUpOnceItIsStarted) {
    EXPECT_TRUE(ends_building("game: C:/games/a b/game/build/native-debug/app/fox.exe"));
    EXPECT_TRUE(ends_building("game: C:/g/fox.exe --headless"));
    EXPECT_FALSE(ends_building("game: node scripts/cpp/cpp.mjs build native-debug"));
    EXPECT_FALSE(ends_building("C:/g/fox.exe"));
}

TEST(Words, TheServersAddressesAreFound) {
    const auto found = served_addresses(
        "retreat-web: players open http://192.0.2.7:8443/?connect= (on this computer: "
        "http://127.0.0.1:8443/?connect=)");
    ASSERT_EQ(found.size(), 2U);
    EXPECT_EQ(found[0], "Other devices on your network: http://192.0.2.7:8443/?connect=");
    EXPECT_EQ(found[1], "This computer: http://127.0.0.1:8443/?connect=");
    EXPECT_TRUE(served_addresses("play-lan: When it prints \"players open http://...\":").empty());
    EXPECT_TRUE(served_addresses("retreat-web: players open http://<this computer's address>:1/").size() == 1U);
}

TEST(Words, FailuresAreExplained) {
    const auto said = [](const std::vector<std::string>& log) {
        return explain("node scripts/cpp/cpp.mjs build native-debug", 1, log);
    };
    EXPECT_TRUE(has(said({"error: failed to fetch `https://github.com/x`"}), "internet"));
    EXPECT_TRUE(has(said({"check_toolchain: LLVM 22 not found"}), "build tool"));
    EXPECT_TRUE(has(said({"LNK1104: cannot open file 'game.exe'"}), "still running"));
    EXPECT_TRUE(has(said({"play: the server did not start listening on port 5000"}), "Another server"));
    const std::string compile =
        said({"FAILED: main.cpp.obj", "main.cpp(2,3): error: mismatched types", "ninja: build stopped"});
    EXPECT_TRUE(has(compile, "does not compile")) << compile;
    EXPECT_TRUE(has(compile, "mismatched types")) << compile;
    const std::string unknown = said({"something odd"});
    EXPECT_TRUE(has(unknown, "`node scripts/cpp/cpp.mjs build native-debug` failed (code 1)")) << unknown;
}

TEST(Words, MissingBrowserToolsComeWithTheirCommands) {
    EXPECT_EQ(pinned_emsdk(R"({"llvm": "22.1.8", "emsdk": "6.0.6"})"), "6.0.6");
    EXPECT_FALSE(pinned_emsdk("not json").has_value());
    const Found ready{.node = true, .emsdk = "6.0.6"};
    EXPECT_TRUE(missing(ready, "6.0.6").empty());
    EXPECT_TRUE(missing(ready, std::nullopt).empty());
    const auto all = missing(Found{.node = false, .emsdk = std::nullopt}, "6.0.6");
    ASSERT_EQ(all.size(), 2U);
    EXPECT_TRUE(has(all[0], "nodejs.org"));
    EXPECT_TRUE(has(all[1], "emsdk install 6.0.6")) << all[1];
    const auto old = missing(Found{.node = true, .emsdk = "5.0.0"}, "6.0.6");
    ASSERT_EQ(old.size(), 1U);
    EXPECT_TRUE(has(old[0], "is version 5.0.0"));
}

TEST(Words, MissingPackagingToolsArePassedOnWithTheirCommands) {
    const std::vector<std::string> log{
        "package: packaging needs more tools. Run these in a terminal, then package again:", "emsdk install 6.0.6",
        "winget install binaryen"};
    const std::string said = explain("node scripts/package.mjs", 1, log);
    EXPECT_TRUE(said.starts_with("Packaging needs more tools.")) << said;
    EXPECT_TRUE(has(said, "press Package again"));
    EXPECT_TRUE(said.ends_with("emsdk install 6.0.6\nwinget install binaryen")) << said;
}

TEST(Words, ThePackageFolderAndSizesAreRead) {
    EXPECT_EQ(package_folder("package: folder: C:\\games\\my game\\dist"), "C:\\games\\my game\\dist");
    EXPECT_EQ(package_sizes("package: done: players download 9.1 MB (30.2 MB unpacked)"),
              "players download 9.1 MB (30.2 MB unpacked)");
    EXPECT_FALSE(package_folder("package: 3 of 3: the folder").has_value());
    EXPECT_FALSE(package_sizes("package: folder: x").has_value());
}

}  // namespace
}  // namespace retreat::forge_window
