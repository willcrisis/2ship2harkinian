#include "ModernControls.h"
#include "2s2h/Enhancements/FrameInterpolation/FrameInterpolation.h"

extern "C" {
#include "z64.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "archives/icon_item_static/icon_item_static_yar.h"
// BenPort.h declares these for C only
int16_t OTRGetRectDimensionFromLeftEdge(float v);
int16_t OTRGetRectDimensionFromRightEdge(float v);
}

// The open row, in the middle of the screen over a darkened game: a strip of item icons that scrolls behind a fixed
// cursor, the pause menu's own, around the chosen one. Drawn with the game's own textures on the overlay display
// list, so it scales with the HUD like the C-buttons do.

static constexpr s16 kIconSize = 24;
static constexpr s16 kChosenSize = 30; // 1.25x
static constexpr s16 kSpacing = 30;
static constexpr s16 kCenterX = SCREEN_WIDTH / 2;
static constexpr s16 kCenterY = SCREEN_HEIGHT / 2;
static constexpr int kVisible = 9;        // icons shown around the chosen one
static constexpr u8 kDarkenAlpha = 140;   // the overlay over the game while a row is open
static constexpr s16 kCursorHalf = 18;    // the cursor's corners, from the chosen icon's centre
static constexpr s16 kCursorCircle = 16;  // each corner is the pause cursor's 16x16 circle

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

static void DrawIcon(PlayState* play, uint8_t item, s16 centerX, s16 size, u8 alpha) {
    if (item >= ARRAY_COUNT(gItemIcons)) {
        return;
    }
    s16 left = centerX - size / 2;
    s16 top = kCenterY - size / 2;
    s16 scale = (ICON_ITEM_TEX_WIDTH << 10) / size;

    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, alpha);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPLoadTextureBlock(OVERLAY_DISP++, gItemIcons[item], G_IM_FMT_RGBA, G_IM_SIZ_32b, ICON_ITEM_TEX_WIDTH,
                        ICON_ITEM_TEX_HEIGHT, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK,
                        G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPTextureRectangle(OVERLAY_DISP++, left << 2, top << 2, (left + size) << 2, (top + size) << 2, G_TX_RENDERTILE, 0,
                        0, scale, scale);
    CLOSE_DISPS(play->state.gfxCtx);
}

// The pause menu's cursor: its circle texture at the four corners of the chosen icon, in its idle colours.
static void DrawCursor(PlayState* play) {
    static const s16 sCornersX[] = { -1, 1, -1, 1 };
    static const s16 sCornersY[] = { -1, -1, 1, 1 };

    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCombineLERP(OVERLAY_DISP++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, PRIMITIVE,
                      ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor(OVERLAY_DISP++, 0, 50, 220, 255);
    gDPLoadTextureBlock(OVERLAY_DISP++, gPauseMenuCursorTex, G_IM_FMT_IA, G_IM_SIZ_8b, 16, 16, 0,
                        G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    for (int i = 0; i < 4; i++) {
        s16 left = kCenterX + sCornersX[i] * kCursorHalf - kCursorCircle / 2;
        s16 top = kCenterY + sCornersY[i] * kCursorHalf - kCursorCircle / 2;
        gSPTextureRectangle(OVERLAY_DISP++, left << 2, top << 2, (left + kCursorCircle) << 2,
                            (top + kCursorCircle) << 2, G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10);
    }
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetEnvColor(OVERLAY_DISP++, 0, 0, 0, 255);
    CLOSE_DISPS(play->state.gfxCtx);
}

extern "C" void ModernControlsHud_Draw(PlayState* play) {
    ModernRowView row = ModernControls_GetRowView();
    if (!row.open || row.entries == nullptr || row.index < 0) {
        return;
    }
    DarkenScreen(play);

    const auto& entries = *row.entries;
    int first = std::max(0, row.index - kVisible / 2);
    int last = std::min((int)entries.size() - 1, row.index + kVisible / 2);
    // The chosen icon stays in the middle and the row moves behind the cursor.
    for (int i = first; i <= last; i++) {
        s16 x = kCenterX + (i - row.index) * kSpacing;
        bool chosen = i == row.index;
        DrawIcon(play, entries[i].item, x, chosen ? kChosenSize : kIconSize, chosen ? 255 : 160);
    }
    DrawCursor(play);
}
