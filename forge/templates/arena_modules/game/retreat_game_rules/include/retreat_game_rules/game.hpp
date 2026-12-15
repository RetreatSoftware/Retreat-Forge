// The game's own code starts here. `configure_game` is what the app calls once at start-up (see game/app/main.cpp).
#pragma once

#include "retreat_engine_api/app.hpp"

namespace retreat::game_rules {

// Everything the game is made of, in order: the world (the engine sandbox scene), then the modules Forge selected, then
// the game's own rules. Insert the game's configuration resources before `install_modules`: a module reads them at
// install.
void configure_game(engine_api::App& app);

}  // namespace retreat::game_rules
