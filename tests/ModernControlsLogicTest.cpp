// Standalone check for the Modern Controls logic (no game code).
// c++ -std=c++20 -I mm/2s2h/Enhancements/Controls mm/2s2h/Enhancements/Controls/ModernControlsLogic.cpp \
//     tests/ModernControlsLogicTest.cpp -o build-logic-test && ./build-logic-test
#include "ModernControlsLogic.h"

#include <cassert>
#include <cstdio>
#include <string>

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

static void text_button_glyphs() {
    // Gameplay text: A confirm, B sword (left face), C buttons ZR, R the shield (LB), Z target (LT), C-Up D-pad Right.
    assert(TextButtonGlyph(0xB0, false, false) == Glyph::South);
    assert(TextButtonGlyph(0xB0, true, false) == Glyph::East); // Switch: confirm on the right
    assert(TextButtonGlyph(0xB1, false, false) == Glyph::West);
    assert(TextButtonGlyph(0xB2, false, false) == Glyph::RT);
    assert(TextButtonGlyph(0xB4, false, false) == Glyph::LB);
    assert(TextButtonGlyph(0xB5, false, false) == Glyph::LT);
    assert(TextButtonGlyph(0xB6, false, false) == Glyph::DRight);
    assert(TextButtonGlyph(0x41, false, false) == Glyph::None); // not a button
    // Song text: the notes, lowest to highest L, R, confirm, left, top.
    assert(TextButtonGlyph(0xB0, false, true) == Glyph::LB);
    assert(TextButtonGlyph(0xB7, false, true) == Glyph::RB);
    assert(TextButtonGlyph(0xB9, true, true) == Glyph::East);
    assert(TextButtonGlyph(0xB8, false, true) == Glyph::West);
    assert(TextButtonGlyph(0xB6, false, true) == Glyph::North);
    // The ocarina staff: button indices A, C-Down, C-Right, C-Left, C-Up.
    assert(OcarinaNoteGlyph(0, false) == Glyph::LB && OcarinaNoteGlyph(4, false) == Glyph::North);
    assert(OcarinaNoteGlyph(2, true) == Glyph::East && OcarinaNoteGlyph(9, false) == Glyph::None);
    // A message that writes three or more notes is a song.
    const uint8_t song[] = { 'P', 0xB9, 0xB0, 0xB7, '.' };
    const uint8_t talk[] = { 'P', 'r', 'e', 's', 's', 0xB6 };
    assert(IsSongText(song, sizeof(song)) && !IsSongText(talk, sizeof(talk)));
}

static void cancel_filter() {
    CancelContext c{};
    assert(!PassCancel(c));
    c.aiming = true;
    assert(PassCancel(c));
}

static void ready_item_answers_item_prompts() {
    // "Choose and use an item": the prompt reads the pad itself and knows only the C buttons
    assert(TranslateItemPromptButtons(kBtnCustomReadyItem) & kBtnCLeft);
    assert(TranslateItemPromptButtons(0) == 0);
    uint32_t others = kBtnA | kBtnB | kBtnDUp | kBtnCDown; // A and B (Stop) and the rest stay as they are
    assert(TranslateItemPromptButtons(others) == others);
}

static void menu_combo_toggles_once() {
    MenuCombo c;
    assert(!c.Update(false, false, false));
    assert(!c.Update(true, false, false)); // Start alone is the pause menu's
    assert(c.Update(true, true, false) && c.target);
    assert(c.Update(true, true, true) && c.target); // held: still open, no flapping
    assert(c.Update(false, true, true) && c.target); // one let go: still the same press
    assert(c.Update(true, true, true) && c.target);
    assert(!c.Update(false, false, true));
    assert(c.Update(true, true, true) && !c.target); // again: closes
    assert(!c.Update(false, false, false));
}

static void menu_combo_survives_select_toggling_the_menu() {
    // With Menu Controller Navigation on, Select alone toggles the menu on its way into the combo
    MenuCombo c;
    c.Update(false, false, false);
    assert(!c.Update(false, true, true));
    assert(c.Update(true, true, true) && c.target);
}

static std::string B(const char* s, size_t n) { // a literal with NULs (colour 0)
    return std::string(s, n - 1);
}
#define RAW(s) B(s, sizeof(s))

static bool Has(const std::string& s, const std::string& part) {
    return s.find(part) != std::string::npos;
}

static void item_texts_explain_the_row() {
    std::string bombs = ModernText(0x14, RAW("\x17You got \x01" "Bombs\x00!\x18\x11\x1F\x00\x0ASet them to \xB8, \xB7 or \xB9 on the\x11\x04Select Item Screen\x00.\x11\x12Light and place one with \xB2,\xBF"));
    assert(Has(bombs, RAW("\x0AHold \xB3 to open the \x04item row\x00,\x11pick them and let go.\x11\x12Light and place one with \xB2")));
    std::string nut = ModernText(0x28, RAW("\x0ASet it to \x04\xB8\x00, \x04\xB7 \x00or \x04\xB9\x00 on the\x11\x04Select Item Screen\x00.\x11\x12Press \x04\xB2\x00 to throw it.\xBF"));
    assert(Has(nut, RAW("pick it and let go.\x11\x12Press \x04\xB2\x00 to throw it.")));
    assert(!Has(nut, "\xB8") && !Has(nut, "\xB7") && !Has(nut, "\xB9"));
    std::string bow = ModernText(0x22, RAW("\x0ASet it to \x04\xB2\x00 to equip it.\x11\x13\x12Press \x04\xB2\x00 to draw it.\xBF"));
    assert(Has(bow, RAW("Hold \xB3 to open the \x04item row\x00,\x11pick it and let go.\x11\x13\x12Press")));
    std::string fire = ModernText(0x25, RAW("Set it to \x04\xB2\x00 to power up your\x11" "arrows. Things will heat up when\x11they hit!\xBF"));
    assert(fire == RAW("Pick it in the item row (hold \xB3)\x11to power up your arrows. Things\x11will heat up when they hit!\xBF"));
    std::string other = RAW("Hello \xB2\xBF");
    assert(ModernText(0x1234, other) == other); // any other message is left alone
}

static void slot_items_name_their_buttons() {
    std::string mask = ModernText(0x8B, RAW("\x0AWear it with \xB2 to become as\x11plain as stone.\xBF"));
    assert(Has(mask, "Wear it with \xB9 to become"));
    assert(Has(mask, RAW("\x12Hold \xB9 to choose another mask.\xBF")) && mask.back() == '\xBF');
    assert(ModernText(0x1739, RAW("Wear it with \xB2 to\xBF")) == RAW("Wear it with \xB9 to\xBF")); // no hint in the menu
    assert(Has(ModernText(0x170E, RAW("Use \xB2 and magic\xBF")), "Use \xB7 and magic"));            // Lens: D-pad Down
    assert(Has(ModernText(0x4C, RAW("\x10Set it to \x04\xB2\x00 and use \x04\xB0 \x00" "and the\x11" "four \x04\xB2\x00 Buttons to play it. Press\x11\xB1 to stop.\x11\x12...Suddenly\xBF")), "Press \xB8 to take it out"));
}

static void song_texts_show_the_five_notes() {
    for (int id : { 0x1B59, 0x1B5A }) {
        std::string t = ModernText(id, RAW("Play it with \xB0 and \xB2.\xBF"));
        assert(t == "Play it with \xB0\xB7\xB9\xB8\xB6.\xBF");
        assert(IsSongText(reinterpret_cast<const uint8_t*>(t.data()), t.size()));
    }
    assert(TextButtonGlyph(0xB3, false, false) == Glyph::RB);
    assert(TextButtonGlyph(0xB9, false, false) == Glyph::DUp);
    assert(TextButtonGlyph(0xB8, false, false) == Glyph::DLeft);
    assert(TextButtonGlyph(0xB7, false, false) == Glyph::DDown);
    assert(TextButtonGlyph(0xB2, false, false) == Glyph::RT);
}

static void targeting_raises_the_shield() {
    ShieldContext c{};
    c.targetHeld = c.targeting = c.formGuards = true;
    assert(RaiseShield(c));
    auto off = [&](bool ShieldContext::*f, bool v) { ShieldContext d = c; d.*f = v; return !RaiseShield(d); };
    assert(off(&ShieldContext::targetHeld, false));
    assert(off(&ShieldContext::targeting, false));   // one frame late: the game must be targeting, or he would crouch
    assert(off(&ShieldContext::formGuards, false));  // Goron and Deku would curl up and stop
    assert(off(&ShieldContext::itemPressed, true));
    assert(off(&ShieldContext::swordBusy, true));
    assert(off(&ShieldContext::itemInHand, true));   // a bow or hookshot in hand keeps the shield away
    assert(off(&ShieldContext::changingItem, true));
    assert(off(&ShieldContext::swimming, true));     // Zora's barrier would drain magic
}

int main() {
    item_texts_explain_the_row();
    slot_items_name_their_buttons();
    song_texts_show_the_five_notes();
    targeting_raises_the_shield();
    ready_item_answers_item_prompts();
    menu_combo_toggles_once();
    menu_combo_survives_select_toggling_the_menu();
    row_entries_carry_slot();
    empty_row_opens_nowhere();
    open_index_nearest();
    step_no_wrap();
    hold_tap_and_open();
    translate_bits();
    hold_repeats_steps();
    text_button_glyphs();
    cancel_filter();
    std::puts("ModernControlsLogic: all passed");
    return 0;
}
