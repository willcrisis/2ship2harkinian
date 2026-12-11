#include "ModernControls.h"
#include "2s2h/Enhancements/FrameInterpolation/FrameInterpolation.h"

extern "C" {
#include "z64.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
}

// The open row: a strip of item icons under the button cluster, the chosen one larger. Drawn with the game's own
// icon textures on the overlay display list, so it scales with the HUD like the C-buttons do.

static constexpr s16 kIconSize = 24;
static constexpr s16 kChosenSize = 30; // 1.25x
static constexpr s16 kSpacing = 28;
static constexpr s16 kCenterX = 160;
static constexpr s16 kTop = 52;
static constexpr int kVisible = 9; // icons shown around the chosen one

static void DrawIcon(PlayState* play, uint8_t item, s16 centerX, s16 size, u8 alpha) {
    if (item >= ARRAY_COUNT(gItemIcons)) {
        return;
    }
    s16 left = centerX - size / 2;
    s16 top = kTop + (kChosenSize - size) / 2;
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

extern "C" void ModernControlsHud_Draw(PlayState* play) {
    ModernRowView row = ModernControls_GetRowView();
    if (!row.open || row.entries == nullptr || row.index < 0) {
        return;
    }
    const auto& entries = *row.entries;
    int first = std::max(0, row.index - kVisible / 2);
    int last = std::min((int)entries.size() - 1, first + kVisible - 1);
    first = std::max(0, last - kVisible + 1);

    for (int i = first; i <= last; i++) {
        s16 x = kCenterX + (i - row.index) * kSpacing;
        bool chosen = i == row.index;
        DrawIcon(play, entries[i].item, x, chosen ? kChosenSize : kIconSize, chosen ? 255 : 160);
    }
}
