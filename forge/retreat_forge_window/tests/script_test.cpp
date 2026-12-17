// Every window script passes without a window. Port of tests/window/scripts.rs (the scripts are the C++ ones,
// scripts/verify/forge_window/). Scripts that create a game need the pinned checkouts (git and, the first time,
// network).
#include "retreat_forge_window/script.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fake_checkouts.hpp"
#include "retreat_forge_disk/disk.hpp"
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

// The `.forge` scripts of `folder`, by name.
[[nodiscard]] std::vector<fs::path> scripts_in(const fs::path& folder) {
    std::vector<fs::path> found;
    for (const auto& entry : fs::directory_iterator(folder)) {
        if (entry.path().extension() == ".forge") {
            found.push_back(entry.path());
        }
    }
    std::ranges::sort(found);
    return found;
}

// The fixture games a script names (`{work}/<name>`) and the options template every session starts with, copied into
// `work`. Copying only these keeps a script's test short.
[[nodiscard]] bool copy_fixtures_for(const std::string& text, const fs::path& work) {
    const fs::path fixtures = fs::path(scripts_folder_name) / "fixtures";
    for (const auto& entry : fs::directory_iterator(fixtures)) {
        const std::string name = entry.path().filename().string();
        if (name == "options_template" || text.find("{work}/" + name) != std::string::npos) {
            if (!prepare_work(entry.path(), work / name).has_value()) {
                return false;
            }
        }
    }
    return true;
}

// Sets an environment variable for the life of this object.
class ScopedVariable {
public:
    ScopedVariable(const char* name, const std::string& value) : name_(name) {
        _putenv_s(name_, value.c_str());
    }
    ScopedVariable(const ScopedVariable&) = delete;
    ScopedVariable& operator=(const ScopedVariable&) = delete;
    ~ScopedVariable() {
        _putenv_s(name_, "");
    }

private:
    const char* name_;
};

// The script's reason not to run here: its `# unit-test-skip: <why>` line, else nothing. Such a script needs real
// processes and waits of seconds (`assert.still`); it runs in `scripts/window/check_cpp.mjs`, and what it shows of the
// window is tested by a fast test of its own (running_test.cpp).
[[nodiscard]] std::optional<std::string> skip_reason(const std::string& text) {
    constexpr std::string_view marker = "# unit-test-skip: ";
    const std::size_t at = text.find(marker);
    if (at == std::string::npos) {
        return std::nullopt;
    }
    const std::size_t from = at + marker.size();
    return text.substr(from, text.find('\n', from) - from);
}

// Stands in for git in the script tests: fails as git does without a network.
[[nodiscard]] std::expected<std::string, std::string> no_program(const std::string& program,
                                                                 const std::vector<std::string>& arguments) {
    return std::unexpected(std::format("`{} {}` is not started in the window's unit tests (no network)", program,
                                       arguments.empty() ? std::string() : arguments.front()));
}

// While it lives, `no_program` stands in for every program the disk side would start.
class NoPrograms {
public:
    NoPrograms() {
        forge_disk::set_program_stand_in(&no_program);
    }
    NoPrograms(const NoPrograms&) = delete;
    NoPrograms& operator=(const NoPrograms&) = delete;
    ~NoPrograms() {
        forge_disk::set_program_stand_in(nullptr);
    }
};

// One script on a fresh window with a fresh copy of the fixtures it names. `{work}/arena_modules` is a small fake
// template whose checkouts are fakes too (the real template and checkouts take about 0.4 s to create a game from; the
// disk tests and the real window check cover them).
void run_one(const fs::path& script) {
    const std::string text = read(script);
    if (const auto reason = skip_reason(text); reason.has_value()) {
        GTEST_SKIP() << *reason;
    }
    const Scratch scratch;
    ASSERT_TRUE(copy_fixtures_for(text, scratch.path()));
    // No git: reading a template's commit and fetching a checkout fail at once, as on a computer without git or a
    // network (create_fails.forge expects that; the other scripts use fake checkouts or none).
    const NoPrograms no_programs;
    std::vector<std::unique_ptr<ScopedVariable>> overrides;
    if (text.find("{work}/arena_modules") != std::string::npos) {
        forge_disk_fake::write_fake_template(scratch.path() / "arena_modules");
        const auto checkouts = forge_disk_fake::write_fake_checkouts(scratch.path() / "checkouts");
        overrides.push_back(
            std::make_unique<ScopedVariable>("RETREAT_CORESDK_DIR", checkouts.coresdk.generic_string()));
        overrides.push_back(std::make_unique<ScopedVariable>("RETREAT_ENGINE_DIR", checkouts.engine.generic_string()));
        overrides.push_back(
            std::make_unique<ScopedVariable>("RETREAT_MODULES_DIR", checkouts.modules.generic_string()));
    }
    Session session(scratch.path() / "options_template");
    const auto result = run_script(session, script.string(), text, scratch.path());
    session.shutdown();
    EXPECT_TRUE(result.has_value()) << result.error().message;
}

[[nodiscard]] std::string test_name(const ::testing::TestParamInfo<fs::path>& info) {
    std::string name = info.param.stem().string();
    std::ranges::replace_if(
        name, [](char character) { return std::isalnum(static_cast<unsigned char>(character)) == 0; }, '_');
    return name;
}

// Each window script passes: one test per script, so each is measured and named alone.
class WindowScript : public ::testing::TestWithParam<fs::path> {};

TEST_P(WindowScript, Passes) {
    run_one(GetParam());
}

INSTANTIATE_TEST_SUITE_P(Scripts, WindowScript, ::testing::ValuesIn(scripts_in(fs::path(scripts_folder_name))),
                         test_name);

// The Windows-only scripts (play on this computer, packaging). The network-play script wants a computer without
// Emscripten.
class WindowsWindowScript : public ::testing::TestWithParam<fs::path> {};

TEST_P(WindowsWindowScript, Passes) {
    _putenv_s("EMSDK", "C:/retreat-forge-no-emsdk");
    run_one(GetParam());
    _putenv_s("EMSDK", "");
}

INSTANTIATE_TEST_SUITE_P(Scripts, WindowsWindowScript,
                         ::testing::ValuesIn(scripts_in(fs::path(scripts_folder_name) / "windows")), test_name);

TEST(Scripts, AFailingLineIsNamed) {
    const Scratch scratch;
    Session session(scratch.path());
    const auto result = run_script(session, "wrong.forge", "# comment\nassert.can_create true\n", scratch.path());
    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().message.starts_with("wrong.forge:2:")) << result.error().message;
}

}  // namespace
}  // namespace retreat::forge_window
