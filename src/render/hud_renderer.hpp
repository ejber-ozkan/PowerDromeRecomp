#pragma once
#include "game/race_sim.hpp"
#include "render/gl_loader.hpp"
#include "render/shader.hpp"
#include <array>
#include <string>
#include <vector>

namespace pd {

struct HudTelemetry {
    int   lap = 1;
    int   totalLaps = 3;
    float elapsedSec = 0.0f;
    float lapSec = 0.0f;
    float speedNorm = 0.0f;     // 0..1.35
    float throttle = 0.0f;      // 0..1
    float boostGlow = 0.0f;     // 0..1
    float fuel = 1.0f;          // 1.0..0.0
    float engineTempL = 0.20f;  // 0..1 left engine temperature (green -> red > 0.78)
    float engineTempR = 0.20f;  // 0..1 right engine temperature
    float wallProximity = 0.0f; // 0..1 wall proximity warning blink rate
    float maxDamage = 0.0f;     // 0..1
    int   bobDamageIdx = 0;     // 0..7 matching DAMG0..DAMG56
    float damageFlash = 0.0f;   // 0..1
    float stickX = 0.0f;        // -1..+1 animated cockpit joystick deflection
    float stickY = 0.0f;        // -1..+1
    int   rank = 1;             // 1..5
    std::array<std::string, 3> top3Names{"YOU", "THORN", "STEIN"};
    std::array<int, 3> top3Laps{1, 1, 1};
    bool  pitchLock = true;
    bool  engineOn = true;
    bool  relocating = false;
    bool  wrongWay = false;
    bool  stormActive = false;
    bool  autopilot = false;
    bool  largeMirrorMode = false; // false = Authentic MFD + Top Mirror, true = Large MFD Mirror
    std::array<std::string, 3> mfdLines{}; // Optional timed MFD override (T/P/L/Z/X/C/E alerts!)
    bool  mfdOverrideActive = false;
    RacePhase phase = RacePhase::Racing;
    float countdownSec = 0.0f;
    float timeSec = 0.0f;
};

class HudRenderer {
public:
    bool init(const std::string& shaderDir);
    void shutdown();
    bool reloadShaders();

    // Draw live gauges, authentic MFD (ENGINE ON / POSITIONS), starting gantry frame, and LED readouts!
    void renderHud(const HudTelemetry& hud, bool showCockpit, bool modernMode);

    // Public immediate-mode 320x200 virtual-space UI primitives (used by MenuSystem)
    void beginBatch();
    void pushRect(float x, float y, float w, float h, float r, float g, float b, float a);
    void pushText(float x, float y, float scale, const std::string& text, float r, float g, float b, float a);
    void endBatch();

private:
    struct Vert2D {
        float x, y;
        float r, g, b, a;
    };

    std::string shaderDir_;
    ShaderProgram shader_;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    std::vector<Vert2D> verts_;
};

} // namespace pd
