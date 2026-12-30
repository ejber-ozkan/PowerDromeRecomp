#pragma once
#include "assets/sound_loader.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

namespace pd {

// 4-channel Amiga Paula hardware-accurate mixer over SDL2 Audio
// Implements exact PD 68000 driver primitives:
//   - 0x17836 One-Shot & 0x178e8 Loop playback with exact PAL period (3546895 / period Hz) & volume (0..64)
//   - 0x17952 / 0x17a06 / 0x17a44 50 Hz VBL multiplicative pitch ramp up/down (engines, pads, RoboPit servos)
//   - 0x5946 / 0x1392e Volume fade envelopes (Title music fade-in, Cheer victory swell/hold/fade)
//   - 0x1803a..0x184b6 Authentic Title Screen generative music sequencer using PDData/Sounds3
class PaulaMixer {
public:
    bool init(int sampleRate = 44100);
    void shutdown();

    // High-level convenience API
    void playSample(int channel, const PaulaSample& sample, bool loop, float volume01, float pitchScale = 1.0f);
    void setChannelParams(int channel, float volume01, float pitchScale);

    // Exact Amiga Paula hardware API (vol64: 0..64, paulaPeriod: e.g. 248..1024; 0 = use sample.period)
    void playSampleAtPeriod(int channel, const PaulaSample& sample, bool loop, int vol64, uint32_t paulaPeriod = 0);
    void setChannelVolPeriod(int channel, int vol64, uint32_t paulaPeriod);
    void setChannelVolume(int channel, int vol64);
    void setChannelPeriod(int channel, uint32_t paulaPeriod);

    // Authentic PD 0x17952 / 0x17a06 50 Hz VBL pitch ramp up/down (chMask bits 0..3; mult14 = fixed 14-bit factor)
    void startPitchRampUp(uint8_t chMask, const PaulaSample& sample, int vol64, uint32_t targetPeriod, uint16_t mult14);
    void startPitchRampDown(uint8_t chMask, uint16_t mult14);

    // Authentic PD 0x138fc..0x1398a stereo Cheer victory sequence (fade 0->63, hold 2s, fade 63->0)
    void playCheerVictory(const PaulaSample& cheer);

    // Authentic PD 0x1803a..0x184b6 Title Screen Music Sequencer (PDData/Sounds3 + PD tables)
    void startTitleMusic(const SoundBank& bank);
    void stopTitleMusic();
    bool isTitleMusicPlaying() const { return musicActive_.load(); }

    void stopChannel(int channel);
    void stopAll();
    bool isChannelActive(int channel);

    void setAmigaFilter(bool enabled) { amigaFilter_.store(enabled); }
    bool amigaFilter() const { return amigaFilter_.load(); }

private:
    struct Channel {
        const PaulaSample* sample = nullptr;
        double phase = 0.0;
        double step = 0.0;
        uint32_t period = 448;
        float volume = 0.0f; // 0..1 (vol64 / 64.0f)
        bool active = false;
        bool loop = false;

        // Per-channel 50 Hz VBL pitch ramp state (PD 0x17a44)
        int rampMode = 0;         // 0 = none, 1 = ramp up (period down to target), 2 = ramp down to stop
        double rampPeriod = 0.0;
        uint32_t rampTarget = 448;
        double rampMult = 1.0;

        // Per-channel Cheer/fade envelope state
        int envStage = 0;         // 0 = none, 1 = fade in, 2 = hold, 3 = fade out
        float envTimer = 0.0f;
    };

    struct TitleMusicState {
        const SoundBank* bank = nullptr;
        uint32_t vblCount = 0;
        uint32_t rng = 0x19890501u;
        int sectionBars = 0;      // 0x18036
        int bassPatIdx = 0;       // 0..7
        int bassStep = 0;         // 0x31e (word index)
        int leadPatIdx = 0;       // 0..13
        int leadStep = 0;         // 0x31c (word index)
        int leadInst = 2;         // 0x17b22 ({2,4,5,6})
        int keyTrans = 18;        // 0x30e(a6)
        bool specialMode = false; // 0x18038 (bass pat 7)
        bool arpActive = false;   // 0x17efa
        bool fastLead = false;    // 0x17b18
        int arpPos = 0;           // 0x17efc
        int arpDir = 1;           // 0x17efe (+1 or -1)
        int fadeVol64 = 0;        // 0x48e8 (0..63 fade in)
    };

    static void audioCallback(void* userdata, uint8_t* stream, int len);
    void mix(float* outStereo, int numFrames);
    void tickPalVblLocked();
    void tickTitleMusicLocked();
    void triggerChannelLocked(int ch, const PaulaSample& sample, bool loop, int vol64, uint32_t paulaPeriod);
    void updateChannelStepLocked(Channel& c);
    uint32_t nextMusicRand(uint32_t mod);

    uint32_t deviceId_ = 0;
    int sampleRate_ = 44100;
    double vblAccum_ = 0.0;
    std::array<Channel, 4> channels_{};
    TitleMusicState music_{};
    std::mutex mutex_;
    std::atomic<bool> amigaFilter_{true};
    std::atomic<bool> musicActive_{false};
    float lpStateL_ = 0.0f;
    float lpStateR_ = 0.0f;
};

} // namespace pd
