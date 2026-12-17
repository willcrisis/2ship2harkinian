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
        case 0xB2: return Glyph::RT;          // C: items, now the ready item
        case 0xB3: return Glyph::RB;          // N64 L: unused by the game's texts; the item row in ModernText's
        case 0xB7: return Glyph::DDown;       // the C-arrows only named item slots, which ModernText rewrites
        case 0xB8: return Glyph::DLeft;
        case 0xB9: return Glyph::DUp;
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

static void ReplaceAll(std::string& s, const std::string& from, const std::string& to) {
    for (size_t i = 0; (i = s.find(from, i)) != std::string::npos; i += to.size()) {
        s.replace(i, from.size(), to);
    }
}

// A literal with NULs in it: 0x00 is the "default colour" code.
template <size_t N> static std::string Raw(const char (&s)[N]) {
    return std::string(s, N - 1);
}

static std::string RowHelp(const std::string& itOrThem) {
    return Raw("Hold \xB3 to open the \x04item row\x00,\x11pick ") + itOrThem + " and let go.";
}

// "Set it to <C-arrows> on the Select Item Screen."
static void ReplaceEquipHelp(std::string& msg) {
    const std::string end = Raw(" Screen\x00.");
    for (const char* what : { "it", "them" }) {
        const std::string start = std::string("Set ") + what + " to ";
        size_t i = msg.find(start);
        size_t j = i == std::string::npos ? i : msg.find(end, i);
        if (j != std::string::npos && j - i < 80) {
            msg.replace(i, j + end.size() - i, RowHelp(what));
        }
    }
}

static const char kNotes[] = "\xB0\xB7\xB9\xB8\xB6"; // low to high, as the staff's buttons

std::string ModernText(uint16_t id, std::string msg) {
    if (id == 0x1B59 || id == 0x1B5A) { // learning a song
        return std::string("Play it with ") + kNotes + ".\xBF";
    }
    if (id == 0x004C) { // the ocarina
        size_t i = msg.find("Set it to ");
        size_t j = msg.find(" to stop.");
        if (i != std::string::npos && j != std::string::npos) {
            msg.replace(i, j + 9 - i, Raw("Press \xB8 to take it out.\x11\x12Play it with ") + kNotes + ".");
        }
        return msg;
    }
    if (id == 0x1700) {
        size_t i = msg.find("Play it with ");
        if (i != std::string::npos) {
            msg = msg.substr(0, i) + "Take it out with \xB8.\x11\x12Play it with " + kNotes + ".\xBF";
        }
        return msg;
    }
    if (id == 0x0042 || id == 0x170E) { // the Lens of Truth
        ReplaceAll(msg, "Set it to ", "Press ");
        ReplaceAll(msg, "\xB2", "\xB7");
        return msg;
    }
    bool gotMask = id >= 0x0078 && id <= 0x008E;
    if (gotMask || (id >= 0x1732 && id <= 0x1748)) {
        ReplaceAll(msg, Raw("Press \x01START\x00 and set it to "), "Set it to ");
        size_t i = msg.find("Set it to ");
        size_t j = i == std::string::npos ? i : msg.find(Raw(" Screen\x00."), i);
        if (j != std::string::npos) {
            msg.replace(i, j + 9 - i, Raw("Hold \xB9 to open the \x04mask row\x00,\x11pick it and let go."));
        }
        ReplaceAll(msg, "\xB2", "\xB9");
        size_t end = msg.rfind('\xBF');
        if (gotMask && i == std::string::npos && end != std::string::npos) {
            // As the game breaks its own boxes: a full one (four lines) with 0x10, others with a new line and 0x12
            size_t box = msg.find_last_of("\x10\x12", end);
            bool full = std::count(msg.begin() + (box == std::string::npos ? 0 : box), msg.begin() + end, '\x11') >= 3;
            msg = msg.substr(0, end) + (full ? "\x10" : "\x11\x12") + "Hold \xB9 to choose another mask.\xBF";
        }
        return msg;
    }
    if (id == 0x005E || id == 0x1716) { // a bottled fairy works by itself
        ReplaceAll(msg, Raw("Set it to \x04\xB2\x00 to keep it by your\x11side."), "It will wait in its bottle.");
        return msg;
    }
    if (id == 0x0059) { // the first potion, bottle included
        size_t i = msg.find(Raw("On the \x04Select Item Screen"));
        size_t j = msg.find("Button to use it.");
        if (i != std::string::npos && j != std::string::npos) {
            msg.replace(i, j + 17 - i, RowHelp("it") + "\x11Then press \xB2 to use it.");
        }
        return msg;
    }
    if (id == 0x09E3) { // the swamp cruise
        ReplaceAll(msg, "Please set your pictograph box to\x11\xB2, then press \xB2 to look\x11through it.",
                   "Please hold \xB3 to pick your\x11pictograph box, then press \xB2\x11to look through it.");
        return msg;
    }
    if ((id >= 0x0014 && id <= 0x0043) || (id >= 0x1701 && id <= 0x1731)) {
        ReplaceEquipHelp(msg);
        for (const std::string& c : { Raw("\x04\xB2\x00"), Raw("\x04\xB2 \x00"), std::string("\xB2") }) {
            std::string gap = c.find(' ') == std::string::npos ? " " : "";
            ReplaceAll(msg, "Set it to " + c + gap + "to equip it.", RowHelp("it"));
            ReplaceAll(msg, "Set it to " + c + gap + "to use it.", RowHelp("it") + " Use it with \xB2.");
            ReplaceAll(msg, "Set it to " + c + gap + "to power up your\x11" "arrows.",
                       "Pick it in the item row (hold \xB3)\x11to power up your arrows.");
            ReplaceAll(msg, "Set it to " + c + gap + "to power\x11up your arrows.",
                       "Pick it in the item row (hold \xB3)\x11to power up your arrows.");
            // the lines that follow, broken again to fit the box
            ReplaceAll(msg, "arrows. Things will heat up when\x11they hit!", "arrows. Things\x11will heat up when they hit!");
            ReplaceAll(msg, "arrows. The light of justice shall\x11target evil!",
                       "arrows. The\x11light of justice shall target evil!");
            ReplaceAll(msg, "Set to it to " + c + gap + "to arm", "Equip it with " + c + gap + "to arm");
            ReplaceAll(msg, "Set it to " + c + gap + "to arm", "Equip it with " + c + gap + "to arm");
        }
    }
    return msg;
}

bool RaiseShield(const ShieldContext& c) {
    return c.targetHeld && c.targeting && c.formGuards && !c.itemPressed && !c.swordBusy && !c.itemInHand &&
           !c.changingItem && !c.swimming;
}

bool PassCancel(const CancelContext& c) {
    return c.holdingItem || c.aiming || c.firstPerson || c.onDekuFlower || c.formSpecialState || c.ocarinaOut;
}

} // namespace ModernControls
