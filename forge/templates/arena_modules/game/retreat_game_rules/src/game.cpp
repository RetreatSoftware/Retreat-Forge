#include "retreat_game_rules/game.hpp"

#include "retreat_engine_sandbox/sandbox.hpp"
#include "retreat_game_modules/install_modules.hpp"
#include "retreat_game_rules/optional_glue.hpp"

namespace retreat::game_rules {

void configure_game(engine_api::App& app) {
    // The sandbox scene stands in for a map until the game has its own: floor, camera, lights and the demo menu.
    engine_sandbox::install_sandbox(app, {.demo_menu = true});
    game_modules::install_modules(app);
    configure_optional_modules(app);
}

}  // namespace retreat::game_rules
