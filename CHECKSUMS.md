# PowerDromeRecomp — Supported Original Asset Checksums (v0.1)

This project does **not** include copyrighted game assets. To run or build the recompiled game, supply your own legally obtained copy of **Powerdrome (1989, Electronic Arts / Michael Powell)** for the Commodore Amiga in one of the verified formats below.

## Supported Releases

### 1. Amiga ADF (Floppy Disk Image)

| File | Size (bytes) | CRC32 | MD5 | SHA-256 |
| :--- | ---: | :--- | :--- | :--- |
| `Powerdrome.adf` *(880 KB AmigaDOS OFS)* | 901,120 | `307090d5` | `bf4f266ea2f2242873e4f233169fa14f` | `38415dad4241385836529534a10d2c6bee006d7a7e8bafecfcd5acc882fd7c74` |

### 2. WHDLoad Archives (LHA)

| File | Size (bytes) | CRC32 | MD5 | SHA-256 |
| :--- | ---: | :--- | :--- | :--- |
| `Powerdrome_v1.0_0140.lha` *(WHDLoad Disk.1)* | 522,860 | `b8bafd60` | `0f6c8653a545c41d792efefbd6c4a030` | `acd1df8a23e273ae51626b02812e4a37944dfdb5e552a0d395cea3b4797b1e49` |
| `Powerdrome_v2.0b_0140.lha` *(WHDLoad Disk.1)* | 559,694 | `3e4e436e` | `a6e90def3490d782b17d0e3f09923ed9` | `e7e4570b3e6288d9abd282b76d2d0a12848bf98576f1d064feee33b357ec3f62` |
| `Powerdrome_v1.0_HD_JOTD_0140.lha` *(File-based HD Install)* | 471,454 | `b0a7f382` | `579f5925dfe9ea5c4a08f5a1e4379774` | `c3ba58fc8f4ed410b0483e8d2ea4a7ffc1a4770b1cbcd5dafec6a618b23c7ab7` |

## Notes on Supported Sources

- **Native Built-In Readers:** `PowerDromeRecomp` decodes AmigaDOS OFS `.adf` images, `-lh0-`/`-lh5-` `.lha` archives (including nested WHDLoad `Disk.1`), and loose extracted folders (`PDArtwork/`, `PDBobs/`, `PDData/`, `PDSounds/`, `PD`) directly in C++ with **no external archive tools required**.
- **Runtime Verification:** Both the graphical launcher (`powerdrome_launcher.py`) and the C++ engine (`AssetManager::validateMountedAssets`) verify required tracks (`Champ0.Trk`–`Champ6.Trk`, `Pits.Trk`), artwork (`COCKPIT`, `boblib`), and compute the SHA-256 fingerprint before loading.
- **ZIP Archives:** If your `.adf` or `.lha` is wrapped inside a `.zip`, the GUI launcher and CLI setup scripts unpack it locally into `extracted/` automatically.
