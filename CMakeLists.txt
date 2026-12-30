# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(BriansSoftwareiOS VERSION 1.4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BSIOS_BUILD_SIMULATOR "Build desktop touch simulator" ON)
option(BSIOS_TARGET_ARM64 "Cross-compile for ARM64 mobile hardware" OFF)

if(BSIOS_TARGET_ARM64)
    add_library(bsios_hal STATIC
        kernel/src/hal_arm64.cpp
    )
else()
    add_library(bsios_hal STATIC
        kernel/src/hal_sim.cpp
    )
endif()
target_include_directories(bsios_hal PUBLIC kernel/include)

add_library(bsios_net STATIC
    deps/BriansSoftwareNet/src/bs_net.c
    src/ios_net_bridge.cpp
)
target_include_directories(bsios_net PUBLIC
    deps/BriansSoftwareNet/include
    src
)

add_library(bsios_foundation STATIC
    frameworks/FoundationClean/src/foundationclean.cpp
    frameworks/FoundationClean/src/plugin_loader.cpp
)
target_include_directories(bsios_foundation PUBLIC frameworks/FoundationClean/include)
if(UNIX AND NOT APPLE)
    target_link_libraries(bsios_foundation PUBLIC dl)
endif()

add_library(bsios_compositor STATIC
    compositor/src/shell.cpp
)
target_include_directories(bsios_compositor PUBLIC compositor/include)
target_link_libraries(bsios_compositor PUBLIC bsios_hal bsios_foundation)

add_executable(bsios_init kernel/src/arm64_init.cpp)
target_link_libraries(bsios_init PRIVATE bsios_compositor bsios_hal bsios_foundation bsios_net)

if(BSIOS_BUILD_SIMULATOR)
    find_package(SDL2 REQUIRED)

    set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/imgui")
    add_library(imgui SHARED
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp
        ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
        ${IMGUI_DIR}/backends/imgui_impl_sdlrenderer2.cpp
    )
    target_include_directories(imgui PUBLIC
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends
        ${SDL2_INCLUDE_DIRS}
    )
    target_link_libraries(imgui PUBLIC ${SDL2_LIBRARIES})

    add_library(bsios_uikitclean STATIC
        frameworks/UIKitClean/src/uikitclean.cpp
    )
    target_include_directories(bsios_uikitclean PUBLIC frameworks/UIKitClean/include)
    target_link_libraries(bsios_uikitclean PUBLIC imgui bsios_foundation)

    add_library(bsios_apps STATIC
        apps/Terminal/src/terminal_app.cpp
        apps/Files/src/files_app.cpp
        apps/Notes/src/notes_app.cpp
        apps/Messages/src/messages_app.cpp
        apps/SafariClean/src/safariclean_app.cpp
        apps/Camera/src/camera_app.cpp
        apps/Photos/src/photos_app.cpp
        apps/Maps/src/maps_app.cpp
        apps/Health/src/health_app.cpp
        apps/Music/src/music_app.cpp
        apps/Calendar/src/calendar_app.cpp
        apps/Clock/src/clock_app.cpp
        apps/ActivityMonitor/src/activity_monitor_app.cpp
        apps/VoiceMemos/src/voice_memos_app.cpp
    )
    target_include_directories(bsios_apps PUBLIC
        apps/Terminal/include
        apps/Files/include
        apps/Notes/include
        apps/Messages/include
        apps/SafariClean/include
        apps/Camera/include
        apps/Photos/include
        apps/Maps/include
        apps/Health/include
        apps/Music/include
        apps/Calendar/include
        apps/Clock/include
        apps/ActivityMonitor/include
        apps/VoiceMemos/include
    )
    target_link_libraries(bsios_apps PUBLIC bsios_uikitclean bsios_foundation bsios_hal bsios_compositor bsios_net imgui)

    add_library(calculator_plugin MODULE
        Applications/Calculator.bsapp/src/calculator_plugin.cpp
    )
    target_include_directories(calculator_plugin PRIVATE
        frameworks/FoundationClean/include
        ${IMGUI_DIR}
    )
    target_link_libraries(calculator_plugin PRIVATE imgui)
    set_target_properties(calculator_plugin PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/Applications/Calculator.bsapp"
    )

    add_library(weather_plugin MODULE
        Applications/WeatherClean.bsapp/src/plugin.cpp
    )
    target_include_directories(weather_plugin PRIVATE
        frameworks/FoundationClean/include
        ${IMGUI_DIR}
    )
    target_link_libraries(weather_plugin PRIVATE imgui)
    set_target_properties(weather_plugin PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/Applications/WeatherClean.bsapp"
    )

    add_executable(bsios_sim compositor/src/sim_main.cpp)
    target_link_libraries(bsios_sim PRIVATE bsios_compositor bsios_hal bsios_apps bsios_uikitclean bsios_foundation imgui)
    add_dependencies(bsios_sim calculator_plugin weather_plugin)
endif()
