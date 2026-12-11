#include "ModernControls.h"
#include "2s2h/Enhancements/FrameInterpolation/FrameInterpolation.h"

extern "C" {
#include "z64.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "interface/parameter_static/parameter_static.h"
// BenPort.h declares these for C only
int16_t OTRGetRectDimensionFromLeftEdge(float v);
int16_t OTRGetRectDimensionFromRightEdge(float v);
}

// The open row, in the middle of the screen over a darkened game: a strip of item icons that scrolls behind a fixed
// square, the pause menu's equipped-item outline, around the chosen one. Drawn with the game's own textures on the overlay display
// list, so it scales with the HUD like the C-buttons do.

static constexpr s16 kIconSize = 20;
static constexpr s16 kChosenSize = 30; // 1.25x
static constexpr s16 kSpacing = 28;
static constexpr s16 kCenterX = SCREEN_WIDTH / 2;
static constexpr s16 kCenterY = SCREEN_HEIGHT / 2;
static constexpr int kVisible = 9;        // icons shown around the chosen one
static constexpr u8 kDarkenAlpha = 140;   // the overlay over the game while a row is open
static constexpr s16 kCursorSize = 36;    // the square around the chosen icon

static void DarkenScreen(PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetRenderMode(OVERLAY_DISP++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 0, 0, 0, kDarkenAlpha);
    gDPFillWideRectangle(OVERLAY_DISP++, OTRGetRectDimensionFromLeftEdge(0), 0,
                         OTRGetRectDimensionFromRightEdge(SCREEN_WIDTH), SCREEN_HEIGHT);
    CLOSE_DISPS(play->state.gfxCtx);
    Gfx_SetupDL39_Overlay(play->state.gfxCtx); // back to the HUD's textured drawing
}

// The chosen icon in its own colours; the others smaller and dimmed.
static void DrawIcon(PlayState* play, uint8_t item, s16 centerX, s16 size, u8 shade) {
    if (item >= ARRAY_COUNT(gItemIcons)) {
        return;
    }
    s16 left = centerX - size / 2;
    s16 top = kCenterY - size / 2;
    s16 scale = (ICON_ITEM_TEX_WIDTH << 10) / size;

    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, shade, shade, shade, 255);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPLoadTextureBlock(OVERLAY_DISP++, gItemIcons[item], G_IM_FMT_RGBA, G_IM_SIZ_32b, ICON_ITEM_TEX_WIDTH,
                        ICON_ITEM_TEX_HEIGHT, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK,
                        G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPTextureRectangle(OVERLAY_DISP++, left << 2, top << 2, (left + size) << 2, (top + size) << 2, G_TX_RENDERTILE, 0,
                        0, scale, scale);
    CLOSE_DISPS(play->state.gfxCtx);
}

// The pause menu's equipped-item square (32x32 IA8), fixed around the chosen icon.
static void DrawCursor(PlayState* play) {
    s16 left = kCenterX - kCursorSize / 2;
    s16 top = kCenterY - kCursorSize / 2;
    s16 scale = (32 << 10) / kCursorSize;

    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, 255);
    gDPLoadTextureBlock(OVERLAY_DISP++, gEquippedItemOutlineTex, G_IM_FMT_IA, G_IM_SIZ_8b, 32, 32, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gSPTextureRectangle(OVERLAY_DISP++, left << 2, top << 2, (left + kCursorSize) << 2, (top + kCursorSize) << 2,
                        G_TX_RENDERTILE, 0, 0, scale, scale);
    gDPPipeSync(OVERLAY_DISP++);
    CLOSE_DISPS(play->state.gfxCtx);
}

extern "C" void ModernControlsHud_Draw(PlayState* play) {
    ModernRowView row = ModernControls_GetRowView();
    if (!row.open || row.entries == nullptr || row.index < 0) {
        return;
    }
    DarkenScreen(play);
    DrawCursor(play); // behind the icons: the square's translucent middle must not dim the chosen one

    const auto& entries = *row.entries;
    int first = std::max(0, row.index - kVisible / 2);
    int last = std::min((int)entries.size() - 1, row.index + kVisible / 2);
    // The chosen icon stays in the middle and the row moves behind the cursor.
    for (int i = first; i <= last; i++) {
        s16 x = kCenterX + (i - row.index) * kSpacing;
        bool chosen = i == row.index;
        DrawIcon(play, entries[i].item, x, chosen ? kChosenSize : kIconSize, chosen ? 255 : 130);
    }
}
