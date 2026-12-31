# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(BriansSoftwareiOS VERSION 1.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(BSIOS_BUILD_SIMULATOR "Build the SDL2 desktop simulator and dynamic plugins" ON)
option(BSIOS_TARGET_ARM64 "Build bsios_init, the PID 1 of the ARM64 image" OFF)
option(BSIOS_BUILD_TESTS "Build the test suite" ON)
option(BSIOS_SANITIZE "Address and undefined-behaviour sanitizers" OFF)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/deps/BriansSoftwareNet/src/bs_net.c")
    message(FATAL_ERROR "deps/BriansSoftwareNet is missing. Run: git submodule update --init")
endif()

if(BSIOS_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

add_library(bsios_options INTERFACE)
target_compile_definitions(bsios_options INTERFACE BSIOS_VERSION="${PROJECT_VERSION}")
target_compile_options(bsios_options INTERFACE -Wall -Wextra)

# ---- Portable layers

add_library(bsios_foundation STATIC
    frameworks/FoundationClean/src/foundationclean.cpp
    frameworks/FoundationClean/src/plugin_loader.cpp
    frameworks/FoundationClean/src/child_process.cpp
    frameworks/FoundationClean/src/backup.cpp
)
target_include_directories(bsios_foundation PUBLIC frameworks/FoundationClean/include)
target_link_libraries(bsios_foundation PUBLIC bsios_options ${CMAKE_DL_LIBS})

add_library(bsios_hal STATIC kernel/src/hal_sim.cpp kernel/src/hal_arm64.cpp)
target_include_directories(bsios_hal PUBLIC kernel/include)
target_link_libraries(bsios_hal PUBLIC bsios_options)

add_library(bsios_net STATIC
    deps/BriansSoftwareNet/src/bs_net.c
    src/ios_net_bridge.cpp
    src/http_fetch.cpp
    src/watch_link.cpp
)
target_include_directories(bsios_net PUBLIC src PRIVATE deps/BriansSoftwareNet/include)
target_link_libraries(bsios_net PUBLIC bsios_foundation)

add_library(bsios_media STATIC
    frameworks/MediaClean/src/image.cpp
    frameworks/MediaClean/src/wav.cpp
)
target_include_directories(bsios_media PUBLIC frameworks/MediaClean/include)
target_link_libraries(bsios_media PUBLIC bsios_foundation)

# Dynamic plugins must share one ImGui with the host, so the simulator uses a
# shared library. The device image links everything statically.
set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/imgui")
if(BSIOS_BUILD_SIMULATOR)
    set(IMGUI_KIND SHARED)
else()
    set(IMGUI_KIND STATIC)
endif()
add_library(imgui ${IMGUI_KIND}
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
)
target_include_directories(imgui SYSTEM PUBLIC ${IMGUI_DIR})
target_compile_features(imgui PUBLIC cxx_std_20)

add_library(bsios_uikitclean STATIC
    frameworks/UIKitClean/src/uikitclean.cpp
    frameworks/UIKitClean/src/widgets.cpp
)
target_include_directories(bsios_uikitclean PUBLIC frameworks/UIKitClean/include)
target_link_libraries(bsios_uikitclean PUBLIC imgui bsios_media)

add_library(bsios_shell STATIC compositor/src/shell.cpp)
target_include_directories(bsios_shell PUBLIC compositor/include)
target_link_libraries(bsios_shell PUBLIC bsios_hal)

set(BSIOS_APPS ActivityMonitor Calendar Camera Clock Files Health Maps Messages Music Notes Phone Photos SafariClean Terminal VoiceMemos Watch)
add_library(bsios_apps STATIC)
foreach(app ${BSIOS_APPS})
    file(GLOB app_sources CONFIGURE_DEPENDS apps/${app}/src/*.cpp)
    target_sources(bsios_apps PRIVATE ${app_sources})
    target_include_directories(bsios_apps PUBLIC apps/${app}/include)
endforeach()
target_link_libraries(bsios_apps PUBLIC bsios_uikitclean bsios_shell bsios_net bsios_media)

# The complete phone UI, independent of any window system.
add_library(bsios_system_ui STATIC
    compositor/src/system_ui.cpp
    compositor/src/on_screen_keyboard.cpp
    compositor/src/icons.cpp
    compositor/src/soft_renderer.cpp
    compositor/src/screen_tour.cpp
)
target_link_libraries(bsios_system_ui PUBLIC bsios_apps)

# ---- ARM64 device image

if(BSIOS_TARGET_ARM64)
    if(BSIOS_BUILD_SIMULATOR)
        message(FATAL_ERROR "BSIOS_TARGET_ARM64 needs -DBSIOS_BUILD_SIMULATOR=OFF")
    endif()
    # First-party plugins are linked in: a static binary cannot dlopen.
    add_library(bsios_builtin_plugins STATIC
        Applications/Calculator.bsapp/src/calculator_plugin.cpp
        Applications/WeatherClean.bsapp/src/plugin.cpp
    )
    set_source_files_properties(Applications/Calculator.bsapp/src/calculator_plugin.cpp PROPERTIES COMPILE_DEFINITIONS bsios_plugin_entry=bsios_plugin_entry_calculator)
    set_source_files_properties(Applications/WeatherClean.bsapp/src/plugin.cpp PROPERTIES COMPILE_DEFINITIONS bsios_plugin_entry=bsios_plugin_entry_weather)
    target_link_libraries(bsios_builtin_plugins PUBLIC bsios_foundation imgui)

    add_executable(bsios_init
        kernel/src/arm64_init.cpp
        kernel/src/framebuffer.cpp
        kernel/src/evdev_input.cpp
    )
    target_link_libraries(bsios_init PRIVATE bsios_system_ui bsios_builtin_plugins)
    target_link_options(bsios_init PRIVATE -static)
endif()

# ---- Desktop simulator

if(BSIOS_BUILD_SIMULATOR)
    find_package(SDL2 REQUIRED)
    if(TARGET SDL2::SDL2)
        set(BSIOS_SDL2 SDL2::SDL2)
    else()
        set(BSIOS_SDL2 ${SDL2_LIBRARIES})
    endif()

    add_library(bsios_sdl STATIC
        ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
        ${IMGUI_DIR}/backends/imgui_impl_sdlrenderer2.cpp
        frameworks/MediaClean/src/sdl_audio.cpp
    )
    target_include_directories(bsios_sdl SYSTEM PUBLIC ${IMGUI_DIR}/backends ${SDL2_INCLUDE_DIRS})
    target_link_libraries(bsios_sdl PUBLIC imgui bsios_media ${BSIOS_SDL2})

    add_executable(bsios_sim compositor/src/sim_main.cpp)
    target_link_libraries(bsios_sim PRIVATE bsios_system_ui bsios_sdl)

    # Every Applications/<Name>.bsapp/src holding C or C++ becomes a plugin.
    file(GLOB bundles CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Applications/*.bsapp")
    foreach(bundle ${bundles})
        file(GLOB plugin_sources CONFIGURE_DEPENDS "${bundle}/src/*.cpp" "${bundle}/src/*.c")
        if(NOT plugin_sources)
            continue()
        endif()
        get_filename_component(name "${bundle}" NAME_WE)
        set(target bsapp_${name})
        add_library(${target} MODULE ${plugin_sources})
        target_include_directories(${target} PRIVATE frameworks/FoundationClean/include sdk/include)
        target_link_libraries(${target} PRIVATE imgui)
        set_target_properties(${target} PROPERTIES
            OUTPUT_NAME ${name}
            PREFIX ""
            SUFFIX ${CMAKE_SHARED_LIBRARY_SUFFIX}
            LIBRARY_OUTPUT_DIRECTORY "${bundle}"
        )
        add_dependencies(bsios_sim ${target})
    endforeach()
endif()

# ---- Tests

if(BSIOS_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    add_executable(bsios_tests
        tests/test_main.cpp
        tests/test_abi.cpp
        tests/test_foundation.cpp
        tests/test_media.cpp
        tests/test_net.cpp
        tests/test_watch_link.cpp
        tests/test_shell.cpp
        tests/test_apps.cpp
        tests/test_system_ui.cpp
    )
    target_include_directories(bsios_tests PRIVATE tests sdk/include Applications/Calculator.bsapp/src)
    target_link_libraries(bsios_tests PRIVATE bsios_system_ui)
    add_test(NAME unit COMMAND bsios_tests)
    if(BSIOS_BUILD_SIMULATOR)
        add_test(NAME screen_tour COMMAND bsios_sim --headless WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
endif()
