# The Forge window: a Win32 window with the page of ui/ in Microsoft Edge WebView2 (the system's runtime; the loader DLL comes
# from vcpkg_ports/webview2 and is put beside the program). The compiled page is put in `ui/` beside the program. Windows only.
if(WIN32 AND NOT EMSCRIPTEN)
    find_package(nlohmann_json CONFIG REQUIRED)
    find_package(unofficial-webview2 CONFIG REQUIRED)
    find_program(retreat_node node REQUIRED)

    add_executable(retreat_forge_app WIN32 src/main.cpp src/web_window.cpp)
    target_link_libraries(retreat_forge_app PRIVATE retreat_forge_window nlohmann_json::nlohmann_json
        unofficial::webview2::webview2)
    target_compile_definitions(retreat_forge_app PRIVATE UNICODE _UNICODE)
    retreat_apply_options(retreat_forge_app)

    add_custom_command(TARGET retreat_forge_app POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different $<TARGET_RUNTIME_DLLS:retreat_forge_app>
            $<TARGET_FILE_DIR:retreat_forge_app>
        COMMAND_EXPAND_LISTS VERBATIM)

    file(GLOB page_sources CONFIGURE_DEPENDS ui/src/*.ts ui/index.html ui/style.css ui/tsconfig.json
        ui/package-lock.json)
    set(page_stamp "${CMAKE_CURRENT_BINARY_DIR}/page.stamp")
    add_custom_command(OUTPUT "${page_stamp}"
        COMMAND "${retreat_node}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/build_ui.mjs"
            "$<TARGET_FILE_DIR:retreat_forge_app>/ui"
        COMMAND "${CMAKE_COMMAND}" -E touch "${page_stamp}"
        DEPENDS ${page_sources} tools/build_ui.mjs
        VERBATIM)
    add_custom_target(retreat_forge_app_page DEPENDS "${page_stamp}")
    add_dependencies(retreat_forge_app retreat_forge_app_page)
endif()
