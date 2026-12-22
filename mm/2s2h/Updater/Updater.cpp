#include "Updater.h"
#include "UpdaterCore.h"

#include <atomic>
#include <mutex>
#include <thread>
#include <SDL2/SDL.h>
#include <imgui.h>
#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/libultraship.h>
#include <spdlog/spdlog.h>
#include "2s2h/BenGui/BenGui.hpp"
#include "2s2h/BenGui/Notification.h"
#include "2s2h/BenGui/UIWidgets.hpp"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipInit.hpp"
#ifndef _WIN32
#include <unistd.h>
#endif

#define CVAR_CHECK "gModernControls.CheckForUpdates"
#define RELEASES_PAGE "https://github.com/willcrisis/2ship2harkinian/releases"
#define RESTART_POPUP "Restart to update?"

namespace Updater {

enum class Step { Idle, Checking, UpToDate, Found, Downloading, Ready, Failed };

// Shared with the worker thread, which may outlive the game's own objects at exit: never destroyed.
struct Shared {
    std::mutex lock;
    Step step = Step::Idle;
    std::optional<Release> release;
    std::string error;
    fs::path file; // what is being downloaded
    bool tell = false;
};
static Shared& sShared = *new Shared;
static bool sRestart = false; // main thread only

static void Set(Step step, const std::string& error = "") {
    std::lock_guard<std::mutex> guard(sShared.lock);
    sShared.step = step;
    sShared.error = error;
}

static void Check(bool atStart) {
    Set(Step::Checking);
    fs::path data = fs::absolute(Ship::Context::GetAppDirectoryPath());
    std::thread([atStart, data] {
        try {
            auto release = FindUpdate(FetchReleases(data), MODERN_CONTROLS_VERSION, ThisPlatform());
            std::lock_guard<std::mutex> guard(sShared.lock);
            sShared.release = release;
            sShared.step = release ? Step::Found : Step::UpToDate;
            sShared.tell = release && atStart;
        } catch (const std::exception& e) {
            Set(atStart ? Step::Idle : Step::Failed, e.what()); // offline is no news at start
        }
    }).detach();
}

static bool CanInstall() {
    static bool can = ThisPlatform() == Platform::Mac || !InstalledGame().empty();
    return can;
}

static void Install(const Release& release) {
    fs::path folder = InstalledGame().parent_path();
    std::string name = "2ship-update.download";
    if (ThisPlatform() == Platform::Windows) {
        folder /= "update";
    } else if (ThisPlatform() == Platform::Mac) {
        const char* home = std::getenv("HOME");
        folder = fs::path(home != nullptr ? home : ".") / "Downloads";
        name = "2ship-modern-controls-v" + release.version + ".dmg";
    }
    {
        std::lock_guard<std::mutex> guard(sShared.lock);
        sShared.step = Step::Downloading;
        sShared.file = folder / name;
    }
    std::thread([release, folder, name] {
        try {
            fs::create_directories(folder);
            Download(release, folder, name);
            if (ThisPlatform() == Platform::Windows) {
                Unpack(folder, name);
            } else if (ThisPlatform() == Platform::Linux) {
                SwapAppImage(InstalledGame(), folder / name);
            }
            Set(Step::Ready);
        } catch (const std::exception& e) { Set(Step::Failed, e.what()); }
    }).detach();
}

static void Quit() {
    auto window = Ship::Context::GetRawInstance()->GetWindow();
    if (ThisPlatform() == Platform::Mac) {
        std::lock_guard<std::mutex> guard(sShared.lock);
        OpenDiskImage(sShared.file);
    } else {
        sRestart = true;
    }
    window->GetGui()->GetMenu()->Hide();
    window->Close();
}

// "Later" comes first: a controller starts there, so pressing on does not restart the game
static void AskToRestart() {
    if (ThisPlatform() == Platform::Mac) {
        BenGui::RegisterPopup(RESTART_POPUP,
                              "The update is in your Downloads folder. The game will close and open it:\n"
                              "drag the app over the old one, then start the game again.\n\n"
                              "Anything since your last save is lost, so save first.",
                              "Later", "Close and open", nullptr, Quit);
    } else {
        BenGui::RegisterPopup(RESTART_POPUP,
                              "The game will close and start again with the new version.\n\n"
                              "Anything since your last save is lost, so save first.",
                              "Later", "Restart", nullptr, Quit);
    }
}

void DrawMenu() {
    Step step;
    std::optional<Release> release;
    std::string error;
    fs::path file;
    {
        std::lock_guard<std::mutex> guard(sShared.lock);
        step = sShared.step;
        release = sShared.release;
        error = sShared.error;
        file = sShared.file;
    }
    auto color = THEME_COLOR;
    auto button = UIWidgets::ButtonOptions().Color(color);
    bool busy = step == Step::Checking || step == Step::Downloading;

    ImGui::SeparatorText("Modern Controls " MODERN_CONTROLS_VERSION);
    if (step == Step::Failed) {
        ImGui::TextWrapped("The update did not work: %s.", error.c_str());
    } else if (step == Step::UpToDate) {
        ImGui::TextWrapped("You have the newest version.");
    } else if (step == Step::Ready) {
        ImGui::TextWrapped("Version %s is ready.", release->version.c_str());
    } else if (release) {
        ImGui::TextWrapped("Version %s is available.", release->version.c_str());
    }

    // One button, so that a controller keeps its place on it
    const char* label = "Check for updates";
    if (step == Step::Checking) {
        label = "Checking...";
    } else if (step == Step::Downloading) {
        std::error_code none;
        auto size = fs::file_size(file, none);
        static char progress[40];
        snprintf(progress, sizeof(progress), "Downloading... %d%%",
                 none || release->size == 0 ? 0 : (int)std::min<uint64_t>(size * 100 / release->size, 100));
        label = progress;
    } else if (step == Step::Ready) {
        label = ThisPlatform() == Platform::Mac ? "Close and open the download" : "Restart to update";
    } else if (release) {
        label = CanInstall() ? "Download and install" : "Open the download page";
    }
    if (UIWidgets::Button((std::string(label) + "###update").c_str(), button) && !busy) {
        if (step == Step::Ready) {
            AskToRestart();
        } else if (!release) {
            Check(false);
        } else if (CanInstall()) {
            Install(*release);
        } else {
            SDL_OpenURL(RELEASES_PAGE);
        }
    }
    UIWidgets::CVarCheckbox("Check for updates at start", CVAR_CHECK,
                            UIWidgets::CheckboxOptions().Color(color).DefaultValue(true).Tooltip(
                                "Asks GitHub for a newer version of Modern Controls when the game starts. "
                                "Nothing is installed until you choose to."));
    if (release && !release->notes.empty()) {
        ImGui::BeginChild("update notes", ImVec2(0, ImGui::GetMainViewport()->WorkSize.y / 4), ImGuiChildFlags_Borders);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(release->notes.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndChild();
    }
}

static void OnFrame() {
    static bool sStarted = false;
    if (!sStarted) {
        sStarted = true;
        if (CVarGetInteger(CVAR_CHECK, 1)) {
            Check(true);
        }
    }
    static Step sLast = Step::Idle;
    std::string version;
    Step step;
    {
        std::lock_guard<std::mutex> guard(sShared.lock);
        step = sShared.step;
        if (sShared.tell) {
            sShared.tell = false;
            version = sShared.release->version;
        }
    }
    if (!version.empty()) {
        Notification::Emit({ .prefix = "Modern Controls " + version,
                             .message = "is available. See Settings > General in the menu.",
                             .mute = true });
    }
    if (step == Step::Ready && sLast != Step::Ready) {
        Notification::Emit({ .prefix = "The update is ready.",
                             .message = "To use it, see Settings > General in the menu.",
                             .mute = true });
    }
    sLast = step;
}

static void RegisterUpdater() {
    COND_HOOK(OnGameStateMainStart, true, OnFrame);
}

static RegisterShipInitFunc initFunc(RegisterUpdater);

} // namespace Updater

int Updater_HandleArgs(int argc, char** argv) {
    return Updater::FinishUpdate(argc, argv);
}

void Updater_AfterExit(char** argv) {
    if (!Updater::sRestart) {
        return;
    }
#ifdef _WIN32
    Updater::StartFinishUpdate(Updater::InstalledGame().parent_path() / "update");
#else
    execv(Updater::InstalledGame().c_str(), argv); // the same process and folder, so a launcher keeps track of it
#endif
}
