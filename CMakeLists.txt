cmake_minimum_required(VERSION 3.20)
project(PowerDromeRecomp VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# --- SDL2 (Cross-platform Window, Input, OpenGL Context, Audio) ---
find_package(SDL2 QUIET)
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
FetchContent_GetProperties(stb)
if(NOT stb_POPULATED)
    FetchContent_Populate(stb)
endif()

find_package(OpenGL REQUIRED)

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
