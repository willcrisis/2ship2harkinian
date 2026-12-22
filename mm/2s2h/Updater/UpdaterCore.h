#pragma once
// The updater without the game: finding a release, checking it and putting it in place. No game headers, so that
// tests/UpdaterCoreTest.cpp runs the same code on each system.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// This fork's version, the one in its release tags (modern-controls-vX.Y.Z). Goes up with each release.
#ifndef MODERN_CONTROLS_VERSION
#define MODERN_CONTROLS_VERSION "0.6.0"
#endif

namespace Updater {
namespace fs = std::filesystem;

enum class Platform { Windows, Linux, Mac };

struct Release {
    std::string version;
    std::string notes;
    std::string url;
    std::string sha256;
    uint64_t size = 0;
};

Platform ThisPlatform();

// The newest release of this fork that is newer than `current` and has a checked download for `platform`.
// `json` is GitHub's list of releases. Throws on anything that is not such a list.
std::optional<Release> FindUpdate(const std::string& json, const std::string& current, Platform platform);
bool IsNewer(const std::string& version, const std::string& than);

std::string Sha256(const fs::path& file); // lowercase hex, empty if it cannot be read

// The file the player starts: the .exe or the .appimage. Empty if this build is not one the updater can replace.
fs::path InstalledGame();

// Downloads with the system's curl, https only. `into` is an existing folder. Throws std::runtime_error with a message
// for the player.
std::string FetchReleases(const fs::path& into);
void Download(const Release& release, const fs::path& into, const std::string& name); // checked against its SHA-256

// Linux: the AppImage is swapped at once (the running game keeps the old file open); the old one becomes <name>.old.
void SwapAppImage(const fs::path& appImage, const fs::path& downloaded);

// Mac: the player drags the app over the old one, as in a first install.
void OpenDiskImage(const fs::path& file);

// Windows: files in use cannot be replaced, so the new game, unpacked in <game>/update/new, does it when the old one is
// gone: it is started with --finish-update <process id>. The files it replaces go to <game>/update/old.
void Unpack(const fs::path& updateFolder, const std::string& zipName);
void ReplaceFiles(const fs::path& from, const fs::path& game, const fs::path& backup); // all of them, or none
void StartFinishUpdate(const fs::path& updateFolder);
bool FinishUpdate(int argc, char** argv); // true: this process was only here to do that

} // namespace Updater
