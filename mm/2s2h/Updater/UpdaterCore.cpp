#include "UpdaterCore.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <nlohmann/json.hpp>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

#define RELEASES_API "https://api.github.com/repos/willcrisis/2ship2harkinian/releases?per_page=20"
#define DOWNLOADS "https://github.com/willcrisis/2ship2harkinian/releases/download/"
#define TAG_PREFIX "modern-controls-v"

namespace Updater {

Platform ThisPlatform() {
#if defined(_WIN32)
    return Platform::Windows;
#elif defined(__APPLE__)
    return Platform::Mac;
#else
    return Platform::Linux;
#endif
}

// ---- Which release ----

static bool ParseVersion(const std::string& text, std::array<int, 3>& out) {
    int end = 0;
    return text.size() < 20 && text.find_first_not_of("0123456789.") == std::string::npos &&
           std::sscanf(text.c_str(), "%d.%d.%d%n", &out[0], &out[1], &out[2], &end) == 3 && end == (int)text.size();
}

bool IsNewer(const std::string& version, const std::string& than) {
    std::array<int, 3> a, b;
    return ParseVersion(version, a) && ParseVersion(than, b) && a > b;
}

static bool StartsWith(const std::string& text, const std::string& start) {
    return text.compare(0, start.size(), start) == 0;
}

static bool EndsWith(const std::string& text, const std::string& end) {
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

// The address goes on curl's command line
static bool GoodDownload(const std::string& url) {
    return StartsWith(url, DOWNLOADS) && url.find("..") == std::string::npos &&
           url.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:/._-") ==
               std::string::npos;
}

static std::string Text(const nlohmann::json& object, const char* key) { // GitHub sends null for what is not there
    auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>() : "";
}

std::optional<Release> FindUpdate(const std::string& json, const std::string& current, Platform platform) {
    const char* suffix = platform == Platform::Windows ? "windows.zip"
                         : platform == Platform::Mac   ? ".dmg"
                                                       : ".appimage";
    std::optional<Release> best;
    auto releases = nlohmann::json::parse(json);
    if (!releases.is_array()) {
        throw std::runtime_error("GitHub did not send a list of releases");
    }
    for (auto& release : releases) {
        std::string tag = Text(release, "tag_name");
        if (!StartsWith(tag, TAG_PREFIX) || release.value("draft", false)) {
            continue;
        }
        std::string version = tag.substr(std::strlen(TAG_PREFIX));
        if (!IsNewer(version, best ? best->version : current)) {
            continue;
        }
        for (auto& asset : release.at("assets")) {
            std::string url = Text(asset, "browser_download_url");
            std::string digest = Text(asset, "digest");
            if (EndsWith(Text(asset, "name"), suffix) && GoodDownload(url) && StartsWith(digest, "sha256:") &&
                digest.size() == 7 + 64) {
                best =
                    Release{ version, Text(release, "body"), url, digest.substr(7), asset.at("size").get<uint64_t>() };
                break;
            }
        }
    }
    return best;
}

// ---- SHA-256 (FIPS 180-4) ----

static uint32_t Rotate(uint32_t x, int n) {
    return (x >> n) | (x << (32 - n));
}

static void Sha256Block(uint32_t h[8], const uint8_t* p) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    };
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t a = w[i - 15], b = w[i - 2];
        w[i] = w[i - 16] + (Rotate(a, 7) ^ Rotate(a, 18) ^ (a >> 3)) + w[i - 7] +
               (Rotate(b, 17) ^ Rotate(b, 19) ^ (b >> 10));
    }
    uint32_t s[8];
    std::copy(h, h + 8, s);
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = s[7] + (Rotate(s[4], 6) ^ Rotate(s[4], 11) ^ Rotate(s[4], 25)) +
                      ((s[4] & s[5]) ^ (~s[4] & s[6])) + k[i] + w[i];
        uint32_t t2 =
            (Rotate(s[0], 2) ^ Rotate(s[0], 13) ^ Rotate(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        std::copy_backward(s, s + 7, s + 8);
        s[4] += t1;
        s[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) {
        h[i] += s[i];
    }
}

std::string Sha256(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return "";
    }
    uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    uint64_t total = 0;
    uint8_t block[128] = {};
    size_t got;
    while (in.read((char*)block, 64), got = (size_t)in.gcount(), got == 64) {
        Sha256Block(h, block);
        total += 64;
    }
    if (in.bad()) {
        return "";
    }
    total += got;
    std::fill(block + got, block + 128, (uint8_t)0);
    block[got] = 0x80;
    size_t length = got < 56 ? 64 : 128;
    for (int i = 0; i < 8; i++) {
        block[length - 1 - i] = (uint8_t)((total * 8) >> (8 * i));
    }
    Sha256Block(h, block);
    if (length == 128) {
        Sha256Block(h, block + 64);
    }
    char hex[65];
    for (int i = 0; i < 8; i++) {
        std::snprintf(hex + i * 8, 9, "%08x", (unsigned)h[i]);
    }
    return hex;
}

// ---- Running curl and tar ----

fs::path InstalledGame() {
#ifdef _WIN32
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), (DWORD)path.size()));
    return path;
#elif defined(__linux__)
    const char* path = std::getenv("APPIMAGE"); // set by the AppImage itself; a build run from its folder has none
    return path != nullptr ? path : "";
#else
    return "";
#endif
}

#ifdef _WIN32
// `arguments` must not hold quotes or end in a backslash; they are this file's own, and folders go in `folder`.
static HANDLE Start(const fs::path& program, const std::vector<std::wstring>& arguments, const fs::path& folder) {
    std::wstring line = L"\"" + program.wstring() + L"\"";
    for (auto& argument : arguments) {
        line += L" \"" + argument + L"\"";
    }
    STARTUPINFOW startup = { sizeof(startup) };
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                        folder.c_str(), &startup, &process)) {
        return nullptr;
    }
    CloseHandle(process.hThread);
    return process.hProcess;
}
#endif

// The system's own program, run in `folder` and waited for. Its exit code, or -1 if it is not there.
static int Run(const std::string& program, const std::vector<std::string>& arguments, const fs::path& folder) {
#ifdef _WIN32
    wchar_t system[MAX_PATH];
    if (GetSystemDirectoryW(system, MAX_PATH) == 0) {
        return -1;
    }
    std::vector<std::wstring> wide;
    for (auto& argument : arguments) {
        wide.emplace_back(argument.begin(), argument.end()); // plain ASCII, see Start
    }
    HANDLE process = Start(fs::path(system) / (program + ".exe"), wide, folder);
    if (process == nullptr) {
        return -1;
    }
    DWORD code = 1;
    WaitForSingleObject(process, INFINITE);
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    return (int)code;
#else
    // Everything is allocated before fork(): other threads may hold the allocator's lock at that moment.
    std::vector<char*> argv = { (char*)program.c_str() };
    for (auto& argument : arguments) {
        argv.push_back((char*)argument.c_str());
    }
    argv.push_back(nullptr);
    std::vector<char*> env; // the system's programs must not load the AppImage's libraries
    for (char** e = environ; *e != nullptr; e++) {
        if (std::strncmp(*e, "LD_LIBRARY_PATH=", 16) != 0 && std::strncmp(*e, "LD_PRELOAD=", 11) != 0) {
            env.push_back(*e);
        }
    }
    env.push_back(nullptr);
    std::vector<std::string> places = { "/usr/bin/" + program, "/bin/" + program, "/usr/local/bin/" + program,
                                        "/run/current-system/sw/bin/" + program };
    std::string where = folder.string();
    pid_t child = fork();
    if (child == 0) {
        int null = open("/dev/null", O_RDWR);
        dup2(null, 0);
        dup2(null, 1);
        dup2(null, 2);
        if (chdir(where.c_str()) == 0) {
            for (auto& place : places) {
                execve(place.c_str(), argv.data(), env.data());
            }
        }
        _exit(127);
    }
    int status = 0;
    while (child > 0 && waitpid(child, &status, 0) < 0 && errno == EINTR) {}
    return child > 0 && WIFEXITED(status) && WEXITSTATUS(status) != 127 ? WEXITSTATUS(status) : -1;
#endif
}

static void Curl(const std::string& url, const fs::path& into, const std::string& name, const char* seconds,
                 uint64_t limit) {
    int code = Run("curl",
                   { "-q", "-fsSL", "--proto", "=https", "--proto-redir", "=https", "--connect-timeout", "15",
                     "--speed-limit", "1", "--speed-time", "30", "--max-time", seconds, "--max-filesize",
                     std::to_string(limit), "-o", name, url },
                   into);
    if (code == -1) {
        throw std::runtime_error("curl was not found on this system");
    } else if (code == 6 || code == 7 || code == 28) {
        throw std::runtime_error("could not reach GitHub");
    } else if (code == 23) {
        throw std::runtime_error("could not write to the game's folder");
    } else if (code != 0) {
        throw std::runtime_error("the download failed (curl error " + std::to_string(code) + ")");
    }
}

std::string FetchReleases(const fs::path& into) {
    Curl(RELEASES_API, into, "releases.json", "30", 8 << 20);
    std::ifstream in(into / "releases.json", std::ios::binary);
    std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    std::error_code ignored;
    fs::remove(into / "releases.json", ignored);
    return json;
}

void Download(const Release& release, const fs::path& into, const std::string& name) {
    std::error_code ignored;
    fs::remove(into / name, ignored);
    Curl(release.url, into, name, "3600", release.size);
    if (Sha256(into / name) != release.sha256) {
        fs::remove(into / name, ignored);
        throw std::runtime_error("the download is damaged, please try again");
    }
}

// ---- Putting it in place ----

void OpenDiskImage(const fs::path& file) {
    Run("open", { file.filename().string() }, file.parent_path());
}

void SwapAppImage(const fs::path& appImage, const fs::path& downloaded) {
    fs::path old = appImage;
    old += ".old";
    fs::permissions(downloaded, fs::status(appImage).permissions() | fs::perms::owner_exec);
    fs::rename(appImage, old);
    std::error_code error;
    fs::rename(downloaded, appImage, error);
    if (error) {
        fs::rename(old, appImage);
        throw std::runtime_error("could not replace the game: " + error.message());
    }
}

void ReplaceFiles(const fs::path& from, const fs::path& game, const fs::path& backup) {
    struct Done {
        fs::path target, old;
    };
    std::vector<Done> done;
    try {
        for (auto& entry : fs::recursive_directory_iterator(from)) {
            fs::path name = entry.path().lexically_relative(from);
            if (!entry.is_regular_file() || *name.begin() == "mods") { // the player's
                continue;
            }
            Done file = { game / name, {} };
            fs::create_directories(file.target.parent_path());
            if (fs::exists(file.target)) {
                fs::create_directories((backup / name).parent_path());
                fs::rename(file.target, backup / name);
                file.old = backup / name;
            }
            done.push_back(file);
            fs::copy_file(entry.path(), file.target);
        }
    } catch (const std::exception&) {
        for (auto file = done.rbegin(); file != done.rend(); file++) {
            std::error_code ignored;
            fs::remove(file->target, ignored);
            if (!file->old.empty()) {
                fs::rename(file->old, file->target, ignored);
            }
        }
        throw;
    }
}

void Unpack(const fs::path& updateFolder, const std::string& zipName) {
    fs::remove_all(updateFolder / "new");
    fs::create_directories(updateFolder / "new");
    if (Run("tar", { "-xf", zipName, "-C", "new" }, updateFolder) != 0 ||
        !fs::exists(updateFolder / "new" / "2ship.exe")) {
        throw std::runtime_error("could not unpack the download");
    }
    std::error_code ignored;
    fs::remove(updateFolder / zipName, ignored);
}

#ifdef _WIN32
void StartFinishUpdate(const fs::path& updateFolder) {
    HANDLE process = Start(updateFolder / "new" / "2ship.exe",
                           { L"--finish-update", std::to_wstring(GetCurrentProcessId()) }, updateFolder.parent_path());
    if (process != nullptr) {
        CloseHandle(process);
    }
}

bool FinishUpdate(int argc, char** argv) {
    if (argc != 3 || std::strcmp(argv[1], "--finish-update") != 0) {
        return false;
    }
    fs::path from = InstalledGame().parent_path();
    fs::path update = from.parent_path();
    if (from.filename() != "new" || update.filename() != "update") {
        return true;
    }
    fs::path game = update.parent_path();
    std::string error;
    HANDLE old = OpenProcess(SYNCHRONIZE, FALSE, std::strtoul(argv[2], nullptr, 10)); // null: it is gone already
    if (old != nullptr && WaitForSingleObject(old, 60000) != WAIT_OBJECT_0) {
        error = "the game is still running";
    }
    if (error.empty()) {
        try {
            fs::remove_all(update / "old");
            ReplaceFiles(from, game, update / "old");
        } catch (const std::exception& e) { error = e.what(); }
    }
    if (!error.empty()) {
        MessageBoxA(nullptr, ("The update was not installed, and your game is as it was.\n\n" + error).c_str(),
                    "2 Ship 2 Harkinian", MB_OK | MB_ICONWARNING);
    }
    HANDLE process = Start(game / "2ship.exe", {}, game);
    if (process != nullptr) {
        CloseHandle(process);
    }
    return true;
}
#else
void StartFinishUpdate(const fs::path&) {
}

bool FinishUpdate(int, char**) {
    return false;
}
#endif

} // namespace Updater
