#pragma once
#include "assets/track_loader.hpp"
#include "game/championship.hpp"
#include "game/race_sim.hpp"
#include "game/settings.hpp"
#include "net/datalink_udp.hpp"
#include "render/hud_renderer.hpp"
#include <string>
#include <vector>

namespace pd {

enum class ScreenState {
    Title,
    MainMenu,
    TuneUp,
    Settings,
    HighScores,
    Datalink,
    Racing,
    Paused,
    PitStop,
    Results
};

enum class MenuAction {
    None,
    StartChampionship,
    StartQuickRace,
    StartPractice,
    StartDemo,
    ResumeRace,
    RestartRace,
    ReturnMainMenu,
    ExportAssets,
    ReloadShaders,
    ApplySettings,
    RepairAndRefuel,
    HostDatalink,
    JoinDatalink,
    StopDatalink,
    NextChampRound,
    Quit
};

struct MenuInput {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool confirm = false;
    bool back = false;
    float mouseX = -1.0f; // virtual 320x200 coordinates
    float mouseY = -1.0f;
    bool mouseMoved = false;
    bool mouseClick = false;
};

class MenuSystem {
public:
    ScreenState state() const { return state_; }
    void setState(ScreenState s);
    void openSettings(ScreenState returnTo);
    void openTuneUp(ScreenState returnTo);

    int selectedTrack() const { return selectedTrack_; }
    void setSelectedTrack(int t) { selectedTrack_ = std::clamp(t, 0, 7); }
    int cursor() const {
        if (state_ == ScreenState::MainMenu) return origBtn_;
        if (state_ == ScreenState::TuneUp)   return origTuneBtn_;
        return cursor_;
    }
    void setStatusBanner(const std::string& msg) { statusMsg_ = msg; statusTimer_ = 3.5f; }
    void setNewRecordFlag(bool v) { newLapRecord_ = v; }

    MenuAction update(const MenuInput& in,
                      float dt,
                      GameSettings& settings,
                      const std::vector<TrackData>& tracks,
                      ChampionshipState& champ,
                      const DatalinkUdp& datalink);

    // Renders active menu overlay into 320x200 virtual space (called inside HDR FBO before PostFX!)
    void render(HudRenderer& hud,
                const GameSettings& settings,
                const std::vector<TrackData>& tracks,
                const RaceSim& race,
                const ChampionshipState& champ,
                const HighScoreTable& scores,
                const DatalinkUdp& datalink,
                float timeSec,
                bool gamepadConnected) const;

    // Which Amiga IFF artwork background key should be displayed behind this screen (empty = live 3D world)
    std::string backgroundArtworkKey() const;

private:
    struct Item {
        std::string label;
        std::string value;
        bool editable = false; // supports Left/Right adjustment
    };

    std::vector<Item> buildCurrentItems(const GameSettings& settings,
                                        const std::vector<TrackData>& tracks,
                                        const ChampionshipState& champ,
                                        const DatalinkUdp& datalink) const;

    ScreenState state_ = ScreenState::Title;
    ScreenState settingsReturn_ = ScreenState::MainMenu;
    ScreenState tuneUpReturn_ = ScreenState::MainMenu;
    int cursor_ = 0;
    int origBtn_ = 4; // 0..8 on Original Amiga Options 3x3 grid (default: Race)
    int origInfoTab_ = 0; // 0=Options list, 1=Track Desc, 2=Pilot Info, 3=Championship
    int origPilotIdx_ = 0;
    int origTuneBtn_ = 0; // 0=OK, 1=TrkUp, 2=TrkDn, 3=PitchLock, 4=FuelUp, 5=FuelDn, 6=FltUp, 7=FltDn
    int scrollOffset_ = 0;
    int selectedTrack_ = 1;
    bool newLapRecord_ = false;
    std::string statusMsg_;
    float statusTimer_ = 0.0f;
};

} // namespace pd
