// SPDX-License-Identifier: GPL-3.0-or-later
// PowerDromeRecomp — v0.1
// Native Cross-Platform C++20 BYOA Builder & Launcher (SDL2 + OpenGL 3.3 + Dear ImGui)
//
// Zero copyrighted game data, zero Python runtime, and zero PyInstaller bootloader.
// Compiles directly to a small, clean native executable with Windows VERSIONINFO
// and asInvoker manifest metadata. Users supply their own legally obtained Amiga copy
// of Powerdrome (.adf, WHDLoad .lha, .zip, or extracted folder) to verify, build,
// and launch locally from the main folder.

#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_opengl.h>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shobjidl.h>
#else
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {

constexpr const char* kVersion = "0.1";

struct DepLink {
    const char* name;
    const char* url;
    const char* desc;
};

constexpr DepLink kDepLinks[] = {
    {"CMake 3.20+", "https://cmake.org/download/", "Cross-platform C++ build generator"},
    {"Git", "https://git-scm.com/downloads", "Fetches open-source SDL2, Dear ImGui, and stb"},
    {"Visual Studio Build Tools (Windows)", "https://visualstudio.microsoft.com/visual-cpp-build-tools/", "Free MSVC C++20 compiler (Desktop C++ workload)"},
    {"Xcode Command Line Tools (macOS)", "https://developer.apple.com/xcode/resources/", "Run: xcode-select --install"},
    {"Homebrew (macOS)", "https://brew.sh/", "Optional one-click installer for CMake & Git"},
};

struct KnownHash {
    const char* sha256;
    const char* label;
};

// Verified SHA-256 checksums matching CHECKSUMS.md (hashes only — zero copyrighted data)
constexpr KnownHash kKnownSha256[] = {
    {"38415dad4241385836529534a10d2c6bee006d7a7e8bafecfcd5acc882fd7c74", "Amiga Floppy Disk (Powerdrome.adf)"},
    {"acd1df8a23e273ae51626b02812e4a37944dfdb5e552a0d395cea3b4797b1e49", "WHDLoad v1.0 Archive (Powerdrome_v1.0_0140.lha)"},
    {"e7e4570b3e6288d9abd282b76d2d0a12848bf98576f1d064feee33b357ec3f62", "WHDLoad v2.0b Archive (Powerdrome_v2.0b_0140.lha)"},
    {"c3ba58fc8f4ed410b0483e8d2ea4a7ffc1a4770b1cbcd5dafec6a618b23c7ab7", "HD-Install Archive (Powerdrome_v1.0_HD_JOTD_0140.lha)"},
};

struct DepStatus {
    std::string name;
    bool ok = false;
    bool required = true;
    std::string detail;
};

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string get_env_str(const char* name) {
    const char* v = std::getenv(name);
    return v ? std::string(v) : std::string();
}

// Compact public-domain SHA-256 for verifying user-supplied Amiga disks/archives
std::string sha256_file(const fs::path& p) {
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
    std::ifstream f(p, std::ios::binary);
    if (!f) return {};

    uint32_t h[8] = {
        0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
        0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u
    };
    auto rotr = [](uint32_t x, uint32_t n) -> uint32_t { return (x >> n) | (x << (32u - n)); };
    auto process_block = [&](const uint8_t blk[64]) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (uint32_t(blk[i * 4]) << 24) | (uint32_t(blk[i * 4 + 1]) << 16) |
                   (uint32_t(blk[i * 4 + 2]) << 8) | uint32_t(blk[i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], ff = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & ff) ^ ((~e) & g);
            uint32_t t1 = hh + S1 + ch + k[i] + w[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + maj;
            hh = g; g = ff; ff = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += ff; h[6] += g; h[7] += hh;
    };

    uint8_t buf[64];
    size_t buf_len = 0;
    uint64_t total_bytes = 0;
    char chunk[8192];
    while (f.good()) {
        f.read(chunk, sizeof(chunk));
        std::streamsize got = f.gcount();
        if (got <= 0) break;
        total_bytes += static_cast<uint64_t>(got);
        size_t off = 0;
        while (off < static_cast<size_t>(got)) {
            size_t take = std::min(size_t(64) - buf_len, static_cast<size_t>(got) - off);
            std::memcpy(buf + buf_len, chunk + off, take);
            buf_len += take;
            off += take;
            if (buf_len == 64) {
                process_block(buf);
                buf_len = 0;
            }
        }
    }
    buf[buf_len++] = 0x80;
    if (buf_len > 56) {
        while (buf_len < 64) buf[buf_len++] = 0;
        process_block(buf);
        buf_len = 0;
    }
    while (buf_len < 56) buf[buf_len++] = 0;
    uint64_t bit_len = total_bytes * 8u;
    for (int i = 0; i < 8; ++i) {
        buf[56 + i] = static_cast<uint8_t>((bit_len >> ((7 - i) * 8)) & 0xFFu);
    }
    process_block(buf);

    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (uint32_t v : h) oss << std::setw(8) << v;
    return oss.str();
}

fs::path detect_repo_root(const char* argv0) {
    std::error_code ec;
    fs::path start;
    if (char* base = SDL_GetBasePath()) {
        start = fs::path(base);
        SDL_free(base);
    } else if (argv0 && argv0[0] != '\0') {
        start = fs::weakly_canonical(fs::path(argv0), ec).parent_path();
    } else {
        start = fs::current_path(ec);
    }
    fs::path cur = start;
    for (int depth = 0; depth < 5 && !cur.empty(); ++depth) {
        if (fs::is_regular_file(cur / "CMakeLists.txt", ec)) {
            return cur;
        }
        if (cur == cur.parent_path()) break;
        cur = cur.parent_path();
    }
    return start;
}

std::string find_in_path(const std::string& exe_name) {
    const std::string path_env = get_env_str("PATH");
    if (path_env.empty()) return {};
#ifdef _WIN32
    constexpr char kSep = ';';
    const std::vector<std::string> exts = {"", ".exe", ".cmd", ".bat"};
#else
    constexpr char kSep = ':';
    const std::vector<std::string> exts = {""};
#endif
    std::size_t pos = 0;
    std::error_code ec;
    while (pos <= path_env.size()) {
        const std::size_t next = path_env.find(kSep, pos);
        const std::string dir = (next == std::string::npos) ? path_env.substr(pos) : path_env.substr(pos, next - pos);
        if (!dir.empty()) {
            for (const auto& ext : exts) {
                const fs::path cand = fs::path(dir) / (exe_name + ext);
                if (fs::is_regular_file(cand, ec)) {
#ifndef _WIN32
                    if (::access(cand.c_str(), X_OK) != 0) continue;
#endif
                    return cand.string();
                }
            }
        }
        if (next == std::string::npos) break;
        pos = next + 1;
    }
    return {};
}

#ifdef _WIN32
std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string wide_to_utf8(const std::wstring& s) {
    if (s.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring quote_win_arg(const std::wstring& arg) {
    if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        return arg;
    }
    std::wstring out = L"\"";
    for (auto it = arg.begin(); ; ++it) {
        std::size_t num_bs = 0;
        while (it != arg.end() && *it == L'\\') { ++it; ++num_bs; }
        if (it == arg.end()) {
            out.append(num_bs * 2, L'\\');
            break;
        } else if (*it == L'"') {
            out.append(num_bs * 2 + 1, L'\\');
            out.push_back(L'"');
        } else {
            out.append(num_bs, L'\\');
            out.push_back(*it);
        }
    }
    out.push_back(L'"');
    return out;
}
#endif

int run_process_logged(const std::vector<std::string>& args,
                       const fs::path& cwd,
                       std::atomic<bool>& cancel_flag,
                       const std::function<void(const std::string&)>& on_line) {
    if (args.empty()) return -1;

    std::ostringstream cmd_disp;
    cmd_disp << "$ ";
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (i > 0) cmd_disp << ' ';
        cmd_disp << args[i];
    }
    on_line(cmd_disp.str());

#ifdef _WIN32
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE read_pipe = nullptr;
    HANDLE write_pipe = nullptr;
    if (!CreatePipe(&read_pipe, &write_pipe, &sa, 0)) {
        on_line("Error: CreatePipe failed.");
        return -1;
    }
    SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);

    std::wstring cmdline;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (i > 0) cmdline.push_back(L' ');
        cmdline += quote_win_arg(utf8_to_wide(args[i]));
    }
    std::wstring wcwd = cwd.wstring();

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = write_pipe;
    si.hStdError = write_pipe;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(
        nullptr, cmdline.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
        nullptr, wcwd.empty() ? nullptr : wcwd.c_str(), &si, &pi
    );
    CloseHandle(write_pipe);

    if (!ok) {
        CloseHandle(read_pipe);
        on_line("Error: could not start process: " + args[0]);
        return -1;
    }

    std::string pending;
    char buf[1024];
    while (true) {
        DWORD avail = 0;
        if (!PeekNamedPipe(read_pipe, nullptr, 0, nullptr, &avail, nullptr)) break;
        if (avail > 0) {
            DWORD got = 0;
            const DWORD want = (avail < sizeof(buf)) ? avail : static_cast<DWORD>(sizeof(buf));
            if (!ReadFile(read_pipe, buf, want, &got, nullptr) || got == 0) break;
            pending.append(buf, got);
            std::size_t nl = 0;
            while ((nl = pending.find('\n')) != std::string::npos) {
                std::string line = pending.substr(0, nl);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                on_line(line);
                pending.erase(0, nl + 1);
            }
        } else {
            if (cancel_flag.load()) {
                TerminateProcess(pi.hProcess, 1);
                break;
            }
            if (WaitForSingleObject(pi.hProcess, 25) == WAIT_OBJECT_0) {
                DWORD got = 0;
                while (PeekNamedPipe(read_pipe, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
                    const DWORD want = (avail < sizeof(buf)) ? avail : static_cast<DWORD>(sizeof(buf));
                    if (!ReadFile(read_pipe, buf, want, &got, nullptr) || got == 0) break;
                    pending.append(buf, got);
                }
                break;
            }
        }
    }
    if (!pending.empty()) {
        if (pending.back() == '\r') pending.pop_back();
        on_line(pending);
    }

    WaitForSingleObject(pi.hProcess, 5000);
    DWORD exit_code = 1;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(read_pipe);
    return static_cast<int>(exit_code);
#else
    int pfd[2] = {-1, -1};
    if (::pipe(pfd) != 0) {
        on_line("Error: pipe() failed.");
        return -1;
    }

    const pid_t pid = ::fork();
    if (pid < 0) {
        ::close(pfd[0]);
        ::close(pfd[1]);
        on_line("Error: fork() failed.");
        return -1;
    }
    if (pid == 0) {
        ::close(pfd[0]);
        ::dup2(pfd[1], STDOUT_FILENO);
        ::dup2(pfd[1], STDERR_FILENO);
        ::close(pfd[1]);
        if (!cwd.empty()) {
            if (::chdir(cwd.c_str()) != 0) _exit(127);
        }
        std::vector<char*> argv_c;
        argv_c.reserve(args.size() + 1);
        for (const auto& a : args) argv_c.push_back(const_cast<char*>(a.c_str()));
        argv_c.push_back(nullptr);
        ::execvp(argv_c[0], argv_c.data());
        _exit(127);
    }

    ::close(pfd[1]);
    ::fcntl(pfd[0], F_SETFL, O_NONBLOCK);
    std::string pending;
    char buf[1024];
    bool eof = false;
    while (!eof) {
        if (cancel_flag.load()) {
            ::kill(pid, SIGTERM);
            break;
        }
        struct pollfd fds{};
        fds.fd = pfd[0];
        fds.events = POLLIN;
        const int pr = ::poll(&fds, 1, 40);
        if (pr > 0) {
            const ssize_t n = ::read(pfd[0], buf, sizeof(buf));
            if (n > 0) {
                pending.append(buf, static_cast<std::size_t>(n));
                std::size_t nl = 0;
                while ((nl = pending.find('\n')) != std::string::npos) {
                    std::string line = pending.substr(0, nl);
                    if (!line.empty() && line.back() == '\r') line.pop_back();
                    on_line(line);
                    pending.erase(0, nl + 1);
                }
            } else if (n == 0) {
                eof = true;
            }
        }
    }
    if (!pending.empty()) {
        if (pending.back() == '\r') pending.pop_back();
        on_line(pending);
    }
    ::close(pfd[0]);
    int status = 0;
    ::waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
#endif
}

bool launch_detached(const fs::path& exe, const fs::path& cwd) {
#ifdef _WIN32
    std::wstring cmdline = quote_win_arg(exe.wstring());
    std::wstring wcwd = cwd.wstring();
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, FALSE, 0, nullptr,
                        wcwd.empty() ? nullptr : wcwd.c_str(), &si, &pi)) {
        return false;
    }
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return true;
#else
    const pid_t pid = ::fork();
    if (pid < 0) return false;
    if (pid == 0) {
        if (!cwd.empty()) {
            if (::chdir(cwd.c_str()) != 0) _exit(127);
        }
        std::string s = exe.string();
        char* argv_c[2] = {s.data(), nullptr};
        ::execv(s.c_str(), argv_c);
        _exit(127);
    }
    return true;
#endif
}

void open_folder_in_os(const fs::path& dir) {
    std::error_code ec;
    fs::create_directories(dir, ec);
#ifdef _WIN32
    ShellExecuteW(nullptr, L"open", dir.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#elif defined(__APPLE__)
    const pid_t pid = ::fork();
    if (pid == 0) {
        std::string s = dir.string();
        char* argv_c[3] = {const_cast<char*>("open"), s.data(), nullptr};
        ::execvp("open", argv_c);
        _exit(127);
    }
#else
    const pid_t pid = ::fork();
    if (pid == 0) {
        std::string s = dir.string();
        char* argv_c[3] = {const_cast<char*>("xdg-open"), s.data(), nullptr};
        ::execvp("xdg-open", argv_c);
        _exit(127);
    }
#endif
}

// Native cross-platform OS File & Folder Pickers (run asynchronously on a worker thread)
std::string native_open_file_dialog(const fs::path& initial_dir) {
#ifdef _WIN32
    wchar_t file_buf[4096] = {0};
    std::wstring init_w = initial_dir.wstring();
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = L"Amiga Disk / Archive (*.adf;*.lha;*.lzh;*.zip)\0*.adf;*.lha;*.lzh;*.zip\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = static_cast<DWORD>(std::size(file_buf));
    ofn.lpstrTitle = L"Select Powerdrome Amiga Disk or Archive";
    ofn.lpstrInitialDir = init_w.empty() ? nullptr : init_w.c_str();
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) {
        return wide_to_utf8(file_buf);
    }
    return {};
#elif defined(__APPLE__)
    std::atomic<bool> cancel{false};
    std::string picked;
    run_process_logged(
        {"osascript", "-e", "POSIX path of (choose file with prompt \"Select Powerdrome .ADF or .LHA archive:\")"},
        {}, cancel, [&](const std::string& l) {
            if (!l.empty() && l[0] != '$') picked = l;
        });
    return picked;
#else
    std::atomic<bool> cancel{false};
    std::string picked;
    if (!find_in_path("zenity").empty()) {
        run_process_logged(
            {"zenity", "--file-selection", "--title=Select Powerdrome Amiga Disk or Archive",
             "--file-filter=Amiga Disk / Archive | *.adf *.ADF *.lha *.LHA *.lzh *.zip *.ZIP",
             "--file-filter=All Files | *"},
            {}, cancel, [&](const std::string& l) {
                if (!l.empty() && l[0] != '$') picked = l;
            });
    } else if (!find_in_path("kdialog").empty()) {
        run_process_logged(
            {"kdialog", "--getopenfilename", initial_dir.string(), "*.adf *.lha *.lzh *.zip | Amiga Archives"},
            {}, cancel, [&](const std::string& l) {
                if (!l.empty() && l[0] != '$') picked = l;
            });
    }
    return picked;
#endif
}

std::string native_open_folder_dialog(const fs::path& initial_dir) {
#ifdef _WIN32
    std::string result;
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool need_uninit = SUCCEEDED(hr);
    IFileOpenDialog* dlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dlg))) && dlg) {
        DWORD opts = 0;
        if (SUCCEEDED(dlg->GetOptions(&opts))) {
            dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);
        }
        dlg->SetTitle(L"Select Folder Containing Powerdrome .ADF/.LHA or Extracted Files");
        if (!initial_dir.empty()) {
            IShellItem* init_item = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(initial_dir.wstring().c_str(), nullptr, IID_PPV_ARGS(&init_item))) && init_item) {
                dlg->SetFolder(init_item);
                init_item->Release();
            }
        }
        if (SUCCEEDED(dlg->Show(nullptr))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item)) && item) {
                PWSTR psz = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &psz)) && psz) {
                    result = wide_to_utf8(psz);
                    CoTaskMemFree(psz);
                }
                item->Release();
            }
        }
        dlg->Release();
    }
    if (need_uninit) CoUninitialize();
    return result;
#elif defined(__APPLE__)
    std::atomic<bool> cancel{false};
    std::string picked;
    run_process_logged(
        {"osascript", "-e", "POSIX path of (choose folder with prompt \"Select Powerdrome Assets Folder:\")"},
        {}, cancel, [&](const std::string& l) {
            if (!l.empty() && l[0] != '$') picked = l;
        });
    return picked;
#else
    std::atomic<bool> cancel{false};
    std::string picked;
    if (!find_in_path("zenity").empty()) {
        run_process_logged(
            {"zenity", "--file-selection", "--directory", "--title=Select Powerdrome Assets Folder"},
            {}, cancel, [&](const std::string& l) {
                if (!l.empty() && l[0] != '$') picked = l;
            });
    } else if (!find_in_path("kdialog").empty()) {
        run_process_logged(
            {"kdialog", "--getexistingdirectory", initial_dir.string()},
            {}, cancel, [&](const std::string& l) {
                if (!l.empty() && l[0] != '$') picked = l;
            });
    }
    return picked;
#endif
}

bool find_msvc_installed() {
#ifdef _WIN32
    if (!find_in_path("cl").empty()) return true;
    std::error_code ec;
    const std::string pf86 = get_env_str("ProgramFiles(x86)");
    const fs::path vswhere = fs::path(pf86.empty() ? "C:\\Program Files (x86)" : pf86) /
                             "Microsoft Visual Studio" / "Installer" / "vswhere.exe";
    if (!fs::is_regular_file(vswhere, ec)) return false;
    std::atomic<bool> cancel{false};
    std::string found_path;
    const int rc = run_process_logged(
        {vswhere.string(), "-latest", "-products", "*",
         "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
         "-property", "installationPath"},
        {}, cancel,
        [&](const std::string& line) {
            if (!line.empty() && line[0] != '$') found_path = line;
        });
    return rc == 0 && !found_path.empty();
#else
    return false;
#endif
}

std::vector<DepStatus> check_dependencies() {
    std::vector<DepStatus> out;
    const std::string cmake_p = find_in_path("cmake");
    out.push_back({"CMake 3.20+", !cmake_p.empty(), true, cmake_p.empty() ? "Not found" : cmake_p});

    const std::string git_p = find_in_path("git");
    out.push_back({"Git", !git_p.empty(), true, git_p.empty() ? "Not found" : git_p});

#ifdef _WIN32
    const bool msvc = find_msvc_installed();
    out.push_back({"MSVC C++20", msvc, true, msvc ? "Visual Studio C++ Tools found" : "Install VS Build Tools"});
#elif defined(__APPLE__)
    const std::string clang = find_in_path("clang++");
    out.push_back({"Xcode Clang++", !clang.empty(), true, clang.empty() ? "Run: xcode-select --install" : clang});
#else
    std::string cxx = find_in_path("g++");
    if (cxx.empty()) cxx = find_in_path("clang++");
    out.push_back({"GCC / Clang C++20", !cxx.empty(), true, cxx.empty() ? "Install g++ or clang++" : cxx});
#endif

    out.push_back({"Built-in ADF/LHA", true, false, "Native C++ readers (no external 7z needed)"});
    return out;
}

bool is_archive_ext(const std::string& ext_lower) {
    return ext_lower == ".adf" || ext_lower == ".lha" || ext_lower == ".lzh" || ext_lower == ".zip";
}

std::pair<bool, std::string> validate_asset_source(const fs::path& p) {
    std::error_code ec;
    if (p.empty() || !fs::exists(p, ec)) return {false, "Path does not exist."};
    if (fs::is_directory(p, ec)) {
        int archives = 0;
        for (const auto& ent : fs::directory_iterator(p, ec)) {
            if (!ent.is_regular_file(ec)) continue;
            std::string ext = to_lower(ent.path().extension().string());
            if (ext == ".adf" || ext == ".lha" || ext == ".lzh") ++archives;
        }
        if (archives > 0) {
            return {true, p.filename().string() + "/ (" + std::to_string(archives) +
                          (archives == 1 ? " Amiga archive)" : " Amiga archives)")};
        }
        for (const auto& ent : fs::recursive_directory_iterator(p, ec)) {
            if (ent.is_regular_file(ec) && to_lower(ent.path().filename().string()) == "champ0.trk") {
                return {true, p.filename().string() + "/ (extracted HD files)"};
            }
        }
        return {false, "Folder contains no .ADF, .LHA, or extracted PDData/Champ0.Trk."};
    }
    const std::string ext = to_lower(p.extension().string());
    if (is_archive_ext(ext)) {
        return {true, p.filename().string()};
    }
    return {false, "Unsupported file type. Choose a .ADF, .LHA, .ZIP, or folder."};
}

fs::path read_saved_assets_path(const fs::path& repo_root) {
    std::error_code ec;
    const fs::path cfg = repo_root / "powerdrome_settings.cfg";
    std::ifstream f(cfg);
    if (!f) return {};
    std::string line;
    while (std::getline(f, line)) {
        if (line.rfind("assetsPath=", 0) == 0) {
            std::string val = line.substr(11);
            while (!val.empty() && (val.back() == '\r' || val.back() == ' ')) val.pop_back();
            if (val.empty()) continue;
            fs::path p(val);
            if (p.is_relative()) p = fs::weakly_canonical(repo_root / p, ec);
            if (fs::exists(p, ec)) return p;
        }
    }
    return {};
}

void save_assets_path(const fs::path& repo_root, const fs::path& asset_path) {
    const fs::path cfg = repo_root / "powerdrome_settings.cfg";
    std::vector<std::pair<std::string, std::string>> entries;
    {
        std::ifstream f(cfg);
        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            entries.emplace_back(line.substr(0, eq), line.substr(eq + 1));
        }
    }
    std::error_code ec;
    std::string stored;
    fs::path rel = fs::relative(asset_path, repo_root, ec);
    if (!ec && !rel.empty() && rel.string().rfind("..", 0) != 0) {
        stored = rel.string();
    } else {
        stored = fs::weakly_canonical(asset_path, ec).string();
        if (stored.empty()) stored = asset_path.string();
    }
    bool updated = false;
    for (auto& kv : entries) {
        if (kv.first == "assetsPath") {
            kv.second = stored;
            updated = true;
            break;
        }
    }
    if (!updated) entries.emplace_back("assetsPath", stored);

    std::ofstream out(cfg);
    for (const auto& kv : entries) {
        out << kv.first << "=" << kv.second << "\n";
    }
}

fs::path detect_local_assets(const fs::path& repo_root) {
    std::error_code ec;
    const fs::path saved = read_saved_assets_path(repo_root);
    if (!saved.empty() && validate_asset_source(saved).first) return saved;

    const fs::path orig = repo_root / "OriginalAssets";
    if (fs::is_directory(orig, ec) && validate_asset_source(orig).first) return orig;

    for (const auto& ent : fs::directory_iterator(repo_root, ec)) {
        if (!ent.is_regular_file(ec)) continue;
        std::string ext = to_lower(ent.path().extension().string());
        if (ext == ".adf" || ext == ".lha" || ext == ".lzh") return ent.path();
    }
    return {};
}

fs::path find_built_game_exe(const fs::path& repo_root) {
#ifdef _WIN32
    const std::string name = "powerdrome.exe";
#else
    const std::string name = "powerdrome";
#endif
    std::error_code ec;
    const fs::path cands[] = {
        repo_root / name,
        repo_root / "build" / "Release" / name,
        repo_root / "build" / name,
    };
    for (const auto& c : cands) {
        if (fs::is_regular_file(c, ec)) return c;
    }
    return {};
}

fs::path stage_root_executable(const fs::path& repo_root) {
#ifdef _WIN32
    const std::string name = "powerdrome.exe";
#else
    const std::string name = "powerdrome";
#endif
    std::error_code ec;
    const fs::path root_exe = repo_root / name;
    const fs::path build_cands[] = {
        repo_root / "build" / "Release" / name,
        repo_root / "build" / name,
    };
    fs::path newest;
    fs::file_time_type newest_time{};
    for (const auto& c : build_cands) {
        if (fs::is_regular_file(c, ec)) {
            auto t = fs::last_write_time(c, ec);
            if (newest.empty() || t > newest_time) {
                newest = c;
                newest_time = t;
            }
        }
    }
    if (!newest.empty()) {
        bool need_copy = !fs::is_regular_file(root_exe, ec) ||
                         fs::file_size(newest, ec) != fs::file_size(root_exe, ec) ||
                         fs::last_write_time(newest, ec) > fs::last_write_time(root_exe, ec);
        if (need_copy) {
            fs::copy_file(newest, root_exe, fs::copy_options::overwrite_existing, ec);
#ifndef _WIN32
            if (!ec) ::chmod(root_exe.c_str(), 0755);
#endif
        }
        return fs::is_regular_file(root_exe, ec) ? root_exe : newest;
    }
    return fs::is_regular_file(root_exe, ec) ? root_exe : fs::path{};
}

std::string format_asset_display(const fs::path& repo_root, const fs::path& asset) {
    std::error_code ec;
    fs::path rel = fs::relative(asset, repo_root, ec);
    std::string s = (!ec && !rel.empty() && rel.string().rfind("..", 0) != 0)
                        ? rel.string()
                        : asset.filename().string();
    std::replace(s.begin(), s.end(), '\\', '/');
    if (fs::is_directory(asset, ec) && !s.empty() && s.back() != '/') s.push_back('/');
    return s;
}

struct PickerAsyncState {
    std::mutex mtx;
    std::string pending_path;
    std::atomic<bool> active{false};
};

struct LauncherState {
    fs::path repo_root;
    fs::path selected_asset;
    std::string asset_status = "No disk selected yet. See CHECKSUMS.md for verified releases.";
    ImVec4 asset_status_col = ImVec4(0.392f, 0.455f, 0.545f, 1.0f);

    std::mutex ui_mtx;
    bool busy = false;
    bool log_visible = false;
    bool scroll_log_bottom = false;
    float progress = 0.0f;
    std::string step_status = "Ready.";
    std::vector<std::string> log_lines;
    std::vector<DepStatus> deps;

    std::atomic<bool> cancel_flag{false};
    std::atomic<bool> worker_done{true};
    std::thread worker;
    PickerAsyncState picker;

    bool show_dep_modal = false;
    bool show_install_confirm = false;
    std::string install_confirm_msg;
    std::vector<std::string> install_cmd;
    bool show_info_popup = false;
    std::string info_popup_title;
    std::string info_popup_msg;

    void append_log(const std::string& line) {
        std::lock_guard<std::mutex> lk(ui_mtx);
        log_lines.push_back(line);
        if (log_lines.size() > 2500) log_lines.erase(log_lines.begin(), log_lines.begin() + 500);
        scroll_log_bottom = true;
    }

    void set_progress(float p, const std::string& msg) {
        std::lock_guard<std::mutex> lk(ui_mtx);
        progress = p;
        step_status = msg;
    }

    void finish_worker(float p, const std::string& msg) {
        {
            std::lock_guard<std::mutex> lk(ui_mtx);
            progress = p;
            step_status = msg;
            busy = false;
        }
        worker_done.store(true);
    }

    bool is_busy() {
        std::lock_guard<std::mutex> lk(ui_mtx);
        return busy;
    }

    void join_worker_if_done() {
        if (worker_done.load() && worker.joinable()) {
            worker.join();
        }
    }

    bool is_game_built(fs::path& out_exe, fs::path& out_assets) const {
        out_exe = find_built_game_exe(repo_root);
        out_assets = detect_local_assets(repo_root);
        return !out_exe.empty() && !out_assets.empty();
    }

    void select_asset(const fs::path& p) {
        auto [ok, desc] = validate_asset_source(p);
        if (!ok) {
            info_popup_title = "Invalid Powerdrome Asset";
            info_popup_msg = desc;
            show_info_popup = true;
            return;
        }
        selected_asset = p;
        std::error_code ec;
        if (fs::is_directory(p, ec)) {
            asset_status = "Selected folder: " + desc;
            asset_status_col = ImVec4(0.486f, 0.953f, 0.831f, 1.0f);
        } else {
            const std::string hex = sha256_file(p);
            const char* matched = nullptr;
            for (const auto& kh : kKnownSha256) {
                if (hex == kh.sha256) {
                    matched = kh.label;
                    break;
                }
            }
            if (matched) {
                asset_status = std::string("[OK] Verified (") + matched + ")  -  " + p.filename().string();
                asset_status_col = ImVec4(0.204f, 0.827f, 0.600f, 1.0f);
            } else {
                asset_status = "Selected: " + p.filename().string() + " (SHA-256: " + hex.substr(0, 16) + "... - unlisted release)";
                asset_status_col = ImVec4(0.984f, 0.749f, 0.141f, 1.0f);
            }
        }
    }

    void start_build_pipeline(const fs::path& source) {
        join_worker_if_done();
        {
            std::lock_guard<std::mutex> lk(ui_mtx);
            busy = true;
            log_visible = true;
            progress = 0.08f;
            step_status = "[1/3] Saving asset configuration & checking files...";
        }
        cancel_flag.store(false);
        worker_done.store(false);

        worker = std::thread([this, source]() {
            auto log_cb = [this](const std::string& l) { append_log(l); };
            std::error_code ec;
            fs::path resolved = source;

            // If user dropped a .zip archive, unpack locally into extracted/ first
            if (fs::is_regular_file(source, ec) && to_lower(source.extension().string()) == ".zip") {
                const fs::path dest = repo_root / "extracted" / source.stem();
                fs::create_directories(dest, ec);
                append_log("[Assets] Unpacking ZIP archive to " + dest.string() + "...");
#ifdef _WIN32
                const std::string ps = !find_in_path("pwsh").empty() ? "pwsh" : "powershell";
                int rc = run_process_logged(
                    {ps, "-NoProfile", "-Command",
                     "Expand-Archive -Force -Path '" + source.string() + "' -DestinationPath '" + dest.string() + "'"},
                    repo_root, cancel_flag, log_cb);
#else
                int rc = run_process_logged({"unzip", "-qo", source.string(), "-d", dest.string()},
                                            repo_root, cancel_flag, log_cb);
#endif
                if (rc != 0 || cancel_flag.load()) {
                    finish_worker(0.0f, "Failed to unpack ZIP archive - check Log.");
                    return;
                }
                resolved = dest;
                for (const auto& ent : fs::recursive_directory_iterator(dest, ec)) {
                    if (!ent.is_regular_file(ec)) continue;
                    std::string ext = to_lower(ent.path().extension().string());
                    if (ext == ".adf" || ext == ".lha" || ext == ".lzh") {
                        resolved = ent.path();
                        break;
                    }
                }
            }

            auto [ok, desc] = validate_asset_source(resolved);
            if (!ok) {
                finish_worker(0.0f, "Invalid asset: " + desc);
                return;
            }
            save_assets_path(repo_root, resolved);
            append_log("[Config] Saved assetsPath -> " + resolved.string());

#ifdef _WIN32
            // Stop any running game instance so MSVC linker doesn't hit LNK1104
            {
                std::atomic<bool> dummy{false};
                run_process_logged({"taskkill", "/F", "/IM", "powerdrome.exe"}, repo_root, dummy, [](const std::string&) {});
            }
#endif

            set_progress(0.32f, "[2/3] Configuring CMake (fetching SDL2 + stb if needed)...");
            std::vector<std::string> cfg_cmd = {"cmake", "-S", repo_root.string(), "-B", (repo_root / "build").string()};
#ifndef _WIN32
            cfg_cmd.push_back("-DCMAKE_BUILD_TYPE=Release");
#endif
            if (run_process_logged(cfg_cmd, repo_root, cancel_flag, log_cb) != 0 || cancel_flag.load()) {
                finish_worker(0.0f, "CMake configure failed - check Log.");
                return;
            }

            set_progress(0.65f, "[3/3] Compiling native powerdrome (C++20 / OpenGL 3.3 Release)...");
            const unsigned cores = std::max(2u, std::thread::hardware_concurrency());
            std::vector<std::string> bld_cmd = {
                "cmake", "--build", (repo_root / "build").string(),
                "--config", "Release", "--target", "powerdrome", "--parallel", std::to_string(cores)
            };
            if (run_process_logged(bld_cmd, repo_root, cancel_flag, log_cb) != 0 || cancel_flag.load()) {
                finish_worker(0.0f, "Native build failed - check Log.");
                return;
            }

            const fs::path exe = stage_root_executable(repo_root);
            if (exe.empty()) {
                finish_worker(0.0f, "Build finished but powerdrome executable was not found.");
                return;
            }
            {
                std::lock_guard<std::mutex> lk(ui_mtx);
                selected_asset.clear();
            }
            append_log("[Done] Built & staged in main folder: " + exe.string());
            launch_detached(exe, repo_root);
            finish_worker(1.0f, "Build complete! Launched " + exe.filename().string() + " - Press F10 for Settings.");
        });
    }

    void start_export_assets() {
        fs::path exe = find_built_game_exe(repo_root);
        fs::path assets = !selected_asset.empty() ? selected_asset : detect_local_assets(repo_root);
        if (exe.empty() || assets.empty()) {
            info_popup_title = "Export Editable PNGs & WAVs";
            info_popup_msg = "Build once from your Amiga disk first so powerdrome and your asset path are ready.";
            show_info_popup = true;
            return;
        }
        join_worker_if_done();
        {
            std::lock_guard<std::mutex> lk(ui_mtx);
            busy = true;
            log_visible = true;
            progress = 0.25f;
            step_status = "Exporting all Amiga artwork PNGs, BOB sprites, and SFX WAVs...";
        }
        cancel_flag.store(false);
        worker_done.store(false);
        const fs::path out_dir = repo_root / "exported_assets";

        worker = std::thread([this, exe, assets, out_dir]() {
            auto log_cb = [this](const std::string& l) { append_log(l); };
            int rc = run_process_logged(
                {exe.string(), "--assets", assets.string(), "--export-assets", out_dir.string()},
                repo_root, cancel_flag, log_cb);
            if (rc == 0) {
                open_folder_in_os(out_dir);
                finish_worker(1.0f, "Exported editable PNGs & WAVs to exported_assets/!");
            } else {
                finish_worker(0.0f, "Asset export failed - check Log.");
            }
        });
    }

    void start_install_deps(const std::vector<std::string>& cmd) {
        join_worker_if_done();
        {
            std::lock_guard<std::mutex> lk(ui_mtx);
            busy = true;
            log_visible = true;
            progress = 0.15f;
            step_status = "Installing missing dependencies...";
        }
        cancel_flag.store(false);
        worker_done.store(false);

        worker = std::thread([this, cmd]() {
            auto log_cb = [this](const std::string& l) { append_log(l); };
            const int rc = run_process_logged(cmd, repo_root, cancel_flag, log_cb);
            const auto refreshed = check_dependencies();
            {
                std::lock_guard<std::mutex> lk(ui_mtx);
                deps = refreshed;
            }
            if (rc == 0) {
                finish_worker(1.0f, "Dependencies installed. Ready to build!");
            } else {
                finish_worker(0.0f, "Dependency installer exited with errors - check Log or Download Links.");
            }
        });
    }
};

void apply_dark_navy_theme() {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 0.0f;
    st.ChildRounding = 10.0f;
    st.FrameRounding = 7.0f;
    st.PopupRounding = 8.0f;
    st.ScrollbarRounding = 6.0f;
    st.WindowPadding = ImVec2(0.0f, 0.0f);
    st.FramePadding = ImVec2(14.0f, 9.0f);
    st.ItemSpacing = ImVec2(10.0f, 8.0f);

    auto& c = st.Colors;
    c[ImGuiCol_WindowBg]      = ImVec4(0.043f, 0.067f, 0.125f, 1.0f); // #0b1120
    c[ImGuiCol_ChildBg]       = ImVec4(0.067f, 0.110f, 0.200f, 1.0f); // #111c33
    c[ImGuiCol_PopupBg]       = ImVec4(0.055f, 0.090f, 0.165f, 1.0f);
    c[ImGuiCol_Border]        = ImVec4(0.141f, 0.204f, 0.322f, 1.0f); // #243452
    c[ImGuiCol_Text]          = ImVec4(0.945f, 0.961f, 0.976f, 1.0f); // #f1f5f9
    c[ImGuiCol_TextDisabled]  = ImVec4(0.580f, 0.639f, 0.722f, 1.0f); // #94a3b8
    c[ImGuiCol_FrameBg]       = ImVec4(0.086f, 0.141f, 0.251f, 1.0f); // #162440
    c[ImGuiCol_Button]        = ImVec4(0.086f, 0.141f, 0.251f, 1.0f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.141f, 0.204f, 0.322f, 1.0f);
    c[ImGuiCol_ButtonActive]  = ImVec4(0.190f, 0.270f, 0.420f, 1.0f);
    c[ImGuiCol_PlotHistogram] = ImVec4(0.486f, 0.953f, 0.831f, 1.0f); // #7cf3d4 mint
    c[ImGuiCol_TitleBg]       = ImVec4(0.043f, 0.067f, 0.125f, 1.0f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.067f, 0.110f, 0.200f, 1.0f);
}

void draw_centered_text(float avail_w, const char* text, ImVec4 col, float scale = 1.0f) {
    ImGui::SetWindowFontScale(scale);
    const float tw = ImGui::CalcTextSize(text).x;
    const float pad = std::max(0.0f, (avail_w - tw) * 0.5f);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + pad);
    ImGui::TextColored(col, "%s", text);
    ImGui::SetWindowFontScale(1.0f);
}

} // namespace

int main(int argc, char** argv) {
    std::string screenshot_path;
    std::string initial_asset;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--screenshot" && i + 1 < argc) {
            screenshot_path = argv[++i];
        } else if (!a.empty() && a[0] != '-') {
            initial_asset = a;
        }
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    const std::string title = std::string("Powerdrome: Static Recomp v") + kVersion;
    Uint32 win_flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (!screenshot_path.empty()) win_flags |= SDL_WINDOW_HIDDEN;
    SDL_Window* win = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 900, 620, win_flags);
    if (!win) {
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowMinimumSize(win, 780, 540);
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);

    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    if (!ctx) {
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    SDL_GL_MakeCurrent(win, ctx);
    SDL_GL_SetSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    apply_dark_navy_theme();
    ImGui_ImplSDL2_InitForOpenGL(win, ctx);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    LauncherState st;
    st.repo_root = detect_repo_root(argc > 0 ? argv[0] : nullptr);
    stage_root_executable(st.repo_root);
    st.deps = check_dependencies();
    if (!initial_asset.empty()) {
        st.select_asset(fs::path(initial_asset));
    } else {
        // If local assets exist but exe isn't built yet, pre-select them automatically!
        fs::path tmp_exe, tmp_assets;
        if (!st.is_game_built(tmp_exe, tmp_assets) && !tmp_assets.empty()) {
            st.select_asset(tmp_assets);
        }
    }

    auto open_file_picker = [&]() {
        if (st.picker.active.exchange(true)) return;
        fs::path init_dir = st.repo_root;
        std::thread([&st, init_dir]() {
            std::string chosen = native_open_file_dialog(init_dir);
            if (!chosen.empty()) {
                std::lock_guard<std::mutex> lk(st.picker.mtx);
                st.picker.pending_path = std::move(chosen);
            }
            st.picker.active.store(false);
        }).detach();
    };
    auto open_folder_picker = [&]() {
        if (st.picker.active.exchange(true)) return;
        fs::path init_dir = st.repo_root;
        std::thread([&st, init_dir]() {
            std::string chosen = native_open_folder_dialog(init_dir);
            if (!chosen.empty()) {
                std::lock_guard<std::mutex> lk(st.picker.mtx);
                st.picker.pending_path = std::move(chosen);
            }
            st.picker.active.store(false);
        }).detach();
    };

    auto trigger_build_or_play = [&]() {
        if (st.is_busy()) return;
        fs::path exe, assets;
        const bool ready = st.is_game_built(exe, assets);
        if (st.selected_asset.empty() && ready) {
            st.append_log("Launching " + exe.string() + "...");
            launch_detached(exe, st.repo_root);
            st.set_progress(1.0f, "Launched " + exe.filename().string() + " - Press F10 in-game for Settings.");
            return;
        }
        if (st.selected_asset.empty()) {
            open_file_picker();
            return;
        }
        std::string missing;
        for (const auto& d : st.deps) {
            if (d.required && !d.ok) {
                if (!missing.empty()) missing += ", ";
                missing += d.name;
            }
        }
        if (!missing.empty()) {
            st.show_dep_modal = true;
            st.info_popup_title = "Missing Build Dependencies";
            st.info_popup_msg = "Required build tools are missing: " + missing +
                                ".\nUse 'Install Missing Dependencies' or open the Download Links below.";
            st.show_info_popup = true;
            return;
        }
        st.start_build_pipeline(st.selected_asset);
    };

    auto prepare_dep_install = [&]() {
        if (st.is_busy()) return;
#ifdef _WIN32
        if (find_in_path("winget").empty()) {
            st.show_dep_modal = true;
            return;
        }
        const std::string ps = !find_in_path("pwsh").empty() ? "pwsh" : "powershell";
        st.install_cmd = {ps, "-NoProfile", "-ExecutionPolicy", "Bypass",
                          "-File", (st.repo_root / "scripts" / "setup.ps1").string(),
                          "-InstallDepsOnly"};
        st.install_confirm_msg =
            "Run Windows winget installer to install any missing build tools\n"
            "(CMake, Git, Visual Studio C++ Build Tools)?";
#elif defined(__APPLE__)
        st.install_cmd = {"bash", (st.repo_root / "scripts" / "setup.sh").string(), "--install-deps-only"};
        st.install_confirm_msg =
            "Install missing macOS build tools using Xcode Command Line Tools / Homebrew (cmake, git)?";
#else
        st.install_cmd = {"bash", (st.repo_root / "scripts" / "setup.sh").string(), "--install-deps-only"};
        st.install_confirm_msg =
            "Install missing Linux build dependencies (cmake, git, g++, OpenGL & SDL2 dev libs)\n"
            "using your system package manager?";
#endif
        st.show_install_confirm = true;
    };

    bool running = true;
    int rendered_frames = 0;
    while (running) {
        st.join_worker_if_done();

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL2_ProcessEvent(&ev);
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_DROPFILE && ev.drop.file) {
                if (!st.is_busy()) st.select_asset(fs::path(ev.drop.file));
                SDL_free(ev.drop.file);
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                if (ev.key.keysym.scancode == SDL_SCANCODE_ESCAPE) {
                    if (st.show_dep_modal) st.show_dep_modal = false;
                    else running = false;
                } else if (ev.key.keysym.scancode == SDL_SCANCODE_F5 && !st.is_busy()) {
                    trigger_build_or_play();
                } else if (ev.key.keysym.scancode == SDL_SCANCODE_RETURN && !st.is_busy() && !st.show_dep_modal) {
                    fs::path exe, assets;
                    if ((st.is_game_built(exe, assets) && st.selected_asset.empty()) || !st.selected_asset.empty()) {
                        trigger_build_or_play();
                    } else {
                        open_file_picker();
                    }
                }
            }
        }

        // Consume any asynchronous file/folder picker selection
        {
            std::string chosen;
            {
                std::lock_guard<std::mutex> lk(st.picker.mtx);
                if (!st.picker.pending_path.empty()) {
                    chosen = std::move(st.picker.pending_path);
                    st.picker.pending_path.clear();
                }
            }
            if (!chosen.empty() && !st.is_busy()) {
                st.select_asset(fs::path(chosen));
            }
        }

        int win_w = 0, win_h = 0, draw_w = 0, draw_h = 0;
        SDL_GetWindowSize(win, &win_w, &win_h);
        SDL_GL_GetDrawableSize(win, &draw_w, &draw_h);
        glViewport(0, 0, draw_w, draw_h);
        glClearColor(0.043f, 0.067f, 0.125f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        // Snapshot thread-shared UI state
        bool busy = false;
        bool log_vis = false;
        bool scroll_log = false;
        float prog = 0.0f;
        std::string step_msg;
        std::vector<DepStatus> deps_copy;
        std::vector<std::string> log_copy;
        {
            std::lock_guard<std::mutex> lk(st.ui_mtx);
            busy = st.busy;
            log_vis = st.log_visible;
            scroll_log = st.scroll_log_bottom;
            st.scroll_log_bottom = false;
            prog = st.progress;
            step_msg = st.step_status;
            deps_copy = st.deps;
            if (log_vis) log_copy = st.log_lines;
        }

        fs::path built_exe, local_assets;
        const bool ready = st.is_game_built(built_exe, local_assets);
        const bool ready_idle = ready && st.selected_asset.empty();

        const ImVec4 col_mint(0.486f, 0.953f, 0.831f, 1.0f);
        const ImVec4 col_mint_hov(0.608f, 0.976f, 0.878f, 1.0f);
        const ImVec4 col_mint_txt(0.027f, 0.125f, 0.149f, 1.0f);
        const ImVec4 col_main(0.945f, 0.961f, 0.976f, 1.0f);
        const ImVec4 col_muted(0.580f, 0.639f, 0.722f, 1.0f);
        const ImVec4 col_dim(0.392f, 0.455f, 0.545f, 1.0f);
        const ImVec4 col_ok(0.204f, 0.827f, 0.600f, 1.0f);
        const ImVec4 col_warn(0.984f, 0.749f, 0.141f, 1.0f);
        const ImVec4 col_err(0.973f, 0.443f, 0.443f, 1.0f);

        const float w = static_cast<float>(win_w);
        const float h = static_cast<float>(win_h);
        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(w, h));
        ImGui::Begin("##main_launcher", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);

        const float pad_x = 32.0f;
        const float content_w = std::max(400.0f, w - pad_x * 2.0f);

        // Header Bar
        auto* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(ImVec2(pad_x, 22.0f), ImVec2(pad_x + 5.0f, 50.0f), IM_COL32(124, 243, 212, 255), 2.0f);
        ImGui::SetCursorPos(ImVec2(pad_x + 16.0f, 25.0f));
        ImGui::SetWindowFontScale(1.30f);
        ImGui::TextColored(col_main, "POWERDROME  /  AMIGA 1989");
        ImGui::SetWindowFontScale(1.0f);

        const std::string ver_badge = std::string("STATIC RECOMP  v") + kVersion;
        const float vbw = ImGui::CalcTextSize(ver_badge.c_str()).x;
        ImGui::SetCursorPos(ImVec2(w - pad_x - vbw, 29.0f));
        ImGui::TextColored(col_mint, "%s", ver_badge.c_str());

        const float footer_h = 44.0f;
        const float dep_h = 74.0f;
        const float log_h = log_vis ? 148.0f : 0.0f;
        const float top_y = 68.0f;
        const float card_h = std::max(240.0f, h - top_y - dep_h - log_h - footer_h - 24.0f);

        // Main Card
        ImGui::SetCursorPos(ImVec2(pad_x, top_y));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.0f, 22.0f));
        ImGui::BeginChild("##drop_card", ImVec2(content_w, card_h), true);
        const float inner_w = ImGui::GetContentRegionAvail().x;

        ImGui::Dummy(ImVec2(0.0f, std::max(2.0f, (card_h - 235.0f) * 0.25f)));
        if (ready_idle) {
            draw_centered_text(inner_w, "Powerdrome is Ready to Play", col_main, 1.45f);
            ImGui::Spacing();
            const std::string sub1 = "Local native build detected (" + built_exe.filename().string() +
                                     " is ready in the main folder).";
            draw_centered_text(inner_w, sub1.c_str(), col_muted);
            draw_centered_text(inner_w, "Click Play below, double-click it directly anytime, or drop/pick a disk to rebuild.", col_muted);
        } else {
            draw_centered_text(inner_w,
                               ready ? "Ready to Rebuild Powerdrome" : "Drop or choose your Amiga disk here",
                               col_main, 1.45f);
            ImGui::Spacing();
            draw_centered_text(inner_w, "Drag & drop or select your legally obtained Powerdrome .ADF, WHDLoad .LHA, .ZIP, or folder.", col_muted);
            draw_centered_text(inner_w, "Nothing copyrighted is bundled - everything compiles locally on your machine.", col_muted);
        }

        ImGui::Dummy(ImVec2(0.0f, 12.0f));

        // Primary Buttons Row
        {
            const float btn1_w = 240.0f;
            const float btn2_w = 175.0f;
            const float total_w = btn1_w + btn2_w + 12.0f;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (inner_w - total_w) * 0.5f));
            ImGui::BeginDisabled(busy);

            const bool primary_mint = ready_idle || st.selected_asset.empty();
            if (primary_mint) {
                ImGui::PushStyleColor(ImGuiCol_Button, col_mint);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, col_mint_hov);
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, col_mint);
                ImGui::PushStyleColor(ImGuiCol_Text, col_mint_txt);
            }
            const char* p_label = ready_idle ? "Play Powerdrome"
                                : (!st.selected_asset.empty() ? "Choose Different Disk..." : "Choose Amiga Disk / Archive");
            if (ImGui::Button(p_label, ImVec2(btn1_w, 40.0f))) {
                if (ready_idle) trigger_build_or_play();
                else open_file_picker();
            }
            if (primary_mint) ImGui::PopStyleColor(4);

            ImGui::SameLine(0.0f, 12.0f);
            if (ImGui::Button(ready_idle ? "Rebuild from Folder..." : "Choose Folder...", ImVec2(btn2_w, 40.0f))) {
                open_folder_picker();
            }
            ImGui::EndDisabled();
        }

        ImGui::Spacing();
        if (ready_idle) {
            const std::string ok_s = "[OK] Built & Ready  -  " + built_exe.filename().string() +
                                     "  +  " + format_asset_display(st.repo_root, local_assets);
            draw_centered_text(inner_w, ok_s.c_str(), col_ok);
        } else {
            draw_centered_text(inner_w, st.asset_status.c_str(), st.asset_status_col);
        }

        ImGui::Spacing();

        // Action Row (Rebuild/Build & Play / Export / Cancel)
        {
            const float b_w = 240.0f;
            const float e_w = 225.0f;
            const float c_w = busy ? 90.0f : 0.0f;
            const float total_w = b_w + e_w + (busy ? (c_w + 20.0f) : 10.0f);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (inner_w - total_w) * 0.5f));

            const bool can_secondary = !busy && (ready_idle || !st.selected_asset.empty());
            ImGui::BeginDisabled(!can_secondary);
            const bool sec_mint = !st.selected_asset.empty();
            if (sec_mint) {
                ImGui::PushStyleColor(ImGuiCol_Button, col_mint);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, col_mint_hov);
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, col_mint);
                ImGui::PushStyleColor(ImGuiCol_Text, col_mint_txt);
            } else if (!ready_idle) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.114f, 0.306f, 0.847f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.145f, 0.388f, 0.922f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.114f, 0.306f, 0.847f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_Text, col_main);
            }
            const char* s_label = ready_idle ? "Rebuild from Disk / Archive..."
                                : (ready ? "Rebuild & Play Powerdrome" : "Build & Play Powerdrome");
            if (ImGui::Button(s_label, ImVec2(b_w, 34.0f))) {
                if (ready_idle) open_file_picker();
                else trigger_build_or_play();
            }
            if (sec_mint || !ready_idle) ImGui::PopStyleColor(4);
            ImGui::EndDisabled();

            ImGui::SameLine(0.0f, 10.0f);
            ImGui::BeginDisabled(busy);
            if (ImGui::Button("Export Editable PNGs & WAVs", ImVec2(e_w, 34.0f))) {
                st.start_export_assets();
            }
            ImGui::EndDisabled();

            if (busy) {
                ImGui::SameLine(0.0f, 10.0f);
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.498f, 0.114f, 0.114f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.600f, 0.106f, 0.106f, 1.0f));
                if (ImGui::Button("Cancel", ImVec2(c_w, 34.0f))) {
                    st.cancel_flag.store(true);
                    st.append_log("[Cancel requested by user]");
                }
                ImGui::PopStyleColor(2);
            }
        }

        ImGui::Spacing();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 18.0f);
        ImGui::ProgressBar(prog, ImVec2(inner_w - 36.0f, 10.0f), "");
        draw_centered_text(inner_w, step_msg.c_str(), col_muted);

        ImGui::EndChild();
        ImGui::PopStyleVar();

        // Dependency Status Card
        const float dep_y = top_y + card_h + 10.0f;
        ImGui::SetCursorPos(ImVec2(pad_x, dep_y));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 10.0f));
        ImGui::BeginChild("##dep_card", ImVec2(content_w, dep_h), true);
        {
            ImGui::TextColored(col_dim, "BUILD DEPENDENCIES");
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 3.0f));
            const float btn_recheck_w = ImGui::CalcTextSize("Recheck").x + 16.0f;
            const float btn_inst_w    = ImGui::CalcTextSize("Install Missing Dependencies").x + 16.0f;
            const float btn_links_w   = ImGui::CalcTextSize("Download Links...").x + 16.0f;
            const float total_dep_btns = btn_recheck_w + btn_inst_w + btn_links_w + 16.0f;
            const float dep_right_x = std::max(180.0f, ImGui::GetWindowContentRegionMax().x - total_dep_btns);
            ImGui::SameLine(dep_right_x);
            ImGui::BeginDisabled(busy);
            if (ImGui::Button("Recheck")) {
                const auto refreshed = check_dependencies();
                std::lock_guard<std::mutex> lk(st.ui_mtx);
                st.deps = refreshed;
            }
            ImGui::SameLine(0.0f, 8.0f);
            ImGui::PushStyleColor(ImGuiCol_Text, col_warn);
            if (ImGui::Button("Install Missing Dependencies")) {
                prepare_dep_install();
            }
            ImGui::PopStyleColor();
            ImGui::SameLine(0.0f, 8.0f);
            ImGui::PushStyleColor(ImGuiCol_Text, col_mint);
            if (ImGui::Button("Download Links...")) {
                st.show_dep_modal = true;
            }
            ImGui::PopStyleColor();
            ImGui::EndDisabled();
            ImGui::PopStyleVar();

            ImGui::Spacing();
            for (std::size_t i = 0; i < deps_copy.size(); ++i) {
                if (i > 0) ImGui::SameLine(0.0f, 12.0f);
                const auto& d = deps_copy[i];
                const ImVec4 c = d.ok ? col_ok : (d.required ? col_err : col_warn);
                const char* tag = d.ok ? "[OK] " : (d.required ? "[X] " : "[o] ");
                ImGui::TextColored(c, "%s%s", tag, d.name.c_str());
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("%s", d.detail.c_str());
                }
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();

        // Optional Collapsible Log Panel
        if (log_vis) {
            const float log_y = dep_y + dep_h + 8.0f;
            ImGui::SetCursorPos(ImVec2(pad_x, log_y));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.024f, 0.039f, 0.078f, 1.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
            ImGui::BeginChild("##log_box", ImVec2(content_w, log_h - 8.0f), true, ImGuiWindowFlags_HorizontalScrollbar);
            for (const auto& line : log_copy) {
                ImGui::TextUnformatted(line.c_str());
            }
            if (scroll_log) ImGui::SetScrollHereY(1.0f);
            ImGui::EndChild();
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
        }

        // Footer Bar
        const float foot_y = h - footer_h + 8.0f;
        ImGui::SetCursorPos(ImVec2(pad_x, foot_y + 4.0f));
        ImGui::TextColored(col_dim, "%s",
            ready_idle ? "Enter  Play   |   F5  Play   |   Esc  Exit   |   GNU GPL v3.0"
                       : "Enter  Choose / Build   |   F5  Build & Play   |   Esc  Exit   |   GNU GPL v3.0");

        ImGui::SetCursorPos(ImVec2(w - pad_x - 245.0f, foot_y));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 4.0f));
        if (ImGui::Button("overrides/")) open_folder_in_os(st.repo_root / "overrides");
        ImGui::SameLine();
        if (ImGui::Button("shaders/"))   open_folder_in_os(st.repo_root / "shaders");
        ImGui::SameLine();
        if (ImGui::Button(log_vis ? "Hide Log" : "Log")) {
            std::lock_guard<std::mutex> lk(st.ui_mtx);
            st.log_visible = !st.log_visible;
        }
        ImGui::PopStyleVar();

        // Download Links Popup Window
        if (st.show_dep_modal) {
            ImGui::SetNextWindowSize(ImVec2(640.0f, 340.0f), ImGuiCond_Appearing);
            ImGui::SetNextWindowPos(ImVec2(w * 0.5f, h * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 14.0f));
            if (ImGui::Begin("Required & Optional Dependencies - Download Links", &st.show_dep_modal,
                             ImGuiWindowFlags_NoCollapse)) {
                ImGui::TextColored(col_muted, "SDL2, Dear ImGui, and stb are fetched automatically by CMake during build.");
                ImGui::Separator();
                ImGui::Spacing();
                for (const auto& dl_item : kDepLinks) {
                    ImGui::TextColored(col_main, "%s", dl_item.name);
                    ImGui::SameLine(260.0f);
                    ImGui::TextColored(col_dim, "%s", dl_item.desc);
                    ImGui::PushID(dl_item.name);
                    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 3.0f));
                    if (ImGui::Button(dl_item.url)) {
                        SDL_OpenURL(dl_item.url);
                    }
                    ImGui::PopStyleVar();
                    ImGui::PopID();
                    ImGui::Spacing();
                }
            }
            ImGui::End();
            ImGui::PopStyleVar();
        }

        // Install Confirmation Modal
        if (st.show_install_confirm) {
            ImGui::OpenPopup("Install Missing Dependencies?");
            st.show_install_confirm = false;
        }
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 14.0f));
        if (ImGui::BeginPopupModal("Install Missing Dependencies?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("%s", st.install_confirm_msg.c_str());
            ImGui::Spacing();
            if (ImGui::Button("Install Now", ImVec2(130.0f, 0.0f))) {
                st.start_install_deps(st.install_cmd);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(100.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (st.show_info_popup) {
            ImGui::OpenPopup("Launcher Notice");
            st.show_info_popup = false;
        }
        if (ImGui::BeginPopupModal("Launcher Notice", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextColored(col_mint, "%s", st.info_popup_title.c_str());
            ImGui::Spacing();
            ImGui::TextWrapped("%s", st.info_popup_msg.c_str());
            ImGui::Spacing();
            if (ImGui::Button("OK", ImVec2(100.0f, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();

        ImGui::End();

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(win);

        ++rendered_frames;
        if (!screenshot_path.empty() && rendered_frames >= 2) {
            std::vector<uint8_t> pixels(size_t(draw_w) * size_t(draw_h) * 4);
            glReadPixels(0, 0, draw_w, draw_h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            // Flip vertically for PNG
            std::vector<uint8_t> flipped(pixels.size());
            const size_t row_bytes = size_t(draw_w) * 4;
            for (int y = 0; y < draw_h; ++y) {
                std::memcpy(flipped.data() + size_t(y) * row_bytes,
                            pixels.data() + size_t(draw_h - 1 - y) * row_bytes, row_bytes);
            }
            stbi_write_png(screenshot_path.c_str(), draw_w, draw_h, 4, flipped.data(), int(row_bytes));
            running = false;
        }
    }

    st.cancel_flag.store(true);
    if (st.worker.joinable()) st.worker.join();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
