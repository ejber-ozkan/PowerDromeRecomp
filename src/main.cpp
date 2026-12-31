#include "assets/asset_manager.hpp"
#include "audio/paula_mixer.hpp"
#include "game/championship.hpp"
#include "game/physics.hpp"
#include "game/race_sim.hpp"
#include "game/settings.hpp"
#include "math3d.hpp"
#include "net/datalink_udp.hpp"
#include "render/gl_loader.hpp"
#include "render/renderer.hpp"
#include "ui/menu_system.hpp"

#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace {

void printUsage() {
    std::printf(
        "PowerDromeRecomp v0.1 (Clean-Room C++20 / OpenGL 3.3 Static Recomp)\n"
        "Usage: powerdrome [options]\n"
        "  --assets <path>         Path to OriginalAssets dir, .adf, .lha, or loose folder (default: OriginalAssets)\n"
        "  --overrides <dir>       Path to user custom PNG/TGA/JPG overrides folder (default: overrides)\n"
        "  --export-assets <dir>   Export all decoded Amiga artwork/BOBs as PNGs + manifest and exit\n"
        "  --track <0..7>          Select initial track (0..6 = Champ0..6, 7 = Pits)\n"
        "  --race                  Skip menus and jump straight into a race\n"
        "  --demo                  Skip menus and start Autopilot Demo\n"
        "  --retro                 Start in Authentic 320x200 16-Color Retro Mode\n"
        "  --shader <0..4>         Initial GLSL post-processing shader preset\n"
        "  --hd-textures           Enable procedural GLSL HD wall/floor/ship/sky textures\n"
        "  --no-hd-textures        Disable procedural HD textures (smooth modern shading)\n"
        "  --orig-menu             Use Authentic Original Amiga Options/TuneUp Menus\n"
        "  --modern-menu           Use Modern Recomp Overlay Menus\n"
        "  --menu <name>           Jump to menu screen (title|main|settings|tuneup|pitstop|scores|datalink)\n"
        "  --screenshot <path>     Render a frame and save PNG screenshot, then exit\n"
        "  --help                  Show this help\n\n"
        "Recomp Hotkeys (F1-F10, zero conflict with Amiga keys):\n"
        "  [F1] HD 3D <-> Retro    [F2] Cycle GLSL Shaders   [F3] Cockpit View      [F4] Artwork Gallery\n"
        "  [F5] Orig/Modern Menus  [F6] Pitch Lock (Y-Lock)  [F7] HD GLSL Textures  [F8] Amiga 4.4kHz Flt\n"
        "  [F9] Weather Storm      [F10] Settings Menu       [R]  Reload Shaders    [M]  Paula Audio\n"
        "Authentic Amiga In-Race Shortcuts:\n"
        "  [E] Engine On/Off   [L-Shift] Afterburners   [R-Shift] Align Down Track   [Z/X/C] Center Field 0..9\n"
        "  [T] Lap Times       [P] Race Positions       [L] Lead Time   [V] Cockpit/Full   [N] Large Mirror\n"
        "  [B] Rescue/RoboPit  [H/Bksp] Relocate Center [U] Wall Beep   [Shift+Q] Quit Session  [Tab] Mouse\n"
        "Authentic RoboPit Keys: [1/3] Eng  [4/6] Wings  [8] Nose  [O] Tune-Up  [*] Inset  [Space] Exit\n"
    );
}

std::string findShaderDir(const char* argv0) {
    if (fs::exists("shaders/track_3d.vert")) return "shaders";
    fs::path exeDir = fs::path(argv0).parent_path();
    if (fs::exists(exeDir / "shaders/track_3d.vert")) return (exeDir / "shaders").string();
    return "shaders";
}

void applyShipTuneUp(pd::PlayerShip& ship, const pd::TrackData& trk, const pd::GameSettings& s) {
    switch (s.fuelGrade) {
        case pd::FuelGrade::NitraMonoPrem:
            ship.maxSpeed = 5280.0f;
            ship.fuelBurnMult = 1.35f;
            break;
        case pd::FuelGrade::EconomySpec:
            ship.maxSpeed = 4500.0f;
            ship.fuelBurnMult = 0.65f;
            break;
        default: // MonoStd
            ship.maxSpeed = 4800.0f;
            ship.fuelBurnMult = 1.0f;
            break;
    }
    ship.filterPenalty = pd::isFilterMatched(trk, s.atmosFilter) ? 0.0f : 0.24f;
    ship.pitchLock = s.pitchLock;
    ship.centeringField = s.centeringField;
}

} // namespace

int main(int argc, char** argv) {
    std::string cliAssetsPath;
    std::string overridesDir = "overrides";
    std::string exportDir;
    std::string screenshotPath;
    std::string startMenu = "title";
    int cliTrack = -1;
    bool cliRetro = false;
    bool cliModern = false;
    bool cliRace = false;
    bool cliDemo = false;
    bool cliForceOnboarding = false;
    int cliHdTextures = -1;
    int cliMenuStyle = -1;
    int cliShader = -1;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") { printUsage(); return 0; }
        else if (arg == "--assets" && i + 1 < argc) cliAssetsPath = argv[++i];
        else if (arg == "--overrides" && i + 1 < argc) overridesDir = argv[++i];
        else if (arg == "--export-assets" && i + 1 < argc) exportDir = argv[++i];
        else if (arg == "--screenshot" && i + 1 < argc) screenshotPath = argv[++i];
        else if (arg == "--menu" && i + 1 < argc) startMenu = argv[++i];
        else if (arg == "--track" && i + 1 < argc) cliTrack = std::clamp(std::atoi(argv[++i]), 0, 7);
        else if (arg == "--shader" && i + 1 < argc) cliShader = std::clamp(std::atoi(argv[++i]), 0, int(pd::PostShaderPreset::Count) - 1);
        else if (arg == "--retro") cliRetro = true;
        else if (arg == "--modern") cliModern = true;
        else if (arg == "--hd-textures") cliHdTextures = 1;
        else if (arg == "--no-hd-textures") cliHdTextures = 0;
        else if (arg == "--orig-menu") cliMenuStyle = int(pd::MenuStyle::OriginalAmiga);
        else if (arg == "--modern-menu") cliMenuStyle = int(pd::MenuStyle::ModernRecomp);
        else if (arg == "--race") cliRace = true;
        else if (arg == "--demo") cliDemo = true;
        else if (arg == "--onboarding") cliForceOnboarding = true;
        else if (!arg.empty() && arg[0] != '-' && cliAssetsPath.empty()) {
            // Support dragging an .adf / .lha / folder directly onto the executable!
            cliAssetsPath = arg;
        }
    }

    // Load persisted Settings, then apply any explicit CLI overrides
    pd::GameSettings settings;
    settings.loadFromFile("powerdrome_settings.cfg");
    if (cliRetro) {
        settings.modernMode = false;
        if (cliShader < 0) settings.postPreset = pd::PostShaderPreset::CrtLottes;
    } else if (cliModern) {
        settings.modernMode = true;
        if (cliShader < 0) settings.postPreset = pd::PostShaderPreset::BloomAcesFxaa;
    }
    if (cliShader >= 0) {
        settings.postPreset = static_cast<pd::PostShaderPreset>(cliShader);
    }
    if (cliHdTextures >= 0) {
        settings.hdTextures = (cliHdTextures != 0);
    }
    if (cliMenuStyle >= 0) {
        settings.menuStyle = static_cast<pd::MenuStyle>(cliMenuStyle);
    }

    // Initialize SDL early so we have OS user-data directory & drag-and-drop onboarding window!
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);

    std::string prefDir;
    if (char* p = SDL_GetPrefPath("PowerDromeRecomp", "PowerDromeRecomp")) {
        prefDir = p;
        SDL_free(p);
    }

    // Try mounting user-supplied .adf / .lha / loose folder from clean priority search list
    pd::AssetManager assets;
    auto tryMountAndValidate = [&](const std::string& candidate) -> bool {
        if (candidate.empty()) return false;
        if (!assets.mount(candidate, overridesDir)) return false;
        auto val = assets.validateMountedAssets();
        if (!val.valid) {
            std::fprintf(stderr, "[AssetManager] %s\n", val.summary.c_str());
            return false;
        }
        return true;
    };

    bool assetsReady = false;
    if (!cliForceOnboarding) {
        fs::path exeParent = fs::path(argv[0]).parent_path();
        std::vector<std::string> searchPaths;
        if (!cliAssetsPath.empty()) {
            searchPaths.push_back(cliAssetsPath);
            if (!exeParent.empty()) searchPaths.push_back((exeParent / cliAssetsPath).string());
        } else {
            if (!settings.assetsPath.empty()) searchPaths.push_back(settings.assetsPath);
            searchPaths.push_back(".");
            searchPaths.push_back("OriginalAssets");
            if (!exeParent.empty()) {
                searchPaths.push_back(exeParent.string());
                searchPaths.push_back((exeParent / "OriginalAssets").string());
                searchPaths.push_back((exeParent.parent_path() / "OriginalAssets").string());
            }
            if (!prefDir.empty()) searchPaths.push_back(prefDir);
        }
        for (const auto& cand : searchPaths) {
            if (tryMountAndValidate(cand)) {
                assetsReady = true;
                break;
            }
        }
    }

    // Headless export mode requires mounted assets immediately
    if (!exportDir.empty()) {
        if (!assetsReady) {
            std::fprintf(stderr, "ERROR: --export-assets requires a valid Powerdrome .adf, .lha, or folder via --assets.\n");
            SDL_Quit();
            return 1;
        }
        int rc = assets.exportAllAssets(exportDir) ? 0 : 1;
        SDL_Quit();
        return rc;
    }

    SDL_GameController* pad = nullptr;
    auto openFirstGamepad = [&]() {
        if (pad) return;
        for (int i = 0; i < SDL_NumJoysticks(); ++i) {
            if (SDL_IsGameController(i)) {
                pad = SDL_GameControllerOpen(i);
                if (pad) {
                    std::printf("[Input] Gamepad connected: %s\n", SDL_GameControllerName(pad));
                    break;
                }
            }
        }
    };
    openFirstGamepad();

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#if defined(__APPLE__)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    int winW = 1280, winH = 720;
    SDL_Window* window = SDL_CreateWindow(
        "PowerDromeRecomp - C++20 / OpenGL 3.3",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        winW, winH,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI
    );
    if (!window) { SDL_Quit(); return 1; }

    SDL_GLContext glCtx = SDL_GL_CreateContext(window);
    if (!glCtx || !pdgl::loadGL()) {
        std::fprintf(stderr, "Failed to initialize OpenGL 3.3 Core!\n");
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_GL_SetSwapInterval(settings.vsync ? 1 : 0);

    pd::Renderer renderer;
    std::string shaderDir = findShaderDir(argv[0]);
    if (!renderer.init(shaderDir, winW, winH)) {
        std::fprintf(stderr, "Renderer init failed!\n");
        SDL_GL_DeleteContext(glCtx);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // BYOA (Bring Your Own Assets) First-Run Onboarding Screen:
    // Shown whenever no user-supplied .ADF / .LHA is found, allowing zero-CLI drag-and-drop!
    if (!assetsReady) {
        pd::TrackData emptyTrack;
        std::vector<pd::ShipRenderInstance> noShips;
        pd::HudTelemetry emptyHud{};
        std::string dropError = cliAssetsPath.empty() ? "" : assets.lastError();
        float onboardTime = 0.0f;
        int onboardFrames = 0;
        uint64_t prevT = SDL_GetPerformanceCounter();
        const double freq = double(SDL_GetPerformanceFrequency());

        while (!assetsReady) {
            uint64_t nowT = SDL_GetPerformanceCounter();
            onboardTime += float(std::min(double(nowT - prevT) / freq, 0.1));
            prevT = nowT;
            ++onboardFrames;

            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT || (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE)) {
                    renderer.shutdown();
                    SDL_GL_DeleteContext(glCtx);
                    SDL_DestroyWindow(window);
                    SDL_Quit();
                    return 0;
                } else if (ev.type == SDL_DROPFILE && ev.drop.file) {
                    std::string dropped = ev.drop.file;
                    SDL_free(ev.drop.file);
                    if (tryMountAndValidate(dropped)) {
                        settings.assetsPath = assets.mountedSourcePath();
                        settings.saveToFile("powerdrome_settings.cfg");
                        assetsReady = true;
                    } else {
                        dropError = assets.lastError().empty()
                            ? "INVALID POWERDROME ARCHIVE (EXPECTED .ADF OR .LHA)"
                            : assets.lastError();
                    }
                }
            }

            auto drawOnboarding = [&](pd::HudRenderer& hr) {
                hr.beginBatch();
                hr.pushRect(0, 0, 320, 200, 0.03f, 0.05f, 0.10f, 1.0f);
                hr.pushRect(12, 10, 296, 180, 0.06f, 0.09f, 0.17f, 0.96f);
                hr.pushRect(12, 10, 296, 2, 0.12f, 0.86f, 1.0f, 1.0f);
                hr.pushRect(12, 188, 296, 2, 0.12f, 0.86f, 1.0f, 1.0f);

                hr.pushText(44, 18, 1.6f, "POWERDROME RECOMP", 0.20f, 0.92f, 1.0f, 1.0f);
                hr.pushText(40, 38, 1.0f, "BRING YOUR OWN AMIGA ASSETS", 1.0f, 0.86f, 0.25f, 1.0f);
                hr.pushText(26, 51, 1.0f, "NO COPYRIGHTED FILES INCLUDED", 0.78f, 0.85f, 0.94f, 1.0f);

                // Animated drag-and-drop target zone
                float pulse = 0.65f + 0.35f * std::sin(onboardTime * 3.5f);
                hr.pushRect(22, 66, 276, 52, 0.04f, 0.12f, 0.22f, 0.95f);
                hr.pushRect(22, 66, 276, 2.0f, 0.15f, 0.95f * pulse, 0.85f * pulse, 1.0f);
                hr.pushRect(22, 116, 276, 2.0f, 0.15f, 0.95f * pulse, 0.85f * pulse, 1.0f);
                hr.pushRect(22, 66, 2.0f, 52, 0.15f, 0.95f * pulse, 0.85f * pulse, 1.0f);
                hr.pushRect(296, 66, 2.0f, 52, 0.15f, 0.95f * pulse, 0.85f * pulse, 1.0f);

                hr.pushText(38, 78, 1.0f, "DRAG AND DROP YOUR .ADF OR", 0.35f, 1.0f, 0.65f, 1.0f);
                hr.pushText(48, 90, 1.0f, ".LHA FILE ONTO THIS WINDOW", 0.35f, 1.0f, 0.65f, 1.0f);
                hr.pushText(36, 104, 1.0f, "ADF - WHDLOAD LHA - HD DIR", 0.80f, 0.90f, 0.98f, 1.0f);

                if (!dropError.empty()) {
                    std::string errUpper = dropError;
                    for (char& c : errUpper) c = char(std::toupper(static_cast<unsigned char>(c)));
                    if (errUpper.size() > 38) errUpper = errUpper.substr(0, 38);
                    hr.pushRect(22, 125, 276, 15, 0.32f, 0.06f, 0.06f, 0.95f);
                    hr.pushText(28, 129, 1.0f, errUpper, 1.0f, 0.45f, 0.45f, 1.0f);
                } else {
                    hr.pushText(26, 126, 1.0f, "OR COPY YOUR .ADF/.LHA NEXT", 0.76f, 0.84f, 0.94f, 1.0f);
                    hr.pushText(26, 139, 1.0f, "TO THE EXE OR USE --ASSETS", 0.76f, 0.84f, 0.94f, 1.0f);
                }

                hr.pushText(26, 157, 1.0f, "ASSET PATH SAVES ON DROP", 0.56f, 0.78f, 0.92f, 1.0f);
                hr.pushText(26, 172, 1.0f, "PRESS ESC TO QUIT", 0.68f, 0.74f, 0.84f, 1.0f);
                hr.endBatch();
            };

            SDL_GL_GetDrawableSize(window, &winW, &winH);
            renderer.resize(winW, winH);
            pd::RenderSettings rs = settings.toRenderSettings();
            rs.showCockpit = false;
            renderer.renderFrame(emptyTrack, {0,0,0}, {0,0,-1}, {0,1,0}, noShips, emptyHud,
                                 onboardTime, 0.0f, 0.0f, rs, 0, drawOnboarding);

            if (!screenshotPath.empty() && onboardFrames >= 3) {
                if (renderer.saveBackbufferPNG(screenshotPath)) {
                    std::printf("[PowerDromeRecomp] Saved onboarding screenshot: %s\n", screenshotPath.c_str());
                }
                renderer.shutdown();
                SDL_GL_DeleteContext(glCtx);
                SDL_DestroyWindow(window);
                SDL_Quit();
                return 0;
            }
            SDL_GL_SwapWindow(window);
        }
    }

    auto valReport = assets.validateMountedAssets();
    std::printf("[PowerDromeRecomp] Mounted: %s\n", assets.mountedDescription().c_str());
    std::printf("[PowerDromeRecomp] Verified: %s\n", valReport.summary.c_str());
    if (settings.assetsPath != assets.mountedSourcePath() && !assets.mountedSourcePath().empty()) {
        settings.assetsPath = assets.mountedSourcePath();
    }

    // Load cockpit & Amiga palette
    pd::ImageRGBA cockpitImg;
    bool cockpitOverride = false;
    std::vector<pd::ColorRGB> gamePalette;
    if (assets.loadImage("PDArtwork/COCKPIT", cockpitImg, &cockpitOverride)) {
        gamePalette = cockpitImg.palette;
    }
    if (gamePalette.empty()) {
        std::vector<uint8_t> rawCockpit;
        pd::ImageRGBA origCockpit;
        if (assets.readRawFile("PDArtwork/COCKPIT", rawCockpit) &&
            pd::decodeIffIlbm(rawCockpit.data(), rawCockpit.size(), origCockpit)) {
            gamePalette = origCockpit.palette;
        }
    }

    // Load all 8 tracks + .Msh moving gate animations for Champ2/3/4
    std::vector<pd::TrackData> tracks(8);
    std::vector<pd::MeshAnimator> meshAnims(8);
    for (int t = 0; t < 8; ++t) {
        assets.loadTrack(t, tracks[t]);
        if (t >= 2 && t <= 4) {
            pd::MeshData msh;
            if (assets.loadMesh(t, msh)) {
                meshAnims[t].loadFromMesh(msh);
            }
        }
    }
    std::vector<pd::TrackData> liveTracks = tracks; // mutable copy for animated .Msh gates!

    // Load High Scores (prefer saved local highscores_local.tab, fallback to original highscores.tab)
    pd::HighScoreTable highScores;
    if (!highScores.loadFromFile("highscores_local.tab")) {
        std::vector<uint8_t> hsRaw;
        if (assets.readRawFile("PDData/highscores.tab", hsRaw)) {
            highScores.loadFromBytes(hsRaw);
        }
    }

    pd::SoundBank origSoundBank;
    pd::SoundBank hdSoundBank;
    int hdSfxOverrideCount = 0;
    assets.loadSoundBank(origSoundBank, false);
    assets.loadSoundBank(hdSoundBank, true, &hdSfxOverrideCount);
    auto activeBank = [&]() -> const pd::SoundBank& {
        return (settings.hdSfxPack && hdSfxOverrideCount > 0) ? hdSoundBank : origSoundBank;
    };
    std::printf("[Audio] Loaded %d authentic Amiga samples (Sounds=%zu, Sounds2=%zu, Sounds3=%zu, Cheer=%s, Thunder=%s, TitleMusic=%s, HD Overrides=%d)\n",
                origSoundBank.countValidSamples(), origSoundBank.sounds.size(), origSoundBank.sounds2.size(), origSoundBank.sounds3.size(),
                origSoundBank.getCheer() ? "OK" : "NO", origSoundBank.getThunder() ? "OK" : "NO",
                origSoundBank.titleMusic.valid ? "OK" : "NO", hdSfxOverrideCount);

    if (!cockpitImg.rgba.empty()) {
        renderer.setCockpitTexture(cockpitImg, cockpitOverride);
    }
    // Load original Amiga BOB sprites (JOY0-4 joystick, STARTLT0-7 lights, DAMG0-56, FLAG1-3, LTNGLT/RT)
    {
        std::vector<pd::ImageRGBA> boblibSprites;
        if (assets.loadBobLib("PDArtwork/boblib", boblibSprites)) {
            renderer.setCockpitBobSprites(boblibSprites, cockpitImg.palette);
        }
    }

    // Load RoboPit BOB sprites (PDBobs/TopRacer0 + PDBobs/Inset) for animated Pit Bay!
    {
        pd::ImageRGBA topRacerImg, insetImg;
        assets.loadImage("PDBobs/TopRacer0", topRacerImg);
        assets.loadImage("PDBobs/Inset", insetImg);
        renderer.setPitBobSprites(topRacerImg, insetImg);
    }

    // Load all original Amiga menu/screen artwork textures (with automatic custom PNG overrides!)
    // Crop 320x256 PAL screens to their authentic 320x200 active viewport so Options buttons align 1:1!
    std::unordered_map<std::string, GLuint> artTextures;
    std::vector<std::pair<std::string, GLuint>> galleryList;
    galleryList.push_back({"Live View", 0});
    for (const char* art : {"PDArtwork/LoadScrn32", "PDArtwork/Options", "PDArtwork/TuneUp",
                            "PDArtwork/PitBack", "PDArtwork/Mirror", "PDArtwork/TVBack", "PDArtwork/FIRST"}) {
        pd::ImageRGBA img;
        bool isOv = false;
        if (assets.loadImage(art, img, &isOv)) {
            if (!isOv && img.width == 320 && img.height == 256) {
                img.height = 200;
                img.rgba.resize(size_t(320) * 200 * 4);
                if (!img.indexed.empty()) img.indexed.resize(size_t(320) * 200);
            }
            GLuint tex = renderer.uploadTextureRGBA(img, isOv);
            artTextures[art] = tex;
            galleryList.push_back({std::string(art) + (isOv ? " [CUSTOM]" : ""), tex});
        }
    }
    int galleryIdx = 0;

    // 4-Channel Amiga Paula Hardware Audio Mixer (exact PD 68000 banks, channels, periods & triggers!)
    pd::PaulaMixer mixer;
    bool audioReady = mixer.init(44100);
    mixer.setAmigaFilter(settings.amigaFilter);
    uint32_t sfxRng = 0x19890801u;
    auto nextSfxRand = [&](uint32_t mod) -> uint32_t {
        sfxRng = sfxRng * 1664525u + 1013904223u;
        return (mod > 0) ? ((sfxRng >> 8) % mod) : 0u;
    };
    auto audioActive = [&]() -> bool {
        return audioReady && settings.audioEnabled && screenshotPath.empty() && !activeBank().empty();
    };
    auto playMenuBeep = [&](int btnIdx, int vol64 = 50) {
        if (!audioActive()) return;
        if (const auto* s = activeBank().getSound(12)) {
            // Authentic PD 0x13038 / 0x132fe: period = 0x1bc - btnIdx * 16!
            uint32_t per = uint32_t(std::clamp(0x1BC - (btnIdx % 12) * 16, 0x10E, 0x220));
            mixer.playSampleAtPeriod(3, *s, false, vol64, per);
        }
    };
    auto playMfdChime = [&]() {
        if (!audioActive()) return;
        // Authentic PD 0xe08e: Sounds[12] at period 0x10e (13.1 kHz), vol 54
        if (const auto* s = activeBank().getSound(12)) {
            mixer.playSampleAtPeriod(3, *s, false, 54, 0x10Eu);
        }
    };
    auto playRandomExplosion = [&]() {
        if (!audioActive()) return;
        // Authentic PD 0xe0e2: 3-way random explosion (Sounds[7], Sounds2[1], Sounds2[2]) on Ch 3 vol 63!
        uint32_t r = nextSfxRand(3);
        const pd::PaulaSample* s = nullptr;
        if (r == 1)      s = activeBank().getSound2(1);
        else if (r == 2) s = activeBank().getSound2(2);
        if (!s) s = activeBank().getSound(7);
        if (s) mixer.playSampleAtPeriod(3, *s, false, 63, s->period);
    };
    auto playRoboPitRepairSfx = [&](bool isEngineOrNose) {
        if (!audioActive()) return;
        // Authentic PD 0x1481e..0x15014: servo arm whir (Sounds[9] or [11]) + clamp (Sounds[5]) + repair hiss (Sounds[10])
        if (const auto* servo = activeBank().getSound(isEngineOrNose ? 11 : 9)) {
            mixer.startPitchRampUp(0x04, *servo, 42, isEngineOrNose ? 275u : 326u, 0x30CCu);
        }
        if (const auto* clamp = activeBank().getSound(5)) {
            mixer.playSampleAtPeriod(0, *clamp, false, 58, clamp->period);
        }
        if (const auto* repair = activeBank().getSound(10)) {
            mixer.playSampleAtPeriod(3, *repair, false, 60, repair->period);
        }
    };

    pd::ChampionshipState champ;
    pd::DatalinkUdp datalink;
    pd::RaceSim race;
    pd::MenuSystem menus;

    int curTrack = (cliTrack >= 0) ? cliTrack : 1;
    menus.setSelectedTrack(curTrack);

    bool autopilot = cliDemo;
    bool recordedResultForRace = false;
    // Authentic PD session state machine ($00be/$00c0/$00e0 in original 68k PD binary):
    //   Practice   -> starts in RoboPit ("PRACTICE SESSION STARTED") -> Pits.Trk -> open track (Shift+Q ends)
    //   Qualifying -> Race/Championship starts in RoboPit ("QUALIFYING SESSION STARTED") -> O=TuneUp ->
    //                 Space -> Pits.Trk -> solo qualifying lap (or Shift+Q) -> Grid Race ("STAND BY FOR START")!
    //   Race       -> 5-ship staggered Grid Start (1st..5th from Qualifying!) + mid-race RoboPit ("PIT STOP")!
    enum class SessionMode { Practice, Qualifying, Race };
    SessionMode sessionMode = SessionMode::Race;
    bool sessionStartedOnce = false; // Mirrors $00e0(a6) in PD!
    bool inPitExitTunnel = false;
    int  pitReturnTrack = curTrack;

    // Animated RoboPit state machine (Entering -> Servicing -> Exiting -> 3D Pits.Trk -> Main Track!)
    enum class PitPhase { Entering, Servicing, Exiting };
    PitPhase pitPhase = PitPhase::Servicing;
    pd::PitRenderState pitState{};
    float pitActionTimer = 0.0f;

    // Timed Cockpit MFD alert state (T=Lap Times, P=Positions, L=Lead Time, Z/X/C=Center Field, E=Engine)
    std::array<std::string, 3> mfdLines{};
    float mfdTimer = 0.0f;
    float wallBeepCooldown = 0.0f;
    float overheatBeepCooldown = 0.0f;
    float pitServoStopTimer = 0.0f;
    float engineStartDelayTimer = 0.0f;
    bool  padHumRunning = false;
    bool  enginesLoopRunning = false;
    auto showMfdAlert = [&](const std::string& l1, const std::string& l2 = "", const std::string& l3 = "", float sec = 2.6f) {
        mfdLines = {l1, l2, l3};
        mfdTimer = sec;
    };

    auto startTwinEngineLoops = [&](bool playStarter) {
        if (!audioActive()) return;
        mixer.stopTitleMusic();
        padHumRunning = false;
        const auto& sb = activeBank();
        if (playStarter) {
            // Authentic PD 0xc4ee / 0x13f26: Sounds[2] Starter whine on Ch 3 (vol 63) before twin engine loops!
            if (const auto* starter = sb.getSound(2)) {
                mixer.playSampleAtPeriod(3, *starter, false, 63, starter->period);
            }
        }
        // Authentic PD 0xc544 / 0xc574: Twin phase-offset stereo engine loops Sounds[0] (Ch0) + Sounds[1] (Ch1)
        // Plus Ch 2 armed with Sounds[0] at vol 0 for live Rival 3D Doppler flybys (0xbe60..0xbec0)!
        if (!race.player().engineLFailed) {
            if (const auto* e0 = sb.getSound(0)) mixer.playSampleAtPeriod(0, *e0, true, 40, e0->period);
        } else {
            mixer.stopChannel(0);
        }
        if (!race.player().engineRFailed) {
            if (const auto* e1 = sb.getSound(1)) mixer.playSampleAtPeriod(1, *e1, true, 40, e1->period);
        } else {
            mixer.stopChannel(1);
        }
        if (const auto* eRival = sb.getSound(0)) {
            mixer.playSampleAtPeriod(2, *eRival, true, 0, 308);
        }
        enginesLoopRunning = true;
    };

    auto syncAudioEngine = [&]() {
        // When using HD ElevenLabs SFX pack, bypass the 4.4kHz lo-fi filter unless user explicitly toggles it on original!
        bool effectiveFilter = settings.amigaFilter && !(settings.hdSfxPack && hdSfxOverrideCount > 0);
        mixer.setAmigaFilter(effectiveFilter);
        if (!audioActive()) {
            mixer.stopAll();
            padHumRunning = false;
            enginesLoopRunning = false;
            return;
        }
        const auto& sb = activeBank();
        const auto st = menus.state();
        if (st == pd::ScreenState::Title) {
            padHumRunning = false;
            enginesLoopRunning = false;
            if (!mixer.isTitleMusicPlaying() && sb.titleMusic.valid) {
                mixer.startTitleMusic(sb);
            }
            return;
        }
        if (mixer.isTitleMusicPlaying()) {
            mixer.stopTitleMusic();
        }
        if (st == pd::ScreenState::Racing) {
            if (!autopilot && race.phase() == pd::RacePhase::Countdown) {
                // Authentic PD 0xc380 / 0xc3c4: Stereo Anti-Grav Pad hum (Sounds[15] Pad.l Ch0 + Sounds[16] Pad.r Ch1)
                if (!padHumRunning) {
                    enginesLoopRunning = false;
                    if (const auto* padL = sb.getSound(15)) mixer.startPitchRampUp(0x01, *padL, 52, padL->period, 0x3A9Du);
                    if (const auto* padR = sb.getSound(16)) mixer.startPitchRampUp(0x02, *padR, 52, padR->period, 0x3A9Du);
                    if (const auto* eRival = sb.getSound(0)) mixer.playSampleAtPeriod(2, *eRival, true, 0, 308);
                    padHumRunning = true;
                }
            } else if (race.player().engineOn && !(race.player().engineLFailed && race.player().engineRFailed)) {
                if (!enginesLoopRunning) {
                    startTwinEngineLoops(false);
                }
            } else {
                enginesLoopRunning = false;
                padHumRunning = false;
                mixer.stopChannel(0);
                mixer.stopChannel(1);
                mixer.stopChannel(2);
            }
        } else if (st == pd::ScreenState::Results) {
            enginesLoopRunning = false;
            padHumRunning = false;
            // Cheer victory stereo sequence is triggered explicitly on finish; leave it playing!
        } else {
            enginesLoopRunning = false;
            padHumRunning = false;
            mixer.stopChannel(0);
            mixer.stopChannel(1);
            mixer.stopChannel(2);
        }
    };

    auto enterRoboPit = [&](bool firstSessionEntry) {
        pitReturnTrack = (curTrack == 7) ? pitReturnTrack : curTrack;
        inPitExitTunnel = false;
        pitPhase = screenshotPath.empty() ? PitPhase::Entering : PitPhase::Servicing;
        pitState.active = true;
        pitState.shipY = (pitPhase == PitPhase::Entering) ? 196.0f : 48.0f;
        pitState.showInset = true;
        pitState.pitTimerSec = 0.0f;
        pitActionTimer = 2.4f; // Hold authentic session banner cleanly on entry!
        if (firstSessionEntry && !sessionStartedOnce) {
            sessionStartedOnce = true;
            if (sessionMode == SessionMode::Practice) {
                pitState.line1 = "PRACTICE";
                pitState.line2 = "SESSION";
                pitState.line3 = "STARTED";
            } else if (sessionMode == SessionMode::Qualifying) {
                pitState.line1 = "QUALIFYING";
                pitState.line2 = "SESSION";
                pitState.line3 = "STARTED";
            } else {
                pitState.line1 = "PIT STOP";
                pitState.line2 = "TIME 00:00";
                pitState.line3 = "AUTO-FUEL";
            }
        } else {
            pitState.line1 = "PIT STOP";
            pitState.line2 = "TIME 00:00";
            pitState.line3 = "AUTO-FUEL";
        }
        menus.setState(pd::ScreenState::PitStop);
        SDL_SetRelativeMouseMode(SDL_FALSE);
        syncAudioEngine();
        if (audioActive()) {
            // Authentic PD 0x1481e: RoboPit dock servo whir + clamp as ship glides into bay!
            if (const auto* servo = activeBank().getSound(9)) mixer.startPitchRampUp(0x04, *servo, 38, servo->period, 0x35B0u);
            pitServoStopTimer = 0.85f;
        }
    };

    auto launchGridRace = [&](int trackIdx, bool isDemo, int gridPos) {
        curTrack = std::clamp(trackIdx, 0, 7);
        if (curTrack < 7) pitReturnTrack = curTrack;
        inPitExitTunnel = false;
        sessionMode = SessionMode::Race;
        sessionStartedOnce = true;
        pitState.active = false;
        menus.setSelectedTrack(curTrack);
        liveTracks[curTrack] = tracks[curTrack];
        renderer.uploadTrack(liveTracks[curTrack], gamePalette);
        race.startRace(liveTracks[curTrack], settings.defaultLaps, gridPos);
        applyShipTuneUp(race.player(), liveTracks[curTrack], settings);
        autopilot = isDemo;
        recordedResultForRace = false;
        menus.setState(pd::ScreenState::Racing);
        if (!isDemo && gridPos >= 1 && gridPos <= 5) {
            showMfdAlert("QUALIFIED", "GRID POS " + std::to_string(gridPos), "STAND BY!", 2.4f);
        }
        SDL_SetRelativeMouseMode((!isDemo && settings.controlMode == pd::ControlMode::MouseKeyboard) ? SDL_TRUE : SDL_FALSE);
        syncAudioEngine();
    };

    auto launchQualifyingInPits = [&](int trackIdx) {
        curTrack = std::clamp(trackIdx, 0, 6);
        pitReturnTrack = curTrack;
        menus.setSelectedTrack(curTrack);
        liveTracks[curTrack] = tracks[curTrack];
        sessionMode = SessionMode::Qualifying;
        sessionStartedOnce = false;
        autopilot = false;
        recordedResultForRace = false;
        race.startSoloSession(liveTracks[curTrack], 1); // 1 timed qualifying lap (or Shift+Q to grid!)
        applyShipTuneUp(race.player(), liveTracks[curTrack], settings);
        enterRoboPit(true);
    };

    auto launchPitExitTunnel = [&]() {
        pitState.active = false;
        inPitExitTunnel = true;
        curTrack = 7; // Pits.Trk 3D exit tunnel!
        liveTracks[7] = tracks[7];
        renderer.uploadTrack(liveTracks[7], gamePalette);
        float savedFuel = race.player().fuel;
        auto savedDmg = race.player().damage;
        int savedLap = race.player().lap;
        int savedTotalLaps = race.player().totalLaps;
        race.player().resetOnTrack(liveTracks[7], 1, 0.0f);
        applyShipTuneUp(race.player(), liveTracks[7], settings);
        race.player().fuel = savedFuel;
        race.player().damage = savedDmg;
        race.player().lap = savedLap;
        race.player().totalLaps = savedTotalLaps;
        race.player().speed = 1100.0f;
        autopilot = false;
        menus.setState(pd::ScreenState::Racing);
        showMfdAlert("LEAVING PITS", "EXIT TUNNEL", (sessionMode == SessionMode::Qualifying ? "QUALIFYING" : "TO TRACK"));
        SDL_SetRelativeMouseMode((settings.controlMode == pd::ControlMode::MouseKeyboard) ? SDL_TRUE : SDL_FALSE);
        // Authentic PD 0x13f26 -> 0x13f9a: Starter whine + stereo twin engine ignition leaving RoboPit!
        enginesLoopRunning = false;
        startTwinEngineLoops(true);
    };

    auto launchRace = [&](int trackIdx, bool isDemo) {
        launchGridRace(trackIdx, isDemo, 5);
    };

    // Initial screen from CLI
    renderer.uploadTrack(liveTracks[curTrack], gamePalette);
    race.startRace(liveTracks[curTrack], settings.defaultLaps);
    applyShipTuneUp(race.player(), liveTracks[curTrack], settings);

    if (cliRace || cliDemo) {
        launchRace(curTrack, cliDemo);
    } else if (startMenu == "main") {
        menus.setState(pd::ScreenState::MainMenu);
    } else if (startMenu == "settings") {
        menus.openSettings(pd::ScreenState::MainMenu);
    } else if (startMenu == "tuneup") {
        menus.openTuneUp(pd::ScreenState::MainMenu);
    } else if (startMenu == "pitstop") {
        sessionMode = SessionMode::Practice;
        sessionStartedOnce = false;
        enterRoboPit(true);
    } else if (startMenu == "qualifying") {
        launchQualifyingInPits(curTrack);
    } else if (startMenu == "scores") {
        menus.setState(pd::ScreenState::HighScores);
    } else if (startMenu == "datalink") {
        menus.setState(pd::ScreenState::Datalink);
    } else {
        menus.setState(pd::ScreenState::Title);
    }
    syncAudioEngine();

    constexpr double kFixedDt = 1.0 / 50.0;
    double accumulator = 0.0;
    uint64_t prevCounter = SDL_GetPerformanceCounter();
    const double perfFreq = double(SDL_GetPerformanceFrequency());

    float mouseSteerAccumX = 0.0f, mouseSteerAccumY = 0.0f;
    float prevDemoT = 0.0f, currDemoT = 0.0f;
    float lightningFlash = 0.0f;
    float stormTimer = 2.5f;
    float totalTime = 0.0f;
    float stickNavCooldown = 0.0f;
    int fpsFrames = 0;
    double fpsTimer = 0.0;
    int displayedFps = 0;

    // Automated self-test mode for verifying steering (left/right/straight) & demo banking!
    if (!screenshotPath.empty() && menus.state() == pd::ScreenState::Racing) {
        pd::PilotInput autoIn{};
        autoIn.throttle = 1.0f;
        int warmupSteps = (startMenu == "countdown") ? 15 : 165;
        for (int step = 0; step < warmupSteps; ++step) {
            if (startMenu == "steer_left") {
                autoIn.steerX = (step > 142) ? -0.75f : 0.0f;
            } else if (startMenu == "steer_right") {
                autoIn.steerX = (step > 142) ? +0.75f : 0.0f;
            } else {
                pd::TrackFrameSample tf;
                pd::evalTrackFrame(liveTracks[curTrack], race.player().segT + 3.0f, tf);
                pd::Vec3 toTarget = pd::normalize(tf.hoverCenter - race.player().pos);
                float desiredYaw = std::atan2(toTarget.x, toTarget.z);
                float errYaw = std::atan2(std::sin(desiredYaw - race.player().yaw), std::cos(desiredYaw - race.player().yaw));
                autoIn.steerX = std::clamp(-errYaw * 2.2f, -1.0f, 1.0f);
            }
            race.stepFixed(liveTracks[curTrack], autoIn, float(kFixedDt), settings.stormEnabled, float(step) * float(kFixedDt));
        }
        pd::Vec3 cp, cf, cu;
        race.player().getInterpolatedPose(1.0f, cp, cf, cu);
        pd::TrackFrameSample tfEnd;
        pd::evalTrackFrame(liveTracks[curTrack], race.player().segT, tfEnd);
        float lat = pd::dot(cp - tfEnd.floorCenter, tfEnd.right);
        float bankDotRight = pd::dot(cu, tfEnd.right);
        std::printf("[ControlVerify:%s] segT=%.2f speed=%.1f lateral=%.1f (R+) fwd=(%.2f,%.2f,%.2f) upDotRight=%.3f (R+ bank)\n",
                    startMenu.c_str(), race.player().segT, race.player().speed, lat, cf.x, cf.y, cf.z, bankDotRight);
    }

    printUsage();

    std::vector<pd::ShipRenderInstance> shipInstances;
    bool running = true;
    while (running) {
        uint64_t now = SDL_GetPerformanceCounter();
        double frameDt = std::min(double(now - prevCounter) / perfFreq, 0.1);
        prevCounter = now;
        totalTime += float(frameDt);
        accumulator += frameDt;
        fpsTimer += frameDt;
        stickNavCooldown = std::max(0.0f, stickNavCooldown - float(frameDt));
        ++fpsFrames;

        pd::MenuInput menuIn{};
        const bool inRace = (menus.state() == pd::ScreenState::Racing);
        const bool inPit  = (menus.state() == pd::ScreenState::PitStop);
        mfdTimer = std::max(0.0f, mfdTimer - float(frameDt));
        wallBeepCooldown = std::max(0.0f, wallBeepCooldown - float(frameDt));
        overheatBeepCooldown = std::max(0.0f, overheatBeepCooldown - float(frameDt));
        if (pitServoStopTimer > 0.0f) {
            pitServoStopTimer -= float(frameDt);
            if (pitServoStopTimer <= 0.0f && audioActive()) {
                mixer.startPitchRampDown(0x04, 0x4C4Bu); // Authentic PD 0x14982 servo wind-down!
            }
        }
        if (engineStartDelayTimer > 0.0f) {
            engineStartDelayTimer -= float(frameDt);
            if (engineStartDelayTimer <= 0.0f && inRace && race.player().engineOn && !enginesLoopRunning) {
                startTwinEngineLoops(false);
            }
        }

        // Update Animated RoboPit Bay (TopRacer0 glide in/out + auto-refuelling + timer!)
        if (inPit) {
            pitState.active = true;
            pitActionTimer = std::max(0.0f, pitActionTimer - float(frameDt));
            if (pitPhase == PitPhase::Entering) {
                pitState.shipY = std::max(48.0f, pitState.shipY - float(frameDt) * 140.0f);
                if (pitState.shipY <= 48.1f) {
                    pitPhase = PitPhase::Servicing;
                    if (audioActive()) {
                        // Authentic PD 0x14b3c: RoboPit mechanical CLAMP on docking!
                        if (const auto* clamp = activeBank().getSound(5)) mixer.playSampleAtPeriod(0, *clamp, false, 60, clamp->period);
                    }
                }
            } else if (pitPhase == PitPhase::Servicing) {
                pitState.pitTimerSec += float(frameDt);
                if (race.player().fuel < 1.0f) {
                    float prevFuel = race.player().fuel;
                    race.player().fuel = std::min(1.0f, race.player().fuel + float(frameDt) * 0.22f);
                    if (prevFuel < 0.99f && race.player().fuel >= 0.99f && audioActive()) {
                        // Authentic PD 0x14ff4: Refuel complete pneumatic hiss (Sounds[10])!
                        if (const auto* ref = activeBank().getSound(10)) mixer.playSampleAtPeriod(3, *ref, false, 56, ref->period);
                    }
                }
                if (pitActionTimer <= 0.0f) {
                    int sec = int(pitState.pitTimerSec);
                    char tb[24];
                    std::snprintf(tb, sizeof(tb), "TIME %02d:%02d", sec / 60, sec % 60);
                    pitState.line1 = (sessionMode == SessionMode::Qualifying) ? "QUALIFYING"
                                   : (sessionMode == SessionMode::Practice)   ? "PRACTICE" : "PIT STOP";
                    pitState.line2 = tb;
                    pitState.line3 = (race.player().fuel < 0.99f) ? "REFUELLING"
                                   : (sessionMode == SessionMode::Qualifying ? "SPC:QUALIFY" : "READY-SPC");
                }
            } else if (pitPhase == PitPhase::Exiting) {
                pitState.shipY -= float(frameDt) * 165.0f;
                pitState.line1 = "LEAVING";
                pitState.line2 = "ROBOPITS";
                pitState.line3 = "GOOD LUCK!";
                if (pitState.shipY < -102.0f) {
                    launchPitExitTunnel();
                }
            }
            pitState.fuel = race.player().fuel;
            pitState.lapsLeft = std::max(0, race.player().totalLaps - race.player().lap + 1);
            pitState.elapsedSec = race.elapsedTimeSec();
            pitState.lapSec = race.currentLapTimeSec();
        } else {
            pitState.active = false;
        }

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            else if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                SDL_GL_GetDrawableSize(window, &winW, &winH);
                renderer.resize(winW, winH);
            } else if (ev.type == SDL_CONTROLLERDEVICEADDED) {
                openFirstGamepad();
            } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED) {
                if (pad && ev.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
                    SDL_GameControllerClose(pad);
                    pad = nullptr;
                    openFirstGamepad();
                }
            } else if (ev.type == SDL_MOUSEMOTION) {
                uint32_t mbtn = SDL_GetMouseState(nullptr, nullptr);
                bool mouseYokeActive = (settings.controlMode == pd::ControlMode::MouseKeyboard) ||
                                       ((mbtn & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0);
                if (inRace && !autopilot && mouseYokeActive) {
                    float sens = 0.0045f * settings.mouseSensitivity;
                    mouseSteerAccumX = std::clamp(mouseSteerAccumX + float(ev.motion.xrel) * sens, -1.0f, 1.0f);
                    mouseSteerAccumY = std::clamp(mouseSteerAccumY - float(ev.motion.yrel) * sens, -1.0f, 1.0f);
                } else if (!inRace) {
                    int lw = 1, lh = 1, vx = 0, vy = 0, vw = 1, vh = 1;
                    SDL_GetWindowSize(window, &lw, &lh);
                    pd::Renderer::computePresentViewport(settings.modernMode, lw, lh, vx, vy, vw, vh);
                    menuIn.mouseX = float(ev.motion.x - vx) / float(std::max(vw, 1)) * 320.0f;
                    menuIn.mouseY = float(ev.motion.y - vy) / float(std::max(vh, 1)) * 200.0f;
                    menuIn.mouseMoved = true;
                }
            } else if (ev.type == SDL_MOUSEBUTTONDOWN && !inRace) {
                int lw = 1, lh = 1, vx = 0, vy = 0, vw = 1, vh = 1;
                SDL_GetWindowSize(window, &lw, &lh);
                pd::Renderer::computePresentViewport(settings.modernMode, lw, lh, vx, vy, vw, vh);
                menuIn.mouseX = float(ev.button.x - vx) / float(std::max(vw, 1)) * 320.0f;
                menuIn.mouseY = float(ev.button.y - vy) / float(std::max(vh, 1)) * 200.0f;
                menuIn.mouseMoved = true;
                if (ev.button.button == SDL_BUTTON_LEFT)  menuIn.mouseClick = true;
                if (ev.button.button == SDL_BUTTON_RIGHT) menuIn.back = true;
            } else if (ev.type == SDL_MOUSEWHEEL && !inRace) {
                if (ev.wheel.y > 0) menuIn.up = true;
                else if (ev.wheel.y < 0) menuIn.down = true;
            } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                auto b = ev.cbutton.button;
                if (inRace) {
                    if (b == SDL_CONTROLLER_BUTTON_START) {
                        menus.setState(pd::ScreenState::Paused);
                        SDL_SetRelativeMouseMode(SDL_FALSE);
                        syncAudioEngine();
                    } else if (b == SDL_CONTROLLER_BUTTON_X) {
                        settings.pitchLock = !settings.pitchLock;
                        race.player().pitchLock = settings.pitchLock;
                    } else if (b == SDL_CONTROLLER_BUTTON_Y) {
                        enterRoboPit(false);
                    } else if (b == SDL_CONTROLLER_BUTTON_LEFTSHOULDER) {
                        settings.modernMode = !settings.modernMode;
                    } else if (b == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) {
                        int nxt = (int(settings.postPreset) + 1) % int(pd::PostShaderPreset::Count);
                        settings.postPreset = static_cast<pd::PostShaderPreset>(nxt);
                    }
                } else if (inPit) {
                    if (b == SDL_CONTROLLER_BUTTON_A || b == SDL_CONTROLLER_BUTTON_START) {
                        if (pitPhase == PitPhase::Servicing) pitPhase = PitPhase::Exiting;
                    } else if (b == SDL_CONTROLLER_BUTTON_X) {
                        race.player().damage = pd::ShipDamage{};
                        race.player().engineTempL = race.player().engineTempR = 0.20f;
                        pitState.line1 = "ALL SYSTEMS"; pitState.line2 = "REPAIRED!"; pitState.line3 = "100% READY";
                        pitActionTimer = 2.0f;
                    } else if (b == SDL_CONTROLLER_BUTTON_Y) {
                        menus.openTuneUp(pd::ScreenState::PitStop);
                    }
                } else {
                    if (b == SDL_CONTROLLER_BUTTON_DPAD_UP)    menuIn.up = true;
                    if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN)  menuIn.down = true;
                    if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT || b == SDL_CONTROLLER_BUTTON_LEFTSHOULDER)  menuIn.left = true;
                    if (b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT || b == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) menuIn.right = true;
                    if (b == SDL_CONTROLLER_BUTTON_A || b == SDL_CONTROLLER_BUTTON_START) menuIn.confirm = true;
                    if (b == SDL_CONTROLLER_BUTTON_B) menuIn.back = true;
                }
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                SDL_Keycode k = ev.key.keysym.sym;
                bool shiftHeld = (ev.key.keysym.mod & KMOD_SHIFT) != 0;
                // Global Recomp Function Hotkeys (F1-F10, zero conflicts with Amiga game keys!)
                if (k == SDLK_F1) {
                    settings.modernMode = !settings.modernMode;
                    settings.saveToFile();
                } else if (k == SDLK_F2) {
                    int nxt = (int(settings.postPreset) + 1) % int(pd::PostShaderPreset::Count);
                    settings.postPreset = static_cast<pd::PostShaderPreset>(nxt);
                    settings.saveToFile();
                } else if (k == SDLK_F3) {
                    settings.showCockpit = !settings.showCockpit;
                    settings.saveToFile();
                } else if (k == SDLK_F4) {
                    galleryIdx = (galleryIdx + 1) % int(galleryList.size());
                } else if (k == SDLK_F5) {
                    settings.menuStyle = (settings.menuStyle == pd::MenuStyle::OriginalAmiga)
                        ? pd::MenuStyle::ModernRecomp : pd::MenuStyle::OriginalAmiga;
                    settings.saveToFile();
                    menus.setStatusBanner(settings.menuStyle == pd::MenuStyle::OriginalAmiga
                        ? "ORIGINAL AMIGA MENUS ACTIVE!" : "MODERN RECOMP MENUS ACTIVE!");
                } else if (k == SDLK_F6) {
                    settings.pitchLock = !settings.pitchLock;
                    race.player().pitchLock = settings.pitchLock;
                    settings.saveToFile();
                    if (inRace) showMfdAlert("PITCH LOCK", settings.pitchLock ? "ENGAGED" : "DISENGAGED");
                } else if (k == SDLK_F7) {
                    settings.hdTextures = !settings.hdTextures;
                    settings.saveToFile();
                    menus.setStatusBanner(settings.hdTextures ? "HD GLSL TEXTURES ON" : "HD GLSL TEXTURES OFF");
                } else if (k == SDLK_F8 || (!inPit && k == SDLK_f)) {
                    settings.amigaFilter = !settings.amigaFilter;
                    settings.saveToFile();
                    mixer.setAmigaFilter(settings.amigaFilter);
                } else if (k == SDLK_F9 || (!inPit && k == SDLK_g)) {
                    settings.stormEnabled = !settings.stormEnabled;
                    if (settings.stormEnabled) lightningFlash = 1.0f;
                    settings.saveToFile();
                    if (inRace && settings.stormEnabled) showMfdAlert("WEATHER", "STORM", "APPROACHING");
                } else if (k == SDLK_F10) {
                    if (menus.state() == pd::ScreenState::Settings) {
                        menuIn.back = true;
                    } else {
                        SDL_SetRelativeMouseMode(SDL_FALSE);
                        menus.openSettings(inRace ? pd::ScreenState::Paused : menus.state());
                        syncAudioEngine();
                    }
                } else if (k == SDLK_r && !inPit) {
                    renderer.reloadShaders();
                    menus.setStatusBanner("GLSL SHADERS HOT-RELOADED!");
                } else if (k == SDLK_m && !inPit) {
                    settings.audioEnabled = !settings.audioEnabled;
                    settings.saveToFile();
                    syncAudioEngine();
                } else if (k == SDLK_TAB) {
                    settings.controlMode = (settings.controlMode == pd::ControlMode::MouseKeyboard)
                        ? pd::ControlMode::KeyboardGamepad : pd::ControlMode::MouseKeyboard;
                    settings.saveToFile();
                    if (inRace && !autopilot) {
                        SDL_SetRelativeMouseMode(settings.controlMode == pd::ControlMode::MouseKeyboard ? SDL_TRUE : SDL_FALSE);
                    }
                } else if (inPit) {
                    // Authentic Amiga RoboPit Keyboard Shortcuts (Manual: 8, 4, 6, 1, 3, *, O, T, P, Space!)
                    if (k == SDLK_8 && !shiftHeld) {
                        race.player().damage.nose = 0.0f;
                        pitState.line1 = "REPLACING"; pitState.line2 = "NOSECONE"; pitState.line3 = "COMPLETE";
                        pitActionTimer = 2.0f;
                        playRoboPitRepairSfx(true);
                        pitServoStopTimer = 0.75f;
                    } else if (k == SDLK_4) {
                        race.player().damage.leftWing = 0.0f;
                        pitState.line1 = "REPLACING"; pitState.line2 = "LEFT WING"; pitState.line3 = "COMPLETE";
                        pitActionTimer = 2.0f;
                        playRoboPitRepairSfx(false);
                        pitServoStopTimer = 0.75f;
                    } else if (k == SDLK_6) {
                        race.player().damage.rightWing = 0.0f;
                        pitState.line1 = "REPLACING"; pitState.line2 = "RIGHT WING"; pitState.line3 = "COMPLETE";
                        pitActionTimer = 2.0f;
                        playRoboPitRepairSfx(false);
                        pitServoStopTimer = 0.75f;
                    } else if (k == SDLK_1) {
                        race.player().damage.engine *= 0.4f;
                        race.player().engineTempL = 0.20f;
                        race.player().engineLFailed = false;
                        pitState.line1 = "REPLACING"; pitState.line2 = "ENGINE 1"; pitState.line3 = "COMPLETE";
                        pitActionTimer = 2.0f;
                        playRoboPitRepairSfx(true);
                        pitServoStopTimer = 0.75f;
                    } else if (k == SDLK_3) {
                        race.player().damage.engine = 0.0f;
                        race.player().engineTempR = 0.20f;
                        race.player().engineRFailed = false;
                        pitState.line1 = "REPLACING"; pitState.line2 = "ENGINE 2"; pitState.line3 = "COMPLETE";
                        pitActionTimer = 2.0f;
                        playRoboPitRepairSfx(true);
                        pitServoStopTimer = 0.75f;
                    } else if (k == SDLK_KP_MULTIPLY || (k == SDLK_8 && shiftHeld) || k == SDLK_k) {
                        pitState.showInset = !pitState.showInset;
                        playMenuBeep(4, 42);
                    } else if (k == SDLK_o) {
                        playMenuBeep(5, 50);
                        menus.openTuneUp(pd::ScreenState::PitStop);
                    } else if (k == SDLK_t) {
                        playMfdChime();
                        char b[24];
                        int bt = int(std::max(0.0f, race.bestLapTimeSec()) * 10.0f);
                        std::snprintf(b, sizeof(b), "%02d:%02d.%d", (bt/600)%100, (bt/10)%60, bt%10);
                        pitState.line1 = "LAP TIMES-"; pitState.line2 = "BEST LAP:"; pitState.line3 = (bt > 0 ? b : "--:--.-");
                        pitActionTimer = 2.6f;
                    } else if (k == SDLK_p) {
                        playMfdChime();
                        if (sessionMode == SessionMode::Qualifying) {
                            int gpos = race.computeQualifyingGridPos(liveTracks[pitReturnTrack]);
                            pitState.line1 = "QUALIFYING-";
                            pitState.line2 = "GRID POS " + std::to_string(gpos);
                            pitState.line3 = "SHFT+Q:GRID";
                        } else {
                            pitState.line1 = "POSITIONS-";
                            pitState.line2 = "RANK " + std::to_string(race.playerRank()) + " / 5";
                            pitState.line3 = "LAP " + std::to_string(race.player().lap);
                        }
                        pitActionTimer = 2.6f;
                    } else if (k == SDLK_q && shiftHeld) {
                        if (sessionMode == SessionMode::Qualifying) {
                            // End Qualifying straight from RoboPit -> Line up on Race Starting Grid!
                            int gpos = race.computeQualifyingGridPos(liveTracks[pitReturnTrack]);
                            launchGridRace(pitReturnTrack, false, gpos);
                        } else {
                            pitState.active = false;
                            menus.setState(pd::ScreenState::MainMenu);
                            syncAudioEngine();
                        }
                    } else if (k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                        if (pitPhase == PitPhase::Entering) {
                            pitState.shipY = 48.0f;
                            pitPhase = PitPhase::Servicing;
                        } else if (pitPhase == PitPhase::Servicing) {
                            pitPhase = PitPhase::Exiting;
                            if (audioActive()) {
                                // Authentic PD 0x14ad2: Mechanical arm RELEASE (Sounds[6]) when leaving bay!
                                if (const auto* rel = activeBank().getSound(6)) mixer.playSampleAtPeriod(0, *rel, false, 60, rel->period);
                            }
                        }
                    } else if (k == SDLK_ESCAPE) {
                        menus.setState(pd::ScreenState::Paused);
                    }
                } else if (inRace) {
                    // Authentic Amiga In-Race Keyboard Shortcuts (verified against 1989 Manual!)
                    if (k == SDLK_ESCAPE) {
                        menus.setState(pd::ScreenState::Paused);
                        SDL_SetRelativeMouseMode(SDL_FALSE);
                        syncAudioEngine();
                    } else if (k == SDLK_q && shiftHeld) {
                        if (sessionMode == SessionMode::Qualifying) {
                            // Authentic PD 0x0c070: END OF QUALIFYING SESSION -> Starting Grid!
                            int gpos = race.computeQualifyingGridPos(liveTracks[pitReturnTrack]);
                            launchGridRace(pitReturnTrack, false, gpos);
                        } else {
                            SDL_SetRelativeMouseMode(SDL_FALSE);
                            menus.setState(pd::ScreenState::MainMenu);
                            syncAudioEngine();
                        }
                    } else if (k == SDLK_e) {
                        // Authentic PD 0xc4ac..0xc5f8: Fuel empty cranks starter only; Turn ON plays Sounds[2] starter then loops; Turn OFF winds down via 0x17a06!
                        if (!race.player().engineOn && race.player().fuel <= 0.001f) {
                            showMfdAlert("FUEL TANKS", "EMPTY!", "STARTER ONLY");
                            if (audioActive()) {
                                if (const auto* st = activeBank().getSound(2)) mixer.playSampleAtPeriod(3, *st, false, 63, st->period);
                            }
                        } else if (!race.player().engineOn && race.player().engineLFailed && race.player().engineRFailed) {
                            showMfdAlert("BOTH ENGINES", "FAILED!", "CALL PIT [B]");
                            if (audioActive()) {
                                if (const auto* st = activeBank().getSound(2)) mixer.playSampleAtPeriod(3, *st, false, 63, st->period);
                            }
                        } else {
                            race.player().engineOn = !race.player().engineOn;
                            showMfdAlert(race.player().engineOn ? "ENGINE ON" : "ENGINE OFF",
                                         race.player().engineOn ? "THRUST READY" : "COASTING");
                            if (race.player().engineOn) {
                                if (audioActive()) {
                                    if (const auto* st = activeBank().getSound(2)) mixer.playSampleAtPeriod(3, *st, false, 63, st->period);
                                    engineStartDelayTimer = 0.55f;
                                    enginesLoopRunning = false;
                                }
                            } else {
                                engineStartDelayTimer = 0.0f;
                                enginesLoopRunning = false;
                                if (audioActive()) {
                                    mixer.startPitchRampDown(0x03, 0x4199u); // Authentic PD 0xc5aa smooth turbine wind-down!
                                }
                            }
                        }
                    } else if (k == SDLK_z) {
                        settings.centeringField = 0;
                        race.player().centeringField = 0;
                        settings.saveToFile();
                        showMfdAlert("CENTERING", "FIELD: OFF");
                    } else if (k == SDLK_x) {
                        settings.centeringField = std::max(0, settings.centeringField - 1);
                        race.player().centeringField = settings.centeringField;
                        settings.saveToFile();
                        showMfdAlert("CENTERING", "FIELD: " + std::to_string(settings.centeringField));
                    } else if (k == SDLK_c) {
                        settings.centeringField = std::min(9, settings.centeringField + 1);
                        race.player().centeringField = settings.centeringField;
                        settings.saveToFile();
                        showMfdAlert("CENTERING", "FIELD: " + std::to_string(settings.centeringField));
                    } else if (k == SDLK_t) {
                        char curB[24], bestB[24];
                        int ct = int(race.currentLapTimeSec() * 10.0f);
                        int bt = int(race.bestLapTimeSec() * 10.0f);
                        std::snprintf(curB, sizeof(curB), "C %02d:%02d.%d", (ct/600)%100, (ct/10)%60, ct%10);
                        std::snprintf(bestB, sizeof(bestB), "B %02d:%02d.%d", (bt/600)%100, (bt/10)%60, bt%10);
                        showMfdAlert("LAP TIMES-", curB, (bt > 0 ? bestB : "B --:--.-"), 3.2f);
                    } else if (k == SDLK_p) {
                        mfdTimer = 0.0f;
                    } else if (k == SDLK_l) {
                        float bestRivalProg = -1e9f;
                        for (const auto& rv : race.rivals()) bestRivalProg = std::max(bestRivalProg, rv.totalProgress);
                        float diffSec = (race.player().segProgress - bestRivalProg) * 0.22f;
                        char lb[24];
                        std::snprintf(lb, sizeof(lb), "%+05.1f SEC", diffSec);
                        showMfdAlert("LEAD TIME-", (diffSec >= 0.0f ? "AHEAD BY" : "BEHIND BY"), lb, 3.0f);
                    } else if (k == SDLK_v) {
                        settings.showCockpit = !settings.showCockpit;
                        settings.saveToFile();
                    } else if (k == SDLK_n) {
                        settings.largeMirrorMode = !settings.largeMirrorMode;
                        settings.saveToFile();
                    } else if (k == SDLK_y) {
                        settings.pitchLock = !settings.pitchLock;
                        race.player().pitchLock = settings.pitchLock;
                        settings.saveToFile();
                        showMfdAlert("PITCH LOCK", settings.pitchLock ? "ENGAGED" : "DISENGAGED");
                    } else if (k == SDLK_u) {
                        settings.wallWarningAudio = !settings.wallWarningAudio;
                        settings.saveToFile();
                        showMfdAlert("WALL WARN", settings.wallWarningAudio ? "AUDIO ON" : "AUDIO OFF");
                    } else if (k == SDLK_b) {
                        enterRoboPit(false);
                    } else if (k == SDLK_h || k == SDLK_BACKSPACE ||
                               (k == SDLK_a && settings.controlMode == pd::ControlMode::MouseKeyboard)) {
                        race.player().relocateToCenter(liveTracks[curTrack]);
                    } else if (k >= SDLK_1 && k <= SDLK_8) {
                        champ.setActive(false);
                        launchRace(int(k - SDLK_1), autopilot);
                    } else if (k == SDLK_SPACE) {
                        autopilot = !autopilot;
                        SDL_SetRelativeMouseMode((!autopilot && settings.controlMode == pd::ControlMode::MouseKeyboard) ? SDL_TRUE : SDL_FALSE);
                    }
                } else {
                    if (k == SDLK_UP || k == SDLK_w)    menuIn.up = true;
                    if (k == SDLK_DOWN || k == SDLK_s)  menuIn.down = true;
                    if (k == SDLK_LEFT || k == SDLK_a)  menuIn.left = true;
                    if (k == SDLK_RIGHT || k == SDLK_d) menuIn.right = true;
                    if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) menuIn.confirm = true;
                    if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE) menuIn.back = true;
                }
            }
        }

        // Gamepad analog stick navigation in menus
        if (!inRace && pad && stickNavCooldown <= 0.0f) {
            float lx = float(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX)) / 32768.0f;
            float ly = float(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY)) / 32768.0f;
            if (ly < -0.55f)      { menuIn.up = true;    stickNavCooldown = 0.20f; }
            else if (ly > 0.55f)  { menuIn.down = true;  stickNavCooldown = 0.20f; }
            else if (lx < -0.55f) { menuIn.left = true;  stickNavCooldown = 0.20f; }
            else if (lx > 0.55f)  { menuIn.right = true; stickNavCooldown = 0.20f; }
        }

        // Update Menu System when not actively racing or in animated RoboPit
        if (!inRace && !inPit) {
            pd::ScreenState prevMenuState = menus.state();
            if (menuIn.confirm || menuIn.mouseClick) {
                playMenuBeep(menus.cursor() + 2, 50);
            } else if (menuIn.back) {
                playMenuBeep(0, 44);
            } else if (menuIn.up || menuIn.down || menuIn.left || menuIn.right) {
                playMenuBeep(menus.cursor() + 5, 26);
            }
            pd::MenuAction act = menus.update(menuIn, float(frameDt), settings, tracks, champ, datalink);
            if (menus.state() != prevMenuState) {
                syncAudioEngine();
            }
            switch (act) {
                case pd::MenuAction::StartChampionship:
                    champ.startNewSeries();
                    // Authentic Amiga Powerdrome: Championship Race starts in RoboPit for Qualifying!
                    launchQualifyingInPits(0);
                    break;
                case pd::MenuAction::StartQuickRace:
                    champ.setActive(false);
                    // Authentic Amiga Powerdrome: Race starts in RoboPit for Qualifying (O=TuneUp, Space=Pits, Shift+Q=Grid)!
                    launchQualifyingInPits(menus.selectedTrack());
                    break;
                case pd::MenuAction::StartPractice:
                    champ.setActive(false);
                    sessionMode = SessionMode::Practice;
                    sessionStartedOnce = false;
                    curTrack = std::clamp(menus.selectedTrack(), 0, 6);
                    pitReturnTrack = curTrack;
                    liveTracks[curTrack] = tracks[curTrack];
                    race.startSoloSession(liveTracks[curTrack], 99);
                    applyShipTuneUp(race.player(), liveTracks[curTrack], settings);
                    enterRoboPit(true);
                    break;
                case pd::MenuAction::StartDemo:
                    champ.setActive(false);
                    launchRace(menus.selectedTrack(), true);
                    break;
                case pd::MenuAction::ResumeRace:
                    if (menus.state() == pd::ScreenState::PitStop) {
                        pitPhase = PitPhase::Exiting;
                    } else {
                        menus.setState(pd::ScreenState::Racing);
                        applyShipTuneUp(race.player(), liveTracks[curTrack], settings);
                        SDL_SetRelativeMouseMode((!autopilot && settings.controlMode == pd::ControlMode::MouseKeyboard) ? SDL_TRUE : SDL_FALSE);
                        syncAudioEngine();
                    }
                    break;
                case pd::MenuAction::RestartRace:
                    launchRace(curTrack, autopilot);
                    break;
                case pd::MenuAction::ReturnMainMenu:
                    SDL_SetRelativeMouseMode(SDL_FALSE);
                    menus.setState(pd::ScreenState::MainMenu);
                    syncAudioEngine();
                    break;
                case pd::MenuAction::ExportAssets:
                    if (assets.exportAllAssets("exported_assets")) {
                        menus.setStatusBanner("EXPORTED 113 PNGS TO ./EXPORTED_ASSETS!");
                    } else {
                        menus.setStatusBanner("EXPORT FAILED!");
                    }
                    break;
                case pd::MenuAction::ReloadShaders:
                    renderer.reloadShaders();
                    menus.setStatusBanner("GLSL SHADERS HOT-RELOADED!");
                    break;
                case pd::MenuAction::ApplySettings:
                    SDL_GL_SetSwapInterval(settings.vsync ? 1 : 0);
                    applyShipTuneUp(race.player(), liveTracks[curTrack], settings);
                    enginesLoopRunning = false;
                    padHumRunning = false;
                    syncAudioEngine();
                    break;
                case pd::MenuAction::RepairAndRefuel:
                    race.player().fuel = 1.0f;
                    race.player().damage = pd::ShipDamage{};
                    race.player().engineLFailed = false;
                    race.player().engineRFailed = false;
                    race.player().engineTempL = 0.20f;
                    race.player().engineTempR = 0.20f;
                    playRoboPitRepairSfx(true);
                    pitServoStopTimer = 0.70f;
                    menus.setStatusBanner("SHIP REPAIRED & REFUELED TO 100%!");
                    break;
                case pd::MenuAction::HostDatalink:
                    if (datalink.startHost(settings.datalinkPort)) menus.setStatusBanner("HOSTING UDP DATALINK!");
                    else menus.setStatusBanner("UDP BIND FAILED!");
                    break;
                case pd::MenuAction::JoinDatalink:
                    if (datalink.startClient(settings.datalinkIp, settings.datalinkPort)) menus.setStatusBanner("CONNECTING TO MASTER...");
                    else menus.setStatusBanner("INVALID HOST IP!");
                    break;
                case pd::MenuAction::StopDatalink:
                    datalink.stop();
                    menus.setStatusBanner("DATALINK DISCONNECTED");
                    break;
                case pd::MenuAction::NextChampRound:
                    champ.advanceTrack();
                    if (!champ.seriesComplete()) launchQualifyingInPits(champ.currentRound());
                    else menus.setState(pd::ScreenState::MainMenu);
                    break;
                case pd::MenuAction::Quit:
                    running = false;
                    break;
                default: break;
            }
            if (menus.state() == pd::ScreenState::PitStop && !pitState.active) {
                enterRoboPit(false);
            }
        }

        // Gather Racing Input (Keyboard + Mouse + Gamepad)
        const uint8_t* keys = SDL_GetKeyboardState(nullptr);
        pd::PilotInput input{};
        if (settings.controlMode != pd::ControlMode::GamepadOnly) {
            if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT])  input.steerX -= 1.0f;
            if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) input.steerX += 1.0f;
            if (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP])    input.throttle = 1.0f;
            if (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN])  input.brake = 1.0f;
            if (keys[SDL_SCANCODE_I] || keys[SDL_SCANCODE_PAGEUP])   input.pitchY += 1.0f;
            if (keys[SDL_SCANCODE_K] || keys[SDL_SCANCODE_PAGEDOWN]) input.pitchY -= 1.0f;
            input.boost      = (keys[SDL_SCANCODE_LSHIFT] != 0);
            input.alignTrack = (keys[SDL_SCANCODE_RSHIFT] != 0);
        }
        if (inRace && settings.controlMode != pd::ControlMode::GamepadOnly) {
            uint32_t mbtn = SDL_GetMouseState(nullptr, nullptr);
            bool mouseHeld = (mbtn & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
            if (settings.controlMode == pd::ControlMode::MouseKeyboard || mouseHeld) {
                input.steerX = std::clamp(input.steerX + mouseSteerAccumX, -1.0f, 1.0f);
                input.pitchY = std::clamp(input.pitchY + mouseSteerAccumY, -1.0f, 1.0f);
                if (mouseHeld) input.throttle = 1.0f;
                if (mbtn & SDL_BUTTON(SDL_BUTTON_RIGHT)) input.brake = 1.0f;
            }
        }
        if (pad) {
            float dz = settings.gamepadDeadzone;
            float lx = float(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX)) / 32768.0f;
            float ly = float(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY)) / 32768.0f;
            float rt = float(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT)) / 32768.0f;
            float lt = float(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT)) / 32768.0f;
            if (std::fabs(lx) > dz) {
                float norm = (std::fabs(lx) - dz) / (1.0f - dz);
                input.steerX = std::clamp(input.steerX + std::copysign(norm, lx) * settings.gamepadSensitivity, -1.0f, 1.0f);
            }
            if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT))  input.steerX = std::clamp(input.steerX - 1.0f, -1.0f, 1.0f);
            if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) input.steerX = std::clamp(input.steerX + 1.0f, -1.0f, 1.0f);
            if (std::fabs(ly) > dz) {
                float norm = (std::fabs(ly) - dz) / (1.0f - dz);
                input.pitchY = std::clamp(input.pitchY - std::copysign(norm, ly) * settings.gamepadSensitivity, -1.0f, 1.0f);
            }
            input.throttle = std::max(input.throttle, rt);
            input.brake    = std::max(input.brake, lt);
            if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A)) {
                input.throttle = 1.0f;
                input.boost = true;
            }
        }

        // Fixed 50 Hz Simulation Ticks (only when Racing!)
        while (accumulator >= kFixedDt) {
            accumulator -= kFixedDt;
            mouseSteerAccumX *= 0.92f;
            mouseSteerAccumY *= 0.92f;
            datalink.poll(float(kFixedDt));

            if (menus.state() == pd::ScreenState::Racing) {
                // Animate moving .Msh gates on Champ2/3/4 cleanly!
                if (meshAnims[curTrack].hasAnimation()) {
                    if (meshAnims[curTrack].applySmooth(liveTracks[curTrack], totalTime)) {
                        renderer.uploadTrack(liveTracks[curTrack], gamePalette);
                    }
                }

                if (autopilot) {
                    prevDemoT = currDemoT;
                    currDemoT += (input.boost ? 12.0f : 6.2f) * float(kFixedDt);
                    float maxSeg = float(liveTracks[curTrack].segments.size());
                    if (currDemoT >= maxSeg) { currDemoT -= maxSeg; prevDemoT -= maxSeg; }
                    pd::PilotInput idle{};
                    race.stepFixed(liveTracks[curTrack], idle, float(kFixedDt), settings.stormEnabled, totalTime);
                } else {
                    race.stepFixed(liveTracks[curTrack], input, float(kFixedDt), settings.stormEnabled, totalTime);
                    if (audioActive()) {
                        // 1. Starting Lights Countdown & Green GO launch (PD 0xc380/0xc4ee/0xe08e)
                        if (race.countdownBeepTriggered()) {
                            if (const auto* s = activeBank().getSound(12)) mixer.playSampleAtPeriod(3, *s, false, 52, 0x1BCu);
                        }
                        if (race.goBeepTriggered()) {
                            startTwinEngineLoops(true); // Switch from Anti-Grav Pad hum -> Starter + Twin Stereo Engines!
                        }
                        // 2. Heavy Wall / Ship Impact (PD 0xfd0a: Sounds[4] Bump with random period 0x1dc + rand(0..8))
                        if (race.player().bumpedThisTick) {
                            if (const auto* bump = activeBank().getSound(4)) {
                                uint32_t per = 0x1DCu + nextSfxRand(9);
                                int vol = int(34.0f + 29.0f * std::clamp(race.player().bumpStrength, 0.0f, 1.0f));
                                mixer.playSampleAtPeriod(3, *bump, false, vol, per);
                            }
                        }
                        // 3. Relocation Shuttle Anti-Grav Hum (PD 0xfee2: Sounds[15] Pad.l on Ch 3)
                        if (race.player().relocatedThisTick) {
                            if (const auto* padSfx = activeBank().getSound(15)) {
                                mixer.playSampleAtPeriod(3, *padSfx, false, 54, padSfx->period);
                            }
                        }
                        // 4. Engine Overheat Danger Alarm (PD 0xde46 / 0xdf0e: Sounds[14], vol 35, Ch 3)
                        if (race.player().overheatWarnThisTick && overheatBeepCooldown <= 0.0f) {
                            if (const auto* ovh = activeBank().getSound(14)) {
                                mixer.playSampleAtPeriod(3, *ovh, false, 35, ovh->period);
                                overheatBeepCooldown = 0.28f;
                            }
                        }
                        // 5. Engine Overheat Blowout (PD 0xe0e2 3-way random explosion + 0xdeb2/0xdf7a single-side turbine wind-down!)
                        if (race.player().engineFailureSideThisTick >= 0) {
                            playRandomExplosion();
                            uint8_t chBit = (race.player().engineFailureSideThisTick == 0) ? 0x01u : 0x02u;
                            mixer.startPitchRampDown(chBit, 0x4199u);
                            showMfdAlert("WARNING-",
                                         race.player().engineFailureSideThisTick == 0 ? "ENGINE 1" : "ENGINE 2",
                                         "FAILURE!", 3.2f);
                        }
                        // 6. Wall Proximity Sonar Warning ['U'] (PD 0xd1be..0xd222: Sounds[13], distance-scaled repeat!)
                        if (settings.wallWarningAudio && race.player().wallProximity > 0.55f && wallBeepCooldown <= 0.0f) {
                            if (const auto* sonar = activeBank().getSound(13)) {
                                mixer.playSampleAtPeriod(3, *sonar, false, 58, sonar->period);
                                wallBeepCooldown = std::max(0.08f, 0.28f - 0.18f * race.player().wallProximity);
                            }
                        }
                        // 7. Lap Complete / Qualifying Time MFD Chime (PD 0xe08e: Sounds[12] @ period 0x10e)
                        if (race.lapCompletedThisTick()) {
                            playMfdChime();
                        }
                    }

                    // Smooth exit from 3D Pit Tunnel (Pits.Trk) -> merge right onto the main track!
                    if (inPitExitTunnel && race.player().segT >= float(liveTracks[7].segments.size() - 3)) {
                        inPitExitTunnel = false;
                        curTrack = std::clamp(pitReturnTrack, 0, 6);
                        liveTracks[curTrack] = tracks[curTrack];
                        renderer.uploadTrack(liveTracks[curTrack], gamePalette);
                        float savedFuel = race.player().fuel;
                        auto savedDmg = race.player().damage;
                        int savedLap = race.player().lap;
                        int savedTotalLaps = race.player().totalLaps;
                        int mergeSeg = (liveTracks[curTrack].pitExitSeg >= 0) ? liveTracks[curTrack].pitExitSeg : 2;
                        race.player().resetOnTrack(liveTracks[curTrack], mergeSeg, -220.0f);
                        applyShipTuneUp(race.player(), liveTracks[curTrack], settings);
                        race.player().fuel = savedFuel;
                        race.player().damage = savedDmg;
                        race.player().lap = savedLap;
                        race.player().totalLaps = savedTotalLaps;
                        race.player().speed = 1650.0f;
                        if (sessionMode == SessionMode::Qualifying) {
                            showMfdAlert("QUALIFYING", "1 TIMED LAP", "SHFT+Q:GRID", 3.2f);
                        } else if (sessionMode == SessionMode::Practice) {
                            showMfdAlert("PRACTICE", "OPEN TRACK", "SHFT+Q:END", 3.0f);
                        } else {
                            showMfdAlert("ON TRACK", liveTracks[curTrack].theme.name.substr(0, 12));
                        }
                    }

                    // Exact PD 0x0fa30 Physical Pit-Entry Portal: fly into the flashing Red/Black Left Wall at pitEntrySeg!
                    if (!inPitExitTunnel && curTrack < 7 && liveTracks[curTrack].pitEntrySeg >= 0 &&
                        race.phase() == pd::RacePhase::Racing && race.elapsedTimeSec() > 2.5f) {
                        const int nSeg = int(liveTracks[curTrack].segments.size());
                        float dSeg = std::fabs(race.player().segT - float(liveTracks[curTrack].pitEntrySeg));
                        dSeg = std::min(dSeg, float(nSeg) - dSeg);
                        if (dSeg <= 1.6f) {
                            pd::TrackFrameSample tfPit;
                            pd::evalTrackFrame(liveTracks[curTrack], race.player().segT, tfPit);
                            float lat = pd::dot(race.player().pos - tfPit.floorCenter, tfPit.right);
                            if (lat < -tfPit.floorHalfW * 0.76f) {
                                enterRoboPit(false);
                            }
                        }
                    }

                    // Broadcast local ship telemetry over UDP Datalink if active
                    if (datalink.role() != pd::DatalinkRole::Off) {
                        pd::Vec3 p, f, u;
                        race.player().getInterpolatedPose(1.0f, p, f, u);
                        datalink.sendLocalPose(p, f, u, curTrack, race.player().lap, race.player().speed / race.player().maxSpeed);
                    }

                    // Transition cleanly when Qualifying finishes -> Starting Grid, or when Race finishes -> Results!
                    if (race.phase() == pd::RacePhase::Finished && !recordedResultForRace) {
                        if (sessionMode == SessionMode::Qualifying) {
                            int gpos = race.computeQualifyingGridPos(liveTracks[pitReturnTrack]);
                            launchGridRace(pitReturnTrack, false, gpos);
                        } else if (sessionMode == SessionMode::Practice) {
                            SDL_SetRelativeMouseMode(SDL_FALSE);
                            menus.setState(pd::ScreenState::MainMenu);
                            syncAudioEngine();
                        } else {
                            recordedResultForRace = true;
                            bool isRec = highScores.submitLapRecord(curTrack, race.bestLapTimeSec(), "PLAYER");
                            if (isRec) highScores.saveToFile("highscores_local.tab");
                            menus.setNewRecordFlag(isRec);
                            if (champ.active()) {
                                std::vector<float> rProg;
                                for (const auto& r : race.rivals()) rProg.push_back(r.totalProgress);
                                champ.recordRaceResult(race.playerRank(), rProg, race.player().segProgress);
                            }
                            SDL_SetRelativeMouseMode(SDL_FALSE);
                            menus.setState(pd::ScreenState::Results);
                            syncAudioEngine();
                            // Authentic PD 0x138fc..0x1398a: Stereo stadium crowd Cheer on race finish!
                            if (audioActive()) {
                                if (const auto* cheer = activeBank().getCheer()) {
                                    mixer.playCheerVictory(*cheer);
                                }
                            }
                        }
                    }
                }

                lightningFlash = std::max(0.0f, lightningFlash - float(kFixedDt) * 4.5f);
                if (settings.stormEnabled) {
                    stormTimer -= float(kFixedDt);
                    if (stormTimer <= 0.0f) {
                        lightningFlash = 1.0f;
                        stormTimer = 2.2f + std::fmod(totalTime * 1.73f, 3.4f);
                        // Authentic PD 0xbcc0: Sounds2[4] (or PDSounds/Thunder) signed 8-bit deep rumble (per=895, vol=63)!
                        if (audioActive()) {
                            if (const auto* th = activeBank().getThunder()) {
                                mixer.playSampleAtPeriod(3, *th, false, 63, 895u);
                            }
                        }
                    }
                }
            }
        }

        // Interpolate camera pose & rival ships
        float alpha = (menus.state() == pd::ScreenState::Racing) ? float(accumulator / kFixedDt) : 1.0f;
        pd::Vec3 camPos, camFwd, camUp;
        float demoStickX = 0.0f;
        if (autopilot) {
            float interpT = prevDemoT + (currDemoT - prevDemoT) * alpha;
            if (!screenshotPath.empty() && startMenu == "demo_turn") {
                interpT = 10.0f; // Right in the middle of Champ1's big right turn!
            } else if (!screenshotPath.empty() && startMenu == "pit_portal") {
                interpT = float(std::max(0, liveTracks[curTrack].pitEntrySeg - 2)); // Looking straight at flashing Left Wall!
            } else if (!screenshotPath.empty() && startMenu == "blackout_tunnel") {
                interpT = 74.2f; // Entering Champ3 Otyaka darkened blackout tunnel (segs 75..89)!
            }
            pd::TrackFrameSample tf, tfAhead;
            pd::evalTrackFrame(liveTracks[curTrack], interpT, tf);
            pd::evalTrackFrame(liveTracks[curTrack], interpT + 2.2f, tfAhead);
            camPos = tf.hoverCenter;
            camFwd = tf.fwd;
            // Bank smoothly INTO the curve: right turn (turnRight > 0) tilts camUp toward +tf.right!
            float turnRight = pd::dot(tfAhead.fwd, tf.right);
            demoStickX = std::clamp(turnRight * 3.5f, -1.0f, 1.0f);
            camUp = pd::normalize(tf.up + tf.right * std::clamp(turnRight * 1.8f, -0.45f, 0.45f));
        } else {
            race.player().getInterpolatedPose(alpha, camPos, camFwd, camUp);
        }

        float speedNorm = autopilot ? 0.65f : (race.player().speed / race.player().maxSpeed);
        if (audioActive() && menus.state() == pd::ScreenState::Racing && enginesLoopRunning) {
            // Authentic PD 0xcef6 (volume 40 normal / 60 afterburner, 20 relocating) + 0xd140..0xd19a (period 810..299, -42 boost, tunnel shift)!
            bool inTunnel = !liveTracks[curTrack].segments.empty() &&
                            (liveTracks[curTrack].segments[race.player().segIndex % liveTracks[curTrack].segments.size()].zone != 0);
            bool boosting = !autopilot && race.player().boostActive;
            int engVol = (race.player().relocateTimer > 0.05f) ? 20 : (boosting ? 60 : 40);
            float basePer = 810.0f - std::clamp(speedNorm, 0.0f, 1.35f) * 470.0f;
            if (boosting) basePer -= 42.0f;   // PD 0xd178: subi.w #$2a, d5
            if (inTunnel) basePer += 48.0f;   // PD 0xd14a..0xd158: underground acoustic resonance shift
            uint32_t engPer = uint32_t(std::clamp(basePer, 299.0f, 810.0f)); // PD 0xd180..0xd194 clamp [0x12b..0x32a]
            if (!race.player().engineLFailed) mixer.setChannelVolPeriod(0, engVol, engPer);
            if (!race.player().engineRFailed) mixer.setChannelVolPeriod(1, engVol, engPer);

            // Authentic PD 0xd776..0xd7f0: Nearest Rival 3D Doppler Engine Flyby on Ch 2!
            if (!autopilot && !inPitExitTunnel && race.phase() == pd::RacePhase::Racing && race.nearestRivalDist() < 3400.0f) {
                int rivalVol = std::clamp(int(60.0f - race.nearestRivalDist() / 56.0f), 0, 56);
                int dopplerShift = std::clamp(int(race.nearestRivalApproachSpeed() * 0.040f), -110, 110);
                uint32_t rivalPer = uint32_t(std::clamp(308 - dopplerShift, 180, 480));
                mixer.setChannelVolPeriod(2, rivalVol, rivalPer);
            } else {
                mixer.setChannelVolume(2, 0);
            }
        }

        race.collectShipInstances(liveTracks[curTrack], alpha, shipInstances);
        // Append remote UDP Datalink human player as a glowing cyan/white 3D ship!
        if (datalink.remote().connected && datalink.remote().trackIndex == curTrack) {
            pd::ShipRenderInstance p2;
            p2.pos = pd::lerp(datalink.remote().prevPos, datalink.remote().pos, alpha);
            p2.fwd = datalink.remote().fwd;
            p2.up  = datalink.remote().up;
            p2.shadowPos = p2.pos - p2.up * 110.0f;
            p2.shadowUp  = p2.up;
            p2.primaryColor = {0.10f, 0.90f, 0.98f};
            p2.accentColor  = {1.00f, 1.00f, 1.00f};
            p2.thrustGlow   = 1.6f;
            shipInstances.push_back(p2);
        }

        // Compute live Top-3 names & laps for authentic MFD POSITIONS table
        struct StandRow { std::string name; int lap; float prog; };
        std::vector<StandRow> standRows;
        standRows.push_back({"YOU", race.player().lap, race.player().segProgress});
        static const char* kShortNames[4] = {"THORN", "STEIN", "NEILS", "YOSHI"};
        for (size_t i = 0; i < race.rivals().size() && i < 4; ++i) {
            standRows.push_back({kShortNames[i], race.rivals()[i].lap, race.rivals()[i].totalProgress});
        }
        std::sort(standRows.begin(), standRows.end(), [](const StandRow& a, const StandRow& b) { return a.prog > b.prog; });

        pd::HudTelemetry hud{};
        hud.lap             = race.player().lap;
        hud.totalLaps       = race.player().totalLaps;
        hud.elapsedSec      = race.elapsedTimeSec();
        hud.lapSec          = race.currentLapTimeSec();
        hud.speedNorm       = speedNorm;
        hud.throttle        = autopilot ? 0.75f : input.throttle;
        hud.boostGlow       = input.boost ? 1.0f : 0.0f;
        hud.fuel            = race.player().fuel;
        hud.engineTempL     = race.player().engineTempL;
        hud.engineTempR     = race.player().engineTempR;
        hud.wallProximity   = race.player().wallProximity;
        hud.maxDamage       = race.player().damage.maxDamage();
        hud.bobDamageIdx    = race.player().damage.bobDamageIndex();
        hud.damageFlash     = race.player().damageFlash;
        hud.stickX          = autopilot ? demoStickX : race.player().stickVisualX;
        hud.stickY          = autopilot ? 0.0f : race.player().stickVisualY;
        hud.rank            = race.playerRank();
        for (int i = 0; i < 3 && i < int(standRows.size()); ++i) {
            hud.top3Names[i] = standRows[i].name;
            hud.top3Laps[i]  = standRows[i].lap;
        }
        hud.pitchLock       = race.player().pitchLock;
        hud.engineOn        = race.player().engineOn;
        hud.relocating      = (race.player().relocateTimer > 0.01f);
        hud.wrongWay        = race.player().wrongWay;
        hud.stormActive     = settings.stormEnabled;
        hud.autopilot       = autopilot;
        hud.largeMirrorMode = settings.largeMirrorMode;
        hud.mfdLines        = mfdLines;
        hud.mfdOverrideActive = (mfdTimer > 0.01f);
        hud.phase           = race.phase();
        hud.countdownSec    = race.countdownSec();
        hud.timeSec         = totalTime;

        // Pick background artwork texture (gallery override OR active menu's Amiga IFF screen)
        GLuint bgTex = 0;
        if (galleryIdx > 0) {
            bgTex = galleryList[galleryIdx].second;
        } else {
            std::string artKey = menus.backgroundArtworkKey();
            if (!artKey.empty() && artTextures.count(artKey)) {
                bgTex = artTextures[artKey];
            }
        }

        std::function<void(pd::HudRenderer&)> menuCb = nullptr;
        if (galleryIdx == 0 && menus.state() != pd::ScreenState::Racing) {
            menuCb = [&](pd::HudRenderer& hr) {
                menus.render(hr, settings, tracks, race, champ, highScores, datalink, totalTime, pad != nullptr);
            };
        }

        SDL_GL_GetDrawableSize(window, &winW, &winH);
        renderer.resize(winW, winH);
        renderer.renderFrame(liveTracks[curTrack], camPos, camFwd, camUp, shipInstances, hud,
                             totalTime, std::clamp(speedNorm, 0.0f, 1.0f),
                             lightningFlash, settings.toRenderSettings(), bgTex, menuCb,
                             pitState.active ? &pitState : nullptr);

        if (!screenshotPath.empty() && fpsFrames >= 3) {
            if (renderer.saveBackbufferPNG(screenshotPath)) {
                std::printf("[PowerDromeRecomp] Saved screenshot: %s\n", screenshotPath.c_str());
            }
            running = false;
        }
        SDL_GL_SwapWindow(window);

        if (fpsTimer >= 0.5) {
            displayedFps = int(std::round(double(fpsFrames) / fpsTimer));
            fpsFrames = 0;
            fpsTimer = 0.0;
            char title[256];
            std::snprintf(title, sizeof(title),
                "PowerDromeRecomp | %d FPS | %s | %s | %s%s",
                displayedFps,
                (menus.state() == pd::ScreenState::Racing) ? liveTracks[curTrack].theme.name.c_str() : "MENU",
                settings.modernMode ? "HD 16:9" : "Original Amiga 320x200 4:3",
                pd::postShaderName(settings.postPreset),
                pad ? " [GAMEPAD]" : "");
            SDL_SetWindowTitle(window, title);
        }
    }

    settings.saveToFile("powerdrome_settings.cfg");
    datalink.stop();
    if (pad) SDL_GameControllerClose(pad);
    mixer.shutdown();
    for (auto& [k, tex] : artTextures) {
        if (tex) glDeleteTextures(1, &tex);
    }
    renderer.shutdown();
    SDL_GL_DeleteContext(glCtx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
