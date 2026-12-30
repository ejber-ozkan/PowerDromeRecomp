#include "assets/sound_loader.hpp"
#include "math3d.hpp"
#include <algorithm>
#include <cstring>

namespace pd {

bool decodeSoundBankHunk(const std::vector<uint8_t>& data, const std::string& bankName, std::vector<PaulaSample>& out) {
    out.clear();
    if (data.size() < 0x20 + 360) return false;
    if (readBE32(data.data()) != 0x000003F3) return false;

    // Single HUNK_CODE starts at offset 0x20 in Powerdrome's Sounds / Sounds2 / Sounds3
    uint32_t hunkLongs = readBE32(data.data() + 0x1C);
    size_t hunkSize = std::min<size_t>(size_t(hunkLongs) * 4, data.size() - 0x20);
    const uint8_t* base = data.data() + 0x20;

    // Preserve EXACT 30-slot 0-based indices (0x6216 in PD loops 30 times, 12 bytes/entry)!
    // Entries with len == 0 or 0xFFFFFFFF remain empty slots so indices NEVER shift!
    out.resize(30);
    bool anyValid = false;

    for (int i = 0; i < 30; ++i) {
        const uint8_t* ent = base + i * 12;
        uint32_t off    = readBE32(ent + 0);
        uint32_t len    = readBE32(ent + 4); // Paula DMA word count (len * 2 bytes)
        uint32_t period = readBE32(ent + 8);
        if (len == 0 || len == 0xFFFFFFFFu || off == 0 || off >= hunkSize) continue;

        size_t byteLen = std::min<size_t>(size_t(len) * 2, hunkSize - off);
        if (byteLen == 0) continue;

        PaulaSample& s = out[i];
        s.name = bankName + "_" + std::to_string(i);
        s.period = (period >= 100 && period <= 4096) ? period : 448;
        s.pcm.resize(byteLen);
        for (size_t k = 0; k < byteLen; ++k) {
            s.pcm[k] = static_cast<int8_t>(base[off + k]);
        }
        anyValid = true;
    }
    return anyValid;
}

bool decodeLooseSignedPcm(const std::vector<uint8_t>& data, const std::string& name, uint32_t defaultPeriod, PaulaSample& out) {
    if (data.empty()) return false;
    out = PaulaSample{};
    out.name = name;
    out.period = defaultPeriod;
    out.pcm.resize(data.size());
    // Verified directly from PD 0x1387c & Sounds2[4] == Thunder[2:]: both Cheer & Thunder are ALREADY signed 8-bit PCM!
    for (size_t i = 0; i < data.size(); ++i) {
        out.pcm[i] = static_cast<int8_t>(data[i]);
    }
    return true;
}

bool decodeWavOverride(const std::vector<uint8_t>& data, const std::string& name, PaulaSample& out) {
    if (data.size() < 44) return false;
    if (std::memcmp(data.data(), "RIFF", 4) != 0 || std::memcmp(data.data() + 8, "WAVE", 4) != 0) return false;

    auto readLE16 = [](const uint8_t* p) -> uint16_t { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); };
    auto readLE32 = [](const uint8_t* p) -> uint32_t {
        return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
    };

    uint16_t audioFmt = 0, channels = 0, bitsPerSample = 0;
    uint32_t sampleRate = 0;
    const uint8_t* pcmPtr = nullptr;
    uint32_t pcmBytes = 0;

    size_t pos = 12;
    while (pos + 8 <= data.size()) {
        uint32_t chunkSize = readLE32(data.data() + pos + 4);
        size_t chunkData = pos + 8;
        if (chunkData + chunkSize > data.size()) break;
        if (std::memcmp(data.data() + pos, "fmt ", 4) == 0 && chunkSize >= 16) {
            audioFmt      = readLE16(data.data() + chunkData + 0);
            channels      = readLE16(data.data() + chunkData + 2);
            sampleRate    = readLE32(data.data() + chunkData + 4);
            bitsPerSample = readLE16(data.data() + chunkData + 14);
        } else if (std::memcmp(data.data() + pos, "data", 4) == 0) {
            pcmPtr = data.data() + chunkData;
            pcmBytes = chunkSize;
        }
        pos = chunkData + chunkSize + (chunkSize & 1u);
    }

    if (!pcmPtr || pcmBytes == 0 || sampleRate < 2000 || (channels != 1 && channels != 2)) return false;
    if (audioFmt != 1 && audioFmt != 3) return false; // PCM or IEEE float

    out = PaulaSample{};
    out.name = name;
    out.overrideRateHz = float(sampleRate);

    if (audioFmt == 1 && bitsPerSample == 16) {
        size_t frames = pcmBytes / (2u * channels);
        out.pcmFloat.resize(frames);
        for (size_t i = 0; i < frames; ++i) {
            float acc = 0.0f;
            for (uint16_t c = 0; c < channels; ++c) {
                int16_t s = static_cast<int16_t>(readLE16(pcmPtr + (i * channels + c) * 2));
                acc += float(s) / 32768.0f;
            }
            out.pcmFloat[i] = acc / float(channels);
        }
        return !out.pcmFloat.empty();
    }
    if (audioFmt == 1 && bitsPerSample == 8) {
        size_t frames = pcmBytes / channels;
        out.pcmFloat.resize(frames);
        for (size_t i = 0; i < frames; ++i) {
            float acc = 0.0f;
            for (uint16_t c = 0; c < channels; ++c) {
                acc += (float(pcmPtr[i * channels + c]) - 128.0f) / 128.0f;
            }
            out.pcmFloat[i] = acc / float(channels);
        }
        return !out.pcmFloat.empty();
    }
    if (audioFmt == 3 && bitsPerSample == 32) {
        size_t frames = pcmBytes / (4u * channels);
        out.pcmFloat.resize(frames);
        for (size_t i = 0; i < frames; ++i) {
            float acc = 0.0f;
            for (uint16_t c = 0; c < channels; ++c) {
                float f = 0.0f;
                std::memcpy(&f, pcmPtr + (i * channels + c) * 4, 4);
                acc += f;
            }
            out.pcmFloat[i] = std::clamp(acc / float(channels), -1.0f, 1.0f);
        }
        return !out.pcmFloat.empty();
    }
    return false;
}

bool parseTitleMusicFromPdBinary(const std::vector<uint8_t>& pdBytes, TitleMusicData& out) {
    out = TitleMusicData{};
    if (pdBytes.size() < 0x18100 || readBE32(pdBytes.data()) != 0x000003F3) return false;
    uint32_t hunkLongs = readBE32(pdBytes.data() + 0x1C);
    size_t codeLen = std::min<size_t>(size_t(hunkLongs) * 4, pdBytes.size() - 0x20);
    const uint8_t* code = pdBytes.data() + 0x20;

    // Locate the 66-entry Amiga period table (5696, 5376, 5075, 4790) at 0x17b24 across all PD versions!
    static const uint8_t kSig[8] = {0x16, 0x40, 0x15, 0x00, 0x13, 0xD3, 0x12, 0xB6};
    size_t perOff = std::string::npos;
    for (size_t i = 0x10000; i + 0x520 <= codeLen; i += 2) {
        if (std::memcmp(code + i, kSig, 8) == 0) {
            perOff = i;
            break;
        }
    }
    if (perOff == std::string::npos || perOff < 10) return false;

    // Relative offsets from perOff (0x17b24 in PD v1.0 & v2.0b):
    //   perOff - 0x0a (0x17b1a): 4 lead instrument indices into Sounds3
    //   perOff + 0x00 (0x17b24): 66 uint16 periods
    //   perOff + 0x334 (0x17e58): special paired lead pattern
    //   perOff + 0x3dc (0x17f00): 24 int16 arpeggio scale notes
    //   perOff + 0x494 (0x17fb8): 8 int32 bass pattern offsets relative to a6 (0x0a6e)
    //   perOff + 0x4b4 (0x17fd8): 14 int32 lead pattern offsets relative to a6 (0x0a6e)
    //   perOff + 0x504 (0x18028): 8 uint16 key transpositions
    const size_t a6Base = 0x0a6e;
    auto readPattern = [&](size_t off) -> std::vector<int16_t> {
        std::vector<int16_t> pat;
        while (off + 2 <= codeLen && pat.size() < 128) {
            int16_t v = static_cast<int16_t>(readBE16(code + off));
            if (v == 0) break;
            pat.push_back(v);
            off += 2;
        }
        return pat;
    };

    for (int i = 0; i < 4; ++i) {
        out.leadInstruments[i] = readBE16(code + (perOff - 10) + i * 2);
    }
    for (int i = 0; i < 66; ++i) {
        out.periodTable[i] = readBE16(code + perOff + i * 2);
    }
    for (int i = 0; i < 24; ++i) {
        out.arpScale[i] = static_cast<int16_t>(readBE16(code + perOff + 0x3DC + i * 2));
    }
    for (int i = 0; i < 8; ++i) {
        out.keyTranspositions[i] = readBE16(code + perOff + 0x504 + i * 2);
    }

    out.bassPatterns.resize(8);
    for (int i = 0; i < 8; ++i) {
        int32_t rel = static_cast<int32_t>(readBE32(code + perOff + 0x494 + i * 4));
        if (rel > 0 && a6Base + size_t(rel) < codeLen) {
            out.bassPatterns[i] = readPattern(a6Base + size_t(rel));
        }
    }
    out.leadPatterns.resize(14);
    for (int i = 0; i < 14; ++i) {
        int32_t rel = static_cast<int32_t>(readBE32(code + perOff + 0x4B4 + i * 4));
        if (rel > 0 && a6Base + size_t(rel) < codeLen) {
            out.leadPatterns[i] = readPattern(a6Base + size_t(rel));
        }
    }
    out.specialLeadPattern = readPattern(perOff + 0x334);

    out.valid = !out.bassPatterns[0].empty() && !out.leadPatterns[0].empty();
    return out.valid;
}

} // namespace pd
