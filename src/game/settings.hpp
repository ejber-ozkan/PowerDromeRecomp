#pragma once
#include "render/renderer.hpp"
#include <string>

namespace pd {

enum class MenuStyle : int {
    OriginalAmiga = 0,
    ModernRecomp  = 1,
    Count         = 2
};

enum class ControlMode : int {
    KeyboardGamepad = 0,
    MouseKeyboard   = 1,
    GamepadOnly     = 2,
    Count           = 3
};

enum class FuelGrade : int {
    NitraMonoPrem = 0, // Highest top speed & boost, faster fuel burn
    MonoStd       = 1, // Balanced
    EconomySpec   = 2, // Longest range, slightly lower peak speed
    Count         = 3
};

enum class AtmosFilter : int {
    Oxygen   = 0,
    Methane  = 1,
    Ammonia  = 2,
    Sulphur  = 3,
    Particle = 4,
    Count    = 5
};

struct GameSettings {
    // Visual / Shader options (also toggleable via CLI & F1/F2/F3/T/G hotkeys!)
    bool modernMode = true;
    bool hdTextures = true; // Procedural GLSL bump-mapped wall/floor/ship/sky HD materials
    PostShaderPreset postPreset = PostShaderPreset::BloomAcesFxaa;
    bool showCockpit = true;
    bool largeMirrorMode = false; // false = Authentic MFD + Top Mirror, true = Large MFD Mirror
    bool stormEnabled = false;
    bool vsync = true;

    // UI / Menu style (toggleable live via F5 & Settings!)
    MenuStyle menuStyle = MenuStyle::ModernRecomp;

    // Flight & Controls (Keyboard + Mouse + Gamepad!)
    bool pitchLock = true;
    int centeringField = 3; // Authentic Powerdrome 0..9 centering field (Z/X/C)
    bool wallWarningAudio = true;
    ControlMode controlMode = ControlMode::KeyboardGamepad;
    float mouseSensitivity = 1.0f;
    float gamepadSensitivity = 1.0f;
    float gamepadDeadzone = 0.14f;

    // Audio options (also toggleable via M/F hotkeys!)
    bool audioEnabled = true;
    bool hdSfxPack = true; // Use optional HD ElevenLabs WAV overrides (overrides/PDSounds/*.wav) when present
    bool amigaFilter = true;

    // Tune-Up & Race defaults
    FuelGrade fuelGrade = FuelGrade::MonoStd;
    AtmosFilter atmosFilter = AtmosFilter::Oxygen;
    int defaultLaps = 3;

    // Datalink LAN/UDP Multiplayer
    std::string datalinkIp = "127.0.0.1";
    int datalinkPort = 19890;

    // BYOA (Bring Your Own Assets) remembered user .adf / .lha / folder path
    std::string assetsPath;

    bool loadFromFile(const std::string& path = "powerdrome_settings.cfg");
    bool saveToFile(const std::string& path = "powerdrome_settings.cfg") const;

    RenderSettings toRenderSettings() const {
        return RenderSettings{modernMode, hdTextures, showCockpit, stormEnabled, postPreset};
    }
};

const char* menuStyleName(MenuStyle m);
const char* controlModeName(ControlMode m);
const char* fuelGradeName(FuelGrade f);
const char* atmosFilterName(AtmosFilter a);

} // namespace pd
