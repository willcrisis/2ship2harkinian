// c++ -std=c++20 -I mm/2s2h/Updater -I <nlohmann> mm/2s2h/Updater/UpdaterCore.cpp tests/UpdaterCoreTest.cpp
// With the argument "live" it also downloads this fork's newest release for this system.
// On Windows it doubles as the game: copied to 2ship.exe it goes through a whole update.
#include "UpdaterCore.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#ifdef _WIN32
#include <windows.h>
#endif

using namespace Updater;

static int sFailed = 0;
#define CHECK(x)                                               \
    do {                                                       \
        if (!(x)) {                                            \
            std::printf("FAILED line %d: %s\n", __LINE__, #x); \
            sFailed++;                                         \
        }                                                      \
    } while (0)

template <typename F> static bool Throws(F f) {
    try {
        f();
    } catch (const std::exception&) { return true; }
    return false;
}

static void Put(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

static std::string Get(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

static std::string Entry(const std::string& tag, const std::string& file, const std::string& digest = "",
                         const std::string& url = "", const char* draft = "false") {
    return "{\"tag_name\":\"" + tag + "\",\"draft\":" + draft + ",\"body\":\"notes " + tag +
           "\",\"assets\":[{\"name\":\"readme.txt\",\"digest\":null,\"size\":1,\"browser_download_url\":\"x\"},{"
           "\"name\":\"" +
           file + "\",\"size\":5,\"digest\":\"" + (digest.empty() ? "sha256:" + std::string(64, 'a') : digest) +
           "\",\"browser_download_url\":\"" +
           (url.empty() ? "https://github.com/willcrisis/2ship2harkinian/releases/download/" + tag + "/" + file : url) +
           "\"}]}";
}

static std::optional<Release> Find(const std::string& entries, Platform platform = Platform::Linux) {
    return FindUpdate("[" + entries + "]", "0.6.0", platform);
}

static void TestReleases() {
    CHECK(IsNewer("0.6.1", "0.6.0") && IsNewer("0.10.0", "0.9.9") && IsNewer("1.0.0", "0.99.0"));
    CHECK(!IsNewer("0.6.0", "0.6.0") && !IsNewer("0.5.9", "0.6.0"));
    CHECK(!IsNewer("0.7", "0.6.0") && !IsNewer("0.7.0-x", "0.6.0") && !IsNewer(" 0.7.0", "0.6.0") && !IsNewer("", ""));

    auto found =
        Find(Entry("modern-controls-v0.7.0", "a.appimage") + "," + Entry("modern-controls-v0.10.0", "b.appimage") +
             "," + Entry("modern-controls-v0.8.0", "c.appimage"));
    CHECK(found && found->version == "0.10.0" && found->notes == "notes modern-controls-v0.10.0" && found->size == 5);
    CHECK(!Find("") && !Find(Entry("modern-controls-v0.6.0", "a.appimage")) && !Find(Entry("5.2.0", "a.appimage")));
    CHECK(!Find(Entry("modern-controls-v0.7.0", "a.appimage", "", "", "true")));
    // Still being uploaded, or nothing to check it against
    CHECK(!Find(Entry("modern-controls-v0.7.0", "a-windows.zip")));
    CHECK(Find(Entry("modern-controls-v0.7.0", "a-windows.zip"), Platform::Windows).has_value());
    CHECK(Find(Entry("modern-controls-v0.7.0", "a.dmg"), Platform::Mac).has_value());
    CHECK(!Find(Entry("modern-controls-v0.7.0", "a.appimage", "sha256:abc")));
    // From anywhere else
    CHECK(!Find(Entry("modern-controls-v0.7.0", "a.appimage", "", "https://example.com/a.appimage")));
    CHECK(!Find(Entry("modern-controls-v0.7.0", "a.appimage", "",
                      "https://github.com/willcrisis/2ship2harkinian/releases/download/../../../x/a.appimage")));
    CHECK(!Find(Entry("modern-controls-v0.7.0", "a.appimage", "",
                      "https://github.com/willcrisis/2ship2harkinian/releases/download/a b.appimage")));
    CHECK(Throws([] { FindUpdate("<html>", "0.6.0", Platform::Linux); }));
    CHECK(Throws([] { FindUpdate("{\"message\":\"rate limit\"}", "0.6.0", Platform::Linux); }));
}

static void TestSha256(const fs::path& dir) {
    Put(dir / "s", "");
    CHECK(Sha256(dir / "s") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    Put(dir / "s", "abc");
    CHECK(Sha256(dir / "s") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    Put(dir / "s", "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
    CHECK(Sha256(dir / "s") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    Put(dir / "s", std::string(1000000, 'a'));
    CHECK(Sha256(dir / "s") == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    CHECK(Sha256(dir / "none").empty());
}

static void TestInstall(const fs::path& dir) {
    fs::path image = dir / "My Games" / "2ship.appimage";
    Put(image, "old");
    Put(image.parent_path() / "new", "new");
    SwapAppImage(image, image.parent_path() / "new");
    CHECK(Get(image) == "new" && Get(image.string() + ".old") == "old" && !fs::exists(image.parent_path() / "new"));
#ifndef _WIN32
    CHECK((fs::status(image).permissions() & fs::perms::owner_exec) != fs::perms::none);
#endif
    CHECK(Throws([&] { SwapAppImage(image, image.parent_path() / "missing"); }) && Get(image) == "new");

    fs::path game = dir / "game", from = dir / "from", backup = dir / "backup";
    Put(game / "2ship.exe", "old");
    Put(game / "2ship2harkinian.json", "settings");
    Put(game / "mm.o2r", "rom");
    Put(game / "Save" / "file1.sav", "save");
    Put(game / "mods" / "a.o2r", "mod");
    Put(from / "2ship.exe", "new");
    Put(from / "assets" / "xml" / "a.xml", "xml");
    Put(from / "mods" / "a.o2r", "not this");
    ReplaceFiles(from, game, backup);
    CHECK(Get(game / "2ship.exe") == "new" && Get(game / "assets" / "xml" / "a.xml") == "xml");
    CHECK(Get(game / "mods" / "a.o2r") == "mod" && Get(game / "Save" / "file1.sav") == "save");
    CHECK(Get(game / "2ship2harkinian.json") == "settings" && Get(game / "mm.o2r") == "rom");
    CHECK(Get(backup / "2ship.exe") == "old");

    // A file that cannot be put in place (a folder needs its name): everything goes back
    fs::remove_all(backup);
    Put(from / "2ship.exe", "newer");
    Put(from / "assets" / "xml" / "a.xml", "newer");
    Put(from / "readme.txt" / "x", "newer");
    Put(game / "readme.txt", "a file");
    CHECK(Throws([&] { ReplaceFiles(from, game, backup); }));
    CHECK(Get(game / "2ship.exe") == "new" && Get(game / "assets" / "xml" / "a.xml") == "xml" &&
          Get(game / "readme.txt") == "a file");
}

static void TestLive(const fs::path& dir) {
    std::string json = FetchReleases(dir);
    CHECK(!fs::exists(dir / "releases.json"));
    auto release = FindUpdate(json, "0.1.0", ThisPlatform());
    if (!release) {
        std::printf("no release for this system\n");
        sFailed++;
        return;
    }
    std::printf("newest: %s, %llu bytes\n", release->version.c_str(), (unsigned long long)release->size);
    Release bad = *release;
    bad.sha256[0] = bad.sha256[0] == '0' ? '1' : '0';
    CHECK(Throws([&] { Download(bad, dir, "download"); }) && !fs::exists(dir / "download"));
    bad.url += "x";
    CHECK(Throws([&] { Download(bad, dir, "download"); }));
    Download(*release, dir, "download");
    CHECK(fs::file_size(dir / "download") == release->size);
    if (ThisPlatform() == Platform::Windows) {
        fs::create_directories(dir / "update");
        fs::rename(dir / "download", dir / "update" / "2ship.zip");
        Unpack(dir / "update", "2ship.zip");
        CHECK(fs::exists(dir / "update" / "new" / "2ship.o2r") && fs::exists(dir / "update" / "new" / "assets"));
    }
}

int main(int argc, char** argv) {
    if (FinishUpdate(argc, argv)) {
        return 0;
    }
#ifdef _WIN32
    // As the game: a folder with "installed" means the new one has just been started
    if (argc == 1 && fs::exists("play-game")) {
        bool isNew = fs::exists("version-new");
        std::ofstream("ran.txt") << (isNew ? "new" : "old");
        if (!isNew) {
            HANDLE open = CreateFileA("2ship.o2r", GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            StartFinishUpdate(fs::absolute("update"));
            Sleep(3000); // still shutting down, with a file in use
            CloseHandle(open);
        }
        return 0;
    }
#endif
    fs::path dir = fs::temp_directory_path() / ("updater test " + std::to_string(std::rand() % 100000));
    fs::remove_all(dir);
    fs::create_directories(dir);
    TestReleases();
    TestSha256(dir);
    TestInstall(dir);
    if (argc > 1 && std::strcmp(argv[1], "live") == 0) {
        TestLive(dir);
    }
    fs::remove_all(dir);
    std::printf(sFailed ? "Updater: %d FAILED\n" : "Updater: all passed\n", sFailed);
    return sFailed != 0;
}
