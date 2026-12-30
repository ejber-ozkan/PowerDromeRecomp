#pragma once
#include "assets/adf_reader.hpp"
#include "assets/lha_reader.hpp"
#include "assets/iff_ilbm.hpp"
#include "assets/track_loader.hpp"
#include "assets/sound_loader.hpp"
#include <string>
#include <unordered_map>
#include <vector>

namespace pd {

struct AssetValidationResult {
    bool valid = false;
    std::string detectedRelease;
    std::string sha256Hex;
    std::string summary;
    std::vector<std::string> missingFiles;
};

class AssetManager {
public:
    // Mounts a base source: a directory (loose files or folder containing .adf/.lha), .adf file, or .lha archive.
    // Also sets an optional user overrides directory for custom PNG/TGA/JPG replacement images.
    bool mount(const std::string& sourcePath, const std::string& overridesDir = "overrides");

    bool isMounted() const { return !vfs_.empty(); }
    const std::string& mountedDescription() const { return mountedDesc_; }
    const std::string& mountedSourcePath() const { return mountedPath_; }
    const std::string& lastError() const { return lastError_; }

    // Verifies required tracks, artwork, BOBs, and audio are present & computes SHA-256 fingerprint.
    AssetValidationResult validateMountedAssets() const;

    // Raw original Amiga file lookup (case-insensitive relative path like "PDData/Champ0.Trk")
    bool readRawFile(const std::string& relPath, std::vector<uint8_t>& out) const;

    // Image lookup: checks overridesDir/<relPath>.(png|tga|jpg|bmp) FIRST, then falls back to original IFF ILBM!
    bool loadImage(const std::string& relPath, ImageRGBA& out, bool* loadedFromOverride = nullptr) const;

    // Load a sprite from boblib or BobLib2 (checks overridesDir/PDArtwork/boblib/bob_XX.png first!)
    bool loadBobLib(const std::string& relPath, std::vector<ImageRGBA>& outSprites) const;

    // Load PanelComp (checks overridesDir/PDArtwork/PanelComp.png first!)
    bool loadPanelComp(const std::vector<ColorRGB>& palette, ImageRGBA& out, bool* loadedFromOverride = nullptr) const;

    // High-level game loaders
    bool loadTrack(int index, TrackData& out) const; // 0..6 = Champ0..6, 7 = Pits
    bool loadDemoLap(DemoLap& out) const;
    bool loadMesh(int champIndex, MeshData& out) const; // 2, 3, or 4
    bool loadAllSounds(std::vector<PaulaSample>& out) const;
    bool loadSoundBank(SoundBank& out, bool applyOverrides = true, int* outOverrideCount = nullptr) const;

    // Export all decoded Amiga artwork, BOBs, PanelComp, and metadata as PNGs + manifest JSON
    bool exportAllAssets(const std::string& outDir) const;

private:
    bool tryLoadOverrideImage(const std::string& relPathNoExt, ImageRGBA& out) const;
    bool tryLoadOverrideSound(const std::string& overrideName, PaulaSample& out) const;
    bool mountAdfFile(const std::string& path);
    bool mountLhaFile(const std::string& path);
    bool mountDirectory(const std::string& dir);

    std::string overridesDir_;
    std::string mountedDesc_;
    std::string mountedPath_;
    std::string lastError_;
    std::unordered_map<std::string, std::vector<uint8_t>> vfs_; // lowercase relPath -> bytes
};

} // namespace pd
