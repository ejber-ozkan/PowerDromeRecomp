#include "render/hud_renderer.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace pd {

namespace {

// Compact 3x5 retro LED pixel font (fits crisp inside Powerdrome's 320x200 cockpit slots!)
const uint8_t* glyph3x5(char c) {
    static const uint8_t kSpace[5] = {0,0,0,0,0};
    static const uint8_t kDigits[10][5] = {
        {7,5,5,5,7}, // 0
        {2,6,2,2,7}, // 1
        {7,1,7,4,7}, // 2
        {7,1,7,1,7}, // 3
        {5,5,7,1,1}, // 4
        {7,4,7,1,7}, // 5
        {7,4,7,5,7}, // 6
        {7,1,1,2,2}, // 7
        {7,5,7,5,7}, // 8
        {7,5,7,1,7}, // 9
    };
    static const uint8_t kLetters[26][5] = {
        {2,5,7,5,5}, // A
        {6,5,6,5,6}, // B
        {7,4,4,4,7}, // C
        {6,5,5,5,6}, // D
        {7,4,6,4,7}, // E
        {7,4,6,4,4}, // F
        {7,4,5,5,7}, // G
        {5,5,7,5,5}, // H
        {7,2,2,2,7}, // I
        {1,1,1,5,7}, // J
        {5,5,6,5,5}, // K
        {4,4,4,4,7}, // L
        {5,7,7,5,5}, // M
        {5,7,7,7,5}, // N
        {7,5,5,5,7}, // O
        {7,5,7,4,4}, // P
        {7,5,5,7,1}, // Q
        {7,5,6,5,5}, // R
        {7,4,7,1,7}, // S
        {7,2,2,2,2}, // T
        {5,5,5,5,7}, // U
        {5,5,5,5,2}, // V
        {5,5,7,7,5}, // W
        {5,5,2,5,5}, // X
        {5,5,2,2,2}, // Y
        {7,1,2,4,7}, // Z
    };
    static const uint8_t kColon[5] = {0,2,0,2,0};
    static const uint8_t kDot[5]   = {0,0,0,0,2};
    static const uint8_t kSlash[5] = {1,1,2,4,4};
    static const uint8_t kDash[5]  = {0,0,7,0,0};
    static const uint8_t kBang[5]  = {2,2,2,0,2};
    static const uint8_t kPlus[5]  = {0,2,7,2,0};
    static const uint8_t kLt[5]    = {1,2,4,2,1};
    static const uint8_t kGt[5]    = {4,2,1,2,4};
    static const uint8_t kLBrk[5]  = {6,4,4,4,6};
    static const uint8_t kRBrk[5]  = {3,1,1,1,3};

    c = char(std::toupper(static_cast<unsigned char>(c)));
    if (c >= '0' && c <= '9') return kDigits[c - '0'];
    if (c >= 'A' && c <= 'Z') return kLetters[c - 'A'];
    if (c == ':') return kColon;
    if (c == '.') return kDot;
    if (c == '/') return kSlash;
    if (c == '-') return kDash;
    if (c == '!') return kBang;
    if (c == '+') return kPlus;
    if (c == '<') return kLt;
    if (c == '>') return kGt;
    if (c == '[' || c == '(') return kLBrk;
    if (c == ']' || c == ')') return kRBrk;
    return kSpace;
}

std::string formatTime(float sec) {
    int totalTenths = int(std::max(0.0f, sec) * 10.0f);
    int mins = totalTenths / 600;
    int secs = (totalTenths / 10) % 60;
    int tenths = totalTenths % 10;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d.%d", mins % 100, secs, tenths);
    return buf;
}

const char* rankString(int rank) {
    switch (rank) {
        case 1: return "1ST";
        case 2: return "2ND";
        case 3: return "3RD";
        case 4: return "4TH";
        default: return "5TH";
    }
}

} // namespace

bool HudRenderer::init(const std::string& shaderDir) {
    shaderDir_ = shaderDir;
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    return reloadShaders();
}

void HudRenderer::shutdown() {
    if (vbo_) { glDeleteBuffers(1, &vbo_); vbo_ = 0; }
    if (vao_) { glDeleteVertexArrays(1, &vao_); vao_ = 0; }
    shader_.destroy();
}

bool HudRenderer::reloadShaders() {
    return shader_.loadFromFiles(shaderDir_ + "/hud_2d.vert", shaderDir_ + "/hud_2d.frag");
}

void HudRenderer::pushRect(float x, float y, float w, float h, float r, float g, float b, float a) {
    Vert2D v0{x,     y,     r, g, b, a};
    Vert2D v1{x + w, y,     r, g, b, a};
    Vert2D v2{x + w, y + h, r, g, b, a};
    Vert2D v3{x,     y + h, r, g, b, a};
    verts_.push_back(v0); verts_.push_back(v1); verts_.push_back(v2);
    verts_.push_back(v0); verts_.push_back(v2); verts_.push_back(v3);
}

void HudRenderer::pushText(float x, float y, float scale, const std::string& text, float r, float g, float b, float a) {
    float cx = x;
    for (char ch : text) {
        const uint8_t* gBits = glyph3x5(ch);
        for (int row = 0; row < 5; ++row) {
            uint8_t bits = gBits[row];
            for (int col = 0; col < 3; ++col) {
                if (bits & (4 >> col)) {
                    pushRect(cx + float(col) * scale, y + float(row) * scale, scale, scale, r, g, b, a);
                }
            }
        }
        cx += 4.0f * scale;
    }
}

void HudRenderer::beginBatch() {
    verts_.clear();
}

void HudRenderer::endBatch() {
    if (verts_.empty()) return;

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    shader_.use();
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(verts_.size() * sizeof(Vert2D)), verts_.data(), GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vert2D), reinterpret_cast<void*>(offsetof(Vert2D, x)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vert2D), reinterpret_cast<void*>(offsetof(Vert2D, r)));
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(verts_.size()));
    glBindVertexArray(0);
    glDisable(GL_BLEND);
}

void HudRenderer::renderHud(const HudTelemetry& hud, bool showCockpit, bool modernMode) {
    beginBatch();
    const float ledBoost = modernMode ? 1.35f : 1.0f;

    // 0. Subtle red impact flash across viewport (matching PD 0x16F4A)
    if (hud.damageFlash > 0.01f) {
        pushRect(0, 18, 320, 134, 1.2f, 0.08f, 0.04f, hud.damageFlash * 0.35f);
    }

    if (showCockpit) {
        // 1. Top Telemetry Bar LEDs (exact cutouts measured from COCKPIT.png!)
        // LAPS remaining (matches video LAPS:03 -> 00!)
        int lapsLeft = std::max(0, hud.totalLaps - hud.lap + (hud.phase == RacePhase::Finished ? 0 : 1));
        char lapBuf[16];
        std::snprintf(lapBuf, sizeof(lapBuf), "%02d", lapsLeft);
        pushText(66.0f, 6.0f, 1.2f, lapBuf, 1.05f * ledBoost, 0.18f, 0.10f, 1.0f);

        // ET (Elapsed Lap Time) & LT (Last/Current Lap Time)
        pushText(152.0f, 6.0f, 1.2f, formatTime(hud.elapsedSec), 1.05f * ledBoost, 0.20f, 0.10f, 1.0f);
        pushText(248.0f, 6.0f, 1.2f, formatTime(hud.lapSec), 1.05f * ledBoost, 0.20f, 0.10f, 1.0f);

        // 2. Horizontal Speedometer Bar (x=73, y=164, w=57, h=5) — authentic solid red fill matching video!
        float spdFrac = std::clamp(hud.speedNorm / 1.25f, 0.0f, 1.0f);
        float fillW = spdFrac * 55.0f;
        if (fillW > 0.5f) {
            float boostTint = (hud.boostGlow > 0.2f && spdFrac > 0.75f) ? 0.45f : 0.0f;
            pushRect(74.0f, 165.0f, fillW, 3.0f, 1.15f * ledBoost, 0.12f + boostTint, 0.08f, 1.0f);
        }

        // 3. Twin Vertical Engine Temperature Gauges (x=89..95 & x=99..105, y=177..194) matching official Manual!
        auto drawTempBar = [&](float bx, float temp01) {
            float h = std::clamp(temp01, 0.05f, 1.0f) * 15.0f;
            float r = (temp01 > 0.78f) ? 1.35f * ledBoost : (temp01 > 0.55f ? 1.15f * ledBoost : 0.12f);
            float g = (temp01 > 0.78f) ? 0.14f : 1.05f * ledBoost;
            pushRect(bx, 193.0f - h, 4.0f, h, r, g, 0.18f, 1.0f);
        };
        drawTempBar(90.0f, hud.engineTempL);
        drawTempBar(100.0f, hud.engineTempR);

        // 4. Fuel Tank Gauge ('F'..'E': x=266, y=177, w=6, h=17)
        float fuelH = std::clamp(hud.fuel, 0.0f, 1.0f) * 15.0f;
        if (fuelH > 0.5f) {
            float fr = (hud.fuel < 0.25f) ? 1.25f * ledBoost : (hud.fuel < 0.5f ? 1.1f * ledBoost : 0.12f);
            float fg = (hud.fuel < 0.25f) ? 0.15f : 1.05f * ledBoost;
            pushRect(267.0f, 193.0f - fuelH, 4.0f, fuelH, fr, fg, 0.15f, 1.0f);
        }

        // 5a. Proximity Warning & Pitch-Lock Indicator LED (x=145, y=171, w=9, h=3)
        if (hud.wallProximity > 0.15f) {
            float blinkFreq = 6.0f + hud.wallProximity * 22.0f;
            bool blinkOn = std::sin(hud.timeSec * blinkFreq) > 0.0f;
            if (blinkOn) pushRect(146.0f, 171.5f, 7.0f, 2.0f, 1.35f * ledBoost, 0.20f, 0.10f, 1.0f);
        } else if (hud.pitchLock) {
            pushRect(146.0f, 171.5f, 7.0f, 2.0f, 0.15f, 1.1f * ledBoost, 0.30f, 1.0f);
        } else {
            pushRect(146.0f, 171.5f, 7.0f, 2.0f, 1.15f * ledBoost, 0.55f, 0.10f, 1.0f);
        }

        // 5b. Systems Status Scanner Light (x=159..174, y=171) — sweeps smoothly when healthy, jitters if damaged!
        {
            float sweep = 0.5f + 0.5f * std::sin(hud.timeSec * (hud.maxDamage > 0.2f ? 14.0f : 4.2f));
            if (hud.maxDamage > 0.2f && std::sin(hud.timeSec * 31.0f) > 0.4f) sweep = 0.15f;
            float sx = 160.0f + sweep * 11.0f;
            pushRect(sx, 171.5f, 3.0f, 2.0f, 1.25f * ledBoost, 0.15f, 0.12f, 1.0f);
        }

        // 6. Authentic Right-Center CRT MFD (x=188, y=160, w=58, h=33) when not in Large Mirror mode!
        if (!hud.largeMirrorMode) {
            if (hud.relocating) {
                pushText(193.0f, 165.0f, 0.85f, "PLEASE WAIT", 1.20f * ledBoost, 0.22f, 0.14f, 1.0f);
                pushText(208.0f, 174.0f, 0.85f, "FOR", 1.20f * ledBoost, 0.22f, 0.14f, 1.0f);
                pushText(195.0f, 183.0f, 0.85f, "RELOCATION", 1.20f * ledBoost, 0.22f, 0.14f, 1.0f);
            } else if (hud.mfdOverrideActive) {
                for (int i = 0; i < 3; ++i) {
                    if (!hud.mfdLines[i].empty()) {
                        pushText(191.0f, 164.0f + float(i) * 9.0f, 0.85f, hud.mfdLines[i],
                                 1.20f * ledBoost, (i == 0 ? 0.88f : 0.25f), 0.16f, 1.0f);
                    }
                }
            } else if (!hud.engineOn) {
                pushText(194.0f, 173.0f, 1.05f, "ENGINE OFF", 1.25f * ledBoost, 0.25f, 0.12f, 1.0f);
            } else if (hud.autopilot) {
                pushText(198.0f, 166.0f, 1.0f, "AUTOPILOT", 0.25f, 1.05f * ledBoost, 1.25f * ledBoost, 1.0f);
                pushText(196.0f, 177.0f, 0.9f, "PRESS SPACE", 0.85f, 0.90f, 0.98f, 0.9f);
                pushText(202.0f, 185.0f, 0.9f, "TO RACE!", 1.15f * ledBoost, 0.85f, 0.20f, 0.95f);
            } else if (hud.phase == RacePhase::Countdown) {
                pushText(196.0f, 171.0f, 1.05f, "STAND BY", 1.15f * ledBoost, 0.85f * ledBoost, 0.15f, 1.0f);
                pushText(197.0f, 181.0f, 0.95f, "FOR START", 1.05f * ledBoost, 0.25f, 0.15f, 1.0f);
            } else if (hud.phase == RacePhase::Racing && hud.elapsedSec < 2.2f) {
                // Exact iconic "ENGINE ON" MFD screen from the video (ET:00:01.7)!
                pushText(197.0f, 173.0f, 1.15f, "ENGINE ON", 1.20f * ledBoost, 0.18f, 0.12f, 1.0f);
            } else if (hud.phase == RacePhase::Racing) {
                // Authentic "POSITIONS-" MFD table matching the video!
                pushText(191.0f, 162.0f, 0.85f, "POSITIONS-", 1.15f * ledBoost, 0.22f, 0.14f, 1.0f);
                const char* ord[3] = {"1ST", "2ND", "3RD"};
                for (int i = 0; i < 3; ++i) {
                    float ry = 170.0f + float(i) * 7.5f;
                    bool isYou = (hud.top3Names[i] == "YOU");
                    float r = isYou ? 1.20f * ledBoost : 1.05f * ledBoost;
                    float g = isYou ? 0.95f * ledBoost : 0.22f;
                    float b = isYou ? 0.22f : 0.14f;
                    pushText(191.0f, ry, 0.8f, ord[i], r, g, b, 1.0f);
                    pushText(206.0f, ry, 0.8f, hud.top3Names[i].substr(0, 5), r, g, b, 1.0f);
                    pushText(231.0f, ry, 0.8f, "L" + std::to_string(hud.top3Laps[i]), r, g, b, 1.0f);
                }
            }
            // Note: on RacePhase::Finished, Renderer draws the actual waving Amiga FLAG1..FLAG3 BOB inside the MFD!
        }
    }

    // 7. Authentic Upper-Right Starting Lights Gantry Inset Frame (matches video at 0:00!)
    // The actual Amiga STARTLT0..STARTLT7 BOB sprite is blitted directly onto the bar by Renderer!
    if (!hud.autopilot && (hud.phase == RacePhase::Countdown || (hud.phase == RacePhase::Racing && hud.elapsedSec < 0.85f))) {
        const float ix = 212.0f, iy = 24.0f, iw = 96.0f, ih = 36.0f;
        pushRect(ix - 2.0f, iy - 2.0f, iw + 4.0f, ih + 4.0f, 0.28f, 0.28f, 0.30f, 1.0f); // outer dark grey bezel
        pushRect(ix - 1.0f, iy - 1.0f, iw + 2.0f, ih + 2.0f, 0.94f, 0.94f, 0.96f, 1.0f); // white inner border
        pushRect(ix, iy, iw, ih, 0.04f, 0.44f, 0.92f, 0.95f);                             // sky-blue inset backdrop
        // Two grey vertical support struts holding the light bar
        pushRect(ix + 20.0f, iy, 3.0f, 16.0f, 0.45f, 0.46f, 0.48f, 1.0f);
        pushRect(ix + iw - 23.0f, iy, 3.0f, 16.0f, 0.45f, 0.46f, 0.48f, 1.0f);
        // Dark housing backing behind the Amiga STARTLT sprite
        pushRect(ix + 10.0f, iy + 15.0f, 76.0f, 12.0f, 0.14f, 0.14f, 0.16f, 1.0f);
        // Bright green GO glow overlay right on launch!
        if (hud.phase == RacePhase::Racing) {
            for (int l = 0; l < 5; ++l) {
                pushRect(ix + 15.0f + float(l) * 14.0f, iy + 18.0f, 8.0f, 6.0f, 0.18f, 1.45f * ledBoost, 0.28f, 1.0f);
            }
        }
    }

    // 8. Center-canopy Alerts (Wrong Way, Race Finished)
    if (!hud.autopilot) {
        if (hud.wrongWay) {
            pushRect(102, 42, 116, 18, 0.12f, 0.02f, 0.02f, 0.82f);
            pushText(108.0f, 46.0f, 2.0f, "WRONG WAY!", 1.35f * ledBoost, 0.18f, 0.12f, 1.0f);
        } else if (hud.phase == RacePhase::Finished) {
            pushRect(88, 38, 144, 24, 0.04f, 0.08f, 0.14f, 0.85f);
            std::string msg = std::string("RACE FINISHED - ") + rankString(hud.rank);
            pushText(94.0f, 46.0f, 1.6f, msg, 0.35f, 1.25f * ledBoost, 0.55f, 1.0f);
        }
    }

    endBatch();
}

} // namespace pd
