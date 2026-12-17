// A small fake template and fake pinned checkouts (CoreSDK, engine, Retreat-Modules with the modules arena, health and
// inventory), so a test creates a project without the network, git or the real 2 MB template. Shared by the disk tests
// (create_test.cpp) and the window's script tests. Point RETREAT_CORESDK_DIR, RETREAT_ENGINE_DIR and
// RETREAT_MODULES_DIR at the `FakeCheckouts` folders to use them.
#pragma once

#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <string_view>

namespace retreat::forge_disk_fake {

inline void write_file(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream stream(path, std::ios::binary);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
}

inline std::string manifest_text(const std::string& id) {
    return std::format(
        R"({{ "manifest_version": 1, "id": "{0}", "display_name": "The {0} module", "summary": "Does {0}.",
            "plugin": "retreat::modules_{0}::install_{0}", "commands": ["{0}.run"], "requires": [],
            "engine_api": "0.1", "targets": ["native", "wasm"] }})",
        id);
}

inline constexpr std::string_view template_json = R"({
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

// Writes the template folder `folder`.
inline void write_fake_template(const std::filesystem::path& folder) {
    write_file(folder / "template.json", std::string(template_json));
    for (const char* pin : {"coresdk", "engine", "modules"}) {
        write_file(folder / "game" / (std::string(pin) + ".pin"),
                   std::format("url https://example.com/{}.git\ncommit {}\n", pin, std::string(40, 'a')));
    }
    write_file(folder / "game/retreat_game_rules/CMakeLists.txt", "# rules\n");
    write_file(folder / "game/retreat_game_rules/optional/inventory/setup.cpp", "// inventory\n");
    write_file(folder / "assets/README.md", "assets\n");
    write_file(folder / "scripts/verify/play.cmds", "# needs: nothing\nwait 1\n");
}

struct FakeCheckouts {
    std::filesystem::path coresdk{};
    std::filesystem::path engine{};
    std::filesystem::path modules{};
};

// Writes the three checkouts under `root`.
inline FakeCheckouts write_fake_checkouts(const std::filesystem::path& root) {
    const FakeCheckouts made{.coresdk = root / "coresdk", .engine = root / "engine", .modules = root / "modules"};
    write_file(made.coresdk / "cpp/tools/cpp.mjs", "//\n");
    write_file(made.coresdk / "cpp/.clang-format", "BasedOnStyle: LLVM\n");
    write_file(made.coresdk / "cpp/.clang-tidy", "Checks: '-*'\n");
    write_file(made.engine / "engine/CMakeLists.txt", "#\n");
    write_file(made.engine / "engine/vcpkg.json", R"({ "name": "retreat-engine", "dependencies": ["gtest"] })");
    write_file(made.engine / "engine/retreat_engine_api/engine_api_version.txt", "0.1.0\n");
    write_file(made.modules / "modules/retreat_gameplay_api/CMakeLists.txt", "#\n");
    for (const char* id : {"arena", "health", "inventory"}) {
        const std::filesystem::path folder = made.modules / "modules" / (std::string("retreat_module_") + id);
        write_file(folder / "module.json", manifest_text(id));
        write_file(folder / "CMakeLists.txt", "#\n");
    }
    return made;
}

}  // namespace retreat::forge_disk_fake
