#include "ui/menu_system.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace pd {

namespace {
std::string fmtSec(float s) {
    if (s <= 0.0f || s >= 999.0f) return "--:--.-";
    int tenths = int(s * 10.0f);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d.%d", (tenths / 600) % 100, (tenths / 10) % 60, tenths % 10);
    return buf;
}

std::string fmtFloat(float v) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%.2f", v);
    return buf;
}

struct Rect { float x, y, w, h; };
bool hitRect(const Rect& r, float mx, float my) {
    return mx >= r.x && mx <= r.x + r.w && my >= r.y && my <= r.y + r.h;
}

// Exact pixel rectangles of the 9 hardware console buttons on PDArtwork/Options (320x200)
// Layout: 3 columns x 3 rows:
//   0:TrackDesc   3:Practice   6:Mouse
//   1:PilotInfo   4:Race       7:Joystick/Gamepad
//   2:ChampPos    5:Tune-Up    8:Datalink
constexpr Rect kOptBtns[9] = {
    { 17, 128, 44, 15}, { 17, 152, 44, 15}, { 17, 176, 44, 15},
    { 69, 128, 44, 15}, { 69, 152, 44, 15}, { 69, 176, 44, 15},
    {144, 128, 44, 15}, {144, 152, 44, 15}, {144, 176, 44, 15}
};
constexpr Rect kOptLed[9] = {
    { 22, 133, 5, 5}, { 22, 157, 5, 5}, { 22, 181, 5, 5},
    { 74, 133, 5, 5}, { 74, 157, 5, 5}, { 74, 181, 5, 5},
    {149, 133, 5, 5}, {149, 157, 5, 5}, {149, 181, 5, 5}
};
constexpr Rect kOptMapBox     = { 15,  13, 160, 100};
constexpr Rect kOptSettingsBtn= {208, 179,  96,  13};

// Matching text rows inside the Right CRT window (x=209..303) for all 9 Options buttons!
constexpr Rect kOptTextRows[9] = {
    {209,  32, 94,  9}, // 0: TRACK DESCRIPTIONS
    {209,  42, 94,  9}, // 1: PILOT INFORMATION
    {209,  52, 94, 17}, // 2: CHAMPIONSHIP POSITIONS (2 lines)
    {209,  76, 94,  9}, // 3: PRACTICE (PITS)
    {209,  86, 94,  9}, // 4: RACE
    {209,  96, 94,  9}, // 5: TUNE-UP
    {209, 112, 94,  9}, // 6: MOUSE CONTROL
    {209, 122, 94,  9}, // 7: JOYSTICK CONTROL
    {209, 132, 94,  9}  // 8: SELECT DATALINK
};

constexpr const char* kOptShortNames[9] = {
    "TRACK DESCRIPTIONS",
    "PILOT INFORMATION",
    "CHAMPIONSHIP POS.",
    "PRACTICE (PITS)",
    "RACE",
    "TUNE-UP",
    "MOUSE CONTROL",
    "JOYSTICK CONTROL",
    "SELECT DATALINK"
};

constexpr const char* kOptHints[9] = {
    "VIEW AND CYCLE TRACKS",
    "VIEW RIVAL PROFILES",
    "POINTS AND RECORDS",
    "START IN ROBOPIT BAY",
    "LAUNCH TRACK RACE",
    "FUEL AND FILTERS",
    "USE MOUSE YOKE STEER",
    "USE GAMEPAD / KEYS",
    "LAN / UDP 2P LINK"
};

constexpr const char* kTuneHoverLabels[8] = {
    "> OK - SAVE/EXIT",
    "> NEXT TRACK (+1)",
    "> PREV TRACK (-1)",
    "> TOGGLE PITCH LOCK",
    "> NEXT FUEL GRADE",
    "> PREV FUEL GRADE",
    "> NEXT ATMOS FILTER",
    "> PREV ATMOS FILTER"
};

// Exact pixel rectangles of hardware buttons on PDArtwork/TuneUp (320x200)
// 0=OK, 1=TrkUp, 2=TrkDn, 3=PitchLock, 4=FuelUp, 5=FuelDn, 6=FilterUp, 7=FilterDn
constexpr Rect kTuneBtns[8] = {
    { 20,  15, 45, 16}, // 0: OK
    { 20,  90, 45, 15}, // 1: Track Up
    { 20, 134, 45, 15}, // 2: Track Down
    {149,  15, 46, 16}, // 3: Pitch Lock (Y-Lock)
    {149,  88, 46, 16}, // 4: Fuel Up
    {149, 110, 46, 16}, // 5: Fuel Down
    {149, 146, 46, 16}, // 6: Filter Up
    {149, 168, 46, 16}  // 7: Filter Down
};
constexpr Rect kTuneLed[8] = {
    { 26,  21, 5, 4},
    { 26,  95, 5, 4},
    { 26, 139, 5, 4},
    {155,  21, 5, 4},
    {155,  94, 5, 4},
    {155, 116, 5, 4},
    {155, 152, 5, 4},
    {155, 174, 5, 4}
};

constexpr int kMaxVisibleRows = 9;
constexpr float kPanelX = 28.0f;
constexpr float kPanelW = 264.0f;
constexpr float kRowStartY = 42.0f;
constexpr float kRowH = 14.0f;

void drawTrackMiniMap(HudRenderer& hud, const TrackData& trk, float rx, float ry, float rw, float rh) {
    // Dark CRT interior + crisp red border matching winuae_1.mp4!
    hud.pushRect(rx, ry, rw, rh, 0.01f, 0.01f, 0.02f, 1.0f);
    hud.pushRect(rx + 2, ry + 2, rw - 4, 1.5f, 0.92f, 0.12f, 0.10f, 1.0f);
    hud.pushRect(rx + 2, ry + rh - 3.5f, rw - 4, 1.5f, 0.92f, 0.12f, 0.10f, 1.0f);
    hud.pushRect(rx + 2, ry + 2, 1.5f, rh - 4, 0.92f, 0.12f, 0.10f, 1.0f);
    hud.pushRect(rx + rw - 3.5f, ry + 2, 1.5f, rh - 4, 0.92f, 0.12f, 0.10f, 1.0f);

    if (trk.segments.size() < 4) return;
    float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
    for (const auto& seg : trk.segments) {
        Vec3 c = (seg.v[2] + seg.v[3]) * 0.5f;
        minX = std::min(minX, c.x); maxX = std::max(maxX, c.x);
        minZ = std::min(minZ, c.z); maxZ = std::max(maxZ, c.z);
    }
    float spanX = std::max(100.0f, maxX - minX);
    float spanZ = std::max(100.0f, maxZ - minZ);
    float pad = 16.0f;
    float scale = std::min((rw - pad * 2.0f) / spanX, (rh - pad * 2.0f) / spanZ);
    float offX = rx + rw * 0.5f - (minX + maxX) * 0.5f * scale;
    float offY = ry + rh * 0.5f - (minZ + maxZ) * 0.5f * scale;

    auto toMap = [&](const Vec3& p) -> Vec2 {
        return {p.x * scale + offX, p.z * scale + offY};
    };

    // Draw thick grey/white ribbon segments for the top-down circuit plan
    const size_t n = trk.segments.size();
    for (size_t i = 0; i < n; ++i) {
        Vec3 c0 = (trk.segments[i].v[2] + trk.segments[i].v[3]) * 0.5f;
        Vec3 c1 = (trk.segments[(i + 1) % n].v[2] + trk.segments[(i + 1) % n].v[3]) * 0.5f;
        Vec2 p0 = toMap(c0), p1 = toMap(c1);
        for (int s = 0; s <= 4; ++s) {
            float t = float(s) / 4.0f;
            float px = p0.x + (p1.x - p0.x) * t;
            float py = p0.y + (p1.y - p0.y) * t;
            hud.pushRect(px - 2.5f, py - 2.5f, 5.0f, 5.0f, 0.78f, 0.80f, 0.84f, 1.0f);
            hud.pushRect(px - 1.5f, py - 1.5f, 3.0f, 3.0f, 0.36f, 0.38f, 0.42f, 1.0f);
        }
    }
    // Checkered Start/Finish marker at segment 1
    Vec3 st = (trk.segments[1 % n].v[2] + trk.segments[1 % n].v[3]) * 0.5f;
    Vec2 sp = toMap(st);
    hud.pushRect(sp.x - 4.0f, sp.y - 4.0f, 4.0f, 4.0f, 1.0f, 1.0f, 1.0f, 1.0f);
    hud.pushRect(sp.x,        sp.y,        4.0f, 4.0f, 1.0f, 1.0f, 1.0f, 1.0f);
    hud.pushRect(sp.x - 4.0f, sp.y,        4.0f, 4.0f, 0.05f, 0.05f, 0.05f, 1.0f);
    hud.pushRect(sp.x,        sp.y - 4.0f, 4.0f, 4.0f, 0.05f, 0.05f, 0.05f, 1.0f);
    hud.pushRect(sp.x - 7.5f, sp.y - 1.5f, 3.5f, 3.0f, 1.0f, 0.15f, 0.12f, 1.0f);
}

} // namespace

void MenuSystem::setState(ScreenState s) {
    state_ = s;
    cursor_ = 0;
    scrollOffset_ = 0;
}

void MenuSystem::openSettings(ScreenState returnTo) {
    if (returnTo != ScreenState::Settings) {
        settingsReturn_ = returnTo;
    } else if (settingsReturn_ == ScreenState::Settings) {
        settingsReturn_ = ScreenState::MainMenu;
    }
    setState(ScreenState::Settings);
}

void MenuSystem::openTuneUp(ScreenState returnTo) {
    if (returnTo != ScreenState::TuneUp) {
        tuneUpReturn_ = returnTo;
    } else if (tuneUpReturn_ == ScreenState::TuneUp) {
        tuneUpReturn_ = ScreenState::MainMenu;
    }
    setState(ScreenState::TuneUp);
}

std::string MenuSystem::backgroundArtworkKey() const {
    switch (state_) {
        case ScreenState::Title:      return "PDArtwork/LoadScrn32";
        case ScreenState::MainMenu:   return "PDArtwork/Options";
        case ScreenState::TuneUp:     return "PDArtwork/TuneUp";
        case ScreenState::Settings:   return (settingsReturn_ == ScreenState::Paused) ? "" : "PDArtwork/Options";
        case ScreenState::HighScores: return "PDArtwork/TVBack";
        case ScreenState::Datalink:   return "PDArtwork/TVBack";
        case ScreenState::PitStop:    return "PDArtwork/PitBack";
        case ScreenState::Results:    return "PDArtwork/FIRST";
        case ScreenState::Racing:
        case ScreenState::Paused:
        default:                      return "";
    }
}

std::vector<MenuSystem::Item> MenuSystem::buildCurrentItems(const GameSettings& s,
                                                            const std::vector<TrackData>& tracks,
                                                            const ChampionshipState& champ,
                                                            const DatalinkUdp& datalink) const {
    std::vector<Item> items;
    if (state_ == ScreenState::MainMenu) {
        items.push_back({"START CHAMPIONSHIP", "7 PLANETS", false});
        items.push_back({"QUICK RACE TRACK", tracks[selectedTrack_].theme.name, true});
        items.push_back({"PRACTICE (ROBOPIT)", "PIT BAY -> TRACK", false});
        items.push_back({"SHIP TUNE-UP", "FUEL + FILTERS", false});
        items.push_back({"SETTINGS", "MENU / SHADERS / INPUT", false});
        items.push_back({"LAP RECORDS", "HIGHSCORES.TAB", false});
        items.push_back({"DATALINK LAN UDP", datalink.statusText(), false});
        items.push_back({"AUTOPILOT DEMO", "60+ FPS FLYTHROUGH", false});
        items.push_back({"QUIT TO DESKTOP", "", false});
    } else if (state_ == ScreenState::TuneUp) {
        items.push_back({"FUEL GRADE", fuelGradeName(s.fuelGrade), true});
        items.push_back({"ATMOS FILTER", atmosFilterName(s.atmosFilter), true});
        items.push_back({"TRACK SELECT", tracks[selectedTrack_].theme.name, true});
        items.push_back({"RACE LAPS", std::to_string(s.defaultLaps), true});
        items.push_back({"LAUNCH RACE!", "START GRID", false});
        items.push_back({"BACK", "", false});
    } else if (state_ == ScreenState::Settings) {
        items.push_back({"MENU STYLE [F5]",     menuStyleName(s.menuStyle), true});
        items.push_back({"RENDER MODE [F1]",    s.modernMode ? "MODERN HD 16:9" : "ORIGINAL AMIGA 4:3", true});
        items.push_back({"GLSL SHADER [F2]",    postShaderName(s.postPreset), true});
        items.push_back({"HD GLSL TEXTURES [F7]", s.hdTextures ? "ON (PROCEDURAL)" : "OFF (SMOOTH)", true});
        items.push_back({"SOUND FX PACK",       s.hdSfxPack ? "NEW HD (11LABS)" : "ORIGINAL AMIGA", true});
        items.push_back({"COCKPIT + MIRROR [F3]", s.showCockpit ? "ON" : "OFF", true});
        items.push_back({"MFD DISPLAY [N]",     s.largeMirrorMode ? "LARGE MIRROR" : "AUTHENTIC MFD", true});
        items.push_back({"WEATHER STORM [F9]",  s.stormEnabled ? "ON" : "OFF", true});
        items.push_back({"PITCH LOCK [Y/F6]",   s.pitchLock ? "ON" : "OFF", true});
        items.push_back({"CENTER FIELD [Z/X/C]", std::to_string(s.centeringField) + "/9", true});
        items.push_back({"WALL PROX BEEP [U]",  s.wallWarningAudio ? "ON" : "OFF", true});
        items.push_back({"INPUT MODE [TAB]",    controlModeName(s.controlMode), true});
        items.push_back({"MOUSE SENSITIVITY",   fmtFloat(s.mouseSensitivity), true});
        items.push_back({"GAMEPAD SENSITIVITY", fmtFloat(s.gamepadSensitivity), true});
        items.push_back({"GAMEPAD DEADZONE",    fmtFloat(s.gamepadDeadzone), true});
        items.push_back({"PAULA AUDIO [M]",     s.audioEnabled ? "ON" : "OFF", true});
        items.push_back({"AMIGA 4.4KHZ [F8]",   s.amigaFilter ? "ON" : "OFF", true});
        items.push_back({"VSYNC",               s.vsync ? "ON" : "OFF", true});
        items.push_back({"EXPORT PNG ASSETS",   "RUN EXPORTER", false});
        items.push_back({"RELOAD SHADERS [R]",  "HOT-RELOAD", false});
        items.push_back({"SAVE AND BACK",       "", false});
    } else if (state_ == ScreenState::Paused) {
        items.push_back({"RESUME RACE", "", false});
        items.push_back({"ENTER ROBOPIT [B]", "ANIMATED PIT BAY", false});
        items.push_back({"SETTINGS [F10]", "MENU / SHADERS / INPUT", false});
        items.push_back({"RESTART RACE", "", false});
        items.push_back({"MAIN MENU", "", false});
    } else if (state_ == ScreenState::PitStop) {
        items.push_back({"REPAIR + REFUEL ALL", "100% RESTORE", false});
        items.push_back({"EXIT ROBOPITS", "LAUNCH VIA PIT TUNNEL", false});
    } else if (state_ == ScreenState::HighScores) {
        items.push_back({"BACK TO MAIN MENU", "", false});
    } else if (state_ == ScreenState::Datalink) {
        items.push_back({"HOST LAN GAME", "MASTER UDP :" + std::to_string(s.datalinkPort), false});
        items.push_back({"JOIN LAN GAME", "SLAVE " + s.datalinkIp, false});
        items.push_back({"DISCONNECT DATALINK", datalink.statusText(), false});
        items.push_back({"LAUNCH RACE!", tracks[selectedTrack_].theme.name, false});
        items.push_back({"BACK TO MAIN MENU", "", false});
    } else if (state_ == ScreenState::Results) {
        if (champ.active() && !champ.seriesComplete()) {
            items.push_back({"NEXT CHAMPIONSHIP TRACK", "", false});
        }
        items.push_back({"RACE AGAIN", "", false});
        items.push_back({"MAIN MENU", "", false});
    }
    return items;
}

MenuAction MenuSystem::update(const MenuInput& in,
                              float dt,
                              GameSettings& s,
                              const std::vector<TrackData>& tracks,
                              ChampionshipState& champ,
                              const DatalinkUdp& datalink) {
    if (statusTimer_ > 0.0f) statusTimer_ = std::max(0.0f, statusTimer_ - dt);

    if (state_ == ScreenState::Title) {
        if (in.confirm || in.mouseClick || in.back) {
            setState(ScreenState::MainMenu);
        }
        return MenuAction::None;
    }

    // -------------------------------------------------------------------------
    // AUTHENTIC ORIGINAL AMIGA MENU NAVIGATION (Options & TuneUp consoles!)
    // -------------------------------------------------------------------------
    if (s.menuStyle == MenuStyle::OriginalAmiga && state_ == ScreenState::MainMenu) {
        int col = origBtn_ / 3;
        int row = origBtn_ % 3;
        if (in.up)    row = (row + 2) % 3;
        if (in.down)  row = (row + 1) % 3;
        if (in.left)  col = (col + 2) % 3;
        if (in.right) col = (col + 1) % 3;
        origBtn_ = col * 3 + row;

        bool hoverSettings = false;
        if (in.mouseMoved) {
            bool hitBtn = false;
            for (int i = 0; i < 9; ++i) {
                if (hitRect(kOptBtns[i], in.mouseX, in.mouseY)) {
                    origBtn_ = i;
                    hitBtn = true;
                    break;
                }
            }
            // Also allow hovering directly over the text rows in the Right CRT!
            if (!hitBtn && origInfoTab_ == 0) {
                for (int i = 0; i < 9; ++i) {
                    if (hitRect(kOptTextRows[i], in.mouseX, in.mouseY)) {
                        origBtn_ = i;
                        break;
                    }
                }
            }
            hoverSettings = hitRect(kOptSettingsBtn, in.mouseX, in.mouseY);
        }

        if (in.back) {
            openSettings(ScreenState::MainMenu);
            return MenuAction::None;
        }

        if (in.mouseClick) {
            if (hoverSettings || hitRect(kOptSettingsBtn, in.mouseX, in.mouseY)) {
                openSettings(ScreenState::MainMenu);
                return MenuAction::None;
            }
            if (hitRect(kOptMapBox, in.mouseX, in.mouseY)) {
                selectedTrack_ = (selectedTrack_ + 1) % 7;
                origInfoTab_ = 1;
                return MenuAction::None;
            }
        }

        if (in.confirm || in.mouseClick) {
            switch (origBtn_) {
                case 0: // Track Descriptions (cycles track & shows map + details)
                    if (origInfoTab_ == 1) selectedTrack_ = (selectedTrack_ + 1) % 7;
                    origInfoTab_ = 1;
                    return MenuAction::None;
                case 1: // Pilot Information
                    if (origInfoTab_ == 2) origPilotIdx_ = (origPilotIdx_ + 1) % 4;
                    origInfoTab_ = 2;
                    return MenuAction::None;
                case 2: // Championship Positions
                    origInfoTab_ = 3;
                    return MenuAction::None;
                case 3: // Practice -> Animated RoboPit -> Pit Exit Tunnel!
                    return MenuAction::StartPractice;
                case 4: // Race!
                    return MenuAction::StartQuickRace;
                case 5: // Tune-Up Console!
                    openTuneUp(ScreenState::MainMenu);
                    return MenuAction::None;
                case 6: // Mouse Control
                    s.controlMode = ControlMode::MouseKeyboard;
                    s.saveToFile();
                    setStatusBanner("MOUSE CONTROL SELECTED");
                    return MenuAction::ApplySettings;
                case 7: // Joystick / Gamepad Control
                    s.controlMode = ControlMode::KeyboardGamepad;
                    s.saveToFile();
                    setStatusBanner("JOYSTICK / GAMEPAD SELECTED");
                    return MenuAction::ApplySettings;
                case 8: // Select Datalink
                    setState(ScreenState::Datalink);
                    return MenuAction::None;
            }
        }
        return MenuAction::None;
    }

    if (s.menuStyle == MenuStyle::OriginalAmiga && state_ == ScreenState::TuneUp) {
        if (in.up || in.left)    origTuneBtn_ = (origTuneBtn_ + 7) % 8;
        if (in.down || in.right) origTuneBtn_ = (origTuneBtn_ + 1) % 8;
        if (in.mouseMoved) {
            for (int i = 0; i < 8; ++i) {
                if (hitRect(kTuneBtns[i], in.mouseX, in.mouseY)) {
                    origTuneBtn_ = i;
                    break;
                }
            }
        }
        if (in.back) {
            s.saveToFile();
            setState(tuneUpReturn_);
            return MenuAction::ApplySettings;
        }
        if (in.confirm || in.mouseClick) {
            switch (origTuneBtn_) {
                case 0: // OK
                    s.saveToFile();
                    setState(tuneUpReturn_);
                    return MenuAction::ApplySettings;
                case 1: selectedTrack_ = (selectedTrack_ + 1) % 7; break;
                case 2: selectedTrack_ = (selectedTrack_ + 6) % 7; break;
                case 3: s.pitchLock = !s.pitchLock; break;
                case 4: s.fuelGrade = static_cast<FuelGrade>((int(s.fuelGrade) + 1) % int(FuelGrade::Count)); break;
                case 5: s.fuelGrade = static_cast<FuelGrade>((int(s.fuelGrade) + int(FuelGrade::Count) - 1) % int(FuelGrade::Count)); break;
                case 6: s.atmosFilter = static_cast<AtmosFilter>((int(s.atmosFilter) + 1) % int(AtmosFilter::Count)); break;
                case 7: s.atmosFilter = static_cast<AtmosFilter>((int(s.atmosFilter) + int(AtmosFilter::Count) - 1) % int(AtmosFilter::Count)); break;
            }
            s.saveToFile();
            return MenuAction::ApplySettings;
        }
        return MenuAction::None;
    }

    // -------------------------------------------------------------------------
    // MODERN RECOMP MENU NAVIGATION (and shared Settings/Pause/Datalink/Results)
    // -------------------------------------------------------------------------
    auto items = buildCurrentItems(s, tracks, champ, datalink);
    if (items.empty()) return MenuAction::None;
    const int count = int(items.size());
    cursor_ = std::clamp(cursor_, 0, count - 1);

    if (in.up)   cursor_ = (cursor_ - 1 + count) % count;
    if (in.down) cursor_ = (cursor_ + 1) % count;

    int visibleRows = std::min(count, kMaxVisibleRows);
    if (cursor_ < scrollOffset_) scrollOffset_ = cursor_;
    if (cursor_ >= scrollOffset_ + visibleRows) scrollOffset_ = cursor_ - visibleRows + 1;

    float listStartY = kRowStartY;
    if (state_ == ScreenState::HighScores) listStartY = 148.0f;
    else if (state_ == ScreenState::PitStop) listStartY = 122.0f;
    else if (state_ == ScreenState::Results) listStartY = 132.0f;

    if (in.mouseMoved && in.mouseX >= kPanelX && in.mouseX <= kPanelX + kPanelW) {
        for (int vi = 0; vi < visibleRows; ++vi) {
            float ry = listStartY + float(vi) * kRowH;
            if (in.mouseY >= ry - 1.5f && in.mouseY < ry + kRowH - 1.5f) {
                cursor_ = scrollOffset_ + vi;
                break;
            }
        }
    }

    // Clickable [BACK] pill in the Settings header (always reachable without scrolling!)
    constexpr Rect kSettingsBackBtn = {216.0f, 15.5f, 46.0f, 11.5f};
    if (state_ == ScreenState::Settings && in.mouseClick && hitRect(kSettingsBackBtn, in.mouseX, in.mouseY)) {
        s.saveToFile();
        ScreenState dst = (settingsReturn_ == ScreenState::Settings) ? ScreenState::MainMenu : settingsReturn_;
        setState(dst);
        return MenuAction::ApplySettings;
    }

    if (in.back) {
        if (state_ == ScreenState::Paused) return MenuAction::ResumeRace;
        if (state_ == ScreenState::PitStop) return MenuAction::ResumeRace;
        if (state_ == ScreenState::TuneUp) {
            s.saveToFile();
            ScreenState dst = (tuneUpReturn_ == ScreenState::TuneUp) ? ScreenState::MainMenu : tuneUpReturn_;
            setState(dst);
            return MenuAction::ApplySettings;
        }
        if (state_ == ScreenState::Settings) {
            s.saveToFile();
            ScreenState dst = (settingsReturn_ == ScreenState::Settings) ? ScreenState::MainMenu : settingsReturn_;
            setState(dst);
            return MenuAction::ApplySettings;
        }
        if (state_ == ScreenState::MainMenu) {
            setState(ScreenState::Title);
            return MenuAction::None;
        }
        setState(ScreenState::MainMenu);
        return MenuAction::None;
    }

    int dir = 0;
    if (in.left) dir = -1;
    if (in.right) dir = +1;
    bool activate = in.confirm || in.mouseClick;

    auto adjustEditable = [&](int delta) -> MenuAction {
        if (state_ == ScreenState::MainMenu && cursor_ == 1) {
            selectedTrack_ = (selectedTrack_ + delta + 8) % 8;
            return MenuAction::None;
        }
        if (state_ == ScreenState::TuneUp) {
            if (cursor_ == 0) s.fuelGrade = static_cast<FuelGrade>((int(s.fuelGrade) + delta + int(FuelGrade::Count)) % int(FuelGrade::Count));
            else if (cursor_ == 1) s.atmosFilter = static_cast<AtmosFilter>((int(s.atmosFilter) + delta + int(AtmosFilter::Count)) % int(AtmosFilter::Count));
            else if (cursor_ == 2) selectedTrack_ = (selectedTrack_ + delta + 8) % 8;
            else if (cursor_ == 3) s.defaultLaps = std::clamp(s.defaultLaps + delta, 1, 10);
            s.saveToFile();
            return MenuAction::ApplySettings;
        }
        if (state_ == ScreenState::Settings) {
            switch (cursor_) {
                case 0:  s.menuStyle = static_cast<MenuStyle>((int(s.menuStyle) + delta + int(MenuStyle::Count)) % int(MenuStyle::Count)); break;
                case 1:  s.modernMode = !s.modernMode; break;
                case 2:  s.postPreset = static_cast<PostShaderPreset>((int(s.postPreset) + delta + int(PostShaderPreset::Count)) % int(PostShaderPreset::Count)); break;
                case 3:  s.hdTextures = !s.hdTextures; break;
                case 4:  s.hdSfxPack = !s.hdSfxPack; break;
                case 5:  s.showCockpit = !s.showCockpit; break;
                case 6:  s.largeMirrorMode = !s.largeMirrorMode; break;
                case 7:  s.stormEnabled = !s.stormEnabled; break;
                case 8:  s.pitchLock = !s.pitchLock; break;
                case 9:  s.centeringField = std::clamp(s.centeringField + delta, 0, 9); break;
                case 10: s.wallWarningAudio = !s.wallWarningAudio; break;
                case 11: s.controlMode = static_cast<ControlMode>((int(s.controlMode) + delta + int(ControlMode::Count)) % int(ControlMode::Count)); break;
                case 12: s.mouseSensitivity = std::clamp(s.mouseSensitivity + float(delta) * 0.15f, 0.25f, 2.5f); break;
                case 13: s.gamepadSensitivity = std::clamp(s.gamepadSensitivity + float(delta) * 0.15f, 0.4f, 2.2f); break;
                case 14: s.gamepadDeadzone = std::clamp(s.gamepadDeadzone + float(delta) * 0.02f, 0.04f, 0.34f); break;
                case 15: s.audioEnabled = !s.audioEnabled; break;
                case 16: s.amigaFilter = !s.amigaFilter; break;
                case 17: s.vsync = !s.vsync; break;
                default: return MenuAction::None;
            }
            s.saveToFile();
            return MenuAction::ApplySettings;
        }
        return MenuAction::None;
    };

    if (dir != 0 && items[cursor_].editable) {
        return adjustEditable(dir);
    }

    if (activate) {
        if (state_ == ScreenState::MainMenu) {
            switch (cursor_) {
                case 0: return MenuAction::StartChampionship;
                case 1: return MenuAction::StartQuickRace;
                case 2: return MenuAction::StartPractice;
                case 3: openTuneUp(ScreenState::MainMenu); return MenuAction::None;
                case 4: openSettings(ScreenState::MainMenu); return MenuAction::None;
                case 5: setState(ScreenState::HighScores); return MenuAction::None;
                case 6: setState(ScreenState::Datalink); return MenuAction::None;
                case 7: return MenuAction::StartDemo;
                case 8: return MenuAction::Quit;
            }
        } else if (state_ == ScreenState::TuneUp) {
            if (cursor_ < 4) return adjustEditable(+1);
            if (cursor_ == 4) return MenuAction::StartQuickRace;
            setState(tuneUpReturn_);
            return MenuAction::None;
        } else if (state_ == ScreenState::Settings) {
            if (cursor_ <= 17) return adjustEditable(+1);
            if (cursor_ == 18) return MenuAction::ExportAssets;
            if (cursor_ == 19) return MenuAction::ReloadShaders;
            s.saveToFile();
            setState(settingsReturn_);
            return MenuAction::ApplySettings;
        } else if (state_ == ScreenState::Paused) {
            switch (cursor_) {
                case 0: return MenuAction::ResumeRace;
                case 1: setState(ScreenState::PitStop); return MenuAction::None;
                case 2: openSettings(ScreenState::Paused); return MenuAction::None;
                case 3: return MenuAction::RestartRace;
                case 4: return MenuAction::ReturnMainMenu;
            }
        } else if (state_ == ScreenState::PitStop) {
            if (cursor_ == 0) return MenuAction::RepairAndRefuel;
            return MenuAction::ResumeRace;
        } else if (state_ == ScreenState::HighScores) {
            setState(ScreenState::MainMenu);
            return MenuAction::None;
        } else if (state_ == ScreenState::Datalink) {
            switch (cursor_) {
                case 0: return MenuAction::HostDatalink;
                case 1: return MenuAction::JoinDatalink;
                case 2: return MenuAction::StopDatalink;
                case 3: return MenuAction::StartQuickRace;
                case 4: setState(ScreenState::MainMenu); return MenuAction::None;
            }
        } else if (state_ == ScreenState::Results) {
            bool hasNext = champ.active() && !champ.seriesComplete();
            if (hasNext && cursor_ == 0) return MenuAction::NextChampRound;
            int idx = hasNext ? cursor_ - 1 : cursor_;
            if (idx == 0) return MenuAction::RestartRace;
            return MenuAction::ReturnMainMenu;
        }
    }

    return MenuAction::None;
}

void MenuSystem::render(HudRenderer& hud,
                        const GameSettings& s,
                        const std::vector<TrackData>& tracks,
                        const RaceSim& race,
                        const ChampionshipState& champ,
                        const HighScoreTable& scores,
                        const DatalinkUdp& datalink,
                        float timeSec,
                        bool gamepadConnected) const {
    hud.beginBatch();
    const float glow = s.modernMode ? 1.25f : 1.0f;

    if (state_ == ScreenState::Title) {
        float pulse = 0.65f + 0.35f * std::sin(timeSec * 5.0f);
        hud.pushRect(24, 166, 272, 24, 0.02f, 0.04f, 0.10f, 0.84f);
        hud.pushRect(24, 166, 272, 1.5f, 0.25f * glow, 0.75f * glow, 1.2f * glow, 0.9f);
        hud.pushText(44, 173, 1.2f, "PRESS ENTER / CLICK / GAMEPAD A TO START", 1.0f * glow * pulse, 0.92f * pulse, 0.25f, 1.0f);
        hud.pushText(40, 182, 0.95f, "F5: ORIGINAL AMIGA / MODERN MENUS   F10: SETTINGS", 0.55f, 0.85f, 1.0f, 0.9f);
        hud.endBatch();
        return;
    }

    // -------------------------------------------------------------------------
    // AUTHENTIC ORIGINAL AMIGA OPTIONS SCREEN (matches winuae_1.mp4 00:12!)
    // -------------------------------------------------------------------------
    if (s.menuStyle == MenuStyle::OriginalAmiga && state_ == ScreenState::MainMenu) {
        // 1. Left Monitor: live 2D track plan with red border & start marker!
        drawTrackMiniMap(hud, tracks[selectedTrack_], kOptMapBox.x, kOptMapBox.y, kOptMapBox.w, kOptMapBox.h);

        // 2. Right CRT Monitor: authentic cyan Powerdrome console readout!
        hud.pushRect(208, 13, 96, 162, 0.01f, 0.01f, 0.02f, 1.0f);
        if (origInfoTab_ == 1) {
            const auto& trk = tracks[selectedTrack_];
            hud.pushText(212, 18, 0.9f, "TRACK " + std::to_string(selectedTrack_) + " INFO:", 0.20f, 0.90f, 1.05f, 1.0f);
            hud.pushText(212, 32, 0.9f, trk.theme.name, 1.05f, 0.88f, 0.25f, 1.0f);
            hud.pushText(212, 46, 0.85f, "ATMOS:", 0.65f, 0.78f, 0.92f, 1.0f);
            hud.pushText(212, 56, 0.85f, trk.theme.atmosphere, 0.35f, 1.05f, 0.55f, 1.0f);
            hud.pushText(212, 72, 0.85f, "LAP RECORD:", 0.65f, 0.78f, 0.92f, 1.0f);
            hud.pushText(212, 82, 0.95f, fmtSec(scores.record(selectedTrack_).bestLapSec), 1.15f, 0.28f, 0.18f, 1.0f);
            hud.pushText(212, 94, 0.85f, "BY " + scores.record(selectedTrack_).holderName, 1.0f, 0.85f, 0.30f, 1.0f);
            hud.pushText(212, 114, 0.85f, "SEGMENTS: " + std::to_string(trk.segments.size()), 0.72f, 0.85f, 0.96f, 1.0f);
            hud.pushText(212, 136, 0.85f, "CLICK MAP OR BTN", 0.55f, 0.85f, 1.0f, 1.0f);
            hud.pushText(212, 146, 0.85f, "TO NEXT TRACK", 0.55f, 0.85f, 1.0f, 1.0f);
        } else if (origInfoTab_ == 2) {
            static const char* kPilots[4][4] = {
                {"M. THORN",     "RANK: VET", "STYLE: AGGR", "CHAMPS: 4"},
                {"K. STEINHAUS", "RANK: PRO", "STYLE: FAST", "CHAMPS: 3"},
                {"N. NEILSEN",   "RANK: PRO", "STYLE: TECH", "CHAMPS: 2"},
                {"K. YOSHIWAKI", "RANK: ACE", "STYLE: APEX", "CHAMPS: 1"}
            };
            hud.pushText(212, 18, 0.9f, "PILOT PROFILE:", 0.20f, 0.90f, 1.05f, 1.0f);
            for (int l = 0; l < 4; ++l) {
                hud.pushText(212, 36.0f + l * 14.0f, 0.9f, kPilots[origPilotIdx_][l],
                             l == 0 ? 1.1f : 0.82f, l == 0 ? 0.88f : 0.90f, l == 0 ? 0.25f : 1.0f, 1.0f);
            }
            hud.pushText(212, 136, 0.85f, "CLICK AGAIN FOR", 0.55f, 0.85f, 1.0f, 1.0f);
            hud.pushText(212, 146, 0.85f, "NEXT PILOT", 0.55f, 0.85f, 1.0f, 1.0f);
        } else if (origInfoTab_ == 3) {
            hud.pushText(212, 18, 0.85f, "CHAMPIONSHIP:", 0.20f, 0.90f, 1.05f, 1.0f);
            auto st = champ.standings();
            std::sort(st.begin(), st.end(), [](const auto& a, const auto& b) { return a.points > b.points; });
            for (size_t i = 0; i < st.size() && i < 5; ++i) {
                float y = 34.0f + float(i) * 14.0f;
                hud.pushText(212, y, 0.85f, st[i].name.substr(0, 8), st[i].isPlayer ? 1.1f : 0.78f, st[i].isPlayer ? 0.9f : 0.88f, 0.95f, 1.0f);
                hud.pushText(270, y, 0.85f, std::to_string(st[i].points) + "P", 1.1f, 0.85f, 0.25f, 1.0f);
            }
            hud.pushText(212, 124, 0.85f, "TRACK " + std::to_string(selectedTrack_) + " REC:", 0.65f, 0.80f, 0.95f, 1.0f);
            hud.pushText(212, 136, 0.9f, fmtSec(scores.record(selectedTrack_).bestLapSec), 1.15f, 0.28f, 0.18f, 1.0f);
        } else {
            // Exact classic Amiga "OPTIONS AVAILABLE -" list at crisp 1.0x pixel scale (razor-sharp even at 320x200!)
            hud.pushText(211, 17, 1.0f, "OPTIONS AVAILABLE -", 0.22f, 0.92f, 1.05f, 1.0f);

            auto drawOptRow = [&](int idx, float y, const char* txt, const char* txt2 = nullptr) {
                bool sel = (idx == origBtn_);
                const auto& r = kOptTextRows[idx];
                if (sel) {
                    hud.pushRect(r.x, r.y, r.w, r.h, 0.14f, 0.42f, 0.78f, 0.92f);
                    hud.pushRect(r.x, r.y, 2.0f, r.h, 1.25f * glow, 0.88f * glow, 0.20f, 1.0f);
                }
                float cr = sel ? 1.25f * glow : 0.20f;
                float cg = sel ? 0.95f * glow : 0.85f;
                float cb = sel ? 0.25f : 1.00f;
                std::string line = (sel ? "> " : "- ") + std::string(txt);
                hud.pushText(212, y, 1.0f, line, cr, cg, cb, 1.0f);
                if (txt2) {
                    hud.pushText(212, y + 8.0f, 1.0f, std::string("  ") + txt2, cr, cg, cb, 1.0f);
                }
            };

            drawOptRow(0,  34, "TRACK DESCRIPTIONS");
            drawOptRow(1,  44, "PILOT INFORMATION");
            drawOptRow(2,  54, "CHAMPIONSHIP", "POSITIONS");
            drawOptRow(3,  78, "PRACTICE (PITS)");
            drawOptRow(4,  88, "RACE");
            drawOptRow(5,  98, "TUNE-UP");
            drawOptRow(6, 114, "MOUSE CONTROL");
            drawOptRow(7, 124, "JOYSTICK CONTROL");
            drawOptRow(8, 134, "SELECT DATALINK");

            // Crisp live hover action description box at bottom of Right CRT!
            hud.pushRect(209, 148, 94, 24, 0.05f, 0.11f, 0.20f, 0.95f);
            hud.pushRect(209, 148, 94, 1.0f, 0.22f, 0.78f, 1.05f, 0.9f);
            hud.pushText(212, 152, 1.0f, kOptShortNames[origBtn_], 1.15f * glow, 0.90f * glow, 0.24f, 1.0f);
            hud.pushText(212, 162, 1.0f, kOptHints[origBtn_], 0.78f, 0.92f, 1.0f, 1.0f);
        }

        // When viewing an info tab (Track/Pilot/Champ), still show live hovered button label at bottom of CRT!
        if (origInfoTab_ != 0 && (statusTimer_ <= 0.0f || statusMsg_.empty())) {
            hud.pushRect(209, 158, 94, 14, 0.12f, 0.32f, 0.60f, 0.95f);
            hud.pushRect(209, 158, 2.0f, 14, 1.25f * glow, 0.88f * glow, 0.20f, 1.0f);
            hud.pushText(213, 162, 1.0f, std::string("> ") + kOptShortNames[origBtn_], 1.20f * glow, 0.94f * glow, 0.25f, 1.0f);
        }

        // 3. Hardware Red LED Indicators on all 9 console buttons!
        for (int i = 0; i < 9; ++i) {
            bool activeLed = (i == origBtn_) ||
                             (i == 6 && s.controlMode == ControlMode::MouseKeyboard) ||
                             (i == 7 && s.controlMode != ControlMode::MouseKeyboard) ||
                             (i == 8 && datalink.role() != DatalinkRole::Off);
            if (activeLed) {
                hud.pushRect(kOptLed[i].x, kOptLed[i].y, kOptLed[i].w, kOptLed[i].h, 1.25f * glow, 0.14f, 0.10f, 1.0f);
            }
            if (i == origBtn_) {
                // Authentic red Amiga crosshair highlight on currently focused button!
                const auto& r = kOptBtns[i];
                hud.pushRect(r.x, r.y, r.w, 1.2f, 1.2f, 0.22f, 0.15f, 0.95f);
                hud.pushRect(r.x, r.y + r.h - 1.2f, r.w, 1.2f, 1.2f, 0.22f, 0.15f, 0.95f);
                hud.pushRect(r.x, r.y, 1.2f, r.h, 1.2f, 0.22f, 0.15f, 0.95f);
                hud.pushRect(r.x + r.w - 1.2f, r.y, 1.2f, r.h, 1.2f, 0.22f, 0.15f, 0.95f);
            }
        }

        // 4. Clean clickable Recomp Settings / Swap Menu pill at bottom-right
        hud.pushRect(kOptSettingsBtn.x, kOptSettingsBtn.y, kOptSettingsBtn.w, kOptSettingsBtn.h, 0.08f, 0.20f, 0.36f, 0.95f);
        hud.pushRect(kOptSettingsBtn.x, kOptSettingsBtn.y, kOptSettingsBtn.w, 1.0f, 0.25f, 0.85f, 1.1f, 1.0f);
        hud.pushText(kOptSettingsBtn.x + 4, kOptSettingsBtn.y + 4, 1.0f, "F10:SETTINGS F5:MOD", 0.95f, 0.95f, 1.0f, 1.0f);

        if (statusTimer_ > 0.0f && !statusMsg_.empty()) {
            hud.pushRect(208, 161, 96, 12, 0.08f, 0.18f, 0.08f, 0.95f);
            hud.pushText(210, 164, 0.78f, statusMsg_.substr(0, 22), 0.35f, 1.2f, 0.45f, 1.0f);
        }
        hud.endBatch();
        return;
    }

    // -------------------------------------------------------------------------
    // AUTHENTIC ORIGINAL AMIGA TUNE-UP CONSOLE (PDArtwork/TuneUp!)
    // -------------------------------------------------------------------------
    if (s.menuStyle == MenuStyle::OriginalAmiga && state_ == ScreenState::TuneUp) {
        // Track number readout box (x=45..66, y=113..126) — bright LED red/yellow on black CRT!
        hud.pushText(52, 117, 1.2f, std::to_string(selectedTrack_), 1.15f * glow, 0.88f * glow, 0.22f, 1.0f);
        // Pitch-lock & sensitivity bar (x=125..164, y=62..67)
        float barFill = s.pitchLock ? 38.0f : 16.0f;
        hud.pushRect(126, 62, barFill, 5, 1.05f, 0.18f, 0.12f, 1.0f);
        // Fuel grade readout box (x=206..304, y=103..114) — crisp cyan on black CRT!
        hud.pushText(209, 106, 0.95f, fuelGradeName(s.fuelGrade), 0.22f, 0.95f * glow, 1.10f * glow, 1.0f);
        // Filter readout box (x=206..304, y=160..171) — bright green when matched, bright red if mismatched!
        bool match = isFilterMatched(tracks[selectedTrack_], s.atmosFilter);
        hud.pushText(209, 163, 0.95f, atmosFilterName(s.atmosFilter),
                     match ? 0.22f : 1.20f * glow, match ? 1.10f * glow : 0.22f, 0.22f, 1.0f);
        // Planet atmosphere badge + live hovered button label in ship side-view CRT box!
        hud.pushRect(212, 15, 92, 11, 0.10f, 0.28f, 0.54f, 0.92f);
        hud.pushRect(212, 15, 2.0f, 11, 1.25f * glow, 0.88f * glow, 0.20f, 1.0f);
        hud.pushText(216, 18, 0.82f, kTuneHoverLabels[std::clamp(origTuneBtn_, 0, 7)], 1.20f * glow, 0.94f * glow, 0.25f, 1.0f);
        hud.pushText(214, 48, 0.9f, tracks[selectedTrack_].theme.name.substr(0, 18), 0.95f, 0.95f, 1.05f, 1.0f);
        // Red LEDs & active focus outline on the 8 hardware buttons
        for (int i = 0; i < 8; ++i) {
            if (i == origTuneBtn_ || (i == 3 && s.pitchLock)) {
                hud.pushRect(kTuneLed[i].x, kTuneLed[i].y, kTuneLed[i].w, kTuneLed[i].h, 1.25f * glow, 0.14f, 0.10f, 1.0f);
            }
            if (i == origTuneBtn_) {
                const auto& r = kTuneBtns[i];
                hud.pushRect(r.x, r.y, r.w, 1.2f, 1.2f, 0.22f, 0.15f, 0.95f);
                hud.pushRect(r.x, r.y + r.h - 1.2f, r.w, 1.2f, 1.2f, 0.22f, 0.15f, 0.95f);
            }
        }
        hud.endBatch();
        return;
    }

    // -------------------------------------------------------------------------
    // AUTHENTIC ANIMATED ROBOPIT FOOTER (leaves PitBack + TopRacer0 + Inset 100% clear!)
    // -------------------------------------------------------------------------
    if (state_ == ScreenState::PitStop) {
        hud.pushRect(8, 183, 304, 14, 0.02f, 0.03f, 0.06f, 0.86f);
        hud.pushRect(8, 183, 304, 1.0f, 0.25f, 0.85f, 1.1f, 0.9f);
        hud.pushText(8, 187, 0.80f, "1/3:ENG 4/6:WING 8:NOSE O:TUNE K:INSET SPACE:PITS SHFT+Q:GRID", 0.95f, 0.92f, 0.35f, 1.0f);
        hud.endBatch();
        return;
    }

    // -------------------------------------------------------------------------
    // MODERN RECOMP MENU OVERLAYS (and shared Settings / Pause / Datalink / Results)
    // -------------------------------------------------------------------------
    // Heavily dim the underlying classic Amiga artwork across the entire 320x200 frame
    // (0.96 alpha in linear space yields a sleek ~12% subtle dark shadow after ACES/sRGB gamma!)
    hud.pushRect(0.0f, 0.0f, 320.0f, 200.0f, 0.003f, 0.005f, 0.012f, 0.96f);
    hud.pushRect(kPanelX - 6.0f, 12.0f, kPanelW + 12.0f, 176.0f, 0.008f, 0.015f, 0.038f, 0.98f);
    hud.pushRect(kPanelX - 6.0f, 12.0f, kPanelW + 12.0f, 2.0f,  0.22f * glow, 0.72f * glow, 1.25f * glow, 1.0f);
    hud.pushRect(kPanelX - 6.0f, 186.0f, kPanelW + 12.0f, 2.0f, 0.22f * glow, 0.72f * glow, 1.25f * glow, 1.0f);

    std::string header = "POWERDROME XXIV";
    if (state_ == ScreenState::MainMenu)        header = "POWERDROME XXIV - MAIN MENU";
    else if (state_ == ScreenState::TuneUp)     header = "SHIP TUNE-UP & ATMOSPHERE FILTERS";
    else if (state_ == ScreenState::Settings)   header = "SETTINGS";
    else if (state_ == ScreenState::Paused)     header = "RACE PAUSED";
    else if (state_ == ScreenState::HighScores) header = "POWERDROME LAP RECORDS (HIGHSCORES.TAB)";
    else if (state_ == ScreenState::Datalink)   header = "DATALINK MULTIPLAYER (LAN / INTERNET UDP)";
    else if (state_ == ScreenState::Results)    header = "RACE RESULTS & CHAMPIONSHIP TABLE";

    hud.pushText(kPanelX, 19.0f, 1.10f, header, 1.15f * glow, 0.88f * glow, 0.22f, 1.0f);
    if (state_ == ScreenState::Settings) {
        // Clickable [ESC:BACK] header pill so mouse users can exit Settings anytime!
        hud.pushRect(216.0f, 15.5f, 46.0f, 11.5f, 0.14f, 0.34f, 0.62f, 0.92f);
        hud.pushRect(216.0f, 15.5f, 46.0f, 1.0f, 0.28f * glow, 0.85f * glow, 1.15f * glow, 1.0f);
        hud.pushText(220.0f, 18.8f, 0.95f, "ESC:BACK", 1.15f * glow, 0.94f * glow, 0.30f, 1.0f);
    }
    hud.pushRect(kPanelX, 29.0f, kPanelW, 1.0f, 0.35f, 0.45f, 0.65f, 0.6f);

    float listStartY = kRowStartY;
    if (state_ == ScreenState::HighScores) {
        for (int t = 0; t < 7; ++t) {
            float y = 38.0f + float(t) * 14.0f;
            hud.pushText(kPanelX + 4, y, 1.05f, tracks[t].theme.name, 0.75f, 0.88f, 1.0f, 1.0f);
            hud.pushText(kPanelX + 148, y, 1.05f, scores.record(t).holderName, 1.0f, 0.85f, 0.30f, 1.0f);
            hud.pushText(kPanelX + 206, y, 1.05f, fmtSec(scores.record(t).bestLapSec), 1.15f * glow, 0.28f, 0.18f, 1.0f);
        }
        listStartY = 148.0f;
    } else if (state_ == ScreenState::Results) {
        char sum[64];
        std::snprintf(sum, sizeof(sum), "FINISHED POS %d/5   TIME %s   BEST %s",
                      race.playerRank(), fmtSec(race.elapsedTimeSec()).c_str(), fmtSec(race.bestLapTimeSec()).c_str());
        hud.pushText(kPanelX + 4, 36.0f, 1.0f, sum, 0.35f, 1.15f * glow, 0.55f, 1.0f);
        if (newLapRecord_) {
            hud.pushText(kPanelX + 4, 46.0f, 1.05f, "NEW TRACK LAP RECORD SAVED!", 1.25f * glow, 0.85f * glow, 0.18f, 1.0f);
        }
        if (champ.active()) {
            hud.pushText(kPanelX + 4, 58.0f, 1.0f, "CHAMPIONSHIP STANDINGS:", 0.85f, 0.90f, 1.0f, 1.0f);
            auto sorted = champ.standings();
            std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.points > b.points; });
            for (size_t i = 0; i < sorted.size() && i < 5; ++i) {
                float y = 70.0f + float(i) * 11.0f;
                float r = sorted[i].isPlayer ? 1.15f * glow : 0.85f;
                float g = sorted[i].isPlayer ? 0.90f * glow : 0.88f;
                float b = sorted[i].isPlayer ? 0.25f : 0.95f;
                hud.pushText(kPanelX + 8, y, 1.0f, std::to_string(i + 1) + ". " + sorted[i].name, r, g, b, 1.0f);
                hud.pushText(kPanelX + 185, y, 1.0f, std::to_string(sorted[i].points) + " PTS", r, g, b, 1.0f);
            }
        }
        listStartY = 132.0f;
    } else if (state_ == ScreenState::TuneUp) {
        const auto& trk = tracks[selectedTrack_];
        bool ok = isFilterMatched(trk, s.atmosFilter);
        std::string info = "PLANET ATMOS: " + trk.theme.atmosphere + (ok ? "  [FILTER OK]" : "  [MISMATCH!]");
        hud.pushText(kPanelX + 4, 134.0f, 1.0f, info, ok ? 0.25f : 1.25f * glow, ok ? 1.1f * glow : 0.25f, 0.25f, 1.0f);
    }

    auto items = buildCurrentItems(s, tracks, champ, datalink);
    int visibleRows = std::min(int(items.size()), kMaxVisibleRows);
    for (int vi = 0; vi < visibleRows; ++vi) {
        int idx = scrollOffset_ + vi;
        if (idx >= int(items.size())) break;
        const auto& it = items[idx];
        float ry = listStartY + float(vi) * kRowH;
        bool sel = (idx == cursor_);

        if (sel) {
            hud.pushRect(kPanelX, ry - 1.5f, kPanelW, kRowH - 1.5f, 0.14f, 0.42f, 0.78f, 0.78f);
            hud.pushRect(kPanelX, ry - 1.5f, 3.0f, kRowH - 1.5f, 1.2f * glow, 0.88f * glow, 0.22f, 1.0f);
        } else {
            hud.pushRect(kPanelX, ry - 1.5f, kPanelW, kRowH - 1.5f, 0.08f, 0.10f, 0.16f, 0.42f);
        }

        float lr = sel ? 1.15f * glow : 0.82f;
        float lg = sel ? 1.15f * glow : 0.88f;
        float lb = sel ? 1.20f * glow : 0.96f;
        hud.pushText(kPanelX + 7.0f, ry + 2.0f, 1.0f, it.label, lr, lg, lb, 1.0f);

        if (!it.value.empty()) {
            std::string val = it.editable ? ("< " + it.value + " >") : it.value;
            float vw = float(val.size()) * 4.0f;
            float vx = std::max(kPanelX + 124.0f, kPanelX + kPanelW - vw - 6.0f);
            hud.pushText(vx, ry + 2.0f, 1.0f, val,
                         sel ? 1.25f * glow : 0.45f,
                         sel ? 0.92f * glow : 0.88f,
                         sel ? 0.28f : 1.05f, 1.0f);
        }
    }

    if (int(items.size()) > kMaxVisibleRows) {
        std::string sc = std::to_string(cursor_ + 1) + "/" + std::to_string(items.size());
        hud.pushText(kPanelX + kPanelW - 22.0f, 19.5f, 1.0f, sc, 0.72f, 0.88f, 1.0f, 1.0f);

        // Crisp right-edge scrollbar track & thumb so users immediately see Settings scrolls down!
        float trackX = kPanelX + kPanelW + 2.0f;
        float trackY = listStartY - 1.5f;
        float trackH = float(visibleRows) * kRowH - 1.5f;
        hud.pushRect(trackX, trackY, 2.5f, trackH, 0.12f, 0.18f, 0.30f, 0.85f);
        float maxScroll = float(std::max(1, int(items.size()) - kMaxVisibleRows));
        float thumbH = std::max(14.0f, trackH * (float(kMaxVisibleRows) / float(items.size())));
        float thumbY = trackY + (trackH - thumbH) * (float(scrollOffset_) / maxScroll);
        hud.pushRect(trackX, thumbY, 2.5f, thumbH, 0.35f * glow, 0.88f * glow, 1.25f * glow, 1.0f);
    }

    if (statusTimer_ > 0.0f && !statusMsg_.empty()) {
        hud.pushText(kPanelX, 175.0f, 1.0f, statusMsg_, 0.30f, 1.25f * glow, 0.45f, 1.0f);
    } else {
        std::string footer = gamepadConnected
            ? "GAMEPAD / KEYS / MOUSE: NAVIGATE   A/ENTER/CLICK: SELECT   B/ESC: BACK"
            : "ARROWS/WASD/MOUSE: NAVIGATE   ENTER/CLICK: SELECT   ESC: BACK";
        hud.pushText(kPanelX, 175.0f, 0.85f, footer, 0.60f, 0.72f, 0.86f, 0.9f);
    }

    hud.endBatch();
}

} // namespace pd
