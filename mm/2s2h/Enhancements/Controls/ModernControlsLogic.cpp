#include "ModernControlsLogic.h"

#include <algorithm>
#include <cstdlib>

namespace ModernControls {

std::vector<RowEntry> BuildRow(const uint8_t* slotItems, size_t count,
                               const std::function<bool(uint8_t slot, uint8_t item)>& include) {
    std::vector<RowEntry> row;
    for (size_t s = 0; s < count; s++) {
        uint8_t item = slotItems[s];
        if (item != kItemNone && include(uint8_t(s), item)) {
            row.push_back({ uint8_t(s), item });
        }
    }
    return row;
}

int OpenIndex(const std::vector<RowEntry>& row, uint8_t currentSlot) {
    int best = -1;
    int bestDist = 0;
    for (int i = 0; i < (int)row.size(); i++) {
        int d = std::abs(int(row[i].slot) - int(currentSlot));
        if (best < 0 || d < bestDist) { // row is in slot order, so a tie keeps the lower slot
            best = i;
            bestDist = d;
        }
    }
    return best;
}

int StepIndex(int index, int delta, int size) {
    return std::clamp(index + delta, 0, std::max(size - 1, 0));
}

HoldEvent HoldTracker::Update(bool held, int threshold) {
    if (held) {
        frames++;
        if (!open && frames == threshold) {
            open = true;
            return HoldEvent::Open;
        }
        return HoldEvent::None;
    }
    HoldEvent e = open ? HoldEvent::Pick : (frames > 0 ? HoldEvent::Tap : HoldEvent::None);
    frames = 0;
    open = false;
    return e;
}

int RepeatStepper::Update(int newDir) {
    if (newDir != dir) {
        dir = newDir;
        frames = 0;
        return newDir;
    }
    if (dir == 0) {
        return 0;
    }
    frames++;
    return (frames >= kRepeatDelayFrames && (frames - kRepeatDelayFrames) % kRepeatEveryFrames == 0) ? dir : 0;
}

uint32_t TranslateGameplayButtons(uint32_t b) {
    uint32_t out = b & ~(kBtnB | kBtnDUp | kBtnDRight | kBtnCustomReadyItem | kBtnCustomItemRow | kBtnCustomSword |
                         kBtnCustomPrevItem);
    if (b & kBtnCustomSword) {
        out |= kBtnB;
    }
    if (b & kBtnCustomReadyItem) {
        out |= kBtnCLeft;
    }
    if (b & kBtnDRight) {
        out |= kBtnCUp;
    }
    return out;
}

uint32_t TranslateItemPromptButtons(uint32_t b) {
    return (b & kBtnCustomReadyItem) ? (b | kBtnCLeft) : b;
}

bool MenuCombo::Update(bool start, bool select, bool menuVisible) {
    if (!start && !select) {
        active = false;
        visibleBefore = menuVisible;
    } else if (start && select && !active) {
        active = true;
        target = !visibleBefore;
    }
    return active;
}

static Glyph Confirm(bool nintendo) {
    return nintendo ? Glyph::East : Glyph::South;
}

Glyph OcarinaNoteGlyph(int buttonIndex, bool nintendo) {
    switch (buttonIndex) {
        case 0: return Glyph::LB;           // A: D4
        case 1: return Glyph::RB;           // C-Down: F4
        case 2: return Confirm(nintendo);   // C-Right: A4
        case 3: return Glyph::West;         // C-Left: B4
        case 4: return Glyph::North;        // C-Up: D5
        default: return Glyph::None;
    }
}

Glyph TextButtonGlyph(uint8_t c, bool nintendo, bool songText) {
    if (songText) {
        switch (c) {
            case 0xB0: return OcarinaNoteGlyph(0, nintendo);
            case 0xB7: return OcarinaNoteGlyph(1, nintendo);
            case 0xB9: return OcarinaNoteGlyph(2, nintendo);
            case 0xB8: return OcarinaNoteGlyph(3, nintendo);
            case 0xB6: return OcarinaNoteGlyph(4, nintendo);
            default: break;
        }
    }
    switch (c) {
        case 0xB0: return Confirm(nintendo);  // A
        case 0xB1: return Glyph::West;        // B: the sword
        case 0xB2:                            // C, and C-Down/Left/Right: items, now the ready item
        case 0xB7:
        case 0xB8:
        case 0xB9: return Glyph::RT;
        case 0xB4: return Glyph::LB;          // R: the shield
        case 0xB5: return Glyph::LT;          // Z: target
        case 0xB6: return Glyph::DRight;      // C-Up: Tatl
        default: return Glyph::None;          // L, Z-target arrow, control pad, and anything not a button
    }
}

bool IsSongText(const uint8_t* chars, size_t count) {
    int notes = 0;
    for (size_t i = 0; i < count; i++) {
        uint8_t c = chars[i];
        notes += (c == 0xB0 || (c >= 0xB6 && c <= 0xB9)) ? 1 : 0;
    }
    return notes >= 3;
}

bool PassCancel(const CancelContext& c) {
    return c.holdingItem || c.aiming || c.firstPerson || c.onDekuFlower || c.formSpecialState || c.ocarinaOut;
}

} // namespace ModernControls
