#include "assets/asset_manager.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace fs = std::filesystem;

namespace pd {

namespace {

std::string toLowerNorm(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '\\') out.push_back('/');
        else out.push_back(char(std::tolower(static_cast<unsigned char>(c))));
    }
    while (!out.empty() && out.front() == '/') out.erase(out.begin());
    return out;
}

bool readFileBytes(const fs::path& p, std::vector<uint8_t>& out) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f) return false;
    auto sz = f.tellg();
    if (sz <= 0) return false;
    out.resize(static_cast<size_t>(sz));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(out.data()), sz);
    return true;
}

// Strip prefix directories like "powerdromehd/" so keys normalize to "pdartwork/...", "pddata/...", etc.
std::string stripToGameRoot(const std::string& lowerPath) {
    static const char* kAnchors[] = {"pdartwork/", "pdbobs/", "pddata/", "pdsounds/"};
    for (const char* a : kAnchors) {
        auto pos = lowerPath.find(a);
        if (pos != std::string::npos) return lowerPath.substr(pos);
    }
    return lowerPath;
}

// Compact public-domain SHA-256 implementation for user archive fingerprinting
std::string computeSha256Hex(const uint8_t* data, size_t len) {
    static const uint32_t k[64] = {
        0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
        0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
        0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
        0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
        0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
        0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
        0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
        0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
    };
    auto rotr = [](uint32_t x, uint32_t n) -> uint32_t { return (x >> n) | (x << (32u - n)); };
    uint32_t h[8] = {
        0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
        0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u
    };
    size_t bitLen = len * 8u;
    size_t paddedLen = ((len + 9u + 63u) / 64u) * 64u;
    std::vector<uint8_t> msg(paddedLen, 0);
    if (len > 0) std::memcpy(msg.data(), data, len);
    msg[len] = 0x80;
    for (int i = 0; i < 8; ++i) {
        msg[paddedLen - 1 - i] = uint8_t((uint64_t(bitLen) >> (i * 8)) & 0xFFu);
    }
    for (size_t off = 0; off < paddedLen; off += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (uint32_t(msg[off + i*4]) << 24) | (uint32_t(msg[off + i*4 + 1]) << 16) |
                   (uint32_t(msg[off + i*4 + 2]) << 8) | uint32_t(msg[off + i*4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i-15], 7) ^ rotr(w[i-15], 18) ^ (w[i-15] >> 3);
            uint32_t s1 = rotr(w[i-2], 17) ^ rotr(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        uint32_t a=h[0], b=h[1], c=h[2], d=h[3], e=h[4], f=h[5], g=h[6], hh=h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t t1 = hh + S1 + ch + k[i] + w[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + maj;
            hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
    }
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (uint32_t v : h) oss << std::setw(8) << v;
    return oss.str();
}

} // namespace

bool AssetManager::mount(const std::string& sourcePath, const std::string& overridesDir) {
    vfs_.clear();
    overridesDir_ = overridesDir;
    mountedDesc_.clear();
    mountedPath_.clear();
    lastError_.clear();

    if (sourcePath.empty() || !fs::exists(sourcePath)) {
        lastError_ = "Path does not exist: " + sourcePath;
        return false;
    }

    if (fs::is_directory(sourcePath)) {
        // First try mounting as a loose extracted folder (e.g. PowerdromeHD/)
        if (mountDirectory(sourcePath)) return true;

        // Otherwise auto-discover an .adf or .lha inside the directory
        std::vector<fs::path> adfs, lhas;
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(sourcePath, ec)) {
            if (!entry.is_regular_file()) continue;
            std::string ext = toLowerNorm(entry.path().extension().string());
            if (ext == ".adf") adfs.push_back(entry.path());
            else if (ext == ".lha" || ext == ".lzh") lhas.push_back(entry.path());
        }
        std::sort(lhas.begin(), lhas.end());
        for (auto it = lhas.rbegin(); it != lhas.rend(); ++it) {
            if (mountLhaFile(it->string())) return true;
        }
        for (const auto& a : adfs) {
            if (mountAdfFile(a.string())) return true;
        }
        lastError_ = "No valid Powerdrome .ADF or .LHA found in folder.";
        return false;
    }

    std::string ext = toLowerNorm(fs::path(sourcePath).extension().string());
    if (ext == ".adf") {
        if (!mountAdfFile(sourcePath)) {
            if (lastError_.empty()) lastError_ = "ADF is not a valid Powerdrome disk image.";
            return false;
        }
        return true;
    }
    if (ext == ".lha" || ext == ".lzh") {
        if (!mountLhaFile(sourcePath)) {
            if (lastError_.empty()) lastError_ = "LHA archive does not contain Powerdrome assets.";
            return false;
        }
        return true;
    }
    lastError_ = "Unsupported file type (drop a .ADF, .LHA, or extracted folder).";
    return false;
}

bool AssetManager::mountAdfFile(const std::string& path) {
    AdfReader adf;
    if (!adf.loadFromFile(path)) {
        lastError_ = "Failed to decode Amiga ADF disk image.";
        return false;
    }
    for (const auto& [k, e] : adf.files()) {
        vfs_[stripToGameRoot(k)] = e.data;
    }
    if (vfs_.count("pddata/champ0.trk") == 0) {
        vfs_.clear();
        lastError_ = "ADF is missing Powerdrome track data (PDData/Champ0.Trk).";
        return false;
    }
    mountedPath_ = path;
    mountedDesc_ = "ADF (" + adf.volumeName() + "): " + path;
    return true;
}

bool AssetManager::mountLhaFile(const std::string& path) {
    LhaReader lha;
    if (!lha.loadFromFile(path)) {
        lastError_ = "Failed to unpack LHA archive.";
        return false;
    }

    // Check if it contains loose game files (like JOTD HD install)
    bool hasLoose = false;
    for (const auto& [k, e] : lha.files()) {
        std::string norm = stripToGameRoot(k);
        if (norm.rfind("pddata/", 0) == 0 || norm.rfind("pdartwork/", 0) == 0 ||
            norm.rfind("pdbobs/", 0) == 0 || norm.rfind("pdsounds/", 0) == 0) {
            vfs_[norm] = e.data;
            hasLoose = true;
        } else if (norm == "pd" || (norm.size() >= 3 && norm.substr(norm.size() - 3) == "/pd")) {
            vfs_["pd"] = e.data;
        }
    }
    if (hasLoose && vfs_.count("pddata/champ0.trk") > 0) {
        mountedPath_ = path;
        mountedDesc_ = "LHA (Loose HD): " + path;
        return true;
    }
    vfs_.clear();

    // Otherwise check if it contains a WHDLoad Disk.1 ADF image!
    for (const auto& [k, e] : lha.files()) {
        if (e.data.size() >= 901120 && e.data[0] == 'D' && e.data[1] == 'O' && e.data[2] == 'S') {
            AdfReader adf;
            if (adf.loadFromMemory(e.data)) {
                for (const auto& [ak, ae] : adf.files()) {
                    vfs_[stripToGameRoot(ak)] = ae.data;
                }
                if (vfs_.count("pddata/champ0.trk") > 0) {
                    mountedPath_ = path;
                    mountedDesc_ = "LHA -> Nested ADF (" + adf.volumeName() + "): " + path;
                    return true;
                }
                vfs_.clear();
            }
        }
    }
    lastError_ = "LHA archive does not contain valid Powerdrome files or Disk.1.";
    return false;
}

bool AssetManager::mountDirectory(const std::string& dir) {
    bool found = false;
    std::error_code ec;
    for (const auto& entry : fs::recursive_directory_iterator(dir, ec)) {
        if (!entry.is_regular_file()) continue;
        std::string rel = toLowerNorm(fs::relative(entry.path(), dir).string());
        std::string norm = stripToGameRoot(rel);
        if (norm.rfind("pddata/", 0) == 0 || norm.rfind("pdartwork/", 0) == 0 ||
            norm.rfind("pdbobs/", 0) == 0 || norm.rfind("pdsounds/", 0) == 0) {
            std::vector<uint8_t> bytes;
            if (readFileBytes(entry.path(), bytes)) {
                vfs_[norm] = std::move(bytes);
                found = true;
            }
        } else if (norm == "pd" || (norm.size() >= 3 && norm.substr(norm.size() - 3) == "/pd")) {
            std::vector<uint8_t> bytes;
            if (readFileBytes(entry.path(), bytes)) {
                vfs_["pd"] = std::move(bytes);
            }
        }
    }
    if (found && vfs_.count("pddata/champ0.trk") > 0) {
        mountedPath_ = dir;
        mountedDesc_ = "Loose Folder: " + dir;
        return true;
    }
    vfs_.clear();
    return false;
}

AssetValidationResult AssetManager::validateMountedAssets() const {
    AssetValidationResult res;
    static const char* kRequired[] = {
        "pdartwork/cockpit",
        "pdartwork/boblib",
        "pddata/champ0.trk",
        "pddata/champ1.trk",
        "pddata/champ2.trk",
        "pddata/champ3.trk",
        "pddata/champ4.trk",
        "pddata/champ5.trk",
        "pddata/champ6.trk",
        "pddata/pits.trk"
    };
    for (const char* req : kRequired) {
        if (vfs_.count(req) == 0) res.missingFiles.push_back(req);
    }

    // Hash the user's archive file (or Champ1.Trk + COCKPIT for loose folders) for version fingerprinting
    std::vector<uint8_t> hashBuf;
    if (!mountedPath_.empty() && fs::is_regular_file(mountedPath_)) {
        readFileBytes(mountedPath_, hashBuf);
    }
    if (hashBuf.empty()) {
        for (const char* req : kRequired) {
            auto it = vfs_.find(req);
            if (it != vfs_.end()) {
                hashBuf.insert(hashBuf.end(), it->second.begin(), it->second.end());
            }
        }
    }
    res.sha256Hex = computeSha256Hex(hashBuf.data(), hashBuf.size());

    res.valid = res.missingFiles.empty();
    if (mountedDesc_.rfind("LHA -> Nested ADF", 0) == 0) {
        res.detectedRelease = "Amiga WHDLoad LHA (Retail Disk.1)";
    } else if (mountedDesc_.rfind("LHA (Loose HD)", 0) == 0) {
        res.detectedRelease = "Amiga HD-Install LHA";
    } else if (mountedDesc_.rfind("ADF", 0) == 0) {
        res.detectedRelease = "Amiga Floppy ADF";
    } else {
        res.detectedRelease = "Extracted Amiga Asset Folder";
    }

    if (res.valid) {
        res.summary = res.detectedRelease + " verified (" + std::to_string(vfs_.size()) +
                      " files, SHA-256 " + res.sha256Hex.substr(0, 12) + "...)";
    } else {
        res.summary = "Incomplete Powerdrome archive: missing " + std::to_string(res.missingFiles.size()) + " required files";
    }
    return res;
}

bool AssetManager::readRawFile(const std::string& relPath, std::vector<uint8_t>& out) const {
    auto it = vfs_.find(toLowerNorm(relPath));
    if (it == vfs_.end()) return false;
    out = it->second;
    return true;
}

bool AssetManager::tryLoadOverrideImage(const std::string& relPathNoExt, ImageRGBA& out) const {
    if (overridesDir_.empty() || !fs::exists(overridesDir_)) return false;
    static const char* kExts[] = {".png", ".tga", ".bmp", ".jpg", ".jpeg"};
    for (const char* ext : kExts) {
        fs::path candidate = fs::path(overridesDir_) / (relPathNoExt + ext);
        if (!fs::exists(candidate)) continue;
        int w = 0, h = 0, ch = 0;
        unsigned char* pixels = stbi_load(candidate.string().c_str(), &w, &h, &ch, 4);
        if (pixels) {
            out = ImageRGBA{};
            out.width = w;
            out.height = h;
            out.hasTransparency = true;
            out.rgba.assign(pixels, pixels + size_t(w) * size_t(h) * 4);
            stbi_image_free(pixels);
            return true;
        }
    }
    return false;
}

bool AssetManager::loadImage(const std::string& relPath, ImageRGBA& out, bool* loadedFromOverride) const {
    if (loadedFromOverride) *loadedFromOverride = false;
    if (tryLoadOverrideImage(relPath, out)) {
        if (loadedFromOverride) *loadedFromOverride = true;
        return true;
    }
    std::vector<uint8_t> raw;
    if (!readRawFile(relPath, raw)) return false;
    return decodeIffIlbm(raw.data(), raw.size(), out);
}

bool AssetManager::loadBobLib(const std::string& relPath, std::vector<ImageRGBA>& outSprites) const {
    std::vector<uint8_t> raw;
    if (!readRawFile(relPath, raw)) return false;
    if (!decodeBobLibrary(raw, outSprites)) return false;

    // Allow per-sprite PNG overrides: overrides/PDArtwork/boblib/bob_00.png
    for (size_t i = 0; i < outSprites.size(); ++i) {
        std::ostringstream oss;
        oss << relPath << "/bob_" << std::setw(2) << std::setfill('0') << i;
        ImageRGBA custom;
        if (tryLoadOverrideImage(oss.str(), custom)) {
            custom.hotspotX = outSprites[i].hotspotX;
            custom.hotspotY = outSprites[i].hotspotY;
            outSprites[i] = std::move(custom);
        }
    }
    return true;
}

bool AssetManager::loadPanelComp(const std::vector<ColorRGB>& palette, ImageRGBA& out, bool* loadedFromOverride) const {
    if (loadedFromOverride) *loadedFromOverride = false;
    if (tryLoadOverrideImage("PDArtwork/PanelComp", out)) {
        if (loadedFromOverride) *loadedFromOverride = true;
        return true;
    }
    std::vector<uint8_t> raw;
    if (!readRawFile("PDArtwork/PanelComp", raw)) return false;
    return decodePanelComp(raw, palette, out);
}

bool AssetManager::loadTrack(int index, TrackData& out) const {
    static const char* kTracks[] = {
        "PDData/Champ0.Trk", "PDData/Champ1.Trk", "PDData/Champ2.Trk",
        "PDData/Champ3.Trk", "PDData/Champ4.Trk", "PDData/Champ5.Trk",
        "PDData/Champ6.Trk", "PDData/Pits.Trk"
    };
    if (index < 0 || index >= 8) return false;
    std::vector<uint8_t> raw;
    if (!readRawFile(kTracks[index], raw)) return false;
    return decodeTrackFile(raw, kTracks[index], index, out);
}

bool AssetManager::loadDemoLap(DemoLap& out) const {
    std::vector<uint8_t> raw;
    if (!readRawFile("PDData/Demo.Lap", raw)) return false;
    return decodeDemoLap(raw, out);
}

bool AssetManager::loadMesh(int champIndex, MeshData& out) const {
    std::string path = "PDData/Champ" + std::to_string(champIndex) + ".Msh";
    std::vector<uint8_t> raw;
    if (!readRawFile(path, raw)) return false;
    return decodeMeshFile(raw, out);
}

bool AssetManager::tryLoadOverrideSound(const std::string& overrideName, PaulaSample& out) const {
    if (overridesDir_.empty() || !fs::exists(overridesDir_)) return false;
    fs::path candidate = fs::path(overridesDir_) / "PDSounds" / (overrideName + ".wav");
    if (!fs::exists(candidate)) return false;
    std::vector<uint8_t> bytes;
    if (!readFileBytes(candidate, bytes)) return false;
    return decodeWavOverride(bytes, overrideName, out);
}

bool AssetManager::loadSoundBank(SoundBank& out, bool applyOverrides, int* outOverrideCount) const {
    out = SoundBank{};
    if (outOverrideCount) *outOverrideCount = 0;
    std::vector<uint8_t> raw;
    if (readRawFile("PDData/Sounds", raw))  decodeSoundBankHunk(raw, "Sounds",  out.sounds);
    if (readRawFile("PDData/Sounds2", raw)) decodeSoundBankHunk(raw, "Sounds2", out.sounds2);
    if (readRawFile("PDData/Sounds3", raw)) decodeSoundBankHunk(raw, "Sounds3", out.sounds3);
    if (readRawFile("PDSounds/Cheer", raw))   decodeLooseSignedPcm(raw, "Cheer",   0x1C0, out.cheer);
    if (readRawFile("PDSounds/Thunder", raw)) decodeLooseSignedPcm(raw, "Thunder", 895,   out.thunder);
    if (readRawFile("pd", raw))               parseTitleMusicFromPdBinary(raw, out.titleMusic);

    if (applyOverrides) {
        // Optional user HD / ElevenLabs WAV overrides in overrides/PDSounds/<name>.wav
        struct OverrideSlot { const char* name; std::vector<PaulaSample>* bank; int idx; };
        const OverrideSlot slots[] = {
            {"EngineL",        &out.sounds,  0}, {"EngineR",        &out.sounds,  1},
            {"Starter",        &out.sounds,  2}, {"Bump",           &out.sounds,  4},
            {"PitConnect",     &out.sounds,  5}, {"PitDisconnect",  &out.sounds,  6},
            {"Explosion1",     &out.sounds,  7}, {"PitServoLow",    &out.sounds,  9},
            {"PitRepair",      &out.sounds, 10}, {"PitServoHigh",   &out.sounds, 11},
            {"MenuBeep",       &out.sounds, 12}, {"WallSonar",      &out.sounds, 13},
            {"OverheatAlarm",  &out.sounds, 14}, {"PadL",           &out.sounds, 15},
            {"PadR",           &out.sounds, 16},
            {"Explosion2",     &out.sounds2, 1}, {"Explosion3",     &out.sounds2, 2},
            {"Thunder",        &out.sounds2, 4},
        };
        int ovCount = 0;
        for (const auto& sl : slots) {
            PaulaSample ov;
            if (tryLoadOverrideSound(sl.name, ov)) {
                if (sl.bank->size() <= size_t(sl.idx)) sl.bank->resize(size_t(sl.idx) + 1);
                // Preserve original Amiga Paula period so live period modulation scales cleanly!
                uint32_t origPer = (*sl.bank)[sl.idx].period;
                if (origPer > 0) ov.period = origPer;
                (*sl.bank)[sl.idx] = std::move(ov);
                ++ovCount;
            }
        }
        PaulaSample ovCheer, ovThunder;
        if (tryLoadOverrideSound("Cheer", ovCheer)) {
            ovCheer.period = 0x1C0;
            out.cheer = std::move(ovCheer);
            ++ovCount;
        }
        if (tryLoadOverrideSound("Thunder", ovThunder)) {
            ovThunder.period = 895;
            out.thunder = std::move(ovThunder);
            ++ovCount;
        }
        if (outOverrideCount) *outOverrideCount = ovCount;
    }

    return !out.empty();
}

bool AssetManager::loadAllSounds(std::vector<PaulaSample>& out) const {
    out.clear();
    SoundBank bank;
    if (!loadSoundBank(bank)) return false;
    auto pushNonEmpty = [&](const std::vector<PaulaSample>& v) {
        for (const auto& s : v) if (!s.empty()) out.push_back(s);
    };
    pushNonEmpty(bank.sounds);
    pushNonEmpty(bank.sounds2);
    pushNonEmpty(bank.sounds3);
    if (!bank.cheer.empty())   out.push_back(bank.cheer);
    if (!bank.thunder.empty()) out.push_back(bank.thunder);
    return !out.empty();
}

bool AssetManager::exportAllAssets(const std::string& outDir) const {
    fs::create_directories(outDir);
    int exportedImages = 0;

    static const char* kArtwork[] = {
        "PDArtwork/LoadScrn32", "PDArtwork/COCKPIT", "PDArtwork/FIRST",
        "PDArtwork/Mirror", "PDArtwork/Options", "PDArtwork/PitBack",
        "PDArtwork/TuneUp", "PDArtwork/TVBack",
        "PDBobs/Banner", "PDBobs/Inset", "PDBobs/TeeVee",
        "PDBobs/TopRacer0", "PDBobs/TopRacer0TP", "PDBobs/TopRacer1",
        "PDBobs/TopRacer2", "PDBobs/TopRacer3", "PDBobs/TopRacer4"
    };

    std::vector<ColorRGB> cockpitPalette;
    for (const char* rel : kArtwork) {
        ImageRGBA img;
        if (loadImage(rel, img)) {
            if (std::string(rel) == "PDArtwork/COCKPIT") cockpitPalette = img.palette;
            fs::path dest = fs::path(outDir) / (std::string(rel) + ".png");
            fs::create_directories(dest.parent_path());
            if (stbi_write_png(dest.string().c_str(), img.width, img.height, 4, img.rgba.data(), img.width * 4)) {
                ++exportedImages;
            }
        }
    }

    // Export PanelComp
    if (!cockpitPalette.empty()) {
        ImageRGBA panel;
        if (loadPanelComp(cockpitPalette, panel)) {
            fs::path dest = fs::path(outDir) / "PDArtwork/PanelComp.png";
            fs::create_directories(dest.parent_path());
            if (stbi_write_png(dest.string().c_str(), panel.width, panel.height, 4, panel.rgba.data(), panel.width * 4)) {
                ++exportedImages;
            }
        }
    }

    // Export BobLib (86) and BobLib2 (9)
    for (const char* lib : {"PDArtwork/boblib", "PDArtwork/BobLib2"}) {
        std::vector<ImageRGBA> bobs;
        if (loadBobLib(lib, bobs)) {
            fs::path dir = fs::path(outDir) / lib;
            fs::create_directories(dir);
            for (size_t i = 0; i < bobs.size(); ++i) {
                std::ostringstream fn;
                fn << "bob_" << std::setw(2) << std::setfill('0') << i << ".png";
                fs::path dest = dir / fn.str();
                if (stbi_write_png(dest.string().c_str(), bobs[i].width, bobs[i].height, 4,
                                   bobs[i].rgba.data(), bobs[i].width * 4)) {
                    ++exportedImages;
                }
            }
        }
    }

    // Export all original decoded Amiga SFX as editable 16-bit PCM WAV files (overrides/PDSounds/*.wav layout!)
    int exportedWavs = 0;
    auto writeMonoWav = [](const fs::path& dest, const PaulaSample& s) -> bool {
        if (s.empty()) return false;
        fs::create_directories(dest.parent_path());
        uint32_t rate = std::max<uint32_t>(4000u, uint32_t(std::lround(s.sampleRateHz())));
        const size_t n = s.frameCount();
        uint32_t dataBytes = uint32_t(n * 2);
        uint32_t riffSize = 36u + dataBytes;
        std::ofstream wf(dest, std::ios::binary);
        if (!wf) return false;
        auto w16 = [&](uint16_t v) { uint8_t b[2] = {uint8_t(v & 0xFF), uint8_t(v >> 8)}; wf.write(reinterpret_cast<const char*>(b), 2); };
        auto w32 = [&](uint32_t v) { uint8_t b[4] = {uint8_t(v & 0xFF), uint8_t((v >> 8) & 0xFF), uint8_t((v >> 16) & 0xFF), uint8_t((v >> 24) & 0xFF)}; wf.write(reinterpret_cast<const char*>(b), 4); };
        wf.write("RIFF", 4); w32(riffSize); wf.write("WAVE", 4);
        wf.write("fmt ", 4); w32(16u); w16(1u); w16(1u); w32(rate); w32(rate * 2u); w16(2u); w16(16u);
        wf.write("data", 4); w32(dataBytes);
        for (size_t i = 0; i < n; ++i) {
            int16_t sample16 = 0;
            if (!s.pcmFloat.empty()) {
                sample16 = static_cast<int16_t>(std::clamp(s.pcmFloat[i], -1.0f, 1.0f) * 32767.0f);
            } else {
                sample16 = static_cast<int16_t>(int(s.pcm[i]) * 256);
            }
            w16(static_cast<uint16_t>(sample16));
        }
        return true;
    };

    SoundBank origBank;
    if (loadSoundBank(origBank, false)) {
        struct NamedSfx { const char* name; const PaulaSample* s; };
        const NamedSfx named[] = {
            {"EngineL", origBank.getSound(0)},       {"EngineR", origBank.getSound(1)},
            {"Starter", origBank.getSound(2)},       {"Bump", origBank.getSound(4)},
            {"PitConnect", origBank.getSound(5)},    {"PitDisconnect", origBank.getSound(6)},
            {"Explosion1", origBank.getSound(7)},    {"PitServoLow", origBank.getSound(9)},
            {"PitRepair", origBank.getSound(10)},    {"PitServoHigh", origBank.getSound(11)},
            {"MenuBeep", origBank.getSound(12)},     {"WallSonar", origBank.getSound(13)},
            {"OverheatAlarm", origBank.getSound(14)},{"PadL", origBank.getSound(15)},
            {"PadR", origBank.getSound(16)},
            {"Explosion2", origBank.getSound2(1)},   {"Explosion3", origBank.getSound2(2)},
            {"Thunder", origBank.getThunder()},      {"Cheer", origBank.getCheer()},
        };
        for (const auto& it : named) {
            if (it.s && writeMonoWav(fs::path(outDir) / "PDSounds" / (std::string(it.name) + ".wav"), *it.s)) {
                ++exportedWavs;
            }
        }
    }

    // Export decoded summary manifest
    std::ofstream mf(fs::path(outDir) / "manifest.txt");
    mf << "PowerDromeRecomp v0.1 Exported Assets\n";
    mf << "Source: " << mountedDesc_ << "\n";
    mf << "Images exported (PNG): " << exportedImages << "\n";
    mf << "Sounds exported (WAV): " << exportedWavs << "\n\n";
    for (int t = 0; t < 8; ++t) {
        TrackData trk;
        if (loadTrack(t, trk)) {
            mf << "Track " << t << " (" << trk.theme.name << ", " << trk.theme.atmosphere
               << "): " << trk.segments.size() << " segments\n";
        }
    }
    DemoLap demo;
    if (loadDemoLap(demo)) {
        mf << "Demo.Lap: " << demo.frames.size() << " frames\n";
    }
    mf << "Audio samples decoded: " << origBank.countValidSamples() << "\n";

    std::printf("[AssetManager] Exported %d PNGs + %d WAVs + manifest to %s\n", exportedImages, exportedWavs, outDir.c_str());
    return exportedImages > 0;
}

} // namespace pd
