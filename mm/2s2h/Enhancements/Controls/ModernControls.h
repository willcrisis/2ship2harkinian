#pragma once
// Modern Controls: the remake-style controller scheme (spec: docs/superpowers/specs/2026-12-10-modern-controls-design.md
// in the item-wheel-mod project). Functions shared by ModernControls*.cpp and the menus.

#define CVAR_MODERN_CONTROLS "gEnhancements.Controls.ModernLayout"
// What turning the option on saved, to give back when it's turned off. Not under the option's own CVar: libultraship's
// config can't hold a key that is both a value and the parent of other keys.
#define CVAR_MODERN_CONTROLS_SAVED "gModernControlsSaved"

#ifdef __cplusplus
#include <cstdint>
#include <vector>
#include "ModernControlsLogic.h"

// Mapping (ModernControlsMapping.cpp)
void ModernControlsMapping_SaveCurrent();
void ModernControlsMapping_Apply();
void ModernControlsMapping_Restore();

// The ready item: the current form's C-Left, written as the pause menu's equip writes it.
void ModernControls_EquipReadySlot(uint8_t slot);

// What the HUD draws while a row is open.
struct ModernRowView {
    bool open;
    const std::vector<ModernControls::RowEntry>* entries;
    int index;
    bool masks;
};
ModernRowView ModernControls_GetRowView();

extern "C" {
#endif

struct PlayState;
int ModernControls_IsOn(void);
void ModernControlsHud_Draw(struct PlayState* play);

#ifdef __cplusplus
}
#endif
