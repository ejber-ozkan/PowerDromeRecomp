#include "game/settings.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>

namespace pd {

const char* menuStyleName(MenuStyle m) {
    switch (m) {
        case MenuStyle::OriginalAmiga: return "ORIGINAL AMIGA";
        case MenuStyle::ModernRecomp:  return "MODERN RECOMP";
        default: return "MODERN RECOMP";
    }
}

const char* controlModeName(ControlMode m) {
    switch (m) {
        case ControlMode::KeyboardGamepad: return "KEYBOARD + GAMEPAD";
        case ControlMode::MouseKeyboard:   return "MOUSE + KEYBOARD";
        case ControlMode::GamepadOnly:     return "GAMEPAD ONLY";
        default: return "KEYBOARD + GAMEPAD";
    }
}

const char* fuelGradeName(FuelGrade f) {
    switch (f) {
        case FuelGrade::NitraMonoPrem: return "A: NITRA-MONO PREM.";
        case FuelGrade::MonoStd:       return "B: MONO STD.";
        case FuelGrade::EconomySpec:   return "C: ECONOMY SPEC.";
        default: return "B: MONO STD.";
    }
}

const char* atmosFilterName(AtmosFilter a) {
    switch (a) {
        case AtmosFilter::Oxygen:   return "OXYGEN FILTERS";
        case AtmosFilter::Methane:  return "METHANE FILTERS";
        case AtmosFilter::Ammonia:  return "AMMONIA FILTERS";
        case AtmosFilter::Sulphur:  return "SULPHUR FILTERS";
        case AtmosFilter::Particle: return "PARTICLE FILTERS";
        default: return "OXYGEN FILTERS";
    }
}

bool GameSettings::loadFromFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        std::string v = line.substr(eq + 1);
        if (k == "modernMode") modernMode = (std::stoi(v) != 0);
        else if (k == "hdTextures") hdTextures = (std::stoi(v) != 0);
        else if (k == "postPreset") postPreset = static_cast<PostShaderPreset>(std::clamp(std::stoi(v), 0, int(PostShaderPreset::Count) - 1));
        else if (k == "showCockpit") showCockpit = (std::stoi(v) != 0);
        else if (k == "largeMirrorMode") largeMirrorMode = (std::stoi(v) != 0);
        else if (k == "stormEnabled") stormEnabled = (std::stoi(v) != 0);
        else if (k == "vsync") vsync = (std::stoi(v) != 0);
        else if (k == "menuStyle") menuStyle = static_cast<MenuStyle>(std::clamp(std::stoi(v), 0, int(MenuStyle::Count) - 1));
        else if (k == "pitchLock") pitchLock = (std::stoi(v) != 0);
        else if (k == "centeringField") centeringField = std::clamp(std::stoi(v), 0, 9);
        else if (k == "wallWarningAudio") wallWarningAudio = (std::stoi(v) != 0);
        else if (k == "controlMode") controlMode = static_cast<ControlMode>(std::clamp(std::stoi(v), 0, int(ControlMode::Count) - 1));
        else if (k == "mouseSensitivity") mouseSensitivity = std::clamp(std::stof(v), 0.25f, 2.5f);
        else if (k == "gamepadSensitivity") gamepadSensitivity = std::clamp(std::stof(v), 0.4f, 2.2f);
        else if (k == "gamepadDeadzone") gamepadDeadzone = std::clamp(std::stof(v), 0.04f, 0.35f);
        else if (k == "audioEnabled") audioEnabled = (std::stoi(v) != 0);
        else if (k == "hdSfxPack") hdSfxPack = (std::stoi(v) != 0);
        else if (k == "amigaFilter") amigaFilter = (std::stoi(v) != 0);
        else if (k == "fuelGrade") fuelGrade = static_cast<FuelGrade>(std::clamp(std::stoi(v), 0, int(FuelGrade::Count) - 1));
        else if (k == "atmosFilter") atmosFilter = static_cast<AtmosFilter>(std::clamp(std::stoi(v), 0, int(AtmosFilter::Count) - 1));
        else if (k == "defaultLaps") defaultLaps = std::clamp(std::stoi(v), 1, 10);
        else if (k == "datalinkIp") datalinkIp = v;
        else if (k == "datalinkPort") datalinkPort = std::clamp(std::stoi(v), 1024, 65535);
        else if (k == "assetsPath") assetsPath = v;
    }
    return true;
}

bool GameSettings::saveToFile(const std::string& path) const {
    std::ofstream f(path);
    if (!f) return false;
    f << "modernMode=" << (modernMode ? 1 : 0) << "\n";
    f << "hdTextures=" << (hdTextures ? 1 : 0) << "\n";
    f << "postPreset=" << int(postPreset) << "\n";
    f << "showCockpit=" << (showCockpit ? 1 : 0) << "\n";
    f << "largeMirrorMode=" << (largeMirrorMode ? 1 : 0) << "\n";
    f << "stormEnabled=" << (stormEnabled ? 1 : 0) << "\n";
    f << "vsync=" << (vsync ? 1 : 0) << "\n";
    f << "menuStyle=" << int(menuStyle) << "\n";
    f << "pitchLock=" << (pitchLock ? 1 : 0) << "\n";
    f << "centeringField=" << centeringField << "\n";
    f << "wallWarningAudio=" << (wallWarningAudio ? 1 : 0) << "\n";
    f << "controlMode=" << int(controlMode) << "\n";
    f << "mouseSensitivity=" << mouseSensitivity << "\n";
    f << "gamepadSensitivity=" << gamepadSensitivity << "\n";
    f << "gamepadDeadzone=" << gamepadDeadzone << "\n";
    f << "audioEnabled=" << (audioEnabled ? 1 : 0) << "\n";
    f << "hdSfxPack=" << (hdSfxPack ? 1 : 0) << "\n";
    f << "amigaFilter=" << (amigaFilter ? 1 : 0) << "\n";
    f << "fuelGrade=" << int(fuelGrade) << "\n";
    f << "atmosFilter=" << int(atmosFilter) << "\n";
    f << "defaultLaps=" << defaultLaps << "\n";
    f << "datalinkIp=" << datalinkIp << "\n";
    f << "datalinkPort=" << datalinkPort << "\n";
    f << "assetsPath=" << assetsPath << "\n";
    return true;
}

} // namespace pd
