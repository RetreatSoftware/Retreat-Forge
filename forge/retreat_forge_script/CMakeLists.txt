# The window without a window, for checks (port of bin/forge_window_script.rs): `retreat_forge_script`. Windows only.
if(WIN32 AND NOT EMSCRIPTEN)
    add_executable(retreat_forge_script src/main.cpp)
    target_link_libraries(retreat_forge_script PRIVATE retreat_forge_window)
    retreat_apply_options(retreat_forge_script)
endif()
