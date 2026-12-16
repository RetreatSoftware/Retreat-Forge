# Forge's overlay of vcpkg's `webview2` port (task F2): the same NuGet package and hash, but always the loader DLL with its
# import library. The upstream port takes WebView2LoaderStatic.lib for static triplets, which MSVC built; CoreSDK's check
# (cpp/tools/dependency_libs.mjs) accepts only clang-cl objects, and import libraries.
vcpkg_download_distfile(ARCHIVE
    URLS "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${VERSION}"
    FILENAME "microsoft.web.webview2.${VERSION}.zip"
    SHA512 10048ce88c166b7f29a563fcdb9487d71bac5723777cd0a98b5c5a0e71cff344551a0bc27410b0cb0f8482a9ecdec7454a45ad0d2a7ae998fc347ead15598889
)
vcpkg_extract_source_archive(SOURCE_PATH ARCHIVE "${ARCHIVE}" SOURCE_BASE "${VERSION}" NO_REMOVE_ONE_LEVEL)

set(native "${SOURCE_PATH}/build/native")
file(INSTALL "${native}/include/" DESTINATION "${CURRENT_PACKAGES_DIR}/include")
set(prefixes "${CURRENT_PACKAGES_DIR}")
if(NOT VCPKG_BUILD_TYPE)
    list(APPEND prefixes "${CURRENT_PACKAGES_DIR}/debug")
endif()
foreach(prefix IN LISTS prefixes)
    file(INSTALL "${native}/x64/WebView2Loader.dll.lib" DESTINATION "${prefix}/lib")
    file(INSTALL "${native}/x64/WebView2Loader.dll" DESTINATION "${prefix}/bin")
endforeach()

file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/unofficial-webview2-config.cmake"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/unofficial-webview2")
# A DLL in a static triplet: it is Microsoft's prebuilt loader.
set(VCPKG_POLICY_DLLS_IN_STATIC_LIBRARY enabled)
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.txt")
