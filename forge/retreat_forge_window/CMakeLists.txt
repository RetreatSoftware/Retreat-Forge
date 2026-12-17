# The Forge window without the window: commands, state, what the screen shows, the jobs it runs, command scripts. Native only.
if(NOT EMSCRIPTEN)
    find_package(nlohmann_json CONFIG REQUIRED)
    retreat_add_library(retreat_forge_window
        src/assertions.cpp src/command.cpp src/explain.cpp src/lan_tools.cpp src/model.cpp src/output.cpp src/script.cpp
        src/session.cpp src/task.cpp src/view_json.cpp src/view_of.cpp)
    target_include_directories(retreat_forge_window PRIVATE src)
    target_link_libraries(retreat_forge_window PUBLIC retreat_forge_disk retreat_forge_run PRIVATE nlohmann_json::nlohmann_json)
    target_compile_definitions(retreat_forge_window PRIVATE _CRT_SECURE_NO_WARNINGS)
    retreat_add_test(retreat_forge_window tests/screen_test.cpp tests/words_test.cpp tests/script_test.cpp
                     tests/running_test.cpp)
    # The fake template and checkouts of the disk tests (fake_checkouts.hpp), for the script tests.
    target_include_directories(retreat_forge_window_test PRIVATE ../retreat_forge_disk/tests)
    target_link_libraries(retreat_forge_window_test PRIVATE nlohmann_json::nlohmann_json)
    target_compile_definitions(retreat_forge_window_test PRIVATE
        RETREAT_FORGE_WINDOW_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/verify/forge_window")
endif()
