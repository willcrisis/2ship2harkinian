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

bool PassCancel(const CancelContext& c) {
    return c.holdingItem || c.aiming || c.firstPerson || c.onDekuFlower || c.formSpecialState || c.ocarinaOut;
}

} // namespace ModernControls
