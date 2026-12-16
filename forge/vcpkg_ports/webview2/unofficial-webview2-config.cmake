get_filename_component(webview2_prefix "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
if(NOT TARGET unofficial::webview2::webview2)
    add_library(unofficial::webview2::webview2 SHARED IMPORTED)
    set_target_properties(unofficial::webview2::webview2 PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${webview2_prefix}/include"
        IMPORTED_LOCATION "${webview2_prefix}/bin/WebView2Loader.dll"
        IMPORTED_IMPLIB "${webview2_prefix}/lib/WebView2Loader.dll.lib")
endif()
unset(webview2_prefix)
