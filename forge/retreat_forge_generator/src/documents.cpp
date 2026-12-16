// The project's README and AI context file, and its record. They say what this project has; numbers and rules stay in
// the code and the module manifests. README.md and CLAUDE.md are written once and are then the project's own.
#include <algorithm>
#include <format>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "internal.hpp"

namespace retreat::forge_generator {
namespace {

[[nodiscard]] std::string verify_scripts_list(const FileMap& files) {
    std::string text;
    for (const auto& [path, bytes] : files) {
        if (path.starts_with("scripts/verify/") && path.ends_with(".cmds")) {
            text += "- `" + path + "`\n";
        }
    }
    return text;
}

}  // namespace

std::string readme_text(const PlanInput& input, const FileMap& files) {
    std::string modules;
    for (const std::string& id : input.plan.modules) {
        const auto manifest = std::ranges::find(input.catalog.manifests, id, &modules_manifest::Manifest::id);
        if (manifest != input.catalog.manifests.end()) {
            modules += "- **" + manifest->display_name + "**: " + manifest->summary + "\n";
        }
    }
    std::string choices;
    for (const auto& [option, choice] : input.selection.choices) {
        choices += std::format("- `{}`: `{}`\n", option, choice);
    }
    return "# " + input.name.title + "\n\nA game made with Retreat Forge from the `" + input.spec.template_id +
           "` template, on the Retreat C++ engine. It runs natively and in the browser from the same code.\n\n"
           "All commands are PowerShell, run from this folder. The first build takes a long time (the engine's "
           "dependencies); "
           "later builds take seconds.\n\n## Play\n\n```powershell\nnode scripts/game.mjs play\n```\n\n"
           "With a server and a client window on this computer, or a server that serves the browser game to the local "
           "network:\n\n```powershell\n.\\play-local.bat\n```\n\n```powershell\n.\\play-lan.bat\n```\n\n"
           "## Package it for players\n\nA folder with the game's server and page, in `dist/`:\n\n"
           "```powershell\nnode scripts/package.mjs\n```\n\n"
           "## Check it\n\nUnit tests, then every script of `scripts/verify/` headless (pictures go to "
           "`target/snapshots/cpp/`; "
           "open them). `--web` also builds the browser version and runs the scripts there, on WebGPU and WebGL2:\n\n"
           "```powershell\nnode scripts/game.mjs check\n```\n\n```powershell\nnode scripts/game.mjs check "
           "--web\n```\n\n"
           "## What is in this game\n\nSelection (recorded in `retreat-project.json`):\n\n" +
           choices + "\nModules, in the order they are installed:\n\n" + modules + "\nScripts:\n\n" +
           verify_scripts_list(files);
}

std::string agent_guide_text(const PlanInput& input, const FileMap& files) {
    std::string choices;
    for (const auto& [option, choice] : input.selection.choices) {
        choices += std::format("- `{}`: `{}`\n", option, choice);
    }
    std::string optional;
    for (const std::string& id : input.selection.modules) {
        optional += optional.empty() ? "" : ", ";
        optional += id;
    }
    if (optional.empty()) {
        optional = "none";
    }
    return "# " + input.name.title + "\n\nA Retreat game, created by Retreat Forge from the `" +
           input.spec.template_id +
           "` template. It is yours: change it freely. This file is for AI agents editing it.\n\n"
           "Selection (recorded in `retreat-project.json`):\n\n" +
           choices + "\nOptional modules in this game: " + optional +
           ".\n\n## Rules\n\n"
           "- The game's own code is `game/retreat_game_rules/`. The engine and the modules are pinned git "
           "dependencies "
           "(`game/*.pin`); never copy their code into the project. Bump pins in the order CoreSDK, engine, modules, "
           "game, "
           "each only to a commit that is on `origin/main` of its repository; `game/retreat_deps.cmake` refuses pins "
           "that "
           "disagree.\n"
           "- Files Forge generated are listed with their fingerprints in `retreat-project.json` (`generated`): "
           "the build files, scripts, `game/retreat_game_modules/` and `optional_glue`. Do not edit them; change the "
           "selection and generate again. Everything else is yours.\n"
           "- All code is written for agents to read and change: explicit, small units, the why documented. "
           "C++ rules: names are `snake_case` (types `PascalCase`), failures are `std::expected`, no raw "
           "`new`/`delete`, "
           "no libm math in simulation code, no `#ifdef __EMSCRIPTEN__` outside a platform file.\n"
           "- Never call cmake. Build and test through `node scripts/cpp/cpp.mjs build|test <preset>` (presets "
           "`native-debug`, `native-release`, `native-asan`, `web-dev`, `web-release`); format with `node "
           "scripts/cpp/cpp.mjs "
           "format`.\n"
           "- Every change is verified (below) and committed before the next one.\n\n"
           "## Layout\n\n"
           "- `game/app/`: the executable (`" +
           input.name.package +
           "`), generated; it calls `configure_game`.\n"
           "- `game/retreat_game_modules/`: generated; `install_modules(app)` installs the modules in the resolver's "
           "order "
           "and registers `game.assert_modules`.\n"
           "- `game/retreat_game_rules/`: the game: `configure_game(app)` (config resources first, then "
           "`install_modules`, then "
           "`configure_optional_modules`), the numbers, the optional modules' code.\n"
           "- `assets/`: models, sounds, fonts.\n"
           "- `scripts/verify/`: command scripts that play the game and assert what happens; those with pictures write "
           "PNGs "
           "to `target/snapshots/`: open them.\n\n"
           "## Verify a change\n\n```powershell\nnode scripts/cpp/cpp.mjs format-check\nnode scripts/game.mjs "
           "check\n```\n\n"
           "Scripts:\n\n" +
           verify_scripts_list(files);
}

std::string project_record_text(const PlanInput& input, const FileMap& files, const FileMap& generated) {
    using Json = nlohmann::ordered_json;
    const auto commit_of = [&](std::string_view path) -> Json {
        const auto found = files.find(path);
        if (found == files.end()) {
            return nullptr;
        }
        const std::string commit = pin_commit(found->second);
        return commit.empty() ? Json(nullptr) : Json(commit);
    };
    Json record = Json::object();
    record["format"] = 2;
    record["name"] = input.name.package;
    record["title"] = input.name.title;
    record["template"] = input.spec.template_id;
    record["template_commit"] = input.template_commit.has_value() ? Json(*input.template_commit) : Json(nullptr);
    record["coresdk_commit"] = commit_of(coresdk_pin_path);
    record["engine_commit"] = commit_of(engine_pin_path);
    record["modules_commit"] = commit_of(modules_pin_path);
    record["engine_api"] = input.catalog.engine_api.to_text();
    Json options = Json::object();
    for (const auto& [option, choice] : input.selection.choices) {
        options[option] = choice;
    }
    record["options"] = options;
    record["modules"] = input.plan.modules;
    Json fingerprints = Json::object();
    for (const auto& [path, bytes] : generated) {
        fingerprints[path] = fingerprint_of(bytes);
    }
    record["generated"] = fingerprints;
    return record.dump(2) + "\n";
}

}  // namespace retreat::forge_generator
