#pragma once
// Modern Controls: game-free decisions, kept apart so tests/ModernControlsLogicTest.cpp can check them without the game.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ModernControls {

// N64 bits (libultraship/libultra/controller.h) and the mod's custom bits (2s2h/BenPort.h); static_asserts in
// ModernControls.cpp keep them equal.
constexpr uint32_t kBtnCRight = 0x00001;
constexpr uint32_t kBtnCLeft = 0x00002;
constexpr uint32_t kBtnCDown = 0x00004;
constexpr uint32_t kBtnCUp = 0x00008;
constexpr uint32_t kBtnR = 0x00010;
constexpr uint32_t kBtnDRight = 0x00100;
constexpr uint32_t kBtnDLeft = 0x00200;
constexpr uint32_t kBtnDDown = 0x00400;
constexpr uint32_t kBtnDUp = 0x00800;
constexpr uint32_t kBtnZ = 0x02000;
constexpr uint32_t kBtnB = 0x04000;
constexpr uint32_t kBtnA = 0x08000;
constexpr uint32_t kBtnCustomReadyItem = 0x01000000;
constexpr uint32_t kBtnCustomItemRow = 0x02000000;
constexpr uint32_t kBtnCustomSword = 0x04000000;
constexpr uint32_t kBtnCustomPrevItem = 0x08000000;

constexpr uint8_t kItemNone = 0xFF;
constexpr int kHoldThresholdFrames = 10;

struct RowEntry {
    uint8_t slot;
    uint8_t item;
};

// The row: every slot whose item isn't ITEM_NONE and that `include` accepts, in slot order.
std::vector<RowEntry> BuildRow(const uint8_t* slotItems, size_t count,
                               const std::function<bool(uint8_t slot, uint8_t item)>& include);

// Where the row opens: on currentSlot, else on the nearest slot (a tie goes to the lower one); -1 for an empty row.
int OpenIndex(const std::vector<RowEntry>& row, uint8_t currentSlot);

// One step along the row, clamped at its ends (no wrap).
int StepIndex(int index, int delta, int size);

enum class HoldEvent { None, Tap, Open, Pick };

// A button that is tapped (released before `threshold` frames) or held (Open once at `threshold`, Pick on release).
struct HoldTracker {
    int frames = 0;
    bool open = false;
    HoldEvent Update(bool held, int threshold);
};

// Holding a direction steps once at once, then after kRepeatDelayFrames every kRepeatEveryFrames, as menus scroll.
constexpr int kRepeatDelayFrames = 10;
constexpr int kRepeatEveryFrames = 3;
struct RepeatStepper {
    int dir = 0;
    int frames = 0;
    int Update(int newDir); // newDir: -1, 0 or 1; returns the step to take now
};

// Gameplay input as the game should see it: sword -> B, ready item -> C-Left, D-pad Right -> C-Up. Cancel's B,
// D-pad Up (the tracker's) and the row/previous bits are dropped. C bits pass: the modern pad mapping sends none, and
// the keyboard's must keep working.
uint32_t TranslateGameplayButtons(uint32_t buttons);

// "Choose and use an item" prompts read the pad themselves, past the gameplay translation: the ready item is C-Left.
uint32_t TranslateItemPromptButtons(uint32_t buttons);

// Start + Select: the 2Ship menu. One toggle per press, held until both are let go. The menu's state is taken from
// before either button, as Select alone toggles it too when Menu Controller Navigation is on.
struct MenuCombo {
    bool visibleBefore = false;
    bool active = false;
    bool target = false;                                    // the menu's visibility to keep while active
    bool Update(bool start, bool select, bool menuVisible); // returns active
};

// Button icons (tools/make_modern_controls_icons.py draws one set per controller family). Positions, not labels:
// South is A on Xbox, Cross on PlayStation, B on Switch.
enum class Glyph { None, South, East, West, North, LB, RB, LT, RT, DRight, DUp, DLeft, DDown };

// The icon for a text button symbol (0xB0 A ... 0xBB), or None to keep the game's own. In song text the A and
// C-arrow symbols are ocarina notes; elsewhere they are the buttons the modern layout put those actions on.
Glyph TextButtonGlyph(uint8_t messageChar, bool nintendo, bool songText);
// The icon for an ocarina staff note, by the game's button index (A, C-Down, C-Right, C-Left, C-Up).
Glyph OcarinaNoteGlyph(int buttonIndex, bool nintendo);
// A message that writes three or more note symbols (A and the C-arrows) is a song.
bool IsSongText(const uint8_t* chars, size_t count);

// The game's item, mask and song texts, rewritten for the item row, the D-pad's own items and the note buttons; any
// other message comes back as it was. msg is the raw message, control codes included. In these texts 0xB3 stands for
// the item row button and 0xB9, 0xB8 and 0xB7 for D-pad Up, Left and Down: the rewrites leave no C-arrow in use.
std::string ModernText(uint16_t textId, std::string msg);

// Holding the target button also raises the shield.
struct ShieldContext {
    bool targetHeld;
    bool targeting;    // locked on or facing ahead since last frame; before that the shield would be a crouch
    bool formGuards;   // human with a shield, or Zora: the others curl up and can't move
    bool itemPressed;  // sword, item, mask or ocarina pressed now
    bool swordBusy;    // swinging, or its button is held
    bool itemInHand;   // a drawn item other than a sword
    bool changingItem; // between items, or using one
    bool swimming;
};
bool RaiseShield(const ShieldContext& c);

// When cancel's N64 B may reach the game: only to back out of something.
struct CancelContext {
    bool holdingItem;
    bool aiming;
    bool firstPerson;
    bool onDekuFlower;
    bool formSpecialState;
    bool ocarinaOut;
};
bool PassCancel(const CancelContext& c);

} // namespace ModernControls
