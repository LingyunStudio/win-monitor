cmake_minimum_required(VERSION 3.20)
project(WinMonitor VERSION 1.7.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(WinMonitor WIN32
    src/main.cpp
    src/core/common.cpp
    src/core/i18n.cpp
    src/core/updater.cpp
    src/telemetry/nt_queries.cpp
    src/telemetry/nt_queries_meta.cpp
    src/telemetry/nt_queries_devices.cpp
    src/telemetry/nt_queries_system.cpp
    src/telemetry/nt_queries_inspector.cpp
    src/telemetry/process_grouper.cpp
    src/telemetry/resource_recorder.cpp
    src/telemetry/resource_recorder_export.cpp
    src/ui/ui_drawing.cpp
    src/ui/icon_cache.cpp
    src/ui/context_menu.cpp
    src/ui/tray_popup.cpp
    src/ui/overlay/overlay_window.cpp
    src/ui/overlay/overlay_window_render.cpp
    src/ui/main_window/main_window.cpp
    src/ui/main_window/main_window_views.cpp
    src/ui/main_window/main_window_process_table.cpp
    src/ui/main_window/main_window_perf.cpp
    src/ui/main_window/main_window_tabs.cpp
    src/ui/main_window/main_window_recorder.cpp
    src/ui/main_window/main_window_settings.cpp
    src/ui/main_window/main_window_actions.cpp
    src/ui/main_window/main_window_search.cpp
    src/ui/main_window/main_window_input.cpp
    src/ui/main_window/main_window_preview.cpp
    src/ui/main_window/release_notes_dialog.cpp
    src/ui/main_window/process_inspector_dialog.cpp
    src/resources/app.rc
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
    string(REPLACE "/O2" "/O1" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
    string(REPLACE "/Ob2" "/Ob1" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    set_property(TARGET WinMonitor PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
    target_compile_definitions(WinMonitor PRIVATE
        $<$<CONFIG:Release>:_HAS_EXCEPTIONS=0 _DISABLE_VECTORIZED_ALGORITHMS=1>
    )
    target_compile_options(WinMonitor PRIVATE
        /utf-8
        /W4
        /GR-
        $<$<CONFIG:Debug>:/EHsc>
        $<$<CONFIG:Release>:/EHs-c- /GL /Gy /Gw /GF /Zc:inline /Zc:threadSafeInit->
    )
    target_link_options(WinMonitor PRIVATE
        /MANIFEST:EMBED
        /MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/src/resources/app.manifest
        /DELAYLOAD:d2d1.dll
        /DELAYLOAD:dwrite.dll
        /DELAYLOAD:shell32.dll
        /DELAYLOAD:version.dll
        /DELAYLOAD:winhttp.dll
        /DELAYLOAD:iphlpapi.dll
        $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF=10 /INCREMENTAL:NO /DEBUG:NONE /FILEALIGN:512 /NOCOFFGRPINFO /NODEFAULTLIB:libucrt.lib>
    )
    target_link_libraries(WinMonitor PRIVATE
        $<$<CONFIG:Release>:ucrt>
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
    winhttp
    delayimp
    user32
    gdi32
)
