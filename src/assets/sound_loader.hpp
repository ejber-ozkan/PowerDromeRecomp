#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace pd {

struct PaulaSample {
    std::string name;
    std::vector<int8_t> pcm;       // Signed 8-bit Amiga Paula PCM (or 8-bit fallback)
    std::vector<float> pcmFloat;   // Optional high-precision float PCM (used for 16-bit WAV overrides)
    uint32_t period = 448;         // Amiga Paula period (PAL clock 3546895 / period Hz)
    float overrideRateHz = 0.0f;   // If > 0, overrides Paula period rate (for custom WAV overrides)

    bool empty() const { return pcm.empty() && pcmFloat.empty(); }
    size_t frameCount() const { return !pcmFloat.empty() ? pcmFloat.size() : pcm.size(); }

    float sampleRateHz() const {
        if (overrideRateHz > 0.0f) return overrideRateHz;
        return (period > 0) ? (3546895.0f / float(period)) : 7917.2f;
    }
    static float periodToHz(uint32_t paulaPeriod) {
        return (paulaPeriod > 0) ? (3546895.0f / float(paulaPeriod)) : 7917.2f;
    }
};

// Dynamically parsed at runtime from the user's own Amiga PD executable (0x17b18..0x1803a)
struct TitleMusicData {
    bool valid = false;
    std::array<uint16_t, 4> leadInstruments{};    // 0x17b1a: {2, 4, 5, 6} -> Sounds3 slots
    std::array<uint16_t, 66> periodTable{};       // 0x17b24: 66 Amiga Paula note periods
    std::array<uint16_t, 8> keyTranspositions{};  // 0x18028: 7 active keys + 0
    std::array<int16_t, 24> arpScale{};           // 0x17f00: 24-note arpeggio run scale
    std::vector<std::vector<int16_t>> bassPatterns;  // 8 patterns (0x17fb8)
    std::vector<std::vector<int16_t>> leadPatterns;  // 14 patterns (0x17fd8)
    std::vector<int16_t> specialLeadPattern;         // 0x17e58 (paired with bass pattern #7)
};

// Authentic Powerdrome 1989 Amiga Sound Banks (exact 0-based slot layout matching PD 68000 code)
struct SoundBank {
    // PDData/Sounds ($5a6.l):
    //   [0]  Engine Left loop (12990B, per=810)  & Rival Doppler Ch2
    //   [1]  Engine Right phase-offset loop (6592B, per=810)
    //   [2]  Engine Ignition / Starter whine (6526B, per=448)
    //   [4]  Heavy Wall / Ship Bump impact (4990B, per=448)
    //   [5]  RoboPit Hydraulic Arm CLAMP / Connect (1262B, per=895)
    //   [6]  RoboPit Hydraulic Arm RELEASE / Disconnect (1102B, per=895)
    //   [7]  Explosion / Blast #1 (3710B, per=448)
    //   [9]  RoboPit Servo Arm Motor Whir Low (558B, per=378)
    //   [10] RoboPit Refuel / Pneumatic Repair Hiss (1726B, per=597)
    //   [11] RoboPit Servo Arm Motor Whir High (558B, per=275)
    //   [12] Console Button Beep (0x1bc - btn*16) & MFD Event Chime (0x10e) (510B, per=444)
    //   [13] Wall Proximity Sonar Beep ['U'] (894B, per=884)
    //   [14] Engine Overheat Danger Alarm (622B, per=1024)
    //   [15] Anti-Grav Pad / Relocation Shuttle Hum Left (1150B, per=511)
    //   [16] Anti-Grav Pad Hum Right (1150B, per=511)
    std::vector<PaulaSample> sounds;

    // PDData/Sounds2 ($5ae.l during racing):
    //   [1]  Explosion / Blowout Variant #2 (15870B, per=296)
    //   [2]  Explosion / Blowout Variant #3 (15870B, per=324)
    //   [4]  Lightning Storm Thunderclap (10174B, per=895)
    std::vector<PaulaSample> sounds2;

    // PDData/Sounds3 ($5ae.l on Title Screen):
    //   [0],[1] Stereo ambient synth pads (34430B each, per=266)
    //   [3]     Bass synth voice (7934B, per=248)
    //   [2],[4],[5],[6] Melodic lead voices (per=248)
    std::vector<PaulaSample> sounds3;

    // Loose PDSounds/ files (already signed 8-bit PCM!)
    PaulaSample cheer;   // PDSounds/Cheer (7552B, per=448 stereo fade-in/out on victory!)
    PaulaSample thunder; // PDSounds/Thunder (10176B, per=895 fallback if Sounds2 missing)

    TitleMusicData titleMusic;

    bool empty() const { return sounds.empty() && sounds2.empty() && sounds3.empty(); }

    const PaulaSample* getSound(int idx) const {
        if (idx < 0 || idx >= int(sounds.size()) || sounds[idx].empty()) return nullptr;
        return &sounds[idx];
    }
    const PaulaSample* getSound2(int idx) const {
        if (idx < 0 || idx >= int(sounds2.size()) || sounds2[idx].empty()) return nullptr;
        return &sounds2[idx];
    }
    const PaulaSample* getSound3(int idx) const {
        if (idx < 0 || idx >= int(sounds3.size()) || sounds3[idx].empty()) return nullptr;
        return &sounds3[idx];
    }
    const PaulaSample* getThunder() const {
        if (const auto* s = getSound2(4)) return s;
        return thunder.empty() ? nullptr : &thunder;
    }
    const PaulaSample* getCheer() const {
        return cheer.empty() ? nullptr : &cheer;
    }
    int countValidSamples() const {
        int n = 0;
        for (const auto& s : sounds)  if (!s.empty()) ++n;
        for (const auto& s : sounds2) if (!s.empty()) ++n;
        for (const auto& s : sounds3) if (!s.empty()) ++n;
        if (!cheer.empty()) ++n;
        if (!thunder.empty()) ++n;
        return n;
    }
};

// Decode PDData/Sounds, Sounds2, Sounds3 preserving exact 0-based 30-slot indices!
bool decodeSoundBankHunk(const std::vector<uint8_t>& data, const std::string& bankName, std::vector<PaulaSample>& out);

// Decode PDSounds/Cheer or PDSounds/Thunder (authentic signed 8-bit Amiga PCM!)
bool decodeLooseSignedPcm(const std::vector<uint8_t>& data, const std::string& name, uint32_t defaultPeriod, PaulaSample& out);

// Decode optional user RIFF/WAVE (.wav) override (8-bit unsigned or 16-bit signed PCM, mono or stereo)
bool decodeWavOverride(const std::vector<uint8_t>& data, const std::string& name, PaulaSample& out);

// Dynamically extract Powerdrome Title Music sequencer tables from user's own Amiga PD executable
bool parseTitleMusicFromPdBinary(const std::vector<uint8_t>& pdBytes, TitleMusicData& out);

} // namespace pd
