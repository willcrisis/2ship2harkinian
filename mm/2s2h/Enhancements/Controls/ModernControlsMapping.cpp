#include "ModernControls.h"

#include <SDL2/SDL.h>
#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/libultraship.h>
#include <ship/controller/controldevice/controller/mapping/sdl/SDLAxisDirectionToButtonMapping.h>
#include <ship/controller/controldevice/controller/mapping/sdl/SDLButtonToButtonMapping.h>
#include <sstream>
#include <string>
#include <vector>
#include "2s2h/BenPort.h"

// The modern layout is written over port 1's gamepad mappings only (keyboard and mouse ones are left alone). The
// player's gamepad mapping ids are kept in CVars first; their details stay in the config because they are only
// unlisted (ClearButtonMappingId), never erased, so Restore can load them back by id.

#define CVAR_SAVED_MAP_PREFIX CVAR_MODERN_CONTROLS_SAVED ".Map."

static const CONTROLLERBUTTONS_T sManagedBits[] = {
    BTN_A,
    BTN_B,
    BTN_L,
    BTN_R,
    BTN_Z,
    BTN_START,
    BTN_CUP,
    BTN_CDOWN,
    BTN_CLEFT,
    BTN_CRIGHT,
    BTN_DUP,
    BTN_DDOWN,
    BTN_DLEFT,
    BTN_DRIGHT,
    BTN_CUSTOM_OCARINA_NOTE_D4,
    BTN_CUSTOM_OCARINA_NOTE_F4,
    BTN_CUSTOM_OCARINA_NOTE_A4,
    BTN_CUSTOM_OCARINA_NOTE_B4,
    BTN_CUSTOM_OCARINA_NOTE_D5,
    BTN_CUSTOM_OCARINA_PITCH_UP,
    BTN_CUSTOM_OCARINA_PITCH_DOWN,
    BTN_CUSTOM_READY_ITEM,
    BTN_CUSTOM_ITEM_ROW,
    BTN_CUSTOM_SWORD,
    BTN_CUSTOM_PREV_ITEM,
};

static std::shared_ptr<Ship::Controller> Port1() {
    return Ship::Context::GetRawInstance()->GetControlDeck()->GetControllerByPort(0);
}

static std::string SavedKey(CONTROLLERBUTTONS_T bit) {
    return CVAR_SAVED_MAP_PREFIX + std::to_string(bit);
}

static std::vector<std::string> GamepadMappingIds(const std::shared_ptr<Ship::ControllerButton>& button) {
    std::vector<std::string> ids;
    for (auto& [id, mapping] : button->GetAllButtonMappings()) {
        if (mapping->GetPhysicalDeviceType() == Ship::PhysicalDeviceType::SDLGamepad) {
            ids.push_back(id);
        }
    }
    return ids;
}

static void UnlistGamepadMappings(const std::shared_ptr<Ship::ControllerButton>& button) {
    for (auto& id : GamepadMappingIds(button)) {
        button->ClearButtonMappingId(id);
    }
}

void ModernControlsMapping_SaveCurrent() {
    auto port = Port1();
    for (CONTROLLERBUTTONS_T bit : sManagedBits) {
        std::string list;
        for (auto& id : GamepadMappingIds(port->GetButton(bit))) {
            list += id + ",";
        }
        CVarSetString(SavedKey(bit).c_str(), list.c_str());
    }
}

void ModernControlsMapping_Restore() {
    auto port = Port1();
    for (CONTROLLERBUTTONS_T bit : sManagedBits) {
        auto button = port->GetButton(bit);
        UnlistGamepadMappings(button);
        std::stringstream saved(CVarGetString(SavedKey(bit).c_str(), ""));
        std::string id;
        while (std::getline(saved, id, ',')) {
            if (!id.empty()) {
                button->LoadButtonMappingFromConfig(id);
            }
        }
        button->SaveButtonMappingIdsToConfig();
        CVarClear(SavedKey(bit).c_str());
    }
}

static bool IsNintendoPad() {
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (!SDL_IsGameController(i)) {
            continue;
        }
        switch (SDL_GameControllerTypeForIndex(i)) {
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
#if SDL_VERSION_ATLEAST(2, 24, 0)
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
#endif
                return true;
            default:
                return false; // the first gamepad decides
        }
    }
    return false;
}

void ModernControlsMapping_Apply() {
    if (!ModernControls_IsOn()) {
        return;
    }
    // SDL names face buttons by position (A = bottom), except on Nintendo pads while SDL's "use button labels" hint is
    // on (SDL2's default), where A is the button labelled A (right).
    bool nintendo = IsNintendoPad();
    bool labels = nintendo && SDL_GetHintBoolean(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, SDL_TRUE);
    int south = labels ? SDL_CONTROLLER_BUTTON_B : SDL_CONTROLLER_BUTTON_A;
    int east = labels ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_B;
    int west = labels ? SDL_CONTROLLER_BUTTON_Y : SDL_CONTROLLER_BUTTON_X;
    int north = labels ? SDL_CONTROLLER_BUTTON_X : SDL_CONTROLLER_BUTTON_Y;
    int confirm = nintendo ? east : south;
    int cancel = nintendo ? south : east;

    struct ButtonRow {
        CONTROLLERBUTTONS_T bit;
        int sdlButton;
    };
    const ButtonRow buttons[] = {
        { BTN_A, confirm },
        { BTN_B, cancel },
        { BTN_CUSTOM_SWORD, west },
        { BTN_CUSTOM_PREV_ITEM, north },
        { BTN_R, SDL_CONTROLLER_BUTTON_LEFTSHOULDER },
        { BTN_CUSTOM_ITEM_ROW, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
        { BTN_START, SDL_CONTROLLER_BUTTON_START },
        { BTN_DUP, SDL_CONTROLLER_BUTTON_DPAD_UP },
        { BTN_DDOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN },
        { BTN_DLEFT, SDL_CONTROLLER_BUTTON_DPAD_LEFT },
        { BTN_DRIGHT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
        // Ocarina notes, lowest to highest (the user's layout). A4 sits on the confirm button, as the remake's notes
        // use A: the bottom face on Xbox/PlayStation, the right face on Switch, where the bottom face is cancel and
        // N64 B would put the ocarina away.
        { BTN_CUSTOM_OCARINA_NOTE_D4, SDL_CONTROLLER_BUTTON_LEFTSHOULDER },
        { BTN_CUSTOM_OCARINA_NOTE_F4, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
        { BTN_CUSTOM_OCARINA_NOTE_A4, confirm },
        { BTN_CUSTOM_OCARINA_NOTE_B4, west },
        { BTN_CUSTOM_OCARINA_NOTE_D5, north },
    };
    const ButtonRow triggers[] = {
        { BTN_Z, SDL_CONTROLLER_AXIS_TRIGGERLEFT },
        { BTN_CUSTOM_READY_ITEM, SDL_CONTROLLER_AXIS_TRIGGERRIGHT },
        { BTN_CUSTOM_OCARINA_PITCH_DOWN, SDL_CONTROLLER_AXIS_TRIGGERLEFT },
        { BTN_CUSTOM_OCARINA_PITCH_UP, SDL_CONTROLLER_AXIS_TRIGGERRIGHT },
    };

    auto port = Port1();
    for (CONTROLLERBUTTONS_T bit : sManagedBits) { // the C buttons and N64 L end up unbound
        UnlistGamepadMappings(port->GetButton(bit));
    }
    for (auto& row : buttons) {
        auto mapping = std::make_shared<Ship::SDLButtonToButtonMapping>(0, row.bit, row.sdlButton);
        mapping->SaveToConfig();
        port->GetButton(row.bit)->AddButtonMapping(mapping);
    }
    for (auto& row : triggers) {
        auto mapping = std::make_shared<Ship::SDLAxisDirectionToButtonMapping>(0, row.bit, row.sdlButton,
                                                                               Ship::AxisDirection::POSITIVE);
        mapping->SaveToConfig();
        port->GetButton(row.bit)->AddButtonMapping(mapping);
    }
    for (CONTROLLERBUTTONS_T bit : sManagedBits) {
        port->GetButton(bit)->SaveButtonMappingIdsToConfig();
    }
}
