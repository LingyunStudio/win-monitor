cmake_minimum_required(VERSION 3.20)
project(WinMonitor VERSION 1.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(WinMonitor WIN32
    src/main.cpp
    src/i18n.cpp
    src/nt_queries.cpp
    src/nt_queries_meta.cpp
    src/nt_queries_devices.cpp
    src/nt_queries_system.cpp
    src/process_grouper.cpp
    src/icon_cache.cpp
    src/overlay_window.cpp
    src/overlay_window_render.cpp
    src/main_window.cpp
    src/main_window_views.cpp
    src/main_window_process_table.cpp
    src/main_window_tabs.cpp
    src/main_window_settings.cpp
    src/main_window_actions.cpp
    src/main_window_search.cpp
    src/main_window_input.cpp
    src/main_window_preview.cpp
    src/app.rc
)

target_include_directories(WinMonitor PRIVATE src)

target_compile_definitions(WinMonitor PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
)

if(MSVC)
    target_compile_options(WinMonitor PRIVATE
        /utf-8
        /W4
        /EHsc
        $<$<CONFIG:Release>:/O2 /GL /Gy /Gw>
    )
    target_link_options(WinMonitor PRIVATE
        /MANIFEST:EMBED
        /MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/src/app.manifest
        /DELAYLOAD:shell32.dll
        /DELAYLOAD:version.dll
        $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
    )
endif()

target_link_libraries(WinMonitor PRIVATE
    d2d1
    dwrite
    dwmapi
    iphlpapi
    psapi
    version
    advapi32
    shell32
    delayimp
    user32
    gdi32
)
