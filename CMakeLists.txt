cmake_minimum_required(VERSION 3.20)
project(PowerDromeRecomp VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PD_BUILD_LAUNCHER "Build standalone native C++20 GUI Launcher (PowerDromeRecomp_Launcher)" ON)
option(PD_FORCE_FETCH_SDL2 "Always fetch and statically link SDL2 instead of using system shared SDL2" OFF)

include(FetchContent)

# --- SDL2 (Cross-platform Window, Input, OpenGL Context, Audio) ---
if(NOT PD_FORCE_FETCH_SDL2)
    find_package(SDL2 QUIET)
endif()
if(NOT SDL2_FOUND)
    message(STATUS "SDL2 not found locally; fetching SDL2 release-2.30.10 via FetchContent...")
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
        SDL2
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        release-2.30.10
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(SDL2)
endif()

# --- stb (Public Domain / MIT PNG/JPG/TGA image load & PNG export) ---
FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        master
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(stb)

find_package(OpenGL REQUIRED)

# --- Optional Standalone Native C++20 GUI Launcher (SDL2 + OpenGL 3.3 + Dear ImGui) ---
# Compiles directly to a small, clean native executable (zero Python, zero PyInstaller!)
if(PD_BUILD_LAUNCHER)
    FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        v1.91.8
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(imgui)

    add_library(pd_imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(pd_imgui PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
    )
    if(TARGET SDL2::SDL2-static)
        target_link_libraries(pd_imgui PUBLIC SDL2::SDL2-static OpenGL::GL)
    elseif(TARGET SDL2::SDL2)
        target_link_libraries(pd_imgui PUBLIC SDL2::SDL2 OpenGL::GL)
    else()
        target_link_libraries(pd_imgui PUBLIC SDL2-static OpenGL::GL)
    endif()

    set(PD_LAUNCHER_SRCS tools/pd_launcher/main.cpp)
    if(WIN32)
        list(APPEND PD_LAUNCHER_SRCS
            tools/pd_launcher/launcher.rc
            tools/pd_launcher/launcher.manifest
        )
    endif()
    add_executable(PowerDromeRecomp_Launcher ${PD_LAUNCHER_SRCS})
    target_include_directories(PowerDromeRecomp_Launcher PRIVATE ${stb_SOURCE_DIR})
    target_link_libraries(PowerDromeRecomp_Launcher PRIVATE pd_imgui OpenGL::GL)
    if(WIN32)
        target_link_libraries(PowerDromeRecomp_Launcher PRIVATE comdlg32 ole32 shell32)
        if(MSVC)
            target_compile_options(PowerDromeRecomp_Launcher PRIVATE /W4 /wd4100 /wd4244 /wd4996)
            target_link_options(PowerDromeRecomp_Launcher PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
        endif()
    elseif(APPLE)
        target_compile_definitions(PowerDromeRecomp_Launcher PRIVATE GL_SILENCE_DEPRECATION)
    endif()

    add_custom_command(TARGET PowerDromeRecomp_Launcher POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:PowerDromeRecomp_Launcher>
            ${CMAKE_SOURCE_DIR}/$<TARGET_FILE_NAME:PowerDromeRecomp_Launcher>
        COMMENT "Staging $<TARGET_FILE_NAME:PowerDromeRecomp_Launcher> to main folder for direct launch"
    )
endif()

add_executable(powerdrome
    src/main.cpp
    src/assets/adf_reader.cpp
    src/assets/lha_reader.cpp
    src/assets/iff_ilbm.cpp
    src/assets/track_loader.cpp
    src/assets/sound_loader.cpp
    src/assets/asset_manager.cpp
    src/game/physics.cpp
    src/game/race_sim.cpp
    src/game/settings.cpp
    src/game/championship.cpp
    src/net/datalink_udp.cpp
    src/ui/menu_system.cpp
    src/render/gl_loader.cpp
    src/render/shader.cpp
    src/render/hud_renderer.cpp
    src/render/renderer.cpp
    src/audio/paula_mixer.cpp
)

target_include_directories(powerdrome PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${stb_SOURCE_DIR}
)

if(TARGET SDL2::SDL2-static)
    target_link_libraries(powerdrome PRIVATE SDL2::SDL2-static)
    if(TARGET SDL2::SDL2main)
        target_link_libraries(powerdrome PRIVATE SDL2::SDL2main)
    endif()
elseif(TARGET SDL2::SDL2)
    target_link_libraries(powerdrome PRIVATE SDL2::SDL2)
    if(TARGET SDL2::SDL2main)
        target_link_libraries(powerdrome PRIVATE SDL2::SDL2main)
    endif()
else()
    target_link_libraries(powerdrome PRIVATE SDL2-static)
endif()

target_link_libraries(powerdrome PRIVATE OpenGL::GL)
if(WIN32)
    target_link_libraries(powerdrome PRIVATE ws2_32)
endif()

if(APPLE)
    target_compile_definitions(powerdrome PRIVATE GL_SILENCE_DEPRECATION)
endif()

if(MSVC)
    target_compile_options(powerdrome PRIVATE /W4 /wd4100 /wd4244 /wd4267 /wd4996)
else()
    target_compile_options(powerdrome PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# Copy shaders next to the built executable AND stage the executable into the repo root
# so users can double-click powerdrome.exe (Windows) or ./powerdrome (macOS/Linux) directly!
add_custom_command(TARGET powerdrome POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders
        $<TARGET_FILE_DIR:powerdrome>/shaders
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:powerdrome>
        ${CMAKE_SOURCE_DIR}/$<TARGET_FILE_NAME:powerdrome>
    COMMENT "Copying shaders and staging $<TARGET_FILE_NAME:powerdrome> to main folder for direct launch"
)

# Clean copyright-free install & CPack release packaging (NEVER bundles OriginalAssets!)
install(TARGETS powerdrome RUNTIME DESTINATION .)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/shaders DESTINATION .)
install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/README.md
    ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
    ${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_LICENSES.md
    DESTINATION .
)

set(CPACK_PACKAGE_NAME "PowerDromeRecomp")
set(CPACK_PACKAGE_VENDOR "PowerDromeRecomp")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Clean-room C++20 / OpenGL 3.3 Powerdrome engine (Bring Your Own .ADF / .LHA)")
set(CPACK_PACKAGE_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(CPACK_PACKAGE_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY TRUE)
if(WIN32 OR APPLE)
    set(CPACK_GENERATOR "ZIP")
else()
    set(CPACK_GENERATOR "TGZ")
endif()
include(CPack)
