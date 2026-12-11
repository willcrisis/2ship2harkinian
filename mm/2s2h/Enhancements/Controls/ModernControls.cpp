#include "ModernControls.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/libultraship.h>
#include <string>
#include "2s2h/BenPort.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipInit.hpp"

#define CVAR CVarGetInteger(CVAR_MODERN_CONTROLS, 0)
#define CVAR_SAVED_DONE CVAR_MODERN_CONTROLS ".Saved.Done"

using namespace ModernControls;

static_assert(kBtnCustomReadyItem == BTN_CUSTOM_READY_ITEM);
static_assert(kBtnCustomItemRow == BTN_CUSTOM_ITEM_ROW);
static_assert(kBtnCustomSword == BTN_CUSTOM_SWORD);
static_assert(kBtnCustomPrevItem == BTN_CUSTOM_PREV_ITEM);
static_assert(kBtnCLeft == BTN_CLEFT && kBtnCUp == BTN_CUP && kBtnCDown == BTN_CDOWN && kBtnCRight == BTN_CRIGHT);
static_assert(kBtnB == BTN_B && kBtnA == BTN_A && kBtnZ == BTN_Z && kBtnR == BTN_R);
static_assert(kBtnDUp == BTN_DUP && kBtnDDown == BTN_DDOWN && kBtnDLeft == BTN_DLEFT && kBtnDRight == BTN_DRIGHT);

// The 2Ship options Modern Controls turns on, kept as the player had them and given back when it's turned off.
static const char* const sDependencies[] = {
    "gEnhancements.Dpad.DpadEquips",
    "gEnhancements.Camera.FreeLook.Enable",
    "gEnhancements.Camera.FirstPerson.RightStickEnabled",
    "gEnhancements.Playback.CustomizeOcarinaControls",
};

static std::string SavedName(const char* cvar) {
    return std::string(CVAR_MODERN_CONTROLS ".Saved.") + cvar;
}

// Idempotent: runs at start-up with the option already on, and on every change of it (ShipInit's update path), so
// the "Done" marker, not a remembered previous value, says whether the player's settings are saved.
static void ApplyOnOff(bool on) {
    bool saved = CVarGetInteger(CVAR_SAVED_DONE, 0);
    if (on && !saved) {
        for (const char* dep : sDependencies) {
            CVarSetInteger(SavedName(dep).c_str(), CVarGetInteger(dep, 0));
            CVarSetInteger(dep, 1);
        }
        ModernControlsMapping_SaveCurrent();
        ModernControlsMapping_Apply();
        CVarSetInteger(CVAR_SAVED_DONE, 1);
    } else if (!on && saved) {
        for (const char* dep : sDependencies) {
            CVarSetInteger(dep, CVarGetInteger(SavedName(dep).c_str(), 0));
            CVarClear(SavedName(dep).c_str());
        }
        ModernControlsMapping_Restore();
        CVarClear(CVAR_SAVED_DONE);
    } else {
        return;
    }
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    // The dependencies' own hooks are registered by their update paths; run them now.
    for (const char* dep : sDependencies) {
        ShipInit::Init(dep);
    }
}

extern "C" int ModernControls_IsOn(void) {
    return CVAR;
}

void RegisterModernControls() {
    ApplyOnOff(CVAR);
}

static RegisterShipInitFunc initFunc(RegisterModernControls, { CVAR_MODERN_CONTROLS });
