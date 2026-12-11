// Standalone check for the Modern Controls logic (no game code).
// c++ -std=c++20 -I mm/2s2h/Enhancements/Controls mm/2s2h/Enhancements/Controls/ModernControlsLogic.cpp \
//     tests/ModernControlsLogicTest.cpp -o build-logic-test && ./build-logic-test
#include "ModernControlsLogic.h"

#include <cassert>
#include <cstdio>

using namespace ModernControls;

static std::vector<RowEntry> RowOfSlots(std::initializer_list<uint8_t> slots) {
    std::vector<RowEntry> row;
    for (uint8_t s : slots) {
        row.push_back({ s, uint8_t(0x10 + s) });
    }
    return row;
}

static void row_entries_carry_slot() {
    uint8_t items[0x14];
    for (auto& i : items) {
        i = kItemNone;
    }
    items[0x12] = 0x13; // two bottles of the same potion
    items[0x13] = 0x13;
    auto row = BuildRow(items, sizeof(items), [](uint8_t, uint8_t) { return true; });
    assert(row.size() == 2);
    assert(row[0].slot == 0x12 && row[1].slot == 0x13);
    assert(row[0].item == 0x13 && row[1].item == 0x13);
}

static void empty_row_opens_nowhere() {
    assert(OpenIndex({}, 3) == -1);
    uint8_t items[3] = { 1, 2, 3 };
    assert(BuildRow(items, 3, [](uint8_t, uint8_t) { return false; }).empty());
}

static void open_index_nearest() {
    auto row = RowOfSlots({ 1, 4, 9 });
    assert(OpenIndex(row, 4) == 1);
    assert(OpenIndex(row, 6) == 1);
    assert(OpenIndex(row, 7) == 2);
    assert(OpenIndex(row, 0) == 0);
}

static void step_no_wrap() {
    assert(StepIndex(0, -1, 3) == 0);
    assert(StepIndex(2, 1, 3) == 2);
    assert(StepIndex(1, 1, 3) == 2);
}

static void hold_tap_and_open() {
    HoldTracker t;
    for (int i = 0; i < 5; i++) {
        assert(t.Update(true, kHoldThresholdFrames) == HoldEvent::None);
    }
    assert(t.Update(false, kHoldThresholdFrames) == HoldEvent::Tap);
    assert(t.Update(false, kHoldThresholdFrames) == HoldEvent::None);

    HoldTracker h;
    int opens = 0;
    for (int i = 1; i <= kHoldThresholdFrames + 5; i++) {
        HoldEvent e = h.Update(true, kHoldThresholdFrames);
        if (e == HoldEvent::Open) {
            opens++;
            assert(i == kHoldThresholdFrames);
        }
    }
    assert(opens == 1);
    assert(h.Update(false, kHoldThresholdFrames) == HoldEvent::Pick);
    assert(h.Update(false, kHoldThresholdFrames) == HoldEvent::None);
}

static void translate_bits() {
    uint32_t in = kBtnCustomSword | kBtnCustomReadyItem | kBtnDRight | kBtnB | kBtnDUp;
    assert(TranslateGameplayButtons(in) == (kBtnB | kBtnCLeft | kBtnCUp));
    // C bits pass (the modern pad mapping sends none; the keyboard's keep working); the row/previous bits never reach
    // the game.
    assert(TranslateGameplayButtons(kBtnCDown | kBtnCRight | kBtnCustomItemRow | kBtnCustomPrevItem) ==
           (kBtnCDown | kBtnCRight));
    // Everything else passes untouched.
    assert(TranslateGameplayButtons(kBtnA | kBtnZ | kBtnR | kBtnDLeft | kBtnDDown) ==
           (kBtnA | kBtnZ | kBtnR | kBtnDLeft | kBtnDDown));
}

static void hold_repeats_steps() {
    RepeatStepper r;
    assert(r.Update(1) == 1); // the press steps at once
    for (int i = 1; i < kRepeatDelayFrames; i++) {
        assert(r.Update(1) == 0); // then waits
    }
    assert(r.Update(1) == 1); // then repeats
    for (int i = 1; i < kRepeatEveryFrames; i++) {
        assert(r.Update(1) == 0);
    }
    assert(r.Update(1) == 1);
    assert(r.Update(-1) == -1); // a turn the other way steps at once
    assert(r.Update(0) == 0);
    assert(r.Update(-1) == -1); // so does a new press
}

static void cancel_filter() {
    CancelContext c{};
    assert(!PassCancel(c));
    c.aiming = true;
    assert(PassCancel(c));
}

int main() {
    row_entries_carry_slot();
    empty_row_opens_nowhere();
    open_index_nearest();
    step_no_wrap();
    hold_tap_and_open();
    translate_bits();
    hold_repeats_steps();
    cancel_filter();
    std::puts("ModernControlsLogic: all passed");
    return 0;
}
