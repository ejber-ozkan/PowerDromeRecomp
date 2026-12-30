#include "audio/paula_mixer.hpp"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace pd {

bool PaulaMixer::init(int sampleRate) {
    sampleRate_ = sampleRate;
    vblAccum_ = 0.0;
    SDL_AudioSpec want{}, have{};
    want.freq = sampleRate;
    want.format = AUDIO_F32SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = &PaulaMixer::audioCallback;
    want.userdata = this;

    deviceId_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (deviceId_ == 0) return false;
    sampleRate_ = have.freq;
    SDL_PauseAudioDevice(deviceId_, 0);
    return true;
}

void PaulaMixer::shutdown() {
    musicActive_.store(false);
    if (deviceId_ != 0) {
        SDL_CloseAudioDevice(deviceId_);
        deviceId_ = 0;
    }
}

void PaulaMixer::updateChannelStepLocked(Channel& c) {
    if (!c.sample || c.sample->empty()) {
        c.step = 0.0;
        return;
    }
    float rateHz = 0.0f;
    if (c.sample->overrideRateHz > 0.0f && c.sample->period > 0 && c.period > 0) {
        // Scale custom WAV override proportionally to Paula period ratio!
        rateHz = c.sample->overrideRateHz * (float(c.sample->period) / float(c.period));
    } else if (c.sample->overrideRateHz > 0.0f) {
        rateHz = c.sample->overrideRateHz;
    } else {
        uint32_t per = std::clamp<uint32_t>(c.period, 113u, 32767u);
        rateHz = PaulaSample::periodToHz(per);
    }
    c.step = double(rateHz) / double(sampleRate_);
}

void PaulaMixer::triggerChannelLocked(int ch, const PaulaSample& sample, bool loop, int vol64, uint32_t paulaPeriod) {
    if (ch < 0 || ch >= 4 || sample.empty()) return;
    auto& c = channels_[ch];
    c.sample = &sample;
    c.phase = 0.0;
    c.period = (paulaPeriod > 0) ? paulaPeriod : (sample.period > 0 ? sample.period : 448u);
    c.volume = std::clamp(float(vol64) / 64.0f, 0.0f, 1.0f);
    c.loop = loop;
    c.active = true;
    c.rampMode = 0;
    c.envStage = 0;
    updateChannelStepLocked(c);
}

void PaulaMixer::playSample(int ch, const PaulaSample& sample, bool loop, float volume01, float pitchScale) {
    if (ch < 0 || ch >= 4 || sample.empty()) return;
    uint32_t basePer = (sample.period > 0) ? sample.period : 448u;
    uint32_t scaledPer = uint32_t(std::clamp(float(basePer) / std::max(0.1f, pitchScale), 113.0f, 32767.0f));
    int vol64 = int(std::clamp(volume01, 0.0f, 1.0f) * 64.0f + 0.5f);
    std::lock_guard<std::mutex> lock(mutex_);
    triggerChannelLocked(ch, sample, loop, vol64, scaledPer);
}

void PaulaMixer::setChannelParams(int ch, float volume01, float pitchScale) {
    if (ch < 0 || ch >= 4) return;
    std::lock_guard<std::mutex> lock(mutex_);
    auto& c = channels_[ch];
    if (!c.sample) return;
    uint32_t basePer = (c.sample->period > 0) ? c.sample->period : 448u;
    c.period = uint32_t(std::clamp(float(basePer) / std::max(0.1f, pitchScale), 113.0f, 32767.0f));
    c.volume = std::clamp(volume01, 0.0f, 1.0f);
    updateChannelStepLocked(c);
}

void PaulaMixer::playSampleAtPeriod(int ch, const PaulaSample& sample, bool loop, int vol64, uint32_t paulaPeriod) {
    if (ch < 0 || ch >= 4 || sample.empty()) return;
    std::lock_guard<std::mutex> lock(mutex_);
    triggerChannelLocked(ch, sample, loop, vol64, paulaPeriod);
}

void PaulaMixer::setChannelVolPeriod(int ch, int vol64, uint32_t paulaPeriod) {
    if (ch < 0 || ch >= 4) return;
    std::lock_guard<std::mutex> lock(mutex_);
    auto& c = channels_[ch];
    c.volume = std::clamp(float(vol64) / 64.0f, 0.0f, 1.0f);
    if (paulaPeriod > 0) {
        c.period = std::clamp<uint32_t>(paulaPeriod, 113u, 32767u);
        updateChannelStepLocked(c);
    }
}

void PaulaMixer::setChannelVolume(int ch, int vol64) {
    if (ch < 0 || ch >= 4) return;
    std::lock_guard<std::mutex> lock(mutex_);
    channels_[ch].volume = std::clamp(float(vol64) / 64.0f, 0.0f, 1.0f);
}

void PaulaMixer::setChannelPeriod(int ch, uint32_t paulaPeriod) {
    if (ch < 0 || ch >= 4 || paulaPeriod == 0) return;
    std::lock_guard<std::mutex> lock(mutex_);
    auto& c = channels_[ch];
    c.period = std::clamp<uint32_t>(paulaPeriod, 113u, 32767u);
    updateChannelStepLocked(c);
}

void PaulaMixer::startPitchRampUp(uint8_t chMask, const PaulaSample& sample, int vol64, uint32_t targetPeriod, uint16_t mult14) {
    if (sample.empty() || chMask == 0) return;
    uint32_t tgt = (targetPeriod > 0) ? targetPeriod : (sample.period > 0 ? sample.period : 448u);
    double mult = std::clamp(double(mult14) / 16384.0, 0.50, 0.995);
    std::lock_guard<std::mutex> lock(mutex_);
    for (int ch = 0; ch < 4; ++ch) {
        if ((chMask & (1u << ch)) == 0) continue;
        // Start from a deep low rumble (4x target period, capped at 4096) and sweep cleanly up to targetPeriod
        uint32_t startPer = std::min<uint32_t>(4096u, tgt * 4u);
        triggerChannelLocked(ch, sample, true, vol64, startPer);
        auto& c = channels_[ch];
        c.rampMode = 1;
        c.rampPeriod = double(startPer);
        c.rampTarget = tgt;
        c.rampMult = mult;
    }
}

void PaulaMixer::startPitchRampDown(uint8_t chMask, uint16_t mult14) {
    if (chMask == 0) return;
    double mult = std::clamp(double(mult14) / 16384.0, 1.005, 1.50);
    std::lock_guard<std::mutex> lock(mutex_);
    for (int ch = 0; ch < 4; ++ch) {
        if ((chMask & (1u << ch)) == 0) continue;
        auto& c = channels_[ch];
        if (!c.active) continue;
        c.rampMode = 2;
        c.rampPeriod = double(c.period);
        c.rampMult = mult;
    }
}

void PaulaMixer::playCheerVictory(const PaulaSample& cheer) {
    if (cheer.empty()) return;
    std::lock_guard<std::mutex> lock(mutex_);
    musicActive_.store(false);
    // Authentic PD 0x138fc..0x1398a: stereo loop on Ch 0 & Ch 1 at period 0x1c0 (448), fade 0->63, hold 2s, fade 63->0
    for (int ch = 0; ch < 2; ++ch) {
        triggerChannelLocked(ch, cheer, true, 0, 0x1C0u);
        auto& c = channels_[ch];
        // Slight stereo phase offset on Ch 1 for lush stadium stereo width
        if (ch == 1) c.phase = double(cheer.frameCount() / 3);
        c.envStage = 1;
        c.envTimer = 0.0f;
    }
    channels_[2].active = false;
    channels_[3].active = false;
}

void PaulaMixer::startTitleMusic(const SoundBank& bank) {
    if (!bank.titleMusic.valid || bank.sounds3.size() < 7) return;
    if (!bank.getSound3(0) || !bank.getSound3(1) || !bank.getSound3(3)) return;
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& c : channels_) {
        c.active = false;
        c.rampMode = 0;
        c.envStage = 0;
    }
    music_ = TitleMusicState{};
    music_.bank = &bank;
    music_.vblCount = 0;
    music_.sectionBars = 0;
    music_.bassPatIdx = 0;
    music_.bassStep = 0;
    music_.leadPatIdx = 0;
    music_.leadStep = 0;
    music_.leadInst = bank.titleMusic.leadInstruments[0];
    music_.keyTrans = bank.titleMusic.keyTranspositions[2]; // 0x18056: key_tbl[2] = 18
    music_.fadeVol64 = 0;
    musicActive_.store(true);
}

void PaulaMixer::stopTitleMusic() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!musicActive_.load()) return;
    musicActive_.store(false);
    music_.bank = nullptr;
    for (auto& c : channels_) {
        c.active = false;
        c.rampMode = 0;
    }
}

void PaulaMixer::stopChannel(int ch) {
    if (ch < 0 || ch >= 4) return;
    std::lock_guard<std::mutex> lock(mutex_);
    channels_[ch].active = false;
    channels_[ch].rampMode = 0;
    channels_[ch].envStage = 0;
}

void PaulaMixer::stopAll() {
    std::lock_guard<std::mutex> lock(mutex_);
    musicActive_.store(false);
    for (auto& c : channels_) {
        c.active = false;
        c.rampMode = 0;
        c.envStage = 0;
    }
}

bool PaulaMixer::isChannelActive(int ch) {
    if (ch < 0 || ch >= 4) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    return channels_[ch].active;
}

uint32_t PaulaMixer::nextMusicRand(uint32_t mod) {
    if (mod == 0) return 0;
    music_.rng = music_.rng * 1664525u + 1013904223u;
    return (music_.rng >> 8) % mod;
}

void PaulaMixer::tickTitleMusicLocked() {
    if (!musicActive_.load() || !music_.bank || !music_.bank->titleMusic.valid) return;
    const auto& tm = music_.bank->titleMusic;
    const auto& bank = *music_.bank;

    // 0x5748: runs every 4th 50 Hz PAL VBL tick (~12.5 Hz)
    uint32_t tick = music_.vblCount++;
    if ((tick & 3u) != 0) return;

    // Smooth fade-in 0 -> 58 (PD 0x5946 runs every 4 VBLs ramping $48e8 up to 63)
    if (music_.fadeVol64 < 58) ++music_.fadeVol64;
    int padVol  = music_.fadeVol64;
    int bassVol = (music_.fadeVol64 * 52) / 64;
    int leadVol = (music_.fadeVol64 * 46) / 64;

    bool bassSubTick = (((tick - 4u) & 7u) != 0); // 0x180e4: alternates every 4 VBLs (8 VBLs per bass step)

    if (bassSubTick) {
        // Every 16 bass steps (word offset & 0x1f == 0): re-trigger stereo ambient synth pads Sounds3[0] & Sounds3[1] (0x1846a)!
        if ((music_.bassStep & 15) == 0) {
            if (const auto* s0 = bank.getSound3(0)) triggerChannelLocked(0, *s0, false, padVol, s0->period);
            if (const auto* s1 = bank.getSound3(1)) triggerChannelLocked(1, *s1, false, padVol, s1->period);
            ++music_.sectionBars;
        } else {
            // Keep pad volume fading up smoothly during initial intro fade-in
            channels_[0].volume = float(padVol) / 64.0f;
            channels_[1].volume = float(padVol) / 64.0f;
        }

        const auto& bPat = tm.bassPatterns[music_.bassPatIdx];
        if (bPat.empty() || music_.bassStep >= int(bPat.size())) {
            // Pattern finished (0x1810c): pick next bass pattern, key, and lead instrument
            if ((music_.sectionBars & 3) == 0) {
                music_.leadInst = tm.leadInstruments[nextMusicRand(4)];
            }
            if (music_.specialMode || nextMusicRand(4) == 0) {
                // 0x18350: pick new bass pattern (0..7)
                int nextPat = int(nextMusicRand(8));
                if (nextPat == 7 && music_.sectionBars < 21) nextPat = int(nextMusicRand(7));
                music_.bassPatIdx = nextPat;
                music_.specialMode = (nextPat == 7);
                if (music_.specialMode) {
                    music_.keyTrans = tm.keyTranspositions[0];
                    music_.arpActive = false;
                    music_.fastLead = false;
                    music_.leadStep = 0;
                } else {
                    if (nextMusicRand(3) == 0) {
                        music_.arpPos = int(nextMusicRand(24));
                        music_.arpActive = true;
                        music_.fastLead = true;
                        music_.arpDir = (nextMusicRand(2) == 0) ? 1 : -1;
                    } else if (music_.arpActive) {
                        music_.arpActive = false;
                        music_.fastLead = false;
                        music_.leadStep = 0;
                    }
                    if (nextMusicRand(2) == 0) {
                        music_.keyTrans = tm.keyTranspositions[nextMusicRand(7)];
                    }
                }
            }
            music_.bassStep = 0;
        }

        const auto& curBass = tm.bassPatterns[music_.bassPatIdx];
        if (!curBass.empty()) {
            int16_t note = curBass[music_.bassStep % curBass.size()];
            // 0x1816a: Bass enters after bar 2 (earlier than original 5 so user hears full arrangement quickly!)
            if (music_.sectionBars >= 2 && note > 0) {
                int idx = int(note) - 0x24 + music_.keyTrans;
                if (idx >= 0 && idx < int(tm.periodTable.size())) {
                    if (const auto* sBass = bank.getSound3(3)) {
                        triggerChannelLocked(2, *sBass, false, bassVol, tm.periodTable[idx]);
                    }
                }
            }
            ++music_.bassStep;
        }
    }

    // Lead voice (0x181c6..0x182d8): plays on half-rate unless fastLead arpeggio is active
    if (music_.fastLead || bassSubTick) {
        int16_t note = -1;
        if (music_.arpActive) {
            music_.arpPos += music_.arpDir;
            if (music_.arpPos < 0) { music_.arpPos = 0; music_.arpDir = -music_.arpDir; }
            if (music_.arpPos >= 24) { music_.arpPos = 23; music_.arpDir = -music_.arpDir; }
            if (nextMusicRand(6) == 0) music_.arpDir = (nextMusicRand(2) == 0) ? 1 : -1;
            note = tm.arpScale[music_.arpPos];
        } else if (music_.specialMode && !tm.specialLeadPattern.empty()) {
            int st = std::max(0, music_.bassStep - 1);
            note = tm.specialLeadPattern[st % tm.specialLeadPattern.size()];
        } else {
            const auto& lPat = tm.leadPatterns[music_.leadPatIdx];
            if (lPat.empty() || music_.leadStep >= int(lPat.size())) {
                music_.leadPatIdx = int(nextMusicRand(uint32_t(tm.leadPatterns.size())));
                music_.leadStep = 0;
            }
            const auto& curLead = tm.leadPatterns[music_.leadPatIdx];
            if (!curLead.empty()) {
                note = curLead[music_.leadStep % curLead.size()];
            }
        }

        if (music_.sectionBars >= 4 && note > 0) {
            int idx = int(note) - 0x30 + music_.keyTrans;
            while (idx > 0x41) idx -= 12;
            if (idx >= 0 && idx < int(tm.periodTable.size())) {
                if (const auto* sLead = bank.getSound3(music_.leadInst)) {
                    triggerChannelLocked(3, *sLead, false, leadVol, tm.periodTable[idx]);
                }
            }
        }
        ++music_.leadStep;
    }
}

void PaulaMixer::tickPalVblLocked() {
    // 1. Pitch ramp up/down (PD 0x17a44) & Cheer fade envelope (PD 0x1392e..0x1398a)
    for (int ch = 0; ch < 4; ++ch) {
        auto& c = channels_[ch];
        if (!c.active) continue;

        if (c.rampMode == 1) {
            c.rampPeriod *= c.rampMult;
            if (c.rampPeriod <= double(c.rampTarget)) {
                c.rampPeriod = double(c.rampTarget);
                c.rampMode = 0;
            }
            c.period = std::clamp<uint32_t>(uint32_t(c.rampPeriod + 0.5), 113u, 32767u);
            updateChannelStepLocked(c);
        } else if (c.rampMode == 2) {
            c.rampPeriod *= c.rampMult;
            if (c.rampPeriod >= 4096.0) {
                // Smoothly silence and disable DMA once turbine winds down
                c.active = false;
                c.rampMode = 0;
                continue;
            }
            c.period = std::clamp<uint32_t>(uint32_t(c.rampPeriod + 0.5), 113u, 32767u);
            // Gently taper volume as turbine approaches stop so there is no click
            if (c.rampPeriod > 1800.0) {
                float fade = float(std::clamp((4096.0 - c.rampPeriod) / (4096.0 - 1800.0), 0.0, 1.0));
                c.volume = std::min(c.volume, fade * 0.65f);
            }
            updateChannelStepLocked(c);
        }

        // Cheer victory stereo fade envelope (1.28s fade-in -> 2.0s hold -> 1.28s fade-out)
        if (c.envStage == 1) {
            c.envTimer += 1.0f / 50.0f;
            c.volume = std::min(1.0f, c.envTimer / 1.28f);
            if (c.envTimer >= 1.28f) { c.envStage = 2; c.envTimer = 0.0f; }
        } else if (c.envStage == 2) {
            c.envTimer += 1.0f / 50.0f;
            c.volume = 1.0f;
            if (c.envTimer >= 2.0f) { c.envStage = 3; c.envTimer = 0.0f; }
        } else if (c.envStage == 3) {
            c.envTimer += 1.0f / 50.0f;
            c.volume = std::max(0.0f, 1.0f - c.envTimer / 1.28f);
            if (c.envTimer >= 1.28f) { c.active = false; c.envStage = 0; }
        }
    }

    // 2. Title Screen Music Sequencer (PD 0x5754 -> 0x180d4)
    if (musicActive_.load()) {
        tickTitleMusicLocked();
    }
}

void PaulaMixer::audioCallback(void* userdata, uint8_t* stream, int len) {
    auto* self = static_cast<PaulaMixer*>(userdata);
    int frames = len / int(sizeof(float) * 2);
    self->mix(reinterpret_cast<float*>(stream), frames);
}

void PaulaMixer::mix(float* out, int numFrames) {
    std::memset(out, 0, size_t(numFrames) * 2 * sizeof(float));
    std::lock_guard<std::mutex> lock(mutex_);

    // Amiga Paula hardware stereo panning: Ch 0 & 3 -> Left, Ch 1 & 2 -> Right (with natural modern crossfeed)
    const float panL[4] = {0.82f, 0.28f, 0.30f, 0.78f};
    const float panR[4] = {0.28f, 0.82f, 0.78f, 0.30f};
    const bool useFilter = amigaFilter_.load();
    const float rc = 1.0f / (2.0f * 3.14159265f * 4400.0f);
    const float dt = 1.0f / float(sampleRate_);
    const float alpha = dt / (rc + dt);
    const double framesPerVbl = double(sampleRate_) / 50.0; // Authentic PAL 50 Hz VBL clock

    for (int i = 0; i < numFrames; ++i) {
        vblAccum_ += 1.0;
        if (vblAccum_ >= framesPerVbl) {
            vblAccum_ -= framesPerVbl;
            tickPalVblLocked();
        }

        float l = 0.0f, r = 0.0f;
        for (int ch = 0; ch < 4; ++ch) {
            auto& c = channels_[ch];
            if (!c.active || !c.sample || c.sample->empty()) continue;

            const size_t nFrames = c.sample->frameCount();
            size_t idx = static_cast<size_t>(c.phase);
            if (idx >= nFrames) {
                if (c.loop) {
                    c.phase = std::fmod(c.phase, double(nFrames));
                    idx = static_cast<size_t>(c.phase);
                } else {
                    c.active = false;
                    c.rampMode = 0;
                    continue;
                }
            }

            // Smooth linear interpolation between adjacent samples (removes harsh aliasing when pitch-shifting)
            size_t nextIdx = idx + 1;
            if (nextIdx >= nFrames) nextIdx = c.loop ? 0 : idx;
            float frac = float(c.phase - double(idx));
            float s0 = 0.0f, s1 = 0.0f;
            if (!c.sample->pcmFloat.empty()) {
                s0 = c.sample->pcmFloat[idx];
                s1 = c.sample->pcmFloat[nextIdx];
            } else {
                s0 = float(c.sample->pcm[idx]) / 128.0f;
                s1 = float(c.sample->pcm[nextIdx]) / 128.0f;
            }
            float s = (s0 + (s1 - s0) * frac) * c.volume * 0.42f;
            l += s * panL[ch];
            r += s * panR[ch];
            c.phase += c.step;
        }
        if (useFilter) {
            lpStateL_ += alpha * (l - lpStateL_);
            lpStateR_ += alpha * (r - lpStateR_);
            l = lpStateL_;
            r = lpStateR_;
        }
        out[i * 2 + 0] = std::clamp(l, -1.0f, 1.0f);
        out[i * 2 + 1] = std::clamp(r, -1.0f, 1.0f);
    }
}

} // namespace pd
