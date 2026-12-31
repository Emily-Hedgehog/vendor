# Use a pinned Microsoft SDK. Only the loader is statically linked.
set(wv_version 1.0.3485.44)
set(wv_dir "${CMAKE_BINARY_DIR}/webview-${wv_version}")
set(wv_archive "${CMAKE_BINARY_DIR}/webview.nupkg")
set(wv_hash "bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e")
if(NOT EXISTS "${wv_dir}/build/native/x64/WebView2LoaderStatic.lib")
    if(EXISTS "${wv_archive}")
        file(SHA256 "${wv_archive}" cached)
    endif()
    if(NOT cached STREQUAL wv_hash)
        file(DOWNLOAD
            "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/${wv_version}/microsoft.web.webview2.${wv_version}.nupkg"
            "${wv_archive}" EXPECTED_HASH "SHA256=${wv_hash}" TLS_VERIFY ON)
    endif()
    file(ARCHIVE_EXTRACT INPUT "${wv_archive}" DESTINATION "${wv_dir}")
endif()
target_sources(opengltest PRIVATE gameplay/desktop/story_host.cpp)
target_include_directories(opengltest PRIVATE "${wv_dir}/build/native/include")
target_link_libraries(opengltest PRIVATE "${wv_dir}/build/native/x64/WebView2LoaderStatic.lib"
    ole32 user32 version shlwapi advapi32)

