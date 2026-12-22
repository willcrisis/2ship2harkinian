#include "ModernControls.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <SDL2/SDL.h>
#include <libultraship/libultraship.h>
#include <string>
#include "2s2h/BenPort.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipInit.hpp"
#include "2s2h/BenGui/HudEditor.h"
#include "2s2h/CustomMessage/CustomMessage.h"

extern "C" {
#include "z64.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"
void Player_UseItem(PlayState* play, Player* player, ItemId item);
s32 Player_UpperAction_7(Player* thisx, PlayState* play);
s32 Player_UpperAction_8(Player* thisx, PlayState* play);
void Player_DetachHeldActor(PlayState* play, Player* thisx);
s32 Player_UpperAction_ChangeHeldItem(Player* thisx, PlayState* play);
s32 Player_UpperAction_3(Player* thisx, PlayState* play); // the shield, raised while targeting
s32 Player_UpperAction_4(Player* thisx, PlayState* play); // a blow on it
void Player_Action_67(Player* thisx, PlayState* play); // drinking
void Player_Action_68(Player* thisx, PlayState* play); // swinging the bottle
void Player_Action_69(Player* thisx, PlayState* play); // letting out what is in it
void Player_Action_84(Player* thisx, PlayState* play); // a sword swing
void func_808309CC(PlayState* play, Player* thisx);    // back to the held item's own upper body action
void func_80123C58(Player* player);                    // back to the held item, out of the shield
}

using namespace ModernControls;

static_assert(kBtnCustomReadyItem == BTN_CUSTOM_READY_ITEM);
static_assert(kBtnCustomItemRow == BTN_CUSTOM_ITEM_ROW);
static_assert(kBtnCustomSword == BTN_CUSTOM_SWORD);
static_assert(kBtnCustomPrevItem == BTN_CUSTOM_PREV_ITEM);
static_assert(kBtnCLeft == BTN_CLEFT && kBtnCUp == BTN_CUP && kBtnCDown == BTN_CDOWN && kBtnCRight == BTN_CRIGHT);
static_assert(kBtnB == BTN_B && kBtnA == BTN_A && kBtnZ == BTN_Z && kBtnR == BTN_R);
static_assert(kBtnDUp == BTN_DUP && kBtnDDown == BTN_DDOWN && kBtnDLeft == BTN_DLEFT && kBtnDRight == BTN_DRIGHT);

// The 2Ship options Modern Controls is built on: always on in this fork.
static const char* const sDependencies[] = {
    "gEnhancements.Dpad.DpadEquips",
    "gEnhancements.Camera.FreeLook.Enable",
    "gEnhancements.Camera.FirstPerson.RightStickEnabled",
    "gEnhancements.Playback.CustomizeOcarinaControls",
    "gEnhancements.Playback.NoDropOcarinaInput", // notes play on the first frame of a press
};

static void EnsureDependencies() {
    bool changed = false;
    for (const char* dep : sDependencies) {
        if (!CVarGetInteger(dep, 0)) {
            CVarSetInteger(dep, 1);
            ShipInit::Init(dep); // registers that option's own hooks
            changed = true;
        }
    }
    if (changed) {
        Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    }
}

// The HUD, once: 2Ship's Widescreen preset (the HUD on the screen's edges), with the D-pad and its items on the left.
#define CVAR_HUD_SET "gModernControls.HudSet"
static void ApplyHudDefaultsOnce() {
    if (CVarGetInteger(CVAR_HUD_SET, 0)) {
        return;
    }
    static const struct {
        HudEditorElementID id;
        HudEditorElementMode mode;
    } sWidescreen[] = {
        { HUD_EDITOR_ELEMENT_B, HUD_EDITOR_ELEMENT_MODE_MOVABLE_RIGHT },
        { HUD_EDITOR_ELEMENT_C_LEFT, HUD_EDITOR_ELEMENT_MODE_MOVABLE_RIGHT },
        { HUD_EDITOR_ELEMENT_C_DOWN, HUD_EDITOR_ELEMENT_MODE_MOVABLE_RIGHT },
        { HUD_EDITOR_ELEMENT_C_RIGHT, HUD_EDITOR_ELEMENT_MODE_MOVABLE_RIGHT },
        { HUD_EDITOR_ELEMENT_A, HUD_EDITOR_ELEMENT_MODE_MOVABLE_RIGHT },
        { HUD_EDITOR_ELEMENT_C_UP, HUD_EDITOR_ELEMENT_MODE_MOVABLE_RIGHT },
        { HUD_EDITOR_ELEMENT_D_PAD, HUD_EDITOR_ELEMENT_MODE_MOVABLE_LEFT },
        { HUD_EDITOR_ELEMENT_MINIMAP, HUD_EDITOR_ELEMENT_MODE_MOVABLE_RIGHT },
        { HUD_EDITOR_ELEMENT_START, HUD_EDITOR_ELEMENT_MODE_MOVABLE_RIGHT },
        { HUD_EDITOR_ELEMENT_CARROT, HUD_EDITOR_ELEMENT_MODE_MOVABLE_43 },
        { HUD_EDITOR_ELEMENT_CLOCK, HUD_EDITOR_ELEMENT_MODE_MOVABLE_43 },
        { HUD_EDITOR_ELEMENT_HEARTS, HUD_EDITOR_ELEMENT_MODE_MOVABLE_LEFT },
        { HUD_EDITOR_ELEMENT_MAGIC_METER, HUD_EDITOR_ELEMENT_MODE_MOVABLE_LEFT },
        { HUD_EDITOR_ELEMENT_TIMERS, HUD_EDITOR_ELEMENT_MODE_MOVABLE_LEFT },
        { HUD_EDITOR_ELEMENT_TIMERS_MOON_CRASH, HUD_EDITOR_ELEMENT_MODE_MOVABLE_43 },
        { HUD_EDITOR_ELEMENT_MINIGAME_COUNTER, HUD_EDITOR_ELEMENT_MODE_MOVABLE_LEFT },
        { HUD_EDITOR_ELEMENT_RUPEE_COUNTER, HUD_EDITOR_ELEMENT_MODE_MOVABLE_LEFT },
        { HUD_EDITOR_ELEMENT_KEY_COUNTER, HUD_EDITOR_ELEMENT_MODE_MOVABLE_LEFT },
        { HUD_EDITOR_ELEMENT_SKULLTULA_COUNTER, HUD_EDITOR_ELEMENT_MODE_MOVABLE_LEFT },
    };
    for (const auto& e : sWidescreen) {
        CVarSetInteger(hudEditorElements[e.id].modeCvar, e.mode);
    }
    // Under the hearts and magic, a little in from the left edge (HUD units; movable in the HUD editor)
    CVarSetInteger(hudEditorElements[HUD_EDITOR_ELEMENT_D_PAD].xCvar, 30);
    CVarSetInteger(hudEditorElements[HUD_EDITOR_ELEMENT_D_PAD].yCvar, 62);
    CVarSetInteger(CVAR_HUD_SET, 1);
    Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
}

// The layout is written for the kind of controller connected (Switch or Xbox/PlayStation), and again whenever another
// kind is connected; the player's own rebinds stay until then.
#define CVAR_LAYOUT_FAMILY "gModernControls.LayoutFamily"
static void FollowControllerFamily() {
    int family = ModernControls_ConnectedFamily();
    if (family >= 0 && family != CVarGetInteger(CVAR_LAYOUT_FAMILY, -1)) {
        ModernControlsMapping_Apply();
        CVarSetInteger(CVAR_LAYOUT_FAMILY, family);
        Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    }
}

extern "C" int ModernControls_IsOn(void) {
    return 1; // this fork's only control scheme
}

// ---- The ready item (C-Left; Majora's shares C-button items across forms) ----

static uint8_t sPrevReadySlot = SLOT_NONE;

static uint8_t EquipItemForSlot(uint8_t slot) {
    uint8_t item = gSaveContext.save.saveInfo.inventory.items[slot];
    switch (item) { // as the pause menu equips magic arrows: the bow with that arrow
        case ITEM_ARROW_FIRE:
            return ITEM_BOW_FIRE;
        case ITEM_ARROW_ICE:
            return ITEM_BOW_ICE;
        case ITEM_ARROW_LIGHT:
            return ITEM_BOW_LIGHT;
        default:
            return item;
    }
}

// A bottle in use writes what it caught into the slot its C button holds when the action ends; changing the ready item
// meanwhile would overwrite another item.
// Only while one is in use: the bottle stays in Link's hand afterwards, and changing the ready item then puts it away.
static bool ReadyItemLocked() {
    Player* player = gPlayState != NULL ? GET_PLAYER(gPlayState) : NULL;
    if (player == NULL) {
        return false;
    }
    bool inUse = player->actionFunc == Player_Action_67 || player->actionFunc == Player_Action_68 ||
                 player->actionFunc == Player_Action_69;
    bool about = player->unk_AA5 == PLAYER_UNKAA5_5 || player->upperActionFunc == Player_UpperAction_ChangeHeldItem ||
                 (player->stateFlags3 & PLAYER_STATE3_START_CHANGING_HELD_ITEM);
    bool bottle = player->heldItemId >= ITEM_BOTTLE && player->heldItemId <= ITEM_OBABA_DRINK;
    return inUse || (about && bottle);
}

void ModernControls_EquipReadySlot(uint8_t slot) {
    uint8_t current = C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT);
    if (ReadyItemLocked() || slot == SLOT_NONE || gSaveContext.save.saveInfo.inventory.items[slot] == ITEM_NONE) {
        return;
    }
    if (slot != current) {
        sPrevReadySlot = current;
    }
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = EquipItemForSlot(slot);
    C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT) = slot;
    Interface_LoadItemIcon(gPlayState, EQUIP_SLOT_C_LEFT);
}

// ---- Gameplay input ----

static bool sInjectDpadUp = false; // a tap of D-pad Up: one press of the mask slot, given to the next input

// An item or the drawn sword and shield in hand (put away by cancel, with no swing).
static bool PlayerHoldsSomething(Player* player) {
    return player->heldItemAction != PLAYER_IA_NONE && player->heldItemId != ITEM_NONE;
}

// A lit bomb or bombchu in hand goes back to the inventory: the actor is removed before it explodes and the ammo
// it took is given back.
static bool PutBackHeldExplosive(Player* player) {
    PlayerExplosive explosive = Player_GetExplosiveHeld(player);
    if (player->heldActor == NULL ||
        (explosive != PLAYER_EXPLOSIVE_BOMB && explosive != PLAYER_EXPLOSIVE_BOMBCHU)) {
        return false;
    }
    Actor_Kill(player->heldActor);
    Player_DetachHeldActor(gPlayState, player);
    Inventory_ChangeAmmo(explosive == PLAYER_EXPLOSIVE_BOMB ? ITEM_BOMB : ITEM_BOMBCHU, 1);
    return true;
}

static bool PlayerAiming(Player* player) { // as ActiveItemOnB.cpp: aiming box, or a first-person item drawn or firing
    return player->unk_AA5 == PLAYER_UNKAA5_3 ||
           (player->unk_AA5 == PLAYER_UNKAA5_0 &&
            (player->upperActionFunc == Player_UpperAction_7 || player->upperActionFunc == Player_UpperAction_8));
}

// ---- The target button raises the shield too ----

static bool ShieldRaised(Player* player) { // the shield of the targeting stance, not the crouch
    return player->upperActionFunc == Player_UpperAction_3 || player->upperActionFunc == Player_UpperAction_4;
}

static void LowerShieldNow(Player* player) { // without its animation, so that the item or sword pressed acts at once
    player->stateFlags1 &= ~PLAYER_STATE1_400000; // first: with it, choosing the models marks the shield as held again
    func_80123C58(player);
    func_808309CC(gPlayState, player);
}

static void ShieldWhileTargeting(Player* player, Input* input) {
    constexpr uint32_t kItemButtons = BTN_B | BTN_CLEFT | BTN_CDOWN | BTN_CRIGHT | BTN_DUP | BTN_DLEFT;
    s8 held = player->heldItemAction;
    bool zora = player->transformation == PLAYER_FORM_ZORA;
    bool explosive = held >= PLAYER_IA_BOMB && held <= PLAYER_IA_BOMBCHU;

    ShieldContext c{};
    c.targetHeld = input->cur.button & BTN_Z;
    c.targeting = player->focusActor != NULL || Player_FriendlyLockOnOrParallel(player);
    c.formGuards = zora || (player->transformation == PLAYER_FORM_HUMAN && player->currentShield != PLAYER_SHIELD_NONE);
    c.itemPressed = input->press.button & kItemButtons;
    c.swordBusy = (input->cur.button & BTN_B) || player->meleeWeaponState != PLAYER_MELEE_WEAPON_STATE_0 ||
                  player->actionFunc == Player_Action_84;
    c.itemInHand = explosive ? player->heldActor != NULL
                             : held > PLAYER_IA_SWORD_TWO_HANDED && !(zora && held == PLAYER_IA_ZORA_BOOMERANG);
    c.changingItem = player->unk_AA5 != PLAYER_UNKAA5_0 || player->upperActionFunc == Player_UpperAction_ChangeHeldItem ||
                     (player->stateFlags3 & PLAYER_STATE3_START_CHANGING_HELD_ITEM);
    c.swimming = player->stateFlags1 & PLAYER_STATE1_8000000;

    if (RaiseShield(c)) {
        input->cur.button |= BTN_R;
    } else if (c.itemPressed && c.targetHeld && c.formGuards && ShieldRaised(player) && !(input->cur.button & BTN_R)) {
        LowerShieldNow(player);
    }
}

static void OnPassPlayerInputs(Input* input) {
    Player* player = GET_PLAYER(gPlayState);
    uint32_t cancelPressed = input->press.button & BTN_B;
    uint32_t cancelHeld = input->cur.button & BTN_B;

    if ((input->press.button & BTN_CUSTOM_PREV_ITEM) && sPrevReadySlot != SLOT_NONE) {
        ModernControls_EquipReadySlot(sPrevReadySlot);
    }

    input->cur.button = TranslateGameplayButtons(input->cur.button);
    input->press.button = TranslateGameplayButtons(input->press.button);
    input->rel.button = TranslateGameplayButtons(input->rel.button);

    if (sInjectDpadUp) {
        input->cur.button |= BTN_DUP;
        input->press.button |= BTN_DUP;
        sInjectDpadUp = false;
    }

    if (player == NULL) {
        return;
    }
    ShieldWhileTargeting(player, input);
    if (!(cancelPressed || cancelHeld)) {
        return;
    }
    // The other forms' B is their own move, which cancel never starts: it only takes them out of aiming it.
    bool human = player->transformation == PLAYER_FORM_HUMAN;
    if (cancelPressed && human && PutBackHeldExplosive(player)) {
        return;
    }
    if (cancelPressed && (PlayerAiming(player) || (human && PlayerHoldsSomething(player)))) {
        if (ShieldRaised(player)) {
            LowerShieldNow(player);
        }
        // The game's own B would swing the sword on the way out of the bow or hookshot; this only puts away.
        Player_UseItem(gPlayState, player, ITEM_NONE);
        return;
    }
    CancelContext c{};
    c.firstPerson = player->unk_AA5 == PLAYER_UNKAA5_1 || player->unk_AA5 == PLAYER_UNKAA5_2;
    if (PassCancel(c)) {
        input->cur.button |= cancelHeld;
        input->press.button |= cancelPressed;
    }
}

// ---- The rows ----

static std::vector<RowEntry> sRow;
static int sRowIndex = -1;
static bool sRowOpen = false;
static bool sRowIsMasks = false;
static bool sFrozeGame = false;
static bool sPrevFrameAdv = false;
static HoldTracker sMaskButton;
static RepeatStepper sRowStepper;

// Free play, with the HUD's item buttons not all switched off. Not C-Left's own status: the game greys it whenever the
// current form can't use the ready item, which is exactly when the row is needed.
static bool GameplayAllowsRow() {
    if (gPlayState == NULL || GET_PLAYER(gPlayState) == NULL) {
        return false;
    }
    bool anyItemButton = false;
    for (int b = EQUIP_SLOT_B; b <= EQUIP_SLOT_C_RIGHT; b++) {
        anyItemButton |= gSaveContext.buttonStatus[b] != BTN_DISABLED;
    }
    // Indoors the sword and most items are off while masks, the ocarina, bottles and trade items still work.
    for (int d = EQUIP_SLOT_D_RIGHT; d <= EQUIP_SLOT_D_UP; d++) {
        anyItemButton |= gSaveContext.shipSaveContext.dpad.status[d] != BTN_DISABLED;
    }
    return anyItemButton && !IS_PAUSED(&gPlayState->pauseCtx) && gPlayState->msgCtx.msgMode == MSGMODE_NONE &&
           gPlayState->csCtx.state == CS_STATE_IDLE && gPlayState->gameOverCtx.state == GAMEOVER_INACTIVE &&
           gPlayState->transitionTrigger == TRANS_TRIGGER_OFF && !Player_InCsMode(gPlayState);
}

static bool UsableByForm(uint8_t item) {
    uint8_t asEquipped = item;
    return asEquipped < ARRAY_COUNT(gPlayerFormItemRestrictions[0]) &&
           gPlayerFormItemRestrictions[GET_PLAYER_FORM][asEquipped];
}

static std::vector<RowEntry> BuildItemRow() {
    return BuildRow(gSaveContext.save.saveInfo.inventory.items, SLOT_BOTTLE_6 + 1, [](uint8_t slot, uint8_t item) {
        return slot != SLOT_OCARINA && slot != SLOT_LENS_OF_TRUTH && UsableByForm(item); // both are on the D-pad
    });
}

static std::vector<RowEntry> BuildMaskRow() {
    return BuildRow(gSaveContext.save.saveInfo.inventory.items, SLOT_MASK_FIERCE_DEITY + 1,
                    [](uint8_t slot, uint8_t item) {
                        return slot >= SLOT_MASK_POSTMAN && UsableByForm(item);
                    });
}

static void CloseRow() {
    if (sFrozeGame && gPlayState != NULL) {
        gPlayState->frameAdvCtx.enabled = sPrevFrameAdv;
    }
    sFrozeGame = false;
    sRowOpen = false;
    sRow.clear();
    sRowIndex = -1;
}

static void OpenRow(bool masks) {
    std::vector<RowEntry> row = masks ? BuildMaskRow() : BuildItemRow();
    uint8_t current =
        masks ? DPAD_SLOT_EQUIP(0, EQUIP_SLOT_D_UP) : C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT);
    int index = OpenIndex(row, current);
    if (index < 0) {
        return; // an empty row opens nowhere and freezes nothing
    }
    sRow = std::move(row);
    sRowIndex = index;
    sRowIsMasks = masks;
    sRowOpen = true;
    sInjectDpadUp = false;
    sRowStepper = RepeatStepper{};
    sPrevFrameAdv = gPlayState->frameAdvCtx.enabled;
    gPlayState->frameAdvCtx.enabled = true; // Play_Update skips the world; drawing goes on
    sFrozeGame = true;
    Audio_PlaySfx(NA_SE_SY_DECIDE);
}

static void PickRow() {
    if (sRowIndex >= 0 && sRowIndex < (int)sRow.size()) {
        RowEntry e = sRow[sRowIndex];
        if (sRowIsMasks) {
            DPAD_BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_D_UP) = e.item;
            DPAD_SLOT_EQUIP(0, EQUIP_SLOT_D_UP) = e.slot;
            Interface_Dpad_LoadItemIcon(gPlayState, EQUIP_SLOT_D_UP);
        } else {
            ModernControls_EquipReadySlot(e.slot);
        }
    }
    CloseRow();
}

static void StepRow(const Input* in) {
    // The D-pad or either stick past half deflection; held, it scrolls on as menus do.
    s8 stickX = (in->cur.right_stick_x <= -40 || in->cur.right_stick_x >= 40) ? in->cur.right_stick_x : in->cur.stick_x;
    int dir = (in->cur.button & BTN_DLEFT) ? -1 : (in->cur.button & BTN_DRIGHT) ? 1 : stickX <= -40 ? -1 : stickX >= 40 ? 1 : 0;
    int next = StepIndex(sRowIndex, sRowStepper.Update(dir), (int)sRow.size());
    if (next != sRowIndex) {
        sRowIndex = next;
        Audio_PlaySfx(NA_SE_SY_CURSOR);
    }
}

// The fixed D-pad items: the ocarina on Left and the Lens of Truth on Down, put back whenever owned.
static void ReserveDpadSlot(u8 dpadButton, u8 slot, u8 item) {
    if (gSaveContext.save.saveInfo.inventory.items[slot] == item && DPAD_BUTTON_ITEM_EQUIP(0, dpadButton) != item) {
        DPAD_BUTTON_ITEM_EQUIP(0, dpadButton) = item;
        DPAD_SLOT_EQUIP(0, dpadButton) = slot;
        Interface_Dpad_LoadItemIcon(gPlayState, dpadButton);
    }
}

// Dims a D-pad item the player can't use where they are. What the game itself disables it dims already.
extern "C" int ModernControls_DpadItemBlocked(int dpadSlot) {
    Player* player = gPlayState != NULL ? GET_PLAYER(gPlayState) : NULL;
    if (player == NULL || (dpadSlot != EQUIP_SLOT_D_UP && dpadSlot != EQUIP_SLOT_D_LEFT)) {
        return false;
    }
    bool hands = player->stateFlags1 & (PLAYER_STATE1_CARRYING_ACTOR | PLAYER_STATE1_2000 | PLAYER_STATE1_4000 |
                                        PLAYER_STATE1_200000); // carrying, hanging from or climbing onto something
    bool flower = player->stateFlags3 & (PLAYER_STATE3_100 | PLAYER_STATE3_200 | PLAYER_STATE3_2000);
    bool water = (player->stateFlags1 & PLAYER_STATE1_8000000) &&
                 DPAD_BUTTON_ITEM_EQUIP(0, dpadSlot) != ITEM_MASK_ZORA &&
                 !(player->currentBoots >= PLAYER_BOOTS_ZORA_UNDERWATER &&
                   (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND));
    return hands || flower || water;
}

// Hold targeting, once (the target button is the shield too): the file select's and the menu's own setting.
#define CVAR_HOLD_SET "gModernControls.HoldTargetSet"
static void HoldTargetingOnce() {
    if (!CVarGetInteger(CVAR_HOLD_SET, 0)) {
        gSaveContext.options.zTargetSetting = 1;
        CVarSetInteger("gSettings.ZTargetSetting", 1);
        CVarSetInteger(CVAR_HOLD_SET, 1);
        Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    }
}

// ---- Start + Select opens and closes the 2Ship menu ----

// Read from the pad itself: the game's own input is blocked while the menu is open, and Select is bound to nothing.
static bool PadHolds(SDL_GameControllerButton button) {
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        SDL_GameController* pad = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
        if (pad != nullptr && SDL_GameControllerGetButton(pad, button)) {
            return true;
        }
    }
    return false;
}

static void UpdateMenuCombo() {
    static MenuCombo sCombo;
    static bool sNavLent = false; // Menu Controller Navigation, turned on only while a menu opened this way is up
    auto window = Ship::Context::GetRawInstance()->GetWindow();
    auto menu = window->GetGui()->GetMenu();
    if (menu == nullptr) {
        return;
    }
    if (sCombo.Update(PadHolds(SDL_CONTROLLER_BUTTON_START), PadHolds(SDL_CONTROLLER_BUTTON_BACK),
                      menu->IsVisible())) {
        if (menu->IsVisible() != sCombo.target) {
            if (sCombo.target && !CVarGetInteger(CVAR_IMGUI_CONTROLLER_NAV, 0)) {
                CVarSetInteger(CVAR_IMGUI_CONTROLLER_NAV, 1);
                sNavLent = true;
            }
            sCombo.target ? menu->Show() : menu->Hide();
            window->GetMouseStateManager()->UpdateMouseCapture();
        }
        if (gGameState != NULL) { // this Start is the menu's, not the pause menu's
            Input* in = CONTROLLER1(gGameState);
            in->press.button &= ~BTN_START;
            in->cur.button &= ~BTN_START;
        }
    } else if (sNavLent && !menu->IsVisible()) {
        CVarSetInteger(CVAR_IMGUI_CONTROLLER_NAV, 0);
        sNavLent = false;
    }
}

// Runs before the game's own update (OnGameStateMainStart), on this frame's input: a Start that closes the row reaches
// the pause menu this frame, and the right stick can be taken from the camera while the row is open.
static void OnGameStateMainStart() {
    FollowControllerFamily();
    HoldTargetingOnce();
    UpdateMenuCombo();
    if (gPlayState == NULL) {
        return;
    }
    Input* in = CONTROLLER1(&gPlayState->state);
    bool allowed = GameplayAllowsRow();

    if (!IS_PAUSED(&gPlayState->pauseCtx) && Message_GetState(&gPlayState->msgCtx) == TEXT_STATE_PAUSE_MENU) {
        in->press.button = TranslateItemPromptButtons(in->press.button);
        in->cur.button = TranslateItemPromptButtons(in->cur.button);
    }

    // In the pause menu ZR equips what the cursor is on: an item as the ready item (C-Left), a mask to the mask slot.
    PauseContext* pauseCtx = &gPlayState->pauseCtx;
    if (IS_PAUSED(pauseCtx) && pauseCtx->state == PAUSE_STATE_MAIN && (in->press.button & BTN_CUSTOM_READY_ITEM)) {
        u32 equipButton = pauseCtx->pageIndex == PAUSE_ITEM ? BTN_CLEFT : pauseCtx->pageIndex == PAUSE_MASK ? BTN_DUP : 0;
        in->press.button |= equipButton;
        in->cur.button |= equipButton;
    }

    if (sRowOpen) {
        // Start, or anything that takes the game away from free play, closes the row without a pick.
        if ((in->press.button & BTN_START) || gPlayState->msgCtx.msgMode != MSGMODE_NONE ||
            gPlayState->csCtx.state != CS_STATE_IDLE || gPlayState->transitionTrigger != TRANS_TRIGGER_OFF) {
            CloseRow();
            sMaskButton = HoldTracker{};
            return;
        }
        StepRow(in);
        if (!sRowIsMasks && !(in->cur.button & BTN_CUSTOM_ITEM_ROW)) {
            PickRow();
        }
    } else if (allowed && !ReadyItemLocked() && (in->press.button & BTN_CUSTOM_ITEM_ROW)) {
        OpenRow(false);
    }

    if (!allowed && !sRowOpen) {
        sMaskButton = HoldTracker{};
    } else {
        switch (sMaskButton.Update(in->cur.button & BTN_DUP, kHoldThresholdFrames)) {
            case HoldEvent::Tap:
                sInjectDpadUp = true;
                break;
            case HoldEvent::Open:
                if (!sRowOpen) {
                    OpenRow(true);
                }
                break;
            case HoldEvent::Pick:
                if (sRowOpen && sRowIsMasks) {
                    PickRow();
                }
                break;
            default:
                break;
        }
    }

    if (allowed) {
        ReserveDpadSlot(EQUIP_SLOT_D_LEFT, SLOT_OCARINA, ITEM_OCARINA_OF_TIME);
        ReserveDpadSlot(EQUIP_SLOT_D_DOWN, SLOT_LENS_OF_TRUTH, ITEM_LENS_OF_TRUTH);
    }
    if (sRowOpen) { // the row has the stick: the camera (still updated while frozen) must not turn
        in->cur.right_stick_x = 0;
        in->cur.right_stick_y = 0;
    }
}

ModernRowView ModernControls_GetRowView() {
    return { sRowOpen, &sRow, sRowIndex, sRowIsMasks };
}

void RegisterModernControls() {
    EnsureDependencies();
    ApplyHudDefaultsOnce();
    COND_HOOK(OnPassPlayerInputs, true, OnPassPlayerInputs);
    // Cancel puts away in human form, so A no longer offers "Put Away" there.
    COND_VB_SHOULD(VB_SHOULD_PUTAWAY, true, {
        if (GET_PLAYER(gPlayState)->transformation == PLAYER_FORM_HUMAN) {
            *should = false;
        }
    });
    // Pause menu: on the Item page nothing goes to the D-pad (its slots are fixed or Tatl's), and the ocarina and the
    // Lens of Truth, which have their own D-pad buttons, never become the ready item; on the Mask page masks go to
    // D-pad Up only.
    COND_VB_SHOULD(VB_KALEIDO_EQUIP_ITEM_TO_BUTTON, true, {
        va_arg(args, int); // cursorSlot
        u16 cursorItem = va_arg(args, int);
        PauseContext* pauseCtx = &gPlayState->pauseCtx;
        bool toDpad = pauseCtx->equipTargetCBtn >= PAUSE_EQUIP_D_RIGHT && pauseCtx->equipTargetCBtn <= PAUSE_EQUIP_D_UP;
        if (pauseCtx->pageIndex == PAUSE_MASK) { // masks go to the mask slot (D-pad Up) only
            if (toDpad && pauseCtx->equipTargetCBtn != PAUSE_EQUIP_D_UP) {
                Audio_PlaySfx(NA_SE_SY_ERROR);
                *should = false;
            }
            return;
        }
        if (pauseCtx->pageIndex != PAUSE_ITEM) {
            return;
        }
        bool fixedItem = cursorItem == ITEM_OCARINA_OF_TIME || cursorItem == ITEM_LENS_OF_TRUTH;
        if (toDpad || fixedItem) {
            Audio_PlaySfx(NA_SE_SY_ERROR);
            *should = false;
        }
    });
    COND_HOOK(OnGameStateMainStart, true, OnGameStateMainStart);
    COND_HOOK(OnOpenText, true, [](u16* textId, bool* loadFromMessageTable) {
        if (!*loadFromMessageTable || gPlayState == NULL || gSaveContext.options.language == LANGUAGE_JPN) {
            return;
        }
        uint16_t id = *textId;
        bool ours = (id >= 0x0014 && id <= 0x008E) || (id >= 0x1700 && id <= 0x1748) || id == 0x1B59 || id == 0x1B5A ||
                    id == 0x09E3;
        if (!ours) {
            return;
        }
        CustomMessage::Entry entry = CustomMessage::LoadVanillaMessageTableEntry(id);
        std::string text = ModernText(id, entry.msg);
        if (text != entry.msg) {
            entry.msg = text;
            entry.autoFormat = false; // already in the game's own codes
            CustomMessage::LoadCustomMessageIntoFont(entry);
            *loadFromMessageTable = false;
        }
    });
    COND_HOOK(OnPlayDestroy, true, []() { CloseRow(); });
    COND_HOOK(OnSceneInit, true, [](s8, s8) { CloseRow(); });
}

static RegisterShipInitFunc initFunc(RegisterModernControls);
