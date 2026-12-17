#include "ModernControls.h"

#include <SDL2/SDL.h>
#include <libultraship/bridge/consolevariablebridge.h>
#include <string>

// Which button icons to show: those of the first connected gamepad's family. The icons are textures in 2ship.o2r
// (mm/assets/custom/textures/modern_controls, drawn by tools/make_modern_controls_icons.py), named by resource path.

using ModernControls::Glyph;

// The player's choice under "Controller Type" (0 Auto, then Xbox, PlayStation, Switch), for a pad that reports
// itself as another kind than its face buttons say.
#define CVAR_CONTROLLER_TYPE "gModernControls.ControllerType"

static int DetectedFamily(void);

extern "C" int ModernControls_ConnectedFamily(void) {
    int detected = DetectedFamily();
    int chosen = CVarGetInteger(CVAR_CONTROLLER_TYPE, 0);
    return (detected < 0 || chosen <= 0) ? detected : chosen - 1;
}

static int DetectedFamily(void) {
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (!SDL_IsGameController(i)) {
            continue;
        }
        switch (SDL_GameControllerTypeForIndex(i)) { // the first gamepad decides
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
#if SDL_VERSION_ATLEAST(2, 24, 0)
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
            case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
#endif
                return MODERN_FAMILY_SWITCH;
            case SDL_CONTROLLER_TYPE_PS3:
            case SDL_CONTROLLER_TYPE_PS4:
            case SDL_CONTROLLER_TYPE_PS5:
                return MODERN_FAMILY_PLAYSTATION;
            default:
                return MODERN_FAMILY_XBOX;
        }
    }
    return -1;
}

extern "C" int ModernControls_Family(void) {
    int family = ModernControls_ConnectedFamily();
    return family >= 0 ? family : MODERN_FAMILY_XBOX;
}

static bool Nintendo() {
    return ModernControls_Family() == MODERN_FAMILY_SWITCH;
}

extern "C" const char* ModernControls_GlyphTexture(int glyph) {
    static const char* const sFamilies[] = { "xbox", "ps", "switch" };
    static const char* const sNames[] = { nullptr, "south", "east", "west", "north", "lb", "rb", "lt", "rt", "dright",
                                          "dup", "dleft", "ddown" };
    static std::string sPaths[3][13];
    if (glyph <= (int)Glyph::None || glyph > (int)Glyph::DDown) {
        return nullptr;
    }
    int family = ModernControls_Family();
    std::string& path = sPaths[family][glyph];
    if (path.empty()) {
        path = std::string("__OTR__textures/modern_controls/") + sFamilies[family] + "_" + sNames[glyph];
    }
    return path.c_str();
}

// Each family's own face-button colours; shoulders and the D-pad in light grey.
extern "C" void ModernControls_GlyphColor(int glyph, u8* r, u8* g, u8* b) {
    static const u8 sFace[3][4][3] = {
        { { 96, 200, 80 }, { 230, 70, 60 }, { 70, 130, 240 }, { 240, 200, 40 } },    // Xbox: A B X Y
        { { 120, 150, 240 }, { 240, 80, 90 }, { 230, 120, 200 }, { 60, 200, 160 } }, // PlayStation: × ○ □ △
        { { 220, 220, 220 }, { 220, 220, 220 }, { 220, 220, 220 }, { 220, 220, 220 } },
    };
    u8 grey = 210;
    *r = *g = *b = grey;
    if (glyph >= (int)Glyph::South && glyph <= (int)Glyph::North) {
        const u8* c = sFace[ModernControls_Family()][glyph - (int)Glyph::South];
        *r = c[0];
        *g = c[1];
        *b = c[2];
    }
}

extern "C" int ModernControls_TextButtonGlyph(u8 character, int songText) {
    return (int)ModernControls::TextButtonGlyph(character, Nintendo(), songText != 0);
}

extern "C" int ModernControls_IsSongText(const char* chars, int count) {
    return ModernControls::IsSongText(reinterpret_cast<const uint8_t*>(chars), count > 0 ? (size_t)count : 0);
}

extern "C" const char* ModernControls_OcarinaNoteTexture(int buttonIndex, const char* original) {
    if (!ModernControls_IsOn()) {
        return original;
    }
    const char* tex = ModernControls_GlyphTexture((int)ModernControls::OcarinaNoteGlyph(buttonIndex, Nintendo()));
    return tex != nullptr ? tex : original;
}
