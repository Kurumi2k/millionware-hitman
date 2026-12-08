cmake_minimum_required(VERSION 3.20)
project(Hitman2Trainer LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "HITMAN 2 is 64-bit: configure with -A x64")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)

# SOURCE_SUBDIR points nowhere on purpose: we only want the sources, and compile them ourselves.
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.8
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-add)
FetchContent_Declare(minhook
    GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
    GIT_TAG v1.3.3
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-add)
FetchContent_MakeAvailable(imgui minhook)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)

add_library(minhook STATIC
    ${minhook_SOURCE_DIR}/src/buffer.c
    ${minhook_SOURCE_DIR}/src/hook.c
    ${minhook_SOURCE_DIR}/src/trampoline.c
    ${minhook_SOURCE_DIR}/src/hde/hde64.c)
target_include_directories(minhook PUBLIC ${minhook_SOURCE_DIR}/include)

add_library(Hitman2Trainer SHARED
    src/dllmain.cpp
    src/config/config.cpp
    src/core/keybind.cpp
    src/core/log.cpp
    src/features/chams.cpp
    src/features/esp.cpp
    src/features/speedhack.cpp
    src/game/bots.cpp
    src/game/camera.cpp
    src/game/entity.cpp
    src/game/game.cpp
    src/game/instance_finder.cpp
    src/game/meshes.cpp
    src/game/rtti.cpp
    src/game/weapon_dump.cpp
    src/game/weapons.cpp
    src/hooks/draws.cpp
    src/hooks/hook.cpp
    src/hooks/input.cpp
    src/hooks/renderer.cpp
    src/ui/menu.cpp
    src/ui/theme.cpp
    src/ui/watermark.cpp
    src/ui/widgets.cpp)
target_include_directories(Hitman2Trainer PRIVATE src)
target_compile_definitions(Hitman2Trainer PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(Hitman2Trainer PRIVATE /W4 /permissive- /utf-8)
target_link_libraries(Hitman2Trainer PRIVATE imgui minhook d3d11 dxgi winmm gdi32 shell32 dinput8 dxguid d3dcompiler)
