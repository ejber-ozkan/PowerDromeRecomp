# Third-Party Licenses

PowerDromeRecomp uses the following open-source / public-domain libraries and shader algorithms:

## 1. SDL2 (Simple DirectMedia Layer 2.30.10)
- **URL:** https://www.libsdl.org/
- **License:** zlib License
- Used for cross-platform window creation, OpenGL context setup, keyboard/mouse/gamepad input, drag-and-drop (`SDL_DROPFILE`), and audio output.

## 2. Dear ImGui (v1.91.8)
- **URL:** https://github.com/ocornut/imgui
- **License:** MIT License
- **Usage:** Fetched automatically via CMake `FetchContent` for the standalone native C++20 GUI Launcher (`PowerDromeRecomp_Launcher`).

## 3. stb (`stb_image.h`, `stb_image_write.h`)
- **Author:** Sean Barrett
- **URL:** https://github.com/nothings/stb
- **License:** Dual-licensed Public Domain (Unlicense) / MIT License
- Used for loading optional user PNG/TGA/JPG asset overrides and exporting decoded assets to PNG.

## 4. CRT-Lottes Scanline & Shadow-Mask Shader (`shaders/post_crt_lottes.frag`)
- **Author:** Timothy Lottes
- **License:** Public Domain
- Authentic CRT phosphor mask, curvature, and scanline post-processing shader.

## 5. ACES Filmic Tone Mapping (`shaders/post_bloom_aces.frag`)
- **Reference:** Krzysztof Narkowicz (Public Domain analytical ACES Filmic fit)
- Used for HDR bloom tone mapping and FXAA anti-aliasing in Modern HD mode.
