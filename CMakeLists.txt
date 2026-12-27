# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(BriansSoftwareIOS VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BSIOS_BUILD_SIMULATOR "Build desktop touch simulator" ON)
option(BSIOS_TARGET_ARM64 "Cross-compile for ARM64 mobile hardware" OFF)

add_library(bsios_hal STATIC
    kernel/src/hal_sim.cpp
)
target_include_directories(bsios_hal PUBLIC kernel/include)

add_library(bsios_compositor STATIC
    compositor/src/shell.cpp
)
target_include_directories(bsios_compositor PUBLIC compositor/include)
target_link_libraries(bsios_compositor PUBLIC bsios_hal)

if(BSIOS_BUILD_SIMULATOR)
    find_package(SDL2 REQUIRED)

    set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/imgui")
    add_library(imgui STATIC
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

    add_executable(bsios_sim compositor/src/sim_main.cpp)
    target_link_libraries(bsios_sim PRIVATE bsios_compositor bsios_hal imgui)
endif()
