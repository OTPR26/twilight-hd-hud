#include "config.hpp"
#include "dual_screen.hpp"
#include "wolf_touch_icons.hpp"
#include "localized_labels.hpp"
#include "action_prompt_layout.hpp"
#include "collection_layout.hpp"
#include "controller_prompts.hpp"
#include "companion_item_help.hpp"
#include "diamond_layout.hpp"
#include "dungeon_map_layout.hpp"
#include "overworld_map_layout.hpp"
#include "map_palette.hpp"
#include "map_responsive_layout.hpp"
#include "dialogue_text_layout.hpp"
#include "font_override.hpp"
#include "file_select_layout.hpp"
#include "hud_layout.hpp"
#include "hud_visibility.hpp"
#include "input_gate.hpp"
#include "menu_shortcuts.hpp"
#include "dpad_map_policy.hpp"
#include "map_touch_portals.hpp"
#include "menu_input_state.hpp"
#include "dungeon_map_input.hpp"
#include "item_help_text.hpp"
#include "wallet_description.hpp"
#include "item_bank_layout.hpp"
#include "service_imports.hpp"
#include "touch_input_state.hpp"
#include "ui_refinements.hpp"

#include "global.h"
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
#include "dusk/ui/controls.hpp"
// The host's touch_controls.hpp pulls in RmlUi, which the minimal mod SDK
// does not ship. Keep these matching API declarations local to mobile builds.
namespace dusk::ui {
enum class ControlOverride { Default, Action };
class TouchControls;
}
#endif
#include "Z2AudioLib/Z2AudioMgr.h"
#include "Z2AudioLib/Z2SeMgr.h"
#include "d/actor/d_a_alink.h"
#include "d/d_com_inf_game.h"
#include "d/d_bright_check.h"
#include "d/d_kantera_icon_meter.h"
#include "d/d_item.h"
#include "d/d_item_data.h"
#include "d/d_lib.h"
#include "d/d_meter_HIO.h"
#include "d/d_meter_haihai.h"
#include "d/d_meter_hakusha.h"
#include "d/d_meter2.h"
#include "d/d_meter2_info.h"
#include "d/d_pane_class.h"
#include "d/d_msg_object.h"
#include "d/d_msg_scrn_howl.h"
#include "d/d_msg_scrn_item.h"
#include "d/d_msg_scrn_talk.h"
#include "JSystem/J2DGraph/J2DPane.h"
#include "JSystem/J2DGraph/J2DScreen.h"
#include "JSystem/J2DGraph/J2DPicture.h"
#include "JSystem/J2DGraph/J2DTextBox.h"
#include "JSystem/J2DGraph/J2DWindow.h"
#include "JSystem/J2DGraph/J2DOrthoGraph.h"
#include "JSystem/JKernel/JKRExpHeap.h"
#include "JSystem/JUtility/JUTFont.h"
#include "JSystem/JUtility/JUTResFont.h"
#define private public
#include "d/d_menu_window.h"
#include "JSystem/J2DGraph/J2DPrint.h"
#include "d/d_msg_class.h"
#include "d/d_menu_item_explain.h"
#include "d/d_msg_out_font.h"
#include "d/d_msg_scrn_3select.h"
#include "d/d_msg_scrn_explain.h"
#include "d/d_msg_string.h"
#include "d/d_select_cursor.h"
#define PaneCache FileSelectPaneCache
#include "d/d_file_select.h"
#undef PaneCache
#include "d/d_file_sel_info.h"
#include "d/d_file_sel_warning.h"
#include "d/d_menu_save.h"
#include "d/d_menu_collect.h"
#include "d/d_menu_letter.h"
#include "d/d_menu_fishing.h"
#include "d/d_menu_skill.h"
#include "d/d_menu_insect.h"
#include "d/d_menu_fmap.h"
#include "d/d_menu_fmap2D.h"
#include "d/d_menu_fmap_map.h"
#include "d/d_menu_dmap.h"
#include "d/d_menu_option.h"
#include "d/d_menu_ring.h"
#include "d/d_meter_map.h"
#include "d/d_meter_button.h"
#include "d/d_meter2_draw.h"
#undef private
#include "dolphin/pad.h"
#include "m_Do/m_Do_controller_pad.h"
#include "m_Do/m_Do_ext.h"
#include "m_Do/m_Do_graphic.h"
#include "mods/service.hpp"
#include "mods/svc/hook.h"
#include "mods/svc/hook.hpp"
#include "mods/svc/resource.h"
#include "dusk/menu_pointer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include <memory>

namespace twilight_hd_hud {
namespace {

DualScreenHost s_dualScreenHost;

void* resolve_host_symbol(const char* name) {
        void* address = nullptr;
        HookSymbolFlags flags{};
        return svc_hook->resolve(mod_ctx, name, &address, &flags) == MOD_OK ?
            address : nullptr;
}

std::array<J2DPicture*, 2> s_companionShoulders{};
std::array<J2DPicture*, 2> s_companionFaceBackings{};
J2DPicture* s_companionBackdrop = nullptr;
J2DPicture* s_companionSymbol = nullptr;
ResourceBuffer s_companionSymbolResources[2][4]{};
ResourceBuffer s_companionWolfPortraitResource = RESOURCE_BUFFER_INIT;
f32* s_companionWolfBlend = nullptr;
f32 (*s_companionMeasureText)(f32, const char*) = nullptr;
bool (*s_companionItemUsable)(dMeter2Draw_c*, int) = nullptr;


void resolve_dual_screen_host() {
    s_dualScreenHost = {};
    s_companionItemUsable = nullptr;
    s_companionMeasureText = nullptr;
    s_companionWolfBlend = nullptr;
    if (!dual_screen_compatibility_enabled()) {
        svc_log->info(mod_ctx, "Dual-screen compatibility disabled by setting");
        return;
    }
    s_dualScreenHost.hudOnCompanion = reinterpret_cast<DualScreenHost::HudQuery>(
        resolve_host_symbol("dusk::dualscreen::hudOnCompanion"));
    s_dualScreenHost.slotTriggerBits = reinterpret_cast<DualScreenHost::SlotQuery>(
        resolve_host_symbol("dusk::companion::slotTriggerBits"));
    s_dualScreenHost.slotHoldBits = reinterpret_cast<DualScreenHost::SlotQuery>(
        resolve_host_symbol("dusk::companion::slotHoldBits"));

    s_companionItemUsable = reinterpret_cast<decltype(s_companionItemUsable)>(
        resolve_host_symbol("dMeter2Draw_c::isItemUsable"));
    s_companionMeasureText = reinterpret_cast<f32 (*)(f32, const char*)>(
        resolve_host_symbol("dusk::companion::measureText"));
    s_companionWolfBlend = static_cast<f32*>(resolve_host_symbol("dusk::companion::s_wolfBlend"));
    if (s_dualScreenHost.hudOnCompanion != nullptr) {
        svc_log->info(mod_ctx, "Dual-screen host interface detected; HUD mode follows host settings");
    }
}


bool use_mod_item_slot() {
    return feature_enabled(Feature::ThirdItemSlot) &&
        !s_dualScreenHost.owns_item_slots();
}

std::string localized_label(MenuLabel label) {
    char text[512]{};
    dMeter2Info_getStringKanji(static_cast<u32>(label), text, nullptr);
    return single_line_label(text);
}

constexpr u8 kZItemSlot = SELECT_ITEM_DOWN;
// SDL_GamepadButton values are ABI-stable; the shoulders are L/R (L1/R1).
constexpr s32 kSdlLeftShoulderButton = 9;
constexpr s32 kSdlRightShoulderButton = 10;
constexpr s32 kSdlDpadUpButton = 11;
constexpr s32 kSdlDpadDownButton = 12;
constexpr s32 kSdlDpadLeftButton = 13;
constexpr s32 kSdlDpadRightButton = 14;
constexpr s32 kSdlLeftTriggerAxis = 4;
constexpr s32 kSdlRightTriggerAxis = 5;
constexpr s16 kSdlTriggerThreshold = 16384;
constexpr int kExtendedSelectItemCount = 3;
constexpr int kSelectItemNotFound = 3;
constexpr int kItemProcBootsEquip = 1;
int s_descenderCorrectionDrawDepth = 0;
dFile_select_c* s_activeFileSelect = nullptr;
bool s_fileSelectScreenActive = false;
bool s_fileSelectYesNoLayoutReady = false;
bool s_fileSelectStylePending = false;
f32 s_fileSelectYesNoX[2] = {};
f32 s_fileSelectYesNoY[2] = {};

struct WolfIconLayout {
    f32 offsetX;
    f32 offsetY;
    f32 size;
    f32 opacity;
};

constexpr WolfIconLayout kDigIconLayout = {-22.5f, 6.5f, 23.0f, 255.0f};
constexpr WolfIconLayout kSenseIconLayout = {-26.2f, -23.2f, 18.4f, 255.0f};
constexpr WolfIconLayout kAttackIconLayout = {6.0f, -37.0f, 22.0f, 220.0f};

DEFINE_HOOK(&dComIfGp_getSelectItem, GetSelectItemHook);
DEFINE_HOOK(&dComIfGp_setSelectItem, SetSelectItemHook);
DEFINE_HOOK(&dComIfGs_setSelectItemIndex, SetSelectItemIndexHook);
DEFINE_HOOK(&dMenu_Ring_c::_create, RingCreateHook);
DEFINE_HOOK(&dMw_c::dMw_ring_delete, MenuRingDeleteHook);
DEFINE_HOOK(&dMenu_Ring_c::_draw, RingDrawHook);
DEFINE_HOOK(&dMenu_Ring_c::_move, RingMoveHook);
DEFINE_HOOK(&dMenu_Ring_c::setRotate, RingRotateHook);
DEFINE_HOOK(&dMenu_Ring_c::getStickInfo, RingStickHook);
DEFINE_HOOK(&dMenu_Ring_c::stick_wait_init, RingWaitInitHook);
DEFINE_HOOK(&dMenu_Ring_c::isMoveEnd, RingMoveEndHook);
DEFINE_HOOK(&dMenu_Ring_c::setActiveCursor, RingSetActiveCursorHook);
DEFINE_HOOK(&dMenu_Ring_c::setMixMessage, RingSetMixMessageHook);
DEFINE_HOOK(&dMenu_Ring_c::isMixItemOn, RingIsMixItemOnHook);
DEFINE_HOOK(&dMenu_Ring_c::isMixItemOff, RingIsMixItemOffHook);
DEFINE_HOOK(&dMenu_ItemExplain_c::draw, ItemExplainDrawHook);
DEFINE_HOOK(&JMessage::TControl::setMessageCode_inSequence_, ItemHelpMessageHook);
DEFINE_HOOK(&dMsgObject_c::setMessageIndex, ItemGetMessageIndexHook);
DEFINE_HOOK(&dMsgObject_c::setMessageIndexDemo, ItemGetMessageIndexDemoHook);
DEFINE_HOOK(&dMeterButton_c::_execute, MeterButtonExecuteHook);
DEFINE_HOOK(&dMeterButton_c::_create, MeterButtonCreateHook);
DEFINE_HOOK(&dMeterButton_c::_delete, MeterButtonDeleteHook);
DEFINE_HOOK(&dMeterButton_c::draw, MeterButtonDrawHook);
DEFINE_HOOK(&dMeter2Draw_c::draw, MeterDrawHook);
DEFINE_HOOK(&dMeterHakusha_c::draw, HorseSpurDrawHook);
DEFINE_HOOK(&dMeter2Draw_c::drawButtonCross, MeterDrawButtonCrossHook);
DEFINE_HOOK(&dMeter2Draw_c::drawButtonZ, MeterDrawButtonZHook);
DEFINE_HOOK(&dMeter2Draw_c::drawKanteraMeter, MeterDrawKanteraMeterHook);
DEFINE_HOOK(&dMeter2_c::moveButtonCross, MeterMoveButtonCrossHook);
DEFINE_HOOK(&dMeter2Draw_c::drawKanteraScreen, MeterGaugeScreenHook);
DEFINE_HOOK(&J2DScreen::draw, ScreenDrawHook);
DEFINE_HOOK(&dMsgObject_c::_draw, MessageObjectDrawHook);
DEFINE_HOOK(&dMsgScrnBase_c::draw, MessageScreenDrawHook);
DEFINE_HOOK(&dMsgScrnItem_c::drawSelf, ItemMessageDrawHook);
DEFINE_HOOK(&dMeter2Draw_c::setButtonIconMidonaAlpha, MeterMidnaAlphaHook);
DEFINE_HOOK(&dMeterMap_c::draw, MeterMapDrawHook);
DEFINE_HOOK(&dMeterMap_c::ctrlShowMap, MeterMapCtrlShowHook);
DEFINE_HOOK(&dMenu_Collect2D_c::_create, CollectCreateHook);
DEFINE_HOOK(&dMenu_Collect2D_c::_move, CollectMoveHook);
DEFINE_HOOK(&dMenu_Collect2D_c::_draw, CollectDrawHook);
DEFINE_HOOK(&dMenu_Collect2D_c::_delete, CollectDeleteHook);
DEFINE_HOOK(&dMenu_Collect2D_c::cursorMove, CollectCursorHook);
DEFINE_HOOK(&dMenu_Collect3D_c::_move, CollectModelMoveHook);
DEFINE_HOOK(&daAlink_c::statusWindowExecute, CollectLinkPoseHook);
DEFINE_HOOK(&dMenu_Collect3D_c::setupItem3D, CollectProjectionHook);
DEFINE_HOOK(&dMenu_Collect3D_c::toItem3Dpos, CollectPositionHook);
DEFINE_HOOK(&jmessage_string_tMeasureProcessor::do_tag, CollectIconMeasureHook);
DEFINE_HOOK(&jmessage_string_tRenderingProcessor::do_outfont, CollectIconRenderHook);
DEFINE_HOOK(&J2DPrint::parse, CollectTextParseHook);
DEFINE_HOOK(&J2DPrint::doEscapeCode, CollectTextEscapeHook);
DEFINE_HOOK(&dMsgString_c::drawOutFontLocal, CollectOutFontDrawHook);
#if defined(_WIN32)
DEFINE_HOOK(&dMenu_Collect2D_c::menuCollectWide, CollectWideHook);
#endif
DEFINE_HOOK(&dMenu_Letter_c::_create, LetterCreateHook);
DEFINE_HOOK(&dMenu_Letter_c::_move, LetterMoveHook);
DEFINE_HOOK(&dMenu_Letter_c::_draw, LetterDrawHook);
DEFINE_HOOK(&dMenu_Letter_c::wait_move, LetterWaitMoveHook);
DEFINE_HOOK(&dMenu_Fishing_c::_create, FishingCreateHook);
DEFINE_HOOK(&dMenu_Fishing_c::_move, FishingMoveHook);
DEFINE_HOOK(&dMenu_Fishing_c::_draw, FishingDrawHook);
DEFINE_HOOK(&dMenu_Skill_c::_create, SkillCreateHook);
DEFINE_HOOK(&dMenu_Skill_c::_move, SkillMoveHook);
DEFINE_HOOK(&dMenu_Skill_c::wait_move, SkillWaitMoveHook);
DEFINE_HOOK(&dMenu_Skill_c::_draw, SkillDrawHook);
DEFINE_HOOK(&dMenu_Insect_c::_create, InsectCreateHook);
DEFINE_HOOK(&dMenu_Insect_c::_move, InsectMoveHook);
DEFINE_HOOK(&dMenu_Insect_c::wait_move, InsectWaitMoveHook);
DEFINE_HOOK(&dMenu_Insect_c::_draw, InsectDrawHook);
DEFINE_HOOK(&dSelect_cursor_c::draw, SelectCursorDrawHook);
DEFINE_HOOK(&dSelect_cursor_c::update, SelectCursorUpdateHook);
DEFINE_HOOK(&dMsgScrn3Select_c::draw, ThreeSelectDrawHook);
DEFINE_HOOK(&dMsgScrnExplain_c::draw, ExplainDrawHook);
DEFINE_HOOK(&dMenu_Fmap_c::_move, FmapMoveHook);
DEFINE_HOOK(&dMenu_Fmap_c::_draw, FmapDrawHook);
#if defined(_MSC_VER)
// Resolve the same native functions without MSVC's non-constant member pointers.
DEFINE_HOOK_SYMBOL("dMenu_Fmap2DBack_c::draw", void(dMenu_Fmap2DBack_c*), FmapBackDrawHook);
DEFINE_HOOK_SYMBOL("dMenu_Fmap2DBack_c::regionTextureDraw", void(dMenu_Fmap2DBack_c*), FmapRegionDrawHook);
#else
DEFINE_HOOK(&dMenu_Fmap2DBack_c::draw, FmapBackDrawHook);
DEFINE_HOOK(&dMenu_Fmap2DBack_c::regionTextureDraw, FmapRegionDrawHook);
#endif
DEFINE_HOOK(&J2DGrafContext::setScissor, FmapScissorHook);
DEFINE_HOOK(&dMenu_Fmap_c::getNextStatus, FmapNextStatusHook);
DEFINE_HOOK(&dMenu_Fmap2DTop_c::draw, FmapTopDrawHook);
DEFINE_HOOK(&renderingFmap_c::preDrawPath, FmapPaletteHook);
DEFINE_HOOK(&dMenu_Dmap_c::_draw, DmapDrawHook);
DEFINE_HOOK(&dMenu_Dmap_c::getNextStatus, DmapNextStatusHook);
#if defined(_MSC_VER)
// MSVC cannot constant-initialize these multiple-inheritance member pointers.
// The SDK resolves their unique qualified names to the same native functions.
DEFINE_HOOK_SYMBOL("dMenu_DmapBg_c::draw", void(dMenu_DmapBg_c*), DmapBgDrawHook);
DEFINE_HOOK_SYMBOL("dMenu_DmapBg_c::dMapBgWide", void(dMenu_DmapBg_c*), DmapWideHook);
#else
DEFINE_HOOK(&dMenu_DmapBg_c::draw, DmapBgDrawHook);
DEFINE_HOOK(&dMenu_DmapBg_c::dMapBgWide, DmapWideHook);
#endif
DEFINE_HOOK((static_cast<void (J2DPicture::*)(f32, f32, f32, f32, bool, bool, bool)>(&J2DPicture::draw)), DmapPoeIconDrawHook);
DEFINE_HOOK((static_cast<void (J2DTextBox::*)(f32, f32, f32, J2DTextBoxHBinding)>(&J2DTextBox::draw)), DmapPoeTextDrawHook);
DEFINE_HOOK(&dMenu_Option_c::_create, OptionCreateHook);
DEFINE_HOOK(&dMenu_Option_c::_move, OptionMoveHook);
DEFINE_HOOK(&dMenu_Option_c::vib_move, OptionVibrationMoveHook);
DEFINE_HOOK(&dMenu_Option_c::_draw, OptionDrawHook);
DEFINE_HOOK(&dMenu_Option_c::drawHaihai, OptionDrawArrowsHook);
DEFINE_HOOK(&dBrightCheck_c::screenSet, BrightCheckScreenSetHook);
DEFINE_HOOK(&dBrightCheck_c::_draw, BrightCheckDrawHook);
DEFINE_HOOK(&JUTResFont::drawChar_scale, ResFontDrawCharHook);
DEFINE_HOOK(&dFile_select_c::_create, FileSelectCreateHook);
DEFINE_HOOK(&dFile_select_c::_draw, FileSelectDrawHook);
DEFINE_HOOK(&dDlst_FileSel_c::draw, FileSelectMainDrawHook);
DEFINE_HOOK(&dDlst_FileSel3m_c::draw, FileSelectActionDrawHook);
DEFINE_HOOK(&dMenu_save_c::screenSet, SaveMenuScreenSetHook);
DEFINE_HOOK(&dMenu_save_c::_delete, SaveMenuDeleteHook);
DEFINE_HOOK(&dMenu_save_c::_draw2, SaveMenuDrawHook);
DEFINE_HOOK(&dMenu_save_c::menuSaveWide, SaveMenuWideHook);
DEFINE_HOOK(&dDlst_MenuSave_c::draw, SaveDlstDrawHook);
DEFINE_HOOK(&dMw_c::_execute, MenuWindowExecuteHook);
DEFINE_HOOK(&daAlink_c::midnaTalkTrigger, MidnaTalkTriggerHook);
DEFINE_HOOK(&daAlink_c::itemActionTrigger, ItemActionTriggerHook);
DEFINE_HOOK(&daAlink_c::setStickData, SetStickDataHook);
DEFINE_HOOK(&mDoCPd_c::read, PadReadHook);
#if !defined(_WIN32)
DEFINE_HOOK(&PADSetVirtualStatus, PadSetVirtualStatusHook);
DEFINE_HOOK(&PADClearVirtualStatus, PadClearVirtualStatusHook);
#endif
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
DEFINE_HOOK_SYMBOL("_ZN4dusk2ui20set_control_overrideENS0_7ControlENS0_15ControlOverrideE",
    void(dusk::ui::Control, dusk::ui::ControlOverride), TouchSetControlOverrideHook);
DEFINE_HOOK_SYMBOL("_ZN4dusk2ui13TouchControls17sync_visual_stateEv",
    void(dusk::ui::TouchControls*), TouchSyncVisualStateHook);
#endif
#if !defined(__APPLE__) || !TARGET_OS_IPHONE
DEFINE_HOOK_SYMBOL("dusk::ui::midna_icon_source",
    std::string(), TouchZIconSourceHook);
#endif
DEFINE_HOOK_SYMBOL("dusk::companion::drawItemInfo",
    void(f32, f32, f32, f32), CompanionItemInfoHook);
DEFINE_HOOK_SYMBOL("dusk::companion::drawTransformCorner",
    void(f32, f32, f32, f32), CompanionTransformHook);
DEFINE_HOOK_SYMBOL("dusk::companion::dmapFloorFaceTimgSharp",
    const ResTIMG*(bool), CompanionTransformFaceHook);
DEFINE_HOOK_SYMBOL("dMeter2Info_c::getStringFull",
    void(dMeter2Info_c*, u32, char*, int, int), CompanionItemTextHook);
DEFINE_HOOK_SYMBOL("dusk::companion::drawTextEllipsized",
    void(f32, f32, f32, f32, u32, const char*), CompanionEquipHintHook);
DEFINE_HOOK_SYMBOL("dusk::companion::drawBackdrop",
    void(f32, f32), CompanionBackdropHook);
DEFINE_HOOK_SYMBOL("dusk::companion::drawButtonCircleBase",
    void(dMeter2Draw_c*, int, f32, f32, f32), CompanionCircleHook);
DEFINE_HOOK_SYMBOL("dusk::companion::drawFunctionalItemButtons",
    void(dMeter2Draw_c*, f32, f32, f32), CompanionFaceLabelsHook);
DEFINE_HOOK_SYMBOL("dusk::companion::drawFunctionalSlotCorners",
    void(dMeter2Draw_c*, f32, f32, f32, f32, f32, f32), CompanionSlotsHook);
DEFINE_HOOK_SYMBOL("dusk::companion::drawFunctionalZCorner",
    void(dMeter2Draw_c*, f32, f32, f32, f32), CompanionMidnaHook);
DEFINE_HOOK_SYMBOL("dusk::companion::drawBeveledCornerButton",
    void(f32, f32, f32, f32, bool, int), CompanionPlateHook);
DEFINE_HOOK_SYMBOL("dusk::companion::drawPaneComposite",
    void(J2DPane*, f32, f32, f32, f32, u8, bool, bool, f32*, bool), CompanionCompositeHook);
DEFINE_HOOK_SYMBOL("dusk::getActionBindHold", bool(int, u32), CompanionItemHoldHook);
DEFINE_HOOK(&daAlink_c::checkItemButtonChange, CheckItemButtonChangeHook);
DEFINE_HOOK(&daAlink_c::checkItemChangeFromButton, CheckItemChangeFromButtonHook);
DEFINE_HOOK(&daAlink_c::checkSetItemTrigger, CheckSetItemTriggerHook);
DEFINE_HOOK(&daAlink_c::checkItemSetButton, CheckItemSetButtonHook);
DEFINE_HOOK(&daAlink_c::checkNewItemChange, CheckNewItemChangeHook);
DEFINE_HOOK(&daAlink_c::procFishingFoodInit, FishingFoodInitHook);
DEFINE_HOOK(&daAlink_c::orderTalk, OrderTalkHook);
DEFINE_HOOK(&dEvt_control_c::talkXyCheck, TalkItemCheckHook);
DEFINE_HOOK(&dEvt_control_c::entry, TalkQueueEntryHook);
DEFINE_HOOK(&daAlink_c::setHeavyBoots, SetHeavyBootsHook);
DEFINE_HOOK(&daAlink_c::execute, PlayerExecuteHook);

struct PendingAssign {
    dMenu_Ring_c* ring = nullptr;
    u8 targetSlot = dItemNo_NONE_e;
    u8 selectedSlot = dItemNo_NONE_e;
    u8 oldTargetSlot = dItemNo_NONE_e;
    u8 oldTargetMix = dItemNo_NONE_e;
    bool active = false;
};

PendingAssign s_pendingAssign;

struct RingZButtonPrompt {
    dMenu_Ring_c* ring = nullptr;
    J2DScreen* screen = nullptr;
    CPaneMgr* button = nullptr;
    J2DPicture* buttonX = nullptr;
    J2DPicture* buttonY = nullptr;
    J2DPicture* buttonR = nullptr;
    J2DTextBox* comboZL = nullptr;
};

RingZButtonPrompt s_ringZPrompt;
alignas(32) u8 s_zHudItemTexBuf[2][2][0xC00];
u8 s_zHudItemTexPage = 0;
u8 s_zHudLastItem = dItemNo_NONE_e;
dMeter2Draw_c* s_zHudItemMeter = nullptr;
bool s_zHudItemUsable = false;
J2DPicture* s_zItemNumTex[3] = {};
J2DPicture* s_rupeeDigitTex[4] = {};
J2DPicture* s_wiiURButtonPicture = nullptr;
ResourceBuffer s_senseIconResource = RESOURCE_BUFFER_INIT;
J2DPicture* s_senseIconPicture = nullptr;
ResourceBuffer s_digIconResource = RESOURCE_BUFFER_INIT;
J2DPicture* s_digIconPicture = nullptr;
ResourceBuffer s_attackIconResource = RESOURCE_BUFFER_INIT;
J2DPicture* s_attackIconPicture = nullptr;
ResourceBuffer s_tphdMapIconResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_playStationDpadResources[2] = {RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT};
J2DPicture* s_playStationDpadPictures[2]{};
J2DPicture* s_tphdMapIconPicture = nullptr;
ResourceBuffer s_faceButtonAResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_faceButtonBResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_blackProFaceButtonResources[4] = {
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
};
ResourceBuffer s_playStationFaceButtonResources[3][4] = {
    {RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
        RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT},
    {RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
        RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT},
    {RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
        RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT},
};
ResourceBuffer s_playStationShoulderButtonResources[2][3] = {
    {RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT},
    {RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT},
};
ResourceBuffer s_playStationL1ButtonResources[2] = {
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
};
ResourceBuffer s_xboxShoulderButtonResources[2][4] = {
    {RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT},
    {RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT},
};
ResourceBuffer s_blackProBlankFaceButtonResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_silverBlankFaceButtonResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_blankShoulderResources[5] = {
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
};
ResourceBuffer s_blackProShoulderButtonResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_lShoulderButtonResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_blackProLShoulderButtonResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_zlShoulderButtonResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_blackProZlShoulderButtonResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_zrShoulderButtonResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_blackProZrShoulderButtonResource = RESOURCE_BUFFER_INIT;
J2DScreen* s_contextRButtonScreen = nullptr;
ResTIMG const* s_contextRButtonTexture = nullptr;
bool s_contextRButtonReplaced = false;
struct ContextRPictureState {
    J2DPane* pane = nullptr;
    bool visible = false;
};
std::array<ContextRPictureState, 8> s_contextRPictureStates = {};
std::size_t s_contextRPictureStateCount = 0;
ResourceBuffer s_collectBackgroundResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_collectParchmentResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_collectBannerResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_collectEquipmentFrameResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_dmapFrameResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fmapFrameResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fmapBannerPatternResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fmapPortalResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_dmapBackDpadResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_itemBankCellResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_itemBankCircleResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_itemBankShadowResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_collectMenuButtonResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fishJournalSeamResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fishJournalSelectionResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fishJournalDividerResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fishJournalRecordValueResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fishJournalRuleResource = RESOURCE_BUFFER_INIT;
// Save-data species order, not the journal's visual book order.
constexpr const char* kFishArtworkNames[6] = {
    "hyrule-bass", "hylian-loach", "hylian-pike",
    "ordon-catfish", "reekfish", "greengill",
};
ResourceBuffer s_fishArtworkResources[6] = {
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
};
ResourceBuffer s_lettersCornerResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_lettersScrollArrowResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_lettersScrollStateResources[11] = {
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
};
ResourceBuffer s_goldenBugMaleResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_goldenBugFemaleResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_goldenBugConnectorResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_hiddenSkillPanelResources[7] = {
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
    RESOURCE_BUFFER_INIT,
};
ResourceBuffer s_fileSelectBackgroundResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fileSelectRowResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fileSelectSelectedRowResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_midnaChoiceRowResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_midnaChoiceSelectedRowResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fileSelectRowShadowResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fileSelectClearRowResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fileSelectTitleRulesResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fileSelectPromptFlourishResource = RESOURCE_BUFFER_INIT;
ResourceBuffer s_fileSelectNumberResources[3] = {
    RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT, RESOURCE_BUFFER_INIT,
};
dMenu_save_c* s_activeSaveMenu = nullptr;
dMenu_Collect2D_c* s_activeCollectMenu = nullptr;
dMenu_Insect_c* s_activeGoldenBugsDrawMenu = nullptr;
f32 s_goldenBugsExplainAlpha = 0.0f;
bool s_goldenBugsExplainAlphaSuppressed = false;
bool s_goldenBugsChoiceDraw = false;
dSelect_cursor_c* s_activeThreeSelectCursor = nullptr;
J2DPicture* s_activeThreeSelectFrame = nullptr;
J2DPicture* s_collectTitleFrame = nullptr;
J2DPicture* s_collectSaveFrame = nullptr;
J2DPicture* s_collectOptionsFrame = nullptr;
J2DPicture* s_collectTopRule = nullptr;
J2DPicture* s_collectBottomRule = nullptr;
J2DPicture* s_collectTopRuleInner = nullptr;
J2DPicture* s_collectBottomRuleInner = nullptr;
J2DTextBox* s_collectTitleLabel = nullptr;
struct CollectPromptWidthState {
    J2DScreen* screen = nullptr;
    f32 rightOffset = 0.0f;
};
std::array<CollectPromptWidthState, 8> s_collectPromptWidthStates = {};
std::size_t s_nextCollectPromptWidthState = 0;
bool s_collectLayoutReady = false;
dMeter2Draw_c* s_wiiURButtonMeter = nullptr;
dKantera_icon_c* s_zOilMeter = nullptr;
struct GaugeDrawState {
    dMeter2Draw_c* meter = nullptr;
    J2DPane* pane = nullptr;
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
};
GaugeDrawState s_gaugeDraw;
daAlink_c* s_zHeavyBootsGuardLink = nullptr;
bool s_zHeavyBootsManualToggleOff = false;
bool s_zHeavyBootsWaitRelease = false;
u8 s_zHeavyBootsGuardFrames = 0;
bool s_fixedMidnaHeld = false;
bool s_fixedMidnaTrig = false;
bool s_fixedOpenMapTrig = false;
bool s_fixedToggleMinimapTrig = false;
bool s_combinedMapMinimapTrig = false;
bool s_rightShoulderHeld = false;
bool s_rightShoulderTrig = false;
TouchInputState s_touchInput;
bool s_touchMidnaTrig = false;
// midna_icon_source() is queried once per active touch-overlay update. Keep a
// small grace window because the Rml and game HUD draws are not guaranteed to
// occur in the same order every frame.
u8 s_touchControlsActiveFrames = 0;
#if defined(__APPLE__) && TARGET_OS_IPHONE
using GetTouchEquipTargetFn = bool (*)(int, dusk::ui::EquipTarget&) noexcept;
GetTouchEquipTargetFn s_getTouchEquipTarget = nullptr;
#endif
dMeter2Draw_c* s_touchHudMeter = nullptr;
bool s_touchControlsWereActive = false;
bool s_fixedZlHeld = false;
bool s_fixedZlTrig = false;
bool s_fixedZrHeld = false;
bool s_fixedZrTrig = false;
u32 s_menuWindowSuppressedHeld = 0;
u32 s_menuWindowSuppressedTrig = 0;
u32 s_menuWindowRestoreMask = 0;
dMenu_Dmap_c* s_dmapInputScope = nullptr;
bool s_dmapBackTriggered = false;
dMenu_Fmap_c* s_fmapInputScope = nullptr;
bool s_fmapBackTriggered = false;
bool s_fmapCloseInjected = false;
u32 s_fmapCloseOriginalTrig = 0;
InputGate s_inputGate;
constexpr u32 kInputL = 1 << 0;
constexpr u32 kInputR = 1 << 1;
constexpr u32 kInputZl = 1 << 2;
constexpr u32 kInputZr = 1 << 3;

enum class DusklightActionBind {
    FirstPersonCamera,
    CallMidna,
    OpenMapScreen,
    ToggleMinimap,
    UseSlotItem1 = 6,
};

using GetActionBindTrigFn = bool (*)(DusklightActionBind, u32);
GetActionBindTrigFn s_getActionBindTrig = nullptr;
using GetActionBindButtonFn = int (*)(DusklightActionBind, u32);
GetActionBindButtonFn s_getActionBindButton = nullptr;
using SetVirtualActionBindFn = void (*)(DusklightActionBind, u32, bool, bool);
SetVirtualActionBindFn s_setVirtualActionBind = nullptr;
using GetSdlGamepadAxisFn = s16 (*)(SDL_Gamepad*, int);
GetSdlGamepadAxisFn s_getSdlGamepadAxis = nullptr;
using GetSdlGamepadButtonFn = bool (*)(SDL_Gamepad*, int);
GetSdlGamepadButtonFn s_getSdlGamepadButton = nullptr;
using MenuPointerBeginContextFn = void (*)(dusk::menu_pointer::Context);
using MenuPointerStateFn = const dusk::menu_pointer::State& (*)();
using MenuPointerSetHoverTargetFn = void (*)(dusk::menu_pointer::TargetId);
using MenuPointerConsumeClickFn = bool (*)();
MenuPointerBeginContextFn s_menuPointerBeginContext = nullptr;
MenuPointerStateFn s_menuPointerState = nullptr;
MenuPointerSetHoverTargetFn s_menuPointerSetHoverTarget = nullptr;
MenuPointerConsumeClickFn s_menuPointerConsumeClick = nullptr;

SDL_Gamepad* primary_sdl_gamepad() {
    const s32 index = PADGetIndexForPort(PAD_1);
    return index < 0 ? nullptr : PADGetSDLGamepadForIndex(static_cast<u32>(index));
}

bool raw_physical_axis_held(s32 axis) {
    if (SDL_Gamepad* gamepad = primary_sdl_gamepad();
        gamepad != nullptr && s_getSdlGamepadAxis != nullptr)
    {
        return s_getSdlGamepadAxis(gamepad, axis) >= kSdlTriggerThreshold;
    }

    const PADSignedNativeAxis pulled = PADGetNativeAxisPulled(PAD_1);
    return pulled.nativeAxis == axis && pulled.sign == AXIS_SIGN_POSITIVE;
}

bool raw_physical_button_held(s32 button) {
    if (SDL_Gamepad* gamepad = primary_sdl_gamepad();
        gamepad != nullptr && s_getSdlGamepadButton != nullptr)
    {
        return s_getSdlGamepadButton(gamepad, button);
    }
    return PADGetNativeButtonPressed(PAD_1) == button;
}

bool s_mapLeftHeld = false;
bool s_mapLeftPressed = false;
MapTouchPortals s_mapTouchPortals;
u32 s_mapPortalHeldOriginal = 0;
u32 s_mapPortalPressedOriginal = 0;
bool s_mapPortalInputActive = false;
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
dusk::ui::ControlOverride s_hostTouchLOverride = dusk::ui::ControlOverride::Default;
bool s_mapTouchLOverrideActive = false;

bool map_touch_l_needed() {
    const u8 status = dMeter2Info_getWindowStatus();
    return status == 4 || status == 5;
}

void sync_map_touch_l_override() {
    if (TouchSetControlOverrideHook::g_orig == nullptr) return;
    const bool active = map_touch_l_needed();
    if (active || s_mapTouchLOverrideActive) {
        TouchSetControlOverrideHook::g_orig(dusk::ui::Control::L,
            active ? dusk::ui::ControlOverride::Action : s_hostTouchLOverride);
    }
    s_mapTouchLOverrideActive = active;
}

HookAction before_touch_set_control_override(ModContext*, void* args, void*, void*) {
    if (mods::arg<dusk::ui::Control>(args, 0) != dusk::ui::Control::L)
        return HOOK_CONTINUE;
    auto& requested = mods::arg_ref<dusk::ui::ControlOverride>(args, 1);
    const bool mapActive = map_touch_l_needed();
    // Another touch mod may already have changed a map-time request to Action.
    // Do not mistake that temporary value for the host state to restore.
    if (!mapActive || requested != dusk::ui::ControlOverride::Action)
        s_hostTouchLOverride = requested;
    if (mapActive) {
        requested = dusk::ui::ControlOverride::Action;
        s_mapTouchLOverrideActive = true;
    }
    return HOOK_CONTINUE;
}

HookAction before_touch_sync_visual_state(ModContext*, void*, void*, void*) {
    sync_map_touch_l_override();
    return HOOK_CONTINUE;
}
#endif

void update_input_gate() {
    // This is the same visibility check used by Dusklight's PADBlockInput.
    // If the query fails, do not inject input into an unknown UI context.
    bool visible = true;
    const bool blocked = svc_ui == nullptr ||
        svc_ui->is_any_document_visible == nullptr ||
        svc_ui->is_any_document_visible(mod_ctx, &visible) != MOD_OK || visible;
    const u32 held =
        (raw_physical_button_held(kSdlLeftShoulderButton) ? kInputL : 0) |
        (raw_physical_button_held(kSdlRightShoulderButton) ? kInputR : 0) |
        (raw_physical_axis_held(kSdlLeftTriggerAxis) ? kInputZl : 0) |
        (raw_physical_axis_held(kSdlRightTriggerAxis) ? kInputZr : 0);
    s_inputGate.update(blocked, held);
    const bool leftHeld = s_inputGate.held(kInputL);
    s_mapLeftPressed = leftHeld && !s_mapLeftHeld;
    s_mapLeftHeld = leftHeld;
}

bool physical_button_held(s32 button) {
    return s_inputGate.held(button == kSdlLeftShoulderButton ? kInputL :
        button == kSdlRightShoulderButton ? kInputR : 0);
}

bool physical_axis_held(s32 axis) {
    return s_inputGate.held(axis == kSdlLeftTriggerAxis ? kInputZl :
        axis == kSdlRightTriggerAxis ? kInputZr : 0);
}

int midna_native_button() {
    if (controller_compatibility() != ControllerCompatibility::FollowDusklight ||
        s_getActionBindButton == nullptr)
    {
        return PAD_NATIVE_BUTTON_INVALID;
    }
    return s_getActionBindButton(DusklightActionBind::CallMidna, PAD_1);
}

int action_native_button(const DusklightActionBind action) {
    if (controller_compatibility() != ControllerCompatibility::FollowDusklight ||
        s_getActionBindButton == nullptr)
    {
        return PAD_NATIVE_BUTTON_INVALID;
    }
    return s_getActionBindButton(action, PAD_1);
}

bool use_tphd_midna_binding() {
    if (!use_mod_item_slot()) return false;
    return controller_compatibility() == ControllerCompatibility::FixedTphd ||
        midna_native_button() == PAD_NATIVE_BUTTON_INVALID;
}

bool use_legacy_follow_dpad_layout() {
    // An empty Dusklight custom action deliberately falls back to the TPHD
    // defaults. Only an explicit Follow-mode assignment restores the 1.1.1
    // D-Pad cluster that the custom binding is expected to inhabit.
    return controller_compatibility() == ControllerCompatibility::FollowDusklight &&
        midna_native_button() != PAD_NATIVE_BUTTON_INVALID;
}

u32 game_button_mask_for_native(const int nativeButton) {
    if (nativeButton == PAD_NATIVE_BUTTON_INVALID) {
        return 0;
    }

    u32 mappingCount = 0;
    PADButtonMapping* mappings = PADGetButtonMappings(PAD_1, &mappingCount);
    u32 gameButtonMask = 0;
    for (u32 index = 0; mappings != nullptr && index < mappingCount; ++index) {
        if (mappings[index].nativeButton == nativeButton) {
            gameButtonMask |= mappings[index].padButton;
        }
    }
    return gameButtonMask;
}

bool midna_action_triggered() {
    if (!use_mod_item_slot()) return false;
    if (!feature_enabled(Feature::DpadShortcuts) &&
        (game_button_mask_for_native(midna_native_button()) &
            (PAD_BUTTON_UP | PAD_BUTTON_DOWN | PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT)) != 0)
        return false;
    if (s_inputGate.blocked()) {
        return false;
    }
    // Dusklight's custom actions can report a fresh edge when a menu closes.
    // Apply the same release requirement to a custom Midna shoulder binding,
    // without treating keyboard scancodes as physical controller buttons.
    u32 keyBindingCount = 0;
    if (PADGetKeyButtonBindings(PAD_1, &keyBindingCount) == nullptr) {
        const int button = midna_native_button();
        const u32 mask = button == kSdlLeftShoulderButton ? kInputL :
            button == kSdlRightShoulderButton ? kInputR : 0;
        if (s_inputGate.suppressed(mask)) {
            return false;
        }
    }
    return controller_compatibility() == ControllerCompatibility::FollowDusklight &&
        s_getActionBindTrig != nullptr &&
        s_getActionBindTrig(DusklightActionBind::CallMidna, PAD_1);
}

u32 midna_game_button_mask() {
    if (controller_compatibility() != ControllerCompatibility::FollowDusklight ||
        s_getActionBindButton == nullptr)
    {
        return 0;
    }

    return game_button_mask_for_native(midna_native_button());
}

bool midna_uses_dpad_down() {
    return controller_compatibility() == ControllerCompatibility::FollowDusklight &&
        (midna_native_button() == kSdlDpadDownButton ||
            (midna_game_button_mask() & PAD_BUTTON_DOWN) != 0);
}

enum class DpadDirection {
    None,
    Up,
    Down,
    Left,
    Right,
};

DpadDirection dpad_direction_for_native_button(const int nativeButton) {
    switch (nativeButton) {
    case kSdlDpadUpButton:
        return DpadDirection::Up;
    case kSdlDpadDownButton:
        return DpadDirection::Down;
    case kSdlDpadLeftButton:
        return DpadDirection::Left;
    case kSdlDpadRightButton:
        return DpadDirection::Right;
    default:
        return DpadDirection::None;
    }
}

u32 game_button_for_dpad_direction(const DpadDirection direction) {
    switch (direction) {
    case DpadDirection::Up:
        return PAD_BUTTON_UP;
    case DpadDirection::Down:
        return PAD_BUTTON_DOWN;
    case DpadDirection::Left:
        return PAD_BUTTON_LEFT;
    case DpadDirection::Right:
        return PAD_BUTTON_RIGHT;
    default:
        return 0;
    }
}

struct FollowDpadLayout {
    DpadDirection midna = DpadDirection::None;
    DpadDirection map = DpadDirection::Up;
    DpadDirection minimap = DpadDirection::Right;
    DpadDirection collection = DpadDirection::Down;
    bool combinedMapAndMinimap = false;
};

FollowDpadLayout follow_dpad_layout() {
    FollowDpadLayout layout;
    layout.midna = dpad_direction_for_native_button(midna_native_button());
    switch (layout.midna) {
    case DpadDirection::Right:
        // Keep the parchment on Up and let that control cycle the minimap and
        // full map. Right is reserved exclusively for Midna.
        layout.minimap = DpadDirection::Up;
        layout.combinedMapAndMinimap = true;
        break;
    case DpadDirection::Up:
        // Midna owns the authored map position, so move the combined map
        // control to the normal Minimap direction.
        layout.map = DpadDirection::Right;
        layout.minimap = DpadDirection::Right;
        layout.combinedMapAndMinimap = true;
        break;
    case DpadDirection::Down:
        // Down normally owns Collection. Move it to Right and Minimap to Left so
        // all four D-Pad roles remain distinct.
        layout.collection = DpadDirection::Right;
        layout.minimap = DpadDirection::Left;
        break;
    default:
        break;
    }
    return layout;
}

DpadMapMasks active_map_masks() {
    const bool fixed = controller_compatibility() == ControllerCompatibility::FixedTphd;
    const auto layout = follow_dpad_layout();
    return dpad_map_masks(fixed ? PAD_BUTTON_UP : game_button_for_dpad_direction(layout.map),
        fixed ? PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT : game_button_for_dpad_direction(layout.minimap),
        !fixed && layout.combinedMapAndMinimap, combined_map_control(),
        fixed ? 0u : game_button_for_dpad_direction(layout.midna),
        PAD_BUTTON_UP, PAD_BUTTON_LEFT, PAD_BUTTON_RIGHT);
}

bool use_tphd_dpad_map_bindings() {
    // Fixed mode retains its established TPHD mapping. Follow mode resolves
    // the same roles around the live custom Midna direction below.
    return feature_enabled(Feature::DpadShortcuts);
}

bool midna_uses_right_shoulder() {
    return controller_compatibility() == ControllerCompatibility::FollowDusklight &&
        midna_native_button() == kSdlRightShoulderButton;
}

void resolve_action_binding_functions() {
    void* address = nullptr;
    HookSymbolFlags flags = {};
    const ModResult result = svc_hook->resolve(
        mod_ctx, "dusk::getActionBindTrig", &address, &flags);
    if (result == MOD_OK && address != nullptr) {
        s_getActionBindTrig = reinterpret_cast<GetActionBindTrigFn>(address);
    } else {
        s_getActionBindTrig = nullptr;
        svc_log->warn(mod_ctx,
            "Unable to read Dusklight's Call Midna trigger; D-pad Up remains available");
    }

    address = nullptr;
    const ModResult buttonResult = svc_hook->resolve(
        mod_ctx, "dusk::getActionBindButton", &address, &flags);
    if (buttonResult == MOD_OK && address != nullptr) {
        s_getActionBindButton = reinterpret_cast<GetActionBindButtonFn>(address);
    } else {
        s_getActionBindButton = nullptr;
        svc_log->warn(mod_ctx,
            "Unable to isolate Dusklight's Call Midna button from its normal game action");
    }

    address = nullptr;
    const ModResult virtualBindResult = svc_hook->resolve(
        mod_ctx, "dusk::setVirtualActionBind", &address, &flags);
    if (virtualBindResult == MOD_OK && address != nullptr) {
        s_setVirtualActionBind = reinterpret_cast<SetVirtualActionBindFn>(address);
    } else {
        s_setVirtualActionBind = nullptr;
        svc_log->warn(mod_ctx,
            "Unable to install the fixed TPHD map and minimap bindings");
    }

    address = nullptr;
    const ModResult axisResult = svc_hook->resolve(
        mod_ctx, "SDL_GetGamepadAxis", &address, &flags);
    s_getSdlGamepadAxis = axisResult == MOD_OK && address != nullptr ?
        reinterpret_cast<GetSdlGamepadAxisFn>(address) : nullptr;

    address = nullptr;
    const ModResult physicalButtonResult = svc_hook->resolve(
        mod_ctx, "SDL_GetGamepadButton", &address, &flags);
    s_getSdlGamepadButton = physicalButtonResult == MOD_OK && address != nullptr ?
        reinterpret_cast<GetSdlGamepadButtonFn>(address) : nullptr;

    if (s_getSdlGamepadAxis == nullptr || s_getSdlGamepadButton == nullptr) {
        svc_log->warn(mod_ctx,
            "Exact physical controller reads unavailable; using compatibility fallback");
    }

}

void resolve_fish_journal_pointer_functions() {
    void* address = nullptr;
    HookSymbolFlags flags = {};
    auto resolve = [&](const char* symbol, auto& function) {
        address = nullptr;
        const ModResult result = svc_hook->resolve(
            mod_ctx, symbol, &address, &flags);
        function = result == MOD_OK && address != nullptr ?
            reinterpret_cast<std::remove_reference_t<decltype(function)>>(address) : nullptr;
        return function != nullptr;
    };
    const bool available =
        resolve("dusk::menu_pointer::begin_context", s_menuPointerBeginContext) &&
        resolve("dusk::menu_pointer::state", s_menuPointerState) &&
        resolve("dusk::menu_pointer::set_hover_target", s_menuPointerSetHoverTarget) &&
        resolve("dusk::menu_pointer::consume_click", s_menuPointerConsumeClick);
    if (!available) {
        s_menuPointerBeginContext = nullptr;
        s_menuPointerState = nullptr;
        s_menuPointerSetHoverTarget = nullptr;
        s_menuPointerConsumeClick = nullptr;
        svc_log->warn(mod_ctx,
            "Fish Journal touch targets unavailable in this Dusklight build");
    }
}

struct HudPaneTransformState {
    J2DPane* pane = nullptr;
    f32 offsetX = 0.0f;
    f32 offsetY = 0.0f;
    f32 scale = 1.0f;
    f32 appliedX = 0.0f;
    f32 appliedY = 0.0f;
    f32 appliedScaleX = 1.0f;
    f32 appliedScaleY = 1.0f;
    bool active = false;
};

enum class HudPaneSlot : std::size_t {
    ButtonZ,
    TextZ,
    DPad,
    Hearts,
    RupeeKey,
    Rupee0,
    Rupee1,
    Rupee2,
    Count,
};

std::array<HudPaneTransformState, static_cast<std::size_t>(HudPaneSlot::Count)>
    s_wiiUHudPaneTransforms;

struct MinimapTransformState {
    dMeterMap_c* map = nullptr;
    f32 drawPosX = 0.0f;
    f32 drawPosY = 0.0f;
    f32 sizeW = 0.0f;
    f32 sizeH = 0.0f;
    bool active = false;
};

MinimapTransformState s_wiiUMinimapTransform;

struct ItemNumTransformState {
    dMeter2Draw_c* meter = nullptr;
    f32 posX[2] = {};
    f32 posY[2] = {};
    f32 scale[2] = {};
    bool active = false;
};

ItemNumTransformState s_wiiUItemNumTransform;

bool consume_touch_midna_trigger() {
    const bool triggered = s_touchMidnaTrig;
    s_touchMidnaTrig = false;
    return triggered;
}

bool z_item_menu_or_pause_context();
bool midna_unlocked();
void position_cursor_outside_frame(dSelect_cursor_c*, J2DPane*,
    f32 = 7.0f, f32 = 5.0f);
void position_file_select_cursor(dFile_select_c*);
void move_file_select_pane_center(J2DPane*, f32, f32);
void apply_file_select_row_texture(J2DPicture*, ResTIMG const*);
void set_copy_file_info_visible(dFile_select_c*, std::size_t, bool);

ResTIMG* z_hud_item_tex(const u8 page, const u8 layer) {
    return reinterpret_cast<ResTIMG*>(s_zHudItemTexBuf[page][layer]);
}

u8 hud_texture_item(u8 itemNo) {
    return itemNo == dItemNo_LIGHT_ARROW_e ? dItemNo_BOW_e : itemNo;
}

#if !defined(__APPLE__) || !TARGET_OS_IPHONE
HookAction before_touch_z_icon_source(
    ModContext*, void*, void*, void*) {
    s_touchControlsActiveFrames = 8;
    // Observe the active touch presentation without changing Dusklight's
    // Midna icon or the button's native behavior.
    return HOOK_CONTINUE;
}
#endif

bool touch_controls_active() {
#if defined(__APPLE__) && TARGET_OS_IPHONE
    // Query the same live targets that Dusklight uses for its native HUD.
    // The host clears them when touch controls are disabled or suppressed.
    // Unlike an icon-function detour, this needs no writable code or prepatch
    // entry in the official signed iOS executable.
    if (s_getTouchEquipTarget != nullptr) {
        for (int slot = 0; slot < 4; ++slot) {
            dusk::ui::EquipTarget target{};
            if (s_getTouchEquipTarget(slot, target) && target.valid) {
                return true;
            }
        }
    }
    return false;
#else
    return !show_native_touch_replaced_hud(s_touchControlsActiveFrames != 0);
#endif
}

void refresh_native_face_button_items_after_touch(dMeter2Draw_c* meter) {
    if (meter == nullptr || meter->mpScreen == nullptr || daPy_py_c::checkNowWolf()) {
        return;
    }

    // Dusklight hides the native item-bearing panes while its touch overlay is
    // active. Disabling touch does not rebuild those textures until the player
    // reassigns an item. Mirror that native reassignment refresh once when the
    // overlay disappears so B/X/Y immediately recover their current artwork.
    const u8 sword = dComIfGs_getSelectEquipSword();
    if (sword != dItemNo_NONE_e && sword != 0) {
        if (J2DPane* pane = meter->mpScreen->search(MULTI_CHAR('item_b_n'))) {
            pane->show();
        }
        meter->mButtonBItem = sword;
        meter->changeTextureItemB(sword);
    }

    constexpr u64 itemTags[] = {
        MULTI_CHAR('item_x_n'),
        MULTI_CHAR('item_y_n'),
    };
    for (int slot = 0; slot < 2; ++slot) {
        const u8 item = dComIfGp_getSelectItem(slot);
        if (item == dItemNo_NONE_e || item == 0) {
            continue;
        }
        if (J2DPane* pane = meter->mpScreen->search(itemTags[slot])) {
            pane->show();
        }
        meter->changeTextureItemXY(slot, item);
    }
}

void refresh_native_face_button_items_for_touch_transition(dMeter2Draw_c* meter) {
    const bool touchActive = touch_controls_active();
    const bool meterChanged = meter != s_touchHudMeter;
    if (!touchActive && (meterChanged || s_touchControlsWereActive)) {
        refresh_native_face_button_items_after_touch(meter);
    }
    s_touchHudMeter = meter;
    s_touchControlsWereActive = touchActive;
}

#if !defined(_WIN32)
HookAction before_pad_set_virtual_status(ModContext*, void* args, void*, void*) {
    const u32 port = mods::arg<u32>(args, 0);
    const auto* status = mods::arg<const PADStatus*>(args, 1);
    if (port == PAD_1 && status != nullptr) {
        s_touchInput.update(status->button, PAD_BUTTON_UP, PAD_BUTTON_START,
            PAD_TRIGGER_Z, PAD_TRIGGER_L, PAD_TRIGGER_R);
    }
    return HOOK_CONTINUE;
}

HookAction before_pad_clear_virtual_status(ModContext*, void* args, void*, void*) {
    if (mods::arg<u32>(args, 0) == PAD_1) {
        s_touchInput.clear();
    }
    return HOOK_CONTINUE;
}
#endif

u8 hud_layout_item(u8 itemNo) {
    return itemNo == dItemNo_HAWK_ARROW_e ? dItemNo_BOW_e : hud_texture_item(itemNo);
}

u8 clamp_hud_alpha(const f32 alpha) {
    if (alpha <= 0.0f) {
        return 0;
    }
    if (alpha >= 255.0f) {
        return 255;
    }
    return static_cast<u8>(alpha);
}

void hide_pane_tree(J2DPane* pane) {
    if (pane == nullptr) {
        return;
    }

    pane->hide();
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane())
    {
        hide_pane_tree(child);
    }
}

void show_pane_tree(J2DPane* pane) {
    if (pane == nullptr) {
        return;
    }

    pane->show();
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane())
    {
        show_pane_tree(child);
    }
}

void set_pane_tree_alpha_visible(J2DPane* pane, const bool visible, const u8 alpha) {
    if (pane == nullptr) {
        return;
    }

    pane->setAlpha(alpha);
    if (visible) {
        pane->show();
    } else {
        pane->hide();
    }

    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane())
    {
        set_pane_tree_alpha_visible(child, visible, alpha);
    }
}

void set_pane_influenced_alpha_tree(J2DPane* pane, const bool influenced) {
    if (pane == nullptr) {
        return;
    }

    pane->setInfluencedAlpha(influenced, true);
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane())
    {
        set_pane_influenced_alpha_tree(child, influenced);
    }
}

void show_pane_parents(J2DPane* pane) {
    for (J2DPane* parent = pane; parent != nullptr; parent = parent->getParentPane()) {
        parent->show();
    }
}

J2DPicture* as_picture(J2DPane* pane) {
    if (pane == nullptr || pane->getTypeID() != 18) {
        return nullptr;
    }

    return static_cast<J2DPicture*>(pane);
}

const char* text_box_string(const J2DTextBox* text) {
    if (text == nullptr) {
        return nullptr;
    }
#if TARGET_PC
    return text->getStringPtr().buffer;
#else
    return text->getStringPtr();
#endif
}

void fit_localized_label(J2DTextBox* text, float size) {
    if (text == nullptr || text->getFont() == nullptr) return;
    auto* font = text->getFont();
    const auto* cursor = reinterpret_cast<const unsigned char*>(text_box_string(text));
    float width = 0, line = 0;
    while (cursor != nullptr && *cursor != 0) {
        unsigned code = *cursor++;
        if (code == '\n') { width = std::max(width, line); line = 0; continue; }
        if (font->isLeadByte(code) && *cursor != 0) code = (code << 8) | *cursor++;
        line += font->getWidth(code) * size / std::max(1, font->getHeight());
    }
    width = std::max(width, line);
    const float scale = width > 0 ? std::min(1.0f, std::max(1.0f, text->getWidth() - 4) / width) : 1.0f;
    text->setFontSize(size * scale, size * scale);
    text->setLineSpace(size * scale * 1.25f);
}

void hide_other_text(J2DPane* parent, J2DPane* keep) {
    if (parent == nullptr) return;
    if (dynamic_cast<J2DTextBox*>(parent) != nullptr && parent != keep) parent->hide();
    for (auto* child = parent->getFirstChildPane(); child != nullptr; child = child->getNextChildPane())
        hide_other_text(child, keep);
}

J2DPicture* first_picture_pane(J2DPane* pane) {
    if (J2DPicture* picture = as_picture(pane)) {
        return picture;
    }

    if (pane == nullptr) {
        return nullptr;
    }

    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane())
    {
        if (J2DPicture* picture = first_picture_pane(child)) {
            return picture;
        }
    }

    return nullptr;
}

void resize_pane_around_center(J2DPane* pane, const f32 width, const f32 height) {
    const JGeometry::TBox2<f32> bounds = pane->getBounds();
    const f32 centerX = bounds.i.x + bounds.getWidth() * 0.5f;
    const f32 centerY = bounds.i.y + bounds.getHeight() * 0.5f;

    pane->resize(width, height);
    pane->move(centerX - width * 0.5f, centerY - height * 0.5f);
}

bool nearly_equal(const f32 lhs, const f32 rhs) {
    return std::fabs(lhs - rhs) < 0.01f;
}

HudPaneTransformState& hud_pane_state(const HudPaneSlot slot) {
    return s_wiiUHudPaneTransforms[static_cast<std::size_t>(slot)];
}

J2DPane* pane_ptr(CPaneMgrAlpha* pane) {
    return pane != nullptr ? pane->getPanePtr() : nullptr;
}

void apply_hud_pane_transform(HudPaneTransformState& state, J2DPane* pane, const bool enabled,
    const f32 offsetX, const f32 offsetY, const f32 scale) {
    if (pane == nullptr || scale <= 0.0f) {
        state = {};
        return;
    }

    if (state.active && state.pane == pane) {
        // Restore mod-controlled translation and scale independently: native
        // transitions can change either component without changing the other.
        if (nearly_equal(pane->getTranslateX(), state.appliedX) &&
            nearly_equal(pane->getTranslateY(), state.appliedY))
        {
            pane->translate(pane->getTranslateX() - state.offsetX,
                pane->getTranslateY() - state.offsetY);
        }
        if (nearly_equal(pane->getScaleX(), state.appliedScaleX) &&
            nearly_equal(pane->getScaleY(), state.appliedScaleY))
        {
            const f32 appliedScale = state.scale > 0.0f ? state.scale : 1.0f;
            pane->scale(pane->getScaleX() / appliedScale,
                pane->getScaleY() / appliedScale);
        }
    }

    if (!enabled) {
        state = {};
        return;
    }

    const f32 baseX = pane->getTranslateX();
    const f32 baseY = pane->getTranslateY();
    const f32 baseScaleX = pane->getScaleX();
    const f32 baseScaleY = pane->getScaleY();
    pane->translate(baseX + offsetX, baseY + offsetY);
    pane->scale(baseScaleX * scale, baseScaleY * scale);

    state = {
        .pane = pane,
        .offsetX = offsetX,
        .offsetY = offsetY,
        .scale = scale,
        .appliedX = pane->getTranslateX(),
        .appliedY = pane->getTranslateY(),
        .appliedScaleX = pane->getScaleX(),
        .appliedScaleY = pane->getScaleY(),
        .active = true,
    };
}

void apply_hud_pane_transform(const HudPaneSlot slot, CPaneMgr* pane, const bool enabled,
    const f32 offsetX, const f32 offsetY, const f32 scale) {
    apply_hud_pane_transform(hud_pane_state(slot), pane_ptr(pane), enabled, offsetX, offsetY,
        scale);
}

void apply_hud_pane_transform(const HudPaneSlot slot, CPaneMgrAlpha* pane, const bool enabled,
    const f32 offsetX, const f32 offsetY, const f32 scale) {
    apply_hud_pane_transform(hud_pane_state(slot), pane_ptr(pane), enabled, offsetX, offsetY,
        scale);
}

void restore_archive_pane(CPaneMgr* pane) {
    if (pane == nullptr) {
        return;
    }
    pane->scale(pane->getInitScaleX(), pane->getInitScaleY());
    // Preserve the archive-authored Wii U diamond while moving the complete
    // face-button group toward the right safe-area edge.
    pane->paneTrans(30.0f, 0.0f);
}

void enable_linear_filtering(J2DPane* pane) {
    if (pane == nullptr) {
        return;
    }

    if (J2DPicture* picture = as_picture(pane)) {
        for (u8 index = 0; index < picture->getTextureCount(); ++index) {
            JUTTexture* texture = picture->getTexture(index);
            if (texture != nullptr && texture->getTexInfo() != nullptr) {
                ResTIMG* info = const_cast<ResTIMG*>(texture->getTexInfo());
                info->minFilter = GX_LINEAR;
                info->magFilter = GX_LINEAR;
            }
        }
    }

    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane())
    {
        enable_linear_filtering(child);
    }
}

void align_action_text_shadow_group(dMeter2Draw_c* meter, const u64 foregroundTag,
    const std::array<u64, 4>& shadowTags) {
    if (meter == nullptr || meter->mpScreen == nullptr) {
        return;
    }

    J2DPane* foreground = meter->mpScreen->search(foregroundTag);
    if (foreground == nullptr) {
        return;
    }

    const JGeometry::TBox2<f32> foregroundBounds = foreground->getBounds();
    constexpr std::array<Vec, 4> offsets = {{
        {-0.5f, -0.5f, 0.0f},
        { 0.5f, -0.5f, 0.0f},
        {-0.5f,  0.5f, 0.0f},
        { 0.5f,  0.5f, 0.0f},
    }};
    const bool foregroundVisible = foreground->isVisible() && foreground->getAlpha() != 0;
    for (std::size_t index = 0; index < shadowTags.size(); ++index) {
        if (J2DPane* shadow = meter->mpScreen->search(shadowTags[index])) {
            shadow->move(foregroundBounds.i.x + offsets[index].x,
                foregroundBounds.i.y + offsets[index].y);
            shadow->setAlpha(foreground->getAlpha());
            if (foregroundVisible) {
                shadow->show();
            } else {
                shadow->hide();
            }
        }
    }
}

void align_action_text_shadow_layers(dMeter2Draw_c* meter) {
    // TPHD uses a tight black stroke around the glyph rather than an offset
    // drop shadow. Four half-pixel copies reproduce that thin outline.
    align_action_text_shadow_group(meter, MULTI_CHAR('cont_at'), {{
        MULTI_CHAR('cont_at1'), MULTI_CHAR('cont_at2'),
        MULTI_CHAR('cont_at3'), MULTI_CHAR('cont_at4'),
    }});
    align_action_text_shadow_group(meter, MULTI_CHAR('cont_bt'), {{
        MULTI_CHAR('cont_bt1'), MULTI_CHAR('cont_bt2'),
        MULTI_CHAR('cont_bt3'), MULTI_CHAR('cont_bt4'),
    }});
    align_action_text_shadow_group(meter, MULTI_CHAR('cont_xt5'), {{
        MULTI_CHAR('cont_xt1'), MULTI_CHAR('cont_xt2'),
        MULTI_CHAR('cont_xt3'), MULTI_CHAR('cont_xt4'),
    }});
    align_action_text_shadow_group(meter, MULTI_CHAR('cont_yt5'), {{
        MULTI_CHAR('cont_yt1'), MULTI_CHAR('cont_yt2'),
        MULTI_CHAR('cont_yt3'), MULTI_CHAR('cont_yt4'),
    }});
    align_action_text_shadow_group(meter, MULTI_CHAR('cont_rt'), {{
        MULTI_CHAR('cont_zt1'), MULTI_CHAR('cont_zt2'),
        MULTI_CHAR('cont_zt3'), MULTI_CHAR('cont_zt4'),
    }});
}

ResTIMG const* archive_texture(const char* textureName) {
    return textureName != nullptr ? static_cast<ResTIMG const*>(
        dComIfGp_getMain2DArchive()->getResource('TIMG', textureName)) : nullptr;
}

ResTIMG const* resource_texture(const ResourceBuffer& resource) {
    return resource.data != nullptr && resource.size >= sizeof(ResTIMG) ?
        static_cast<ResTIMG const*>(resource.data) : nullptr;
}

ResTIMG const* styled_face_button_texture(const char letter) {
    if (uses_dark_buttons(button_style())) {
        const int index = letter == 'A' ? 0 : letter == 'B' ? 1 :
            letter == 'X' ? 2 : letter == 'Y' ? 3 : -1;
        if (index >= 0) {
            if (ResTIMG const* texture = resource_texture(s_blackProFaceButtonResources[index])) {
                return texture;
            }
        }
    }

    switch (letter) {
    case 'A':
        if (ResTIMG const* texture = resource_texture(s_faceButtonAResource)) return texture;
        return archive_texture("wiiu_a.bti");
    case 'B':
        if (ResTIMG const* texture = resource_texture(s_faceButtonBResource)) return texture;
        return archive_texture("wiiu_b.bti");
    case 'X': return archive_texture("wiiu_x.bti");
    case 'Y': return archive_texture("wiiu_y.bti");
    default: return nullptr;
    }
}

ResTIMG const* playstation_face_button_texture(const char nativeLetter) {
    // Preserve the native action positions while translating their labels:
    // A/east = Circle, B/south = Cross, X/north = Triangle, Y/west = Square.
    const int index = nativeLetter == 'A' ? 0 : nativeLetter == 'B' ? 1 :
        nativeLetter == 'X' ? 2 : nativeLetter == 'Y' ? 3 : -1;
    if (index < 0) {
        return nullptr;
    }
    const int style = button_style() == ButtonStyle::PlayStationColors ? 2 :
        uses_dark_buttons(button_style()) ? 1 : 0;
    return resource_texture(s_playStationFaceButtonResources[style][index]);
}

ResTIMG const* playstation_shoulder_button_texture(const int index) {
    const int style = uses_dark_buttons(button_style()) ? 1 : 0;
    return index >= 0 && index < 3 ?
        resource_texture(s_playStationShoulderButtonResources[style][index]) : nullptr;
}

ResTIMG const* xbox_shoulder_button_texture(ShoulderPrompt button) {
    const int style = uses_dark_buttons(button_style()) ? 1 : 0;
    return resource_texture(s_xboxShoulderButtonResources[style][static_cast<int>(button)]);
}

ResTIMG const* styled_r_button_texture() {
    if (uses_xbox_prompts(button_layout())) {
        return xbox_shoulder_button_texture(ShoulderPrompt::R);
    }
    if (is_playstation_layout(button_layout()) || is_steam_deck_layout(button_layout())) {
        return playstation_shoulder_button_texture(1); // R1
    }
    if (uses_dark_buttons(button_style())) {
        if (ResTIMG const* texture = resource_texture(s_blackProShoulderButtonResource)) {
            return texture;
        }
    }
    return archive_texture("wiiu_r.bti");
}

ResTIMG const* styled_l_button_texture() {
    if (uses_xbox_prompts(button_layout())) {
        return xbox_shoulder_button_texture(ShoulderPrompt::L);
    }
    if (is_playstation_layout(button_layout()) || is_steam_deck_layout(button_layout())) {
        const int style = uses_dark_buttons(button_style()) ? 1 : 0;
        return resource_texture(s_playStationL1ButtonResources[style]);
    }
    if (uses_dark_buttons(button_style())) {
        if (ResTIMG const* texture = resource_texture(s_blackProLShoulderButtonResource)) {
            return texture;
        }
    }
    return resource_texture(s_lShoulderButtonResource);
}

ResTIMG const* styled_zl_button_texture() {
    if (uses_xbox_prompts(button_layout())) {
        return xbox_shoulder_button_texture(ShoulderPrompt::Zl);
    }
    if (is_playstation_layout(button_layout()) || is_steam_deck_layout(button_layout())) {
        return playstation_shoulder_button_texture(0); // L2
    }
    if (uses_dark_buttons(button_style())) {
        if (ResTIMG const* texture = resource_texture(s_blackProZlShoulderButtonResource)) {
            return texture;
        }
    }
    return resource_texture(s_zlShoulderButtonResource);
}

ResTIMG const* styled_zr_button_texture() {
    if (uses_xbox_prompts(button_layout())) {
        return xbox_shoulder_button_texture(ShoulderPrompt::Zr);
    }
    if (is_playstation_layout(button_layout()) || is_steam_deck_layout(button_layout())) {
        return playstation_shoulder_button_texture(2); // R2
    }
    if (uses_dark_buttons(button_style())) {
        if (ResTIMG const* texture = resource_texture(s_blackProZrShoulderButtonResource)) {
            return texture;
        }
    }
    return resource_texture(s_zrShoulderButtonResource);
}

ResTIMG const* styled_blank_face_button_texture() {
    if (button_style() == ButtonStyle::Silver) {
        if (ResTIMG const* texture = resource_texture(s_silverBlankFaceButtonResource)) {
            return texture;
        }
    }
    if (uses_dark_buttons(button_style())) {
        if (ResTIMG const* texture = resource_texture(s_blackProBlankFaceButtonResource)) {
            return texture;
        }
    }
    return archive_texture("tt_zelda_button_ab_maru.bti");
}

ResTIMG const* menu_face_button_texture(const bool nativeAAction) {
    if (is_playstation_layout(button_layout())) {
        return playstation_face_button_texture(face_position_for_action(
            button_layout(), nativeAAction ? 'A' : 'B'));
    }
    if (is_botw_layout(button_layout())) {
        return is_universal_layout(button_layout()) ? styled_blank_face_button_texture() :
            styled_face_button_texture(face_letter_for_action(button_layout(), nativeAAction ? 'A' : 'B'));
    }
    ResTIMG const* buttonA = styled_face_button_texture('A');
    ResTIMG const* buttonB = styled_face_button_texture('B');

    switch (button_layout()) {
    case ButtonLayout::Nintendo:
    case ButtonLayout::BayxFlipped:
    case ButtonLayout::SteamDeck:
        return nativeAAction ? buttonA : buttonB;
    case ButtonLayout::Xbox:
        // The actions retain their original positions. Only the printed
        // letters change to match the Xbox south/east face-button layout.
        return nativeAAction ? buttonB : buttonA;
    case ButtonLayout::Universal:
        return styled_blank_face_button_texture();
    case ButtonLayout::PlayStation:
        return playstation_face_button_texture(nativeAAction ? 'A' : 'B');
    case ButtonLayout::PlayStationSwapped:
    case ButtonLayout::PlayStationFlipped:
        return playstation_face_button_texture(nativeAAction ? 'B' : 'A');
    default: break; // BOTW presets handled above.
    }
    return nativeAAction ? buttonA : buttonB;
}

ResTIMG const* item_assignment_button_texture(const bool nativeXButton) {
    if (is_playstation_layout(button_layout())) {
        return playstation_face_button_texture(face_position_for_action(
            button_layout(), nativeXButton ? 'X' : 'Y'));
    }
    if (is_botw_layout(button_layout())) {
        return is_universal_layout(button_layout()) ? styled_blank_face_button_texture() :
            styled_face_button_texture(face_letter_for_action(button_layout(), nativeXButton ? 'X' : 'Y'));
    }
    switch (button_layout()) {
    case ButtonLayout::Nintendo:
    case ButtonLayout::BayxFlipped:
    case ButtonLayout::SteamDeck:
        return styled_face_button_texture(nativeXButton ? 'X' : 'Y');
    case ButtonLayout::Xbox:
        return styled_face_button_texture(nativeXButton ? 'Y' : 'X');
    case ButtonLayout::Universal:
        return styled_blank_face_button_texture();
    case ButtonLayout::PlayStation:
    case ButtonLayout::PlayStationSwapped:
    case ButtonLayout::PlayStationFlipped:
        return playstation_face_button_texture(face_position_for_action(
            button_layout(), nativeXButton ? 'X' : 'Y'));
    default: break;
    }
    return styled_face_button_texture(nativeXButton ? 'X' : 'Y');
}

void set_neutral_picture_colors(J2DPicture* picture) {
    if (picture == nullptr) {
        return;
    }
    picture->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
        JUtility::TColor(255, 255, 255, 255));
    picture->setCornerColor(JUtility::TColor(255, 255, 255, 255));
}

void replace_item_assignment_buttons(J2DPane* pane) {
    if (pane == nullptr) {
        return;
    }

    ResTIMG const* xBase = archive_texture("tt_zelda_button_x_base.bti");
    ResTIMG const* yBase = archive_texture("tt_zelda_button_y_base.bti");
    ResTIMG const* xText = archive_texture("tt_zelda_button_x_text.bti");
    ResTIMG const* yText = archive_texture("tt_zelda_button_y_text.bti");
    ResTIMG const* xFull = archive_texture("WiiU_zelda_button_x.bti");
    ResTIMG const* yFull = archive_texture("WiiU_zelda_button_y.bti");

    if (J2DPicture* picture = as_picture(pane);
        picture != nullptr && picture->getTexture(0) != nullptr) {
        ResTIMG const* texture = picture->getTexture(0)->getTexInfo();
        if (texture == xBase || texture == yBase) {
            picture->hide();
        } else if (texture == xText || texture == xFull) {
            if (ResTIMG const* replacement = item_assignment_button_texture(true)) {
                picture->changeTexture(replacement, 0);
                set_neutral_picture_colors(picture);
                picture->show();
            }
        } else if (texture == yText || texture == yFull) {
            if (ResTIMG const* replacement = item_assignment_button_texture(false)) {
                picture->changeTexture(replacement, 0);
                set_neutral_picture_colors(picture);
                picture->show();
            }
        }
    }

    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        replace_item_assignment_buttons(child);
    }
}

bool item_help_uses_bow_combination(u8 item) {
    switch (item) {
    case dItemNo_HAWK_EYE_e:
    case dItemNo_BOW_e:
    case dItemNo_NORMAL_BOMB_e:
    case dItemNo_WATER_BOMB_e:
    case dItemNo_POKE_BOMB_e:
    case dItemNo_BOMB_ARROW_e:
    case dItemNo_HAWK_ARROW_e:
        return true;
    default:
        return false;
    }
}

dMenu_ItemExplain_c* s_activeItemExplanation = nullptr;
std::string s_itemHelpText;
std::string s_itemGetHelpText;
J2DTextBox* s_itemHelpDrawText = nullptr;
J2DTextBox::TFontSize s_itemHelpOriginalFont;
float s_itemHelpOriginalSpacing = 0.0f;
dMsgString_c* s_itemHelpFitOwner = nullptr;
u32 s_itemHelpFitMessage = 0;
float s_itemHelpFitScale = 1.0f;

constexpr u64 kItemExplainParchmentTag = MULTI_CHAR('hd_iebg');
constexpr u64 kItemExplainDividerTag = MULTI_CHAR('hd_ied2');
constexpr u64 kItemExplainTitleTag = MULTI_CHAR('hd_iett');
constexpr u64 kItemExplainCornerTag = MULTI_CHAR('hd_ic00');

void set_text_binding(J2DTextBox* text, J2DTextBoxHBinding horizontal,
    J2DTextBoxVBinding vertical) {
    if (text == nullptr) return;
    text->mFlags = (text->mFlags & ~0x0f) |
        (static_cast<u8>(horizontal) << 2) | static_cast<u8>(vertical);
}

bool preserve_item_explain_picture(dMenu_ItemExplain_c* menu, J2DPane* pane,
    J2DPane* itemIcon, J2DPane* itemGlow, J2DPane* itemNumber,
    J2DPicture* parchment, J2DPicture* divider) {
    if (pane == parchment || pane == divider || pane == itemIcon ||
        pane == itemGlow || pane == itemNumber || pane == menu->mpBackTex ||
        pane->mInfoTag == MULTI_CHAR('i_icon_1') ||
        pane->mInfoTag == MULTI_CHAR('i_icon_2') ||
        pane->mInfoTag == MULTI_CHAR('i_icon_3')) {
        return true;
    }
    for (J2DPicture* number : menu->mpItemNumTex) {
        if (pane == number) return true;
    }
    for (J2DPicture* itemLayer : menu->mpExpItemPane) {
        if (pane == itemLayer) return true;
    }
    return false;
}

void hide_item_explain_native_art(dMenu_ItemExplain_c* menu, J2DPane* pane,
    J2DPane* itemIcon, J2DPane* itemGlow, J2DPane* itemNumber,
    J2DPicture* parchment, J2DPicture* divider) {
    if (pane == nullptr) return;

    const bool preserve = preserve_item_explain_picture(menu, pane, itemIcon,
        itemGlow, itemNumber, parchment, divider);

    if (J2DPicture* picture = as_picture(pane);
        picture != nullptr && picture != parchment && picture != divider && !preserve) {
        // The stock flourishes use compact local bounds and are enlarged by
        // their parents, so size-based filtering leaves them visible. Keep the
        // card's functional pictures explicitly and suppress every other
        // native picture layer.
        picture->hide();
    }
    if (pane->getTypeID() == 17 && !preserve) {
        // The original item card border is a J2DWindow. Its corner and title
        // textures are drawn by the window itself rather than child pictures,
        // which is why hiding the picture layers alone leaves stray flourishes.
        const JGeometry::TBox2<f32> bounds = pane->getBounds();
        if (bounds.getWidth() > 36.0f || bounds.getHeight() > 36.0f) {
            pane->hide();
            return;
        }
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        hide_item_explain_native_art(menu, child, itemIcon, itemGlow,
            itemNumber, parchment, divider);
    }
}

void find_item_explain_backing(J2DPane* pane, J2DPane* itemIcon,
    J2DPane* itemGlow, J2DPicture* oldOverlay, J2DPicture*& best, f32& bestArea) {
    if (pane == nullptr || pane == itemIcon || pane == itemGlow) return;
    if (J2DPicture* picture = as_picture(pane);
        picture != nullptr && picture != oldOverlay) {
        const JGeometry::TBox2<f32> bounds = picture->getBounds();
        const f32 area = bounds.getWidth() * bounds.getHeight();
        if (area > bestArea) {
            best = picture;
            bestArea = area;
        }
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        find_item_explain_backing(child, itemIcon, itemGlow, oldOverlay,
            best, bestArea);
    }
}

void style_item_explain_card(dMenu_ItemExplain_c* menu) {
    if (menu == nullptr || menu->mpInfoScreen == nullptr || menu->mpParent[0] == nullptr) {
        return;
    }

    J2DPane* root = menu->mpParent[0]->getPanePtr();
    if (root == nullptr) return;

    J2DPane* itemIcon = menu->mpInfoIcon != nullptr ?
        menu->mpInfoIcon->getPanePtr() : nullptr;
    J2DPane* itemGlow = menu->mpInfoScreen->search(MULTI_CHAR('i_i_back'));
    J2DPane* itemNumber = menu->mpInfoScreen->search(MULTI_CHAR('info_n1'));

    // Hide obsolete parchment children retained across a live reload.
    auto* oldOverlay = as_picture(menu->mpInfoScreen->search(kItemExplainParchmentTag));
    if (oldOverlay != nullptr) oldOverlay->hide();

    auto* parchment = as_picture(
        menu->mpInfoScreen->searchUserInfo(kItemExplainParchmentTag));
    if (parchment == nullptr) {
        f32 largestArea = 0.0f;
        find_item_explain_backing(root, itemIcon, itemGlow, oldOverlay,
            parchment, largestArea);
        if (parchment != nullptr) parchment->setUserInfo(kItemExplainParchmentTag);
    }
    if (parchment == nullptr) return;

    if (ResTIMG const* texture = resource_texture(s_collectParchmentResource)) {
        parchment->changeTexture(texture, 0);
        parchment->setTexCoord(parchment->getTexture(0), BIND15, MIRROR0, false);
        parchment->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
            JUtility::TColor(255, 255, 255, 255));
        parchment->setCornerColor(JUtility::TColor(255, 255, 255, 255));
    }

    J2DPane* cardParent = parchment->getParentPane();
    if (cardParent == nullptr) cardParent = root;
    const JGeometry::TBox2<f32> card = parchment->getBounds();
    const f32 cardWidth = card.getWidth();
    const f32 cardHeight = card.getHeight();

    auto* divider = as_picture(menu->mpInfoScreen->search(kItemExplainDividerTag));
    if (divider == nullptr && cardParent != nullptr) {
        if (ResTIMG const* texture = resource_texture(s_fishJournalDividerResource)) {
            divider = JKR_NEW J2DPicture(kItemExplainDividerTag,
                JGeometry::TBox2<f32>(card.i.x + cardWidth * 0.39f,
                    card.i.y + cardHeight * 0.18f,
                    card.i.x + cardWidth * 0.61f,
                    card.i.y + cardHeight * 0.24f),
                texture, nullptr);
            divider->setTexCoord(divider->getTexture(0), BIND15, MIRROR0, false);
            divider->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
                JUtility::TColor(132, 91, 42, 255));
            divider->setCornerColor(JUtility::TColor(255, 255, 255, 190));
            cardParent->appendChild(divider);
        }
    }
    if (divider != nullptr) {
        divider->move(card.i.x + cardWidth * 0.39f,
            card.i.y + cardHeight * 0.18f);
        divider->resize(cardWidth * 0.22f, cardHeight * 0.06f);
    }

    // The stock card artwork is split across several sibling pane trees. Walk
    // the complete information screen so its title rail and corner flourishes
    // cannot remain around the replacement parchment.
    hide_item_explain_native_art(menu, menu->mpInfoScreen, itemIcon, itemGlow,
        itemNumber, parchment, divider);

    // Item descriptions in TPHD use bare parchment. Remove the four custom
    // ornaments from live-reloaded screens as well as omitting them on newly
    // created cards.
    for (int cornerIndex = 0; cornerIndex < 4; ++cornerIndex) {
        if (J2DPane* corner = menu->mpInfoScreen->search(
                kItemExplainCornerTag + cornerIndex)) {
            corner->hide();
        }
    }
    parchment->show();
    if (divider != nullptr) divider->show();
    if (itemIcon != nullptr) {
        // Native item help scales artwork from the loaded texture dimensions.
        // Recompute that authored scale instead of multiplying the live pane so
        // the card can be restyled every frame without accumulating growth.
        const f32 hioScale = g_drawHIO.mItemScaleAdjustON ?
            g_drawHIO.mItemScalePercent / 100.0f : 1.0f;
        if (menu->mpExpItemTex[0] != nullptr) {
            itemIcon->scale(menu->mpExpItemTex[0]->width / 48.0f * hioScale *
                    kItemHelpArtworkScale,
                menu->mpExpItemTex[0]->height / 48.0f * hioScale *
                    kItemHelpArtworkScale);
        }
        itemIcon->show();
    }
    if (itemGlow != nullptr) {
        itemGlow->scale(kItemHelpArtworkScale, kItemHelpArtworkScale);
        itemGlow->show();
    }

    auto* body = menu->mpInfoText != nullptr ?
        static_cast<J2DTextBox*>(menu->mpInfoText->getPanePtr()) : nullptr;
    if (body != nullptr) {
        body->setFont(mDoExt_getSubFont());
        if (menu->mpInfoString != nullptr && menu->mpInfoString->mpRefer != nullptr) {
            // Keep the message parser and renderer on the same font metrics.
            // Otherwise inline controller glyphs retain the wider stock-font
            // positions and collide with the following punctuation and words.
            menu->mpInfoString->mpRefer->mpFont = mDoExt_getSubFont();
        }
        body->setFontSize(kItemHelpBodyFontSize, kItemHelpBodyFontSize);
        body->setCharSpace(0.0f);
        body->setLineSpace(kItemHelpBodyLineSpace);
        body->setFontColor(JUtility::TColor(76, 54, 28, 255),
            JUtility::TColor(108, 76, 36, 255));
        set_text_binding(body, HBIND_LEFT, VBIND_TOP);
        body->show();
    }

    // This authored title group owns the stock corner scrollwork and short
    // horizontal title rails. The replacement title is attached to the card
    // parent, so the complete native group can be suppressed safely.
    if (menu->mpLabel != nullptr) menu->mpLabel->hide();

    J2DTextBox* nativeTitle = nullptr;
    for (int index = 0; index < 4; ++index) {
        auto* layer = menu->mpNameText[index] != nullptr ?
            static_cast<J2DTextBox*>(menu->mpNameText[index]->getPanePtr()) : nullptr;
        if (layer == nullptr) continue;
        if (index == 3) nativeTitle = layer;
        layer->hide();
    }

    auto* title = static_cast<J2DTextBox*>(
        menu->mpInfoScreen->search(kItemExplainTitleTag));
    if (title == nullptr && cardParent != nullptr) {
        title = JKR_NEW J2DTextBox(kItemExplainTitleTag,
            JGeometry::TBox2<f32>(card.i.x + cardWidth * 0.12f,
                card.i.y + cardHeight * 0.06f,
                card.i.x + cardWidth * 0.88f,
                card.i.y + cardHeight * 0.19f),
            nullptr, "", 64, HBIND_CENTER, VBIND_CENTER);
        title->setFont(mDoExt_getSubFont());
        cardParent->appendChild(title);
    }
    if (title != nullptr) {
        title->move(card.i.x + cardWidth * 0.12f,
            card.i.y + cardHeight * 0.06f);
        title->resize(cardWidth * 0.76f, cardHeight * 0.13f);
        title->setString(64, nativeTitle != nullptr ? text_box_string(nativeTitle) : "");
        title->setFontSize(kItemHelpTitleFontSize, kItemHelpTitleFontSize);
        title->setCharSpace(0.0f);
        title->setFontColor(JUtility::TColor(112, 69, 20, 255),
            JUtility::TColor(139, 89, 28, 255));
        set_text_binding(title, HBIND_CENTER, VBIND_CENTER);
        title->show();
    }
}

HookAction before_item_explain_screen_draw(ModContext*, void* args, void*, void*) {
    auto* screen = mods::arg<J2DScreen*>(args, 0);
    if (s_activeItemExplanation != nullptr &&
        screen == s_activeItemExplanation->mpInfoScreen) {
        // The native message parser refreshes font colors and pane state after
        // the item draw hook starts. Reapply the TPHD treatment at the actual
        // screen draw boundary so those authored defaults cannot win back.
        style_item_explain_card(s_activeItemExplanation);
    }
    return HOOK_CONTINUE;
}

void apply_item_help_fit() {
    if (s_itemHelpDrawText == nullptr) return;
    s_itemHelpDrawText->setFontSize(s_itemHelpOriginalFont.mSizeX * s_itemHelpFitScale,
        s_itemHelpOriginalFont.mSizeY * s_itemHelpFitScale);
    s_itemHelpDrawText->setCharSpace(s_itemHelpOriginalSpacing * s_itemHelpFitScale);
}

void style_item_get_text(dMsgScrnItem_c* itemScreen,
    jmessage_tReference* reference = nullptr) {
    if (itemScreen == nullptr) return;
    // Keep multibyte text and reading guides at their native metrics.
    auto* mainText = itemScreen->mpTm_c[0] != nullptr ?
        static_cast<J2DTextBox*>(itemScreen->mpTm_c[0]->getPanePtr()) : nullptr;
    JUTFont* messageFont = mainText != nullptr ? mainText->getFont() : nullptr;
    if (messageFont == nullptr || messageFont->getFontType() != 0) return;

    JUTFont* font = messageFont;
    itemScreen->field_0x54 = font;
    itemScreen->mFontSize.mSizeX = kItemHelpBodyFontSize;
    itemScreen->mFontSize.mSizeY = kItemHelpBodyFontSize;
    itemScreen->mRubySize = kItemHelpRubyFontSize;
    itemScreen->mLineSpace = kItemHelpBodyLineSpace;
    itemScreen->mCharSpace = 0.0f;
    itemScreen->mRubyCharSpace = 0.0f;

    // All three authored layers draw the same item-get copy: the visible text
    // and its two shadow/outline passes. Keep them on identical metrics so the
    // smaller Dusklight body font remains crisp rather than producing a stock-
    // sized halo around it. Ruby panes are handled separately at half size.
    for (int index = 0; index < 7; ++index) {
        if (itemScreen->mpTm_c[index] != nullptr) {
            auto* text = static_cast<J2DTextBox*>(
                itemScreen->mpTm_c[index]->getPanePtr());
            if (text != nullptr) {
                text->setFont(font);
                text->setFontSize(kItemHelpBodyFontSize, kItemHelpBodyFontSize);
                text->setCharSpace(0.0f);
                text->setLineSpace(kItemHelpBodyLineSpace);
            }
        }
        if (itemScreen->mpTmr_c[index] != nullptr) {
            auto* ruby = static_cast<J2DTextBox*>(
                itemScreen->mpTmr_c[index]->getPanePtr());
            if (ruby != nullptr) {
                ruby->setFont(font);
                ruby->setFontSize(kItemHelpRubyFontSize, kItemHelpRubyFontSize);
                ruby->setCharSpace(0.0f);
                ruby->setLineSpace(kItemHelpBodyLineSpace);
            }
        }
    }

    // The message parser owns the inline controller-glyph positions. Update
    // its metrics at the same time as the panes so X/Y/R and the surrounding
    // words are laid out against the smaller font instead of merely drawn in it.
    if (reference != nullptr) {
        reference->setFont(font);
        reference->setFontSizeX(kItemHelpBodyFontSize);
        reference->setFontSizeY(kItemHelpBodyFontSize);
        reference->setRubySize(kItemHelpRubyFontSize);
        reference->setLineSpace(kItemHelpBodyLineSpace);
        reference->setCharSpace(0.0f);
        reference->setRubyCharSpace(0.0f);
    }
}

void after_item_help_message(ModContext*, void* args, void* result, void*) {
    auto* control = mods::arg<JMessage::TControl*>(args, 0);
    auto* menu = s_activeItemExplanation;
    const bool menuItemHelp = menu != nullptr && menu->mpInfoString != nullptr &&
        menu->mpInfoText != nullptr && control == menu->mpInfoString->mpCtrl &&
        menu->mpInfoString->mpRefer->getPanePtr() == menu->mpInfoText->getPanePtr();
    dMsgObject_c* messageObject = dMsgObject_getMsgObjectClass();
    auto* itemGetScreen = messageObject != nullptr ?
        dynamic_cast<dMsgScrnItem_c*>(messageObject->getScrnDrawPtrLocal()) : nullptr;
    // Some item-get messages clear the transient message-kind flag before the
    // sequence processor reaches their inline button tags. The concrete item
    // screen remains authoritative for the entire card lifetime.
    const bool itemGetHelp = itemGetScreen != nullptr;
    if (itemGetHelp) {
        style_item_get_text(itemGetScreen, messageObject->mpRefer);
    }
    if (result == nullptr || !*static_cast<bool*>(result) ||
        control->pResourceCache_ == nullptr || control->pMessageText_begin_ == nullptr) return;

    const auto* resource = control->pResourceCache_;
    // This wording change is English-only; never reinterpret UTF-16 messages.
    if (resource->oParse_THeader_.get_encoding() == 2 || resource->pMessageText_ == nullptr) return;
    const JMessage::data::TParse_TBlock_messageText block(resource->pMessageText_ - 8);
    const auto blockSize = block.get_size();
    const auto start = reinterpret_cast<std::uintptr_t>(resource->pMessageText_);
    const auto text = reinterpret_cast<std::uintptr_t>(control->pMessageText_begin_);
    if (blockSize < 8 || text < start || text - start >= blockSize - 8) return;
    auto replacement = three_button_item_help({control->pMessageText_begin_,
        blockSize - 8 - (text - start)});
    if (replacement.empty()) return;
    if (!menuItemHelp && !itemGetHelp) return;
    s_itemHelpText = std::move(replacement);

    // Measure with the game's font/tag parser, including dynamic item counts.
    // Only crowded cards shrink, uniformly, retaining their authored line breaks.
    // This separate reference cannot clear or duplicate the real inline icons.
    if (menuItemHelp && s_itemHelpDrawText != nullptr) {
        auto* reference = menu->mpInfoString->mpRefer;
        jmessage_string_tReference fitReference;
        fitReference.setResourceContainer(reference->getResourceContainer());
        fitReference.init(s_itemHelpDrawText, nullptr, reference->getFont(), nullptr, 0);
        jmessage_string_tMeasureProcessor measure(&fitReference);
        measure.process_messageEntryText(control->getProcessor(), control->pEntry_, s_itemHelpText.c_str());
        float widest = 0.0f;
        for (int line = 0; line < fitReference.getLineMax(); ++line) {
            widest = std::max(widest, fitReference.getLineLength(line));
        }
        s_itemHelpFitScale = item_help_fit_scale(s_itemHelpDrawText->getWidth() - 2.0f, widest);
        apply_item_help_fit();
    }
    // Both the native measurement pass and renderer consume this private copy.
    // The original archive and other dialogue remain unchanged.
    control->pMessageText_begin_ = s_itemHelpText.c_str();
    control->pMessageText_current_ = s_itemHelpText.c_str();
}

bool rewrite_item_get_message(JMessage::TControl* control) {
    if (control == nullptr || control->pSequenceProcessor_ == nullptr ||
        control->pResourceCache_ == nullptr || control->pEntry_ == nullptr) {
        return false;
    }

    // Reuse the private message copy across frames. Resetting the sequence
    // on every draw makes inline icons alternate between layouts.
    if (control->pMessageText_begin_ == s_itemGetHelpText.c_str()) return false;

    const auto* resource = control->pResourceCache_;
    // Item-get wording changes are English-only. Keep the read inside the
    // selected message archive's DAT1 block and never reinterpret UTF-16 resources.
    if (resource->oParse_THeader_.get_encoding() == 2 || resource->pMessageText_ == nullptr) {
        return false;
    }
    const JMessage::data::TParse_TBlock_messageText block(resource->pMessageText_ - 8);
    const auto blockSize = block.get_size();
    const auto* source = resource->getMessageText_messageEntry(control->pEntry_);
    const auto start = reinterpret_cast<std::uintptr_t>(resource->pMessageText_);
    const auto text = reinterpret_cast<std::uintptr_t>(source);
    if (source == nullptr || blockSize < 8 || text < start || text - start >= blockSize - 8) {
        return false;
    }

    auto replacement = three_button_item_get_help({source,
        blockSize - 8 - (text - start)});
    if (replacement.empty()) {
        return false;
    }

    // setMessageID has already initialized the sequence processor with the
    // archive text by this point. Reset and reinitialize it once with our
    // private copy so the third R tag participates in parsing, wrapping, and
    // out-font creation instead of merely changing a pointer after parsing.
    s_itemGetHelpText = std::move(replacement);
    control->pSequenceProcessor_->reset();
    control->pMessageText_begin_ = s_itemGetHelpText.c_str();
    control->pszText_update_current_ = nullptr;
    control->pMessageText_current_ = s_itemGetHelpText.c_str();
    control->oStack_renderingProcessor_.clear();
    control->pSequenceProcessor_->setBegin_messageEntryText(
        resource, control->pEntry_, s_itemGetHelpText.c_str());

    // Match TControl::setMessageCode_inSequence_: make both native begin/current
    // pointers ready, then allow dMsgObject's normal update to populate
    // pszText_update_current_. Advancing here consumes the wrong phase of the
    // item-get sequence and can expose stale shared text such as area names.
    return true;
}

void after_item_get_message_index(ModContext*, void* args, void*, void*) {
    auto* messageObject = mods::arg<dMsgObject_c*>(args, 0);
    if (messageObject != nullptr) {
        rewrite_item_get_message(messageObject->mpCtrl);
    }
}

void after_item_get_message_index_demo(ModContext*, void* args, void*, void*) {
    auto* messageObject = mods::arg<dMsgObject_c*>(args, 0);
    if (messageObject != nullptr) {
        rewrite_item_get_message(messageObject->mpCtrl);
    }
}

void apply_item_explain_button_layout(dMenu_ItemExplain_c* menu) {
    if (!use_mod_item_slot()) return;
    if (menu == nullptr) {
        return;
    }
    replace_item_assignment_buttons(menu->mpInfoScreen);
    if (menu->mpInfoString == nullptr || menu->mpInfoString->mpOutFont == nullptr) {
        return;
    }

    COutFont_c* outFont = menu->mpInfoString->mpOutFont;
    const bool combination = item_help_uses_bow_combination(menu->field_0xe1);
    const bool boomerang = menu->field_0xe1 == dItemNo_BOOMERANG_e;
    for (int type : {0, 1, 3, 4, 5, 6, 7}) {
        ResTIMG const* replacement = nullptr;
        switch (item_help_button(type, combination, boomerang)) {
        case ItemHelpButton::Action: replacement = menu_face_button_texture(true); break;
        case ItemHelpButton::Back: replacement = menu_face_button_texture(false); break;
        case ItemHelpButton::Stick: break;
        case ItemHelpButton::ItemX: replacement = item_assignment_button_texture(true); break;
        case ItemHelpButton::ItemY: replacement = item_assignment_button_texture(false); break;
        case ItemHelpButton::Target: replacement = styled_zl_button_texture(); break;
        case ItemHelpButton::Trigger: replacement = styled_zr_button_texture(); break;
        case ItemHelpButton::Shoulder: replacement = styled_r_button_texture(); break;
        case ItemHelpButton::None: break;
        }
        J2DPicture* picture = outFont->mpPane[type];
        if (picture != nullptr && replacement != nullptr) {
            picture->changeTexture(replacement, 0);
            set_neutral_picture_colors(picture);
        }
    }
}

void apply_item_get_assignment_buttons(dMsgScrnItem_c* itemScreen) {
    if (itemScreen == nullptr || itemScreen->mpOutFont == nullptr) return;
    const std::array<std::pair<int, ResTIMG const*>, 3> buttons{{
        {5, item_assignment_button_texture(true)},
        {6, item_assignment_button_texture(false)},
        {7, styled_r_button_texture()},
    }};
    for (const auto& [type, texture] : buttons) {
        if (type == 7 && !use_mod_item_slot()) continue;
        J2DPicture* picture = itemScreen->mpOutFont->mpPane[type];
        if (picture == nullptr || texture == nullptr) continue;
        picture->changeTexture(texture, 0);
        set_neutral_picture_colors(picture);
    }
    if (feature_enabled(Feature::DpadShortcuts) && itemScreen->mItemIndex == dItemNo_MAP_e) {
        // The Dungeon Map acquisition card uses out-font type 2 for its stock
        // white cross. Here it means D-pad Up, not the aiming stick used by
        // other item help, so replace it only on this card.
        J2DPicture* picture = itemScreen->mpOutFont->mpPane[2];
        const ResTIMG* texture = resource_texture(s_dmapBackDpadResource);
        if (picture != nullptr && texture != nullptr) {
            picture->changeTexture(texture, 0);
            set_neutral_picture_colors(picture);
        }
    }
}

struct ItemHelpIconPosition {
    COutFontSet_c* icon = nullptr;
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 width = 0.0f;
    f32 height = 0.0f;
};
std::array<ItemHelpIconPosition, 35> s_itemHelpIconPositions{};
std::size_t s_itemHelpIconPositionCount = 0;
std::array<ItemHelpIconPosition, 35> s_itemGetIconPositions{};
std::size_t s_itemGetIconPositionCount = 0;

void lift_item_get_assignment_icons(dMsgScrnItem_c* itemScreen) {
    if (itemScreen == nullptr || itemScreen->mpOutFont == nullptr ||
        s_itemGetIconPositionCount != 0) return;
    const bool hiddenSkill = itemScreen->isOugiID();
    for (auto* icon : itemScreen->mpOutFont->mpOfs) {
        if (icon == nullptr || s_itemGetIconPositionCount >= s_itemGetIconPositions.size()) {
            continue;
        }
        const int type = icon->getType();
        const bool skillFace = hiddenSkill && (type == 0 || type == 1 || type == 5 || type == 6);
        const bool skillShoulder = hiddenSkill && (type == 3 || type == 4 || type == 7);
        const bool assignment = type == 5 || type == 6 || type == 7;
        // All item cards can embed A/B instructions, including ordinary bombs
        // and skill rewards. The separate Next prompt is not in this queue.
        const bool inlineAction = type == 0 || type == 1;
        // Type 2 is the aiming stick on normal item cards, but the Dungeon Map
        // acquisition deliberately reuses it for D-pad Up.
        const bool aimingStick = (type == 2 && itemScreen->mItemIndex != dItemNo_MAP_e) ||
            type == 9 || type == 69;
        // The map acquisition message uses the directional D-pad glyph 67.
        // Keep its baseline correction local to this card.
        const bool mapDpad = itemScreen->mItemIndex == dItemNo_MAP_e && type == 67;
        if (!assignment && !aimingStick && !inlineAction && !mapDpad && !skillShoulder) continue;
        s_itemGetIconPositions[s_itemGetIconPositionCount++] =
            {icon, icon->getPosX(), icon->getPosY(), icon->getSizeX(), icon->getSizeY()};

        const f32 originalHeight = icon->getSizeY();
        if (skillFace || skillShoulder) {
            // Skill instructions put targeting and attack glyphs on adjacent
            // lines. Moving only the face glyph stacks it onto the unadjusted
            // shoulder glyph. Align both to the same text-line center, retaining
            // the shoulder artwork's size and the parser's reserved advance.
            icon->mPosY -= originalHeight * 0.40f;
            if (skillFace) {
                constexpr f32 faceScale = 0.72f;
                icon->mPosX += icon->getSizeX() * (1.0f - faceScale) * 0.5f;
                icon->mPosY += originalHeight * (1.0f - faceScale) * 0.5f;
                icon->mSizeX *= faceScale;
                icon->mSizeY *= faceScale;
            }
            continue;
        }
        if (assignment) {
            // Leave space before punctuation on all item-acquisition cards.
            // Use the original cell width so Y/X/R shift equally at any HUD
            // scale, before fitting the rectangular shoulder-button artwork.
            icon->mPosX -= icon->getSizeX() * 0.15f;
        }
        if (inlineAction) {
            icon->mPosX -= icon->getSizeX() * 0.15f;
        }
        if (is_playstation_layout(button_layout()) &&
            (type == 0 || type == 1 || type == 5 || type == 6)) {
            // Match the compact face glyphs used on skill cards. Keep the
            // parser's advance unchanged so surrounding text cannot overlap.
            constexpr f32 faceScale = 0.72f;
            icon->mPosX += icon->getSizeX() * (1.0f - faceScale) * 0.5f;
            icon->mPosY += originalHeight * (1.0f - faceScale) * 0.5f;
            icon->mSizeX *= faceScale;
            icon->mSizeY *= faceScale;
        }
        if (type == 7) {
            // Out-font symbols reserve a square cell. Shoulder-button art is
            // rectangular, so fitting its native aspect ratio inside that cell
            // prevents the R texture from being vertically stretched.
            const ResTIMG* texture = styled_r_button_texture();
            if (texture != nullptr && texture->width != 0 && texture->height != 0) {
                const f32 boxWidth = icon->getSizeX();
                const f32 boxHeight = icon->getSizeY();
                const f32 textureAspect = static_cast<f32>(texture->width) /
                    static_cast<f32>(texture->height);
                const f32 boxAspect = boxWidth / boxHeight;
                f32 width = boxWidth;
                f32 height = boxHeight;
                if (textureAspect > boxAspect) {
                    height = width / textureAspect;
                } else {
                    width = height * textureAspect;
                }
                icon->mPosX += (boxWidth - width) * 0.5f;
                icon->mPosY += (boxHeight - height) * 0.5f;
                icon->mSizeX = width;
                icon->mSizeY = height;
            }
        }
        // Assignment caps, inline action caps and the tall aiming-stick art
        // sit below the body-text baseline in the native item-get queue.
        // The map's D-pad needs a smaller lift to center on its instruction
        // line while keeping the lower arm clear of the following line.
        icon->mPosY -= originalHeight * (mapDpad ? 0.25f : 0.40f);
    }
}

void restore_item_get_assignment_icons() {
    for (std::size_t index = 0; index < s_itemGetIconPositionCount; ++index) {
        auto& saved = s_itemGetIconPositions[index];
        saved.icon->mPosX = saved.x;
        saved.icon->mPosY = saved.y;
        saved.icon->mSizeX = saved.width;
        saved.icon->mSizeY = saved.height;
        saved = {};
    }
    s_itemGetIconPositionCount = 0;
}


HookAction before_item_help_out_font_draw(ModContext*, void* args, void*, void*) {
    auto* strings = mods::arg<dMsgString_c*>(args, 0);
    auto* text = mods::arg<J2DTextBox*>(args, 1);
    auto* menu = s_activeItemExplanation;
    const bool menuItemHelp = menu != nullptr && strings == menu->mpInfoString &&
        text != nullptr && text == s_itemHelpDrawText;
    dMsgObject_c* messageObject = dMsgObject_getMsgObjectClass();
    auto* itemScreen = messageObject != nullptr ?
        dynamic_cast<dMsgScrnItem_c*>(messageObject->getScrnDrawPtrLocal()) : nullptr;
    bool itemGetHelp = itemScreen != nullptr && messageObject->mpMsgString == strings;
    if (itemGetHelp) {
        itemGetHelp = false;
        for (int index = 0; index < 7; ++index) {
            if ((itemScreen->mpTm_c[index] != nullptr &&
                    itemScreen->mpTm_c[index]->getPanePtr() == text) ||
                (itemScreen->mpTmr_c[index] != nullptr &&
                    itemScreen->mpTmr_c[index]->getPanePtr() == text)) {
                itemGetHelp = true;
                break;
            }
        }
    }
    if ((!menuItemHelp && !itemGetHelp) || text == nullptr ||
        strings->mpOutFont == nullptr) return HOOK_CONTINUE;

    const bool combination = menuItemHelp &&
        item_help_uses_bow_combination(menu->field_0xe1);
    const bool boomerang = menuItemHelp && menu->field_0xe1 == dItemNo_BOOMERANG_e;
    const bool clawshot = menuItemHelp && (menu->field_0xe1 == dItemNo_HOOKSHOT_e ||
        menu->field_0xe1 == dItemNo_W_HOOKSHOT_e);
    unsigned stickOccurrence = 0;
    for (auto* icon : strings->mpOutFont->mpOfs) {
        if (icon == nullptr || icon->getTextBoxPtr() != text) continue;
        const int type = icon->getType();
        ItemHelpButton button = item_help_button(type, combination, boomerang);
        if (button == ItemHelpButton::None ||
            s_itemHelpIconPositionCount >= s_itemHelpIconPositions.size()) continue;
        if (itemGetHelp && button != ItemHelpButton::ItemX &&
            button != ItemHelpButton::ItemY && button != ItemHelpButton::Shoulder) continue;
        if (button == ItemHelpButton::Stick &&
            !item_help_shift_stick(clawshot, stickOccurrence++)) {
            // Preserve the second Clawshot glyph's already-correct native
            // horizontal and vertical placement.
            continue;
        }
        s_itemHelpIconPositions[s_itemHelpIconPositionCount++] =
            {icon, icon->getPosX(), icon->getPosY()};
        if (menuItemHelp) {
            icon->mPosX = item_help_icon_x(icon->getPosX(), icon->getSizeX(), button);
            icon->mPosY = item_help_icon_y(icon->getPosY(), icon->getSizeY(), button);
        }
    }
    return HOOK_CONTINUE;
}

void after_item_help_out_font_draw(ModContext*, void*, void*, void*) {
    // Item cards cache their icon queue between frames. Restore after drawing
    // so the optical offset never accumulates or leaks into the next card.
    for (std::size_t i = 0; i < s_itemHelpIconPositionCount; ++i) {
        s_itemHelpIconPositions[i].icon->mPosX = s_itemHelpIconPositions[i].x;
        s_itemHelpIconPositions[i].icon->mPosY = s_itemHelpIconPositions[i].y;
    }
    s_itemHelpIconPositionCount = 0;
}

void update_menu_face_button(J2DScreen* screen, const u64 tag,
    const bool nativeAAction) {
    auto* picture = screen != nullptr ?
        as_picture(screen->search(tag)) : nullptr;
    ResTIMG const* texture = menu_face_button_texture(nativeAAction);
    if (picture != nullptr && texture != nullptr) {
        picture->changeTexture(texture, 0);
    }
}

void set_face_button_texture(dMeter2Draw_c* meter, const u64 pictureTag,
    ResTIMG const* texture) {
    if (meter == nullptr || meter->mpScreen == nullptr || texture == nullptr) {
        return;
    }
    J2DPicture* picture = as_picture(meter->mpScreen->search(pictureTag));
    if (picture == nullptr) {
        return;
    }
    const JGeometry::TBox2<f32> originalBounds = picture->getBounds();
    picture->changeTexture(texture, 0);
    // Preserve the archive-authored pane geometry. The replacement uses the
    // same native dimensions. Explicitly restore a single full-image texture
    // span as some archive panes retain atlas-style coordinates when their
    // texture is replaced at runtime.
    picture->resize(originalBounds.getWidth(), originalBounds.getHeight());
    picture->move(originalBounds.i.x, originalBounds.i.y);
    picture->setTexCoord(picture->getTexture(0), BIND15, MIRROR0, false);
    // Texture selection must not override the game's visibility or alpha.
    // Those values drive the wolf/human transformation timing and prompt
    // fades. Replacing the texture can also restore its archive filtering, so
    // explicitly keep the small button lettering bilinear-filtered.
    if (JUTTexture* appliedTexture = picture->getTexture(0);
        appliedTexture != nullptr && appliedTexture->getTexInfo() != nullptr)
    {
        ResTIMG* info = const_cast<ResTIMG*>(appliedTexture->getTexInfo());
        info->minFilter = GX_LINEAR;
        info->magFilter = GX_LINEAR;
    }
}

void set_menu_face_button_texture(J2DScreen* screen, const u64 pictureTag,
    ResTIMG const* texture) {
    if (screen == nullptr || texture == nullptr) {
        return;
    }

    J2DPicture* picture = as_picture(screen->search(pictureTag));
    if (picture == nullptr) {
        return;
    }

    const JGeometry::TBox2<f32> originalBounds = picture->getBounds();
    picture->changeTexture(texture, 0);
    picture->resize(originalBounds.getWidth(), originalBounds.getHeight());
    picture->move(originalBounds.i.x, originalBounds.i.y);
    picture->setTexCoord(picture->getTexture(0), BIND15, MIRROR0, false);
}

// Collection menu -----------------------------------------------------------

ResTIMG const* collect_archive_texture(const char* textureName) {
    JKRArchive* archive = dComIfGp_getCollectResArchive();
    return archive != nullptr && textureName != nullptr ? static_cast<ResTIMG const*>(
        archive->getResource('TIMG', textureName)) : nullptr;
}

f32 collection_right_edge_offset() {
#if TARGET_PC
    // Dusklight's desktop Collection implementation already translates the
    // icon screen by -safeMinX on every widescreen refresh. Adding the same
    // safe-edge delta here a second time pushes the A/B discs beyond the
    // viewport (most visibly on Windows).
    return 0.0f;
#else
    return mDoGph_gInf_c::getMaxXF() - 608.0f;
#endif
}

f32 collection_left_edge() {
#if TARGET_PC
    return mDoGph_gInf_c::getSafeMinXF();
#else
    return mDoGph_gInf_c::getMinXF();
#endif
}

void remember_collect_prompt_width(J2DScreen* screen, const f32 rightOffset) {
    if (screen == nullptr) {
        return;
    }
    for (CollectPromptWidthState& state : s_collectPromptWidthStates) {
        if (state.screen == screen) {
            state.rightOffset = rightOffset;
            return;
        }
    }
    CollectPromptWidthState& state = s_collectPromptWidthStates[
        s_nextCollectPromptWidthState++ % s_collectPromptWidthStates.size()];
    state.screen = screen;
    state.rightOffset = rightOffset;
}

void refresh_collect_prompt_width(J2DScreen* screen) {
    if (screen == nullptr) {
        return;
    }
    for (CollectPromptWidthState& state : s_collectPromptWidthStates) {
        if (state.screen != screen) {
            continue;
        }
        const f32 nextOffset = collection_right_edge_offset();
        const f32 delta = nextOffset - state.rightOffset;
        if (std::fabs(delta) > 0.01f) {
            for (const u64 tag : {MULTI_CHAR('abtn_n'), MULTI_CHAR('a_text_n'),
                     MULTI_CHAR('bbtn_n'), MULTI_CHAR('b_text_n')}) {
                if (J2DPane* pane = screen->search(tag)) {
                    pane->add(delta, 0.0f);
                }
            }
            state.rightOffset = nextOffset;
        }
        return;
    }
}

void simplify_collect_button_decoration(J2DScreen* screen) {
    if (screen == nullptr) {
        return;
    }

    // TPHD retains one shared gold flourish woven behind the A/B diagonal.
    // Keep only the primary wire layer, then reduce and position the group so
    // it supports both discs instead of forming the oversized GameCube halo.
    if (J2DPane* shadow = screen->search(MULTI_CHAR('wire_s'))) {
        shadow->hide();
    }
    if (J2DPane* shadow = screen->search(MULTI_CHAR('wire_s1'))) {
        shadow->hide();
    }
    if (J2DPane* flourish = screen->search(MULTI_CHAR('uzu_n'))) {
        flourish->hide();
    }

    // Anchor to Dusklight's current safe right edge. Unlike a fixed 4:3/16:9
    // branch, this follows arbitrary desktop window sizes and platform safe
    // areas continuously.
    const f32 widescreenOffset = collection_right_edge_offset();

    // Keep both neutral discs compact and place the two rows in the upper-right
    // margin, matching TPHD's right-aligned prompt cluster.
    if (J2DPane* buttonA = screen->search(MULTI_CHAR('abtn_n'))) {
        buttonA->add(widescreenOffset, -6.0f);
        buttonA->scale(0.88f, 0.88f);
    }

    if (J2DPane* actionText = screen->search(MULTI_CHAR('a_text_n'))) {
        // Lift the A action caption slightly so Confirm shares the A disc's
        // visual baseline rather than sitting below it. Move the containing
        // pane so all five native outline/shadow text layers stay registered.
        actionText->add(widescreenOffset - 10.0f, -12.0f);
    }

    // The original B prompt is authored considerably smaller than A. Match
    // their apparent disc sizes while retaining TPHD's tighter second row.
    if (J2DPane* buttonB = screen->search(MULTI_CHAR('bbtn_n'))) {
        buttonB->add(widescreenOffset + 2.0f, -12.0f);
        buttonB->scale(1.25f, 1.25f);
    }
    if (J2DPane* backText = screen->search(MULTI_CHAR('b_text_n'))) {
        backText->add(widescreenOffset - 16.0f, -12.0f);
    }
    remember_collect_prompt_width(screen, widescreenOffset);
}

void replace_collect_background(J2DScreen* screen) {
    ResTIMG const* replacement = resource_texture(s_collectBackgroundResource);
    if (screen == nullptr || replacement == nullptr) {
        return;
    }

    // w_bas05 is the large tiled window-base picture that supplies the brick
    // field behind the Collection UI. Its tag is stable even when an external
    // texture pack replaces the original 128x128 source texture.
    J2DPicture* background = as_picture(screen->search(MULTI_CHAR('w_bas05')));
    if (background == nullptr) {
        return;
    }

    const JGeometry::TBox2<f32> bounds = background->getBounds();
    background->changeTexture(replacement, 0);
    // The original tiled pane's aspect ratio is unrelated to this painting.
    // Establish the artwork's ratio before the viewport-cover transform.
    const f32 width = replacement->height != 0 ?
        bounds.getHeight() * static_cast<f32>(replacement->width) / replacement->height :
        bounds.getWidth();
    background->resize(width, bounds.getHeight());
    background->move(bounds.i.x, bounds.i.y);
    background->setTexCoord(background->getTexture(0), BIND15, MIRROR0, false);
    background->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
        JUtility::TColor(255, 255, 255, 255));
    background->setCornerColor(JUtility::TColor(255, 255, 255, 255));
    background->setAlpha(255);
    background->show();
}

void hide_collect_decoration_texture(J2DPane* pane, ResTIMG const* decorationTexture) {
    if (pane == nullptr || decorationTexture == nullptr) {
        return;
    }

    if (J2DPicture* picture = as_picture(pane);
        picture != nullptr && picture->getTexture(0) != nullptr &&
        picture->getTexture(0)->getTexInfo() == decorationTexture) {
        picture->hide();
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        hide_collect_decoration_texture(child, decorationTexture);
    }
}

void remove_collect_ornaments(J2DScreen* screen) {
    if (screen == nullptr) {
        return;
    }

    // These are the standalone curl, corner, crown, and engraved surround
    // images. The plainer button borders, item cells, and heart components use
    // separate textures and remain visible.
    constexpr const char* ornamentTextures[] = {
        "tt_gold_uzu_long2.bti",
        "tt_horiwaku_lu.bti",
        "tt_horiwaku_side_l_rr.bti",
        "tt_horiwaku_top_rr.bti",
        "tt_kazari_2nd_okan_64.bti",
        "tt_kazari_kani_00.bti",
        "zelda_kazari_sample3_mix_4ch_4_1.bti",
    };
    for (const char* textureName : ornamentTextures) {
        hide_collect_decoration_texture(screen, collect_archive_texture(textureName));
    }
}

void find_largest_picture(J2DPane* pane, J2DPicture*& largest, f32& largestArea) {
    if (pane == nullptr) {
        return;
    }

    if (J2DPicture* picture = as_picture(pane)) {
        const JGeometry::TBox2<f32> bounds = picture->getBounds();
        const f32 area = bounds.getWidth() * bounds.getHeight();
        if (area > largestArea) {
            largest = picture;
            largestArea = area;
        }
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        find_largest_picture(child, largest, largestArea);
    }
}

void hide_other_pictures(J2DPane* pane, J2DPicture* keep) {
    if (pane == nullptr) {
        return;
    }

    if (J2DPicture* picture = as_picture(pane); picture != nullptr && picture != keep) {
        picture->hide();
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        hide_other_pictures(child, keep);
    }
}

void hide_other_pictures(J2DPane* pane, J2DPicture* keepA,
    J2DPicture* keepB) {
    if (pane == nullptr) {
        return;
    }

    if (J2DPicture* picture = as_picture(pane);
        picture != nullptr && picture != keepA && picture != keepB) {
        picture->hide();
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        hide_other_pictures(child, keepA, keepB);
    }
}

void hide_collect_stone_rails(J2DPane* pane) {
    if (pane == nullptr) {
        return;
    }

    if (J2DPicture* picture = as_picture(pane);
        picture != nullptr && picture != s_collectTopRule &&
        picture != s_collectBottomRule) {
        const auto bounds = picture->getBounds();
        if (bounds.getWidth() > 500.0f && bounds.getHeight() < 24.0f &&
            (bounds.i.y < 80.0f || bounds.i.y > 350.0f)) {
            picture->hide();
        }
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        hide_collect_stone_rails(child);
    }
}

void style_collect_edge_rules(J2DScreen* screen) {
    ResTIMG const* texture = resource_texture(s_collectMenuButtonResource);
    if (screen == nullptr || texture == nullptr) {
        return;
    }

    const f32 width = screen->getWidth();
    auto ensureRule = [&](J2DPicture*& rule, const u64 tag, const f32 y) {
        if (rule == nullptr) {
            rule = JKR_NEW J2DPicture(tag,
                JGeometry::TBox2<f32>(0.0f, y, width, y + 1.0f),
                texture, nullptr);
            rule->setTexCoord(rule->getTexture(0), BIND15, MIRROR0, false);
            // Rules belong behind the footer panels, as in TPHD. Appending
            // would draw the lower rule through Save Game and Options.
            screen->insertChild(screen->getFirstChildPane(), rule);
        }
        rule->resize(width, 1.0f);
        rule->move(0.0f, y);
        rule->setBlackWhite(JUtility::TColor(190, 186, 150, 255),
            JUtility::TColor(190, 186, 150, 255));
        rule->setAlpha(210);
        rule->show();
    };

    // TPHD uses a narrow paired rule at each screen edge, not a single
    // GameCube stone band. Keep the pair behind all interactive panels.
    ensureRule(s_collectTopRule, MULTI_CHAR('hd_ctr1'), 20.0f);
    ensureRule(s_collectTopRuleInner, MULTI_CHAR('hd_ctr3'), 23.0f);
    ensureRule(s_collectBottomRule, MULTI_CHAR('hd_ctr2'), 420.0f);
    ensureRule(s_collectBottomRuleInner, MULTI_CHAR('hd_ctr4'), 423.0f);

    // These are the three full-width brick/stone bands in the original
    // Collection screen. Hide them by their stable tags rather than hiding
    // their parent, which also carries part of the HD replacement background.
    for (const u64 tag : {MULTI_CHAR('w_bas02'), MULTI_CHAR('w_sen01'), MULTI_CHAR('w_sen02'),
             MULTI_CHAR('w_sen03'), MULTI_CHAR('w_btn_bg'),
             MULTI_CHAR('w_btn_b1'), MULTI_CHAR('w_btn_kg')}) {
        if (J2DPane* rail = screen->search(tag)) {
            // Visibility is animated back on after Collection queues its
            // screen. Collapse the authored bounds as well, which the
            // animation does not reconstruct.
            rail->hide();
            rail->resize(1.0f, 1.0f);
            rail->move(-1000.0f, -1000.0f);
        }
    }
    hide_collect_stone_rails(screen);
}

void style_collect_menu_panel(J2DScreen* screen, const u64 groupTag,
    const u64 frameTag, J2DPicture*& cachedFrame) {
    ResTIMG const* frameTexture = resource_texture(s_collectMenuButtonResource);
    J2DPane* group = screen != nullptr ? screen->search(groupTag) : nullptr;
    if (group == nullptr || frameTexture == nullptr) {
        return;
    }

    J2DPicture* frame = cachedFrame;
    if (frame == nullptr) {
        J2DPicture* originalFrame = nullptr;
        f32 largestArea = 0.0f;
        find_largest_picture(group, originalFrame, largestArea);
        const auto originalBounds = originalFrame != nullptr ?
            originalFrame->getBounds() : group->getBounds();
        const f32 centerX = (originalBounds.i.x + originalBounds.f.x) * 0.5f;
        const f32 centerY = (originalBounds.i.y + originalBounds.f.y) * 0.5f;
        frame = JKR_NEW J2DPicture(frameTag,
            JGeometry::TBox2<f32>(centerX, centerY, centerX + 1.0f,
                centerY + 1.0f), frameTexture, nullptr);
        frame->setTexCoord(frame->getTexture(0), BIND15, MIRROR0, false);
        group->insertChild(group->getFirstChildPane(), frame);
        cachedFrame = frame;
    }
    if (frame == nullptr) {
        return;
    }

    const JGeometry::TBox2<f32> bounds = frame->getBounds();
    constexpr f32 targetWidth = 156.0f;
    constexpr f32 targetHeight = 28.0f;
    const f32 centerX = (bounds.i.x + bounds.f.x) * 0.5f;
    const f32 centerY = (bounds.i.y + bounds.f.y) * 0.5f;
    hide_other_pictures(group, frame);
    frame->changeTexture(frameTexture, 0);
    frame->resize(targetWidth, targetHeight);
    frame->move(centerX - targetWidth * 0.5f, centerY - targetHeight * 0.5f);
    frame->setTexCoord(frame->getTexture(0), BIND15, MIRROR0, false);
    frame->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
        JUtility::TColor(255, 255, 255, 255));
    frame->setCornerColor(JUtility::TColor(255, 255, 255, 255));
    frame->setAlpha(255);
    frame->show();
}

void configure_hd_picture(J2DPicture* picture);

J2DPane* collect_title_container(J2DScreen* screen) {
    J2DPane* title = screen != nullptr ? screen->search(MULTI_CHAR('t_t00')) : nullptr;
    J2DPane* container = title;
    while (container != nullptr && container->getParentPane() != nullptr) {
        J2DPane* parent = container->getParentPane();
        container = parent;
        if (parent == screen || parent->getWidth() > 220.0f ||
            parent->getHeight() > 40.0f) {
            break;
        }
    }
    return container;
}

void anchor_collect_title_panel() {
    if (s_collectTitleFrame == nullptr) {
        return;
    }
    const auto local = s_collectTitleFrame->getBounds();
#if defined(_WIN32)
    // Windows rewrites the Collection parent transforms immediately before
    // drawing. Compute the current left edge through the complete pane chain;
    // getGlbBounds() can still contain the preceding frame's cached origin at
    // this point, which is what caused the title to flash on entry/return.
    CPaneMgr paneMgr;
    Mtx matrix;
    const Vec globalLeft = paneMgr.getGlobalVtx(
        s_collectTitleFrame, &matrix, 0, false, 0);
    const Vec globalRight = paneMgr.getGlobalVtx(
        s_collectTitleFrame, &matrix, 1, false, 0);
    const f32 localWidth = local.getWidth();
    const f32 globalWidth = std::fabs(globalRight.x - globalLeft.x);
    const f32 scaleX = localWidth > 0.0f && globalWidth > 0.0f ?
        globalWidth / localWidth : 1.0f;
    const f32 targetLeft = collection_left_edge() + 12.0f;
    const f32 delta = targetLeft - globalLeft.x;
#else
    const auto global = s_collectTitleFrame->getGlbBounds();
    const f32 localWidth = local.getWidth();
    const f32 globalWidth = global.getWidth();
    const f32 scaleX = localWidth > 0.0f && globalWidth > 0.0f ?
        globalWidth / localWidth : 1.0f;
    const f32 targetLeft = collection_left_edge() + 12.0f;
    const f32 delta = targetLeft - global.i.x;
#endif
    if (std::fabs(delta) > 0.25f) {
        s_collectTitleFrame->add(delta / scaleX, 0.0f);
    }
    if (s_collectTitleLabel != nullptr) {
        const auto frameBounds = s_collectTitleFrame->getBounds();
        s_collectTitleLabel->resize(frameBounds.getWidth(), frameBounds.getHeight());
        s_collectTitleLabel->move(frameBounds.i.x, frameBounds.i.y);
    }
}

void style_collect_title_panel(J2DScreen* screen, const bool position) {
    J2DPane* container = collect_title_container(screen);
    ResTIMG const* frameTexture = resource_texture(s_collectMenuButtonResource);
    if (container == nullptr || frameTexture == nullptr) {
        return;
    }

    J2DPicture* frame = s_collectTitleFrame;
    if (frame == nullptr) {
        J2DPicture* originalFrame = nullptr;
        f32 largestArea = 0.0f;
        find_largest_picture(container, originalFrame, largestArea);
        if (originalFrame == nullptr) {
            return;
        }
        const auto originalBounds = originalFrame->getBounds();
        const f32 centerX = (originalBounds.i.x + originalBounds.f.x) * 0.5f;
        const f32 centerY = (originalBounds.i.y + originalBounds.f.y) * 0.5f;
        frame = JKR_NEW J2DPicture(MULTI_CHAR('hd_ctfr'),
            JGeometry::TBox2<f32>(centerX, centerY, centerX + 1.0f,
                centerY + 1.0f), frameTexture, nullptr);
        frame->setTexCoord(frame->getTexture(0), BIND15, MIRROR0, false);
        container->insertChild(container->getFirstChildPane(), frame);
        s_collectTitleFrame = frame;
    }
    if (frame == nullptr) {
        return;
    }

    constexpr f32 targetWidth = 235.0f;
    constexpr f32 targetHeight = 36.0f;
    const auto bounds = frame->getBounds();
    const f32 centerX = (bounds.i.x + bounds.f.x) * 0.5f;
    const f32 centerY = (bounds.i.y + bounds.f.y) * 0.5f;
    hide_other_pictures(container, frame);
    frame->changeTexture(frameTexture, 0);
    frame->resize(targetWidth, targetHeight);
    frame->move(centerX - targetWidth * 0.5f, centerY - targetHeight * 0.5f);
    configure_hd_picture(frame);
    frame->setBlackWhite(JUtility::TColor(38, 40, 20, 255),
        JUtility::TColor(224, 224, 178, 255));

    if (!position) {
        if (s_collectTitleLabel != nullptr) {
            const auto frameBounds = frame->getBounds();
            s_collectTitleLabel->resize(frameBounds.getWidth(),
                frameBounds.getHeight());
            s_collectTitleLabel->move(frameBounds.i.x, frameBounds.i.y);
            s_collectTitleLabel->setFontSize(20.0f, 20.0f);
            s_collectTitleLabel->show();
        }
        for (const u64 tag : {MULTI_CHAR('t_t00'), MULTI_CHAR('f_t00')}) {
            if (J2DPane* nativeTitle = screen->search(tag)) {
                nativeTitle->hide();
            }
        }
        anchor_collect_title_panel();
        return;
    }

    container->add(-175.0f, -2.0f);
    frame->add(-138.0f, -5.0f);
    JUTFont* titleFont = nullptr;
    for (const u64 tag : {MULTI_CHAR('t_t00'), MULTI_CHAR('f_t00')}) {
        auto* text = static_cast<J2DTextBox*>(screen->search(tag));
        if (text == nullptr) {
            continue;
        }
        if (titleFont == nullptr && text->getFont() != nullptr) {
            titleFont = text->getFont();
        }
        text->hide();
    }

    const auto frameBounds = frame->getBounds();
    if (s_collectTitleLabel == nullptr) {
        s_collectTitleLabel = JKR_NEW J2DTextBox(MULTI_CHAR('hd_ctxt'),
            frameBounds, nullptr, localized_label(MenuLabel::Collection).c_str(), 512, HBIND_CENTER,
            VBIND_CENTER);
        s_collectTitleLabel->setFont(titleFont);
        container->appendChild(s_collectTitleLabel);
    }
    s_collectTitleLabel->resize(frameBounds.getWidth(), frameBounds.getHeight());
    s_collectTitleLabel->move(frameBounds.i.x, frameBounds.i.y);
    s_collectTitleLabel->setFontSize(20.0f, 20.0f);
    s_collectTitleLabel->setCharSpace(0.0f);
    s_collectTitleLabel->setFontColor(JUtility::TColor(245, 245, 238, 255),
        JUtility::TColor(255, 255, 255, 255));
    s_collectTitleLabel->show();
    anchor_collect_title_panel();
}

void refresh_collect_menu_frames(dMenu_Collect2D_c* menu) {
    if (menu == nullptr || menu->mpScreen == nullptr) {
        return;
    }
    style_collect_title_panel(menu->mpScreen, false);
    style_collect_menu_panel(menu->mpScreen, MULTI_CHAR('sa_tex_n'),
        MULTI_CHAR('hd_csav'), s_collectSaveFrame);
    style_collect_menu_panel(menu->mpScreen, MULTI_CHAR('op_tex_n'),
        MULTI_CHAR('hd_copt'), s_collectOptionsFrame);
    if (J2DPane* footer = menu->mpScreen->search(MULTI_CHAR('sa_op_n'))) {
        hide_other_pictures(footer, s_collectSaveFrame, s_collectOptionsFrame);
    }
    style_collect_edge_rules(menu->mpScreen);
}

void position_collect_footer_cursor(dMenu_Collect2D_c* menu) {
    if (menu == nullptr || menu->mpDrawCursor == nullptr ||
        menu->mpDrawCursor->mpScreen == nullptr ||
        s_collectSaveFrame == nullptr || s_collectOptionsFrame == nullptr) {
        return;
    }

    // Row 5 contains the Save and Options buttons.
    if (menu->getCursorY() != 5) {
        return;
    }
    J2DPicture* target = menu->getCursorX() == 0 ? s_collectSaveFrame :
        menu->getCursorX() == 1 ? s_collectOptionsFrame : nullptr;
    if (target == nullptr) {
        return;
    }
#if defined(_WIN32)
    // The Windows desktop layout scales the footer's parent rather than the
    // frame itself. dSelect_cursor_c::setPos(..., target, true) only sees the
    // frame's local scale, so it places the four corners using the much wider
    // unscaled bounds. Drive the final corner centers from rendered global
    // bounds instead; this is the last pass before the cursor is drawn.
    const auto& bounds = target->getGlbBounds();
    // J2DPane::getGlbBounds() supplies the correct rendered dimensions here,
    // but its cached origin does not include the footer's final PC parent
    // transforms. Use the same recursive center calculation as Collection's
    // native cursorPosSet() so Save Game and Options each inherit their own
    // complete transform chain.
    CPaneMgr paneMgr;
    const Vec center = paneMgr.getGlobalVtxCenter(target, false, 0);
    const f32 halfWidth = bounds.getWidth() * 0.5f + 5.0f;
    const f32 halfHeight = bounds.getHeight() * 0.5f;
    menu->mpDrawCursor->setPos(center.x, center.y, nullptr, false);
    constexpr u64 cornerTags[] = {
        MULTI_CHAR('l_u_null'), MULTI_CHAR('l_d_null'),
        MULTI_CHAR('r_u_null'), MULTI_CHAR('r_d_null'),
    };
    for (int corner = 0; corner < 4; ++corner) {
        if (J2DPane* pane = menu->mpDrawCursor->mpScreen->search(
                cornerTags[corner])) {
            menu->mpDrawCursor->moveCenter(pane,
                corner < 2 ? -halfWidth : halfWidth,
                corner % 2 == 0 ? -halfHeight : halfHeight);
        }
    }
#else
    position_cursor_outside_frame(menu->mpDrawCursor, target, 2.0f, 3.0f);
#endif
}

void apply_collect_menu_typography(dMenu_Collect2D_c* menu) {
    if (menu == nullptr || menu->mpScreen == nullptr || menu->getIconScreen() == nullptr) {
        return;
    }

    J2DScreen* mainScreen = menu->mpScreen;
    J2DScreen* iconScreen = menu->getIconScreen();
    auto* prompt = static_cast<J2DTextBox*>(iconScreen->search(MULTI_CHAR('atext1_5')));
    if (prompt == nullptr || prompt->getFont() == nullptr) {
        return;
    }

    // Collection was authored with the larger ruby/title face. Reuse the
    // action-prompt font so it matches Equip and Back while retaining the
    // title's authored size and centering.
    for (const u64 tag : {MULTI_CHAR('t_t00'), MULTI_CHAR('f_t00')}) {
        auto* title = static_cast<J2DTextBox*>(mainScreen->search(tag));
        if (title != nullptr) {
            title->setFont(prompt->getFont());
        }
    }

    J2DTextBox::TFontSize promptSize;
    prompt->getFontSize(promptSize);
    constexpr u64 saveTextTags[] = {
        MULTI_CHAR('sav_0'), MULTI_CHAR('sav_1'), MULTI_CHAR('sav_2'),
        MULTI_CHAR('f_sav_0'), MULTI_CHAR('f_sav_1'), MULTI_CHAR('f_sav_2'),
    };
    constexpr u64 optionTextTags[] = {
        MULTI_CHAR('opt_0'), MULTI_CHAR('opt_1'), MULTI_CHAR('opt_2'),
        MULTI_CHAR('f_opt_0'), MULTI_CHAR('f_opt_1'), MULTI_CHAR('f_opt_2'),
    };
    for (const u64 tag : saveTextTags) {
        auto* text = static_cast<J2DTextBox*>(mainScreen->search(tag));
        if (text != nullptr) {
            text->hide();
        }
    }
    for (const u64 tag : optionTextTags) {
        auto* text = static_cast<J2DTextBox*>(mainScreen->search(tag));
        if (text != nullptr) {
            text->hide();
        }
    }

    // The GameCube layout stacks three copies of each footer label to create
    // its broad glow. TPHD uses one clean, compact label inside each framed
    // button, so retain only the primary localized text pane.
    auto* saveLabel = static_cast<J2DTextBox*>(
        mainScreen->search(MULTI_CHAR('f_sav_0')));
    auto* optionsLabel = static_cast<J2DTextBox*>(
        mainScreen->search(MULTI_CHAR('f_opt_0')));
    if (saveLabel != nullptr) {
        saveLabel->setFont(prompt->getFont());
        saveLabel->setFontSize(15.0f, 15.0f);
        saveLabel->setFontColor(JUtility::TColor(242, 242, 237, 255),
            JUtility::TColor(255, 255, 255, 255));
        saveLabel->setString(512, localized_label(MenuLabel::Save).c_str());
        // Keep the label centred in the visible HD frame.
        saveLabel->add(0.5f, 5.5f);
        saveLabel->show();
    }
    if (optionsLabel != nullptr) {
        optionsLabel->setFont(prompt->getFont());
        optionsLabel->setFontSize(15.0f, 15.0f);
        optionsLabel->setFontColor(JUtility::TColor(242, 242, 237, 255),
            JUtility::TColor(255, 255, 255, 255));
        optionsLabel->setString(512, localized_label(MenuLabel::Options).c_str());
        // Keep the label centred in the visible HD frame.
        optionsLabel->add(2.5f, 5.5f);
        optionsLabel->show();
    }

    remove_collect_ornaments(mainScreen);
    style_collect_title_panel(mainScreen, true);

    if (J2DPane* save = mainScreen->search(MULTI_CHAR('sa_tex_n'))) {
        save->add(-133.0f, 12.0f);
    }
    if (J2DPane* options = mainScreen->search(MULTI_CHAR('op_tex_n'))) {
        options->add(102.0f, 11.0f);
    }
    style_collect_menu_panel(mainScreen, MULTI_CHAR('sa_tex_n'),
        MULTI_CHAR('hd_csav'), s_collectSaveFrame);
    style_collect_menu_panel(mainScreen, MULTI_CHAR('op_tex_n'),
        MULTI_CHAR('hd_copt'), s_collectOptionsFrame);
    if (s_collectSaveFrame != nullptr) {
        s_collectSaveFrame->add(112.0f, -5.0f);
    }
    if (s_collectOptionsFrame != nullptr) {
        s_collectOptionsFrame->add(-115.0f, -5.0f);
    }
    if (J2DPane* footer = mainScreen->search(MULTI_CHAR('sa_op_n'))) {
        hide_other_pictures(footer, s_collectSaveFrame, s_collectOptionsFrame);
    }
    style_collect_edge_rules(mainScreen);
}

void configure_hd_picture(J2DPicture* picture);

// Options menu --------------------------------------------------------------

void hide_option_native_art(J2DPane* pane) {
    if (pane == nullptr) {
        return;
    }

    if (as_picture(pane) != nullptr || pane->getTypeID() == 17 ||
        pane->getTypeID() == 19) {
        pane->hide();
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        hide_option_native_art(child);
    }
}

void configure_hd_picture(J2DPicture* picture) {
    if (picture == nullptr) {
        return;
    }
    picture->setTexCoord(picture->getTexture(0), BIND15, MIRROR0, false);
    picture->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
        JUtility::TColor(255, 255, 255, 255));
    picture->setCornerColor(JUtility::TColor(255, 255, 255, 255));
    picture->setAlpha(255);
    picture->show();
}

J2DPane* make_hd_prompt_label(u64 tag,
    const JGeometry::TBox2<f32>& bounds, const char* value,
    J2DTextBoxHBinding alignment = HBIND_RIGHT) {
    const auto translated = localized_label(std::strcmp(value, "Confirm") == 0 ?
        MenuLabel::Confirm : MenuLabel::Back);
    auto* label = JKR_NEW J2DTextBox(tag, bounds, nullptr,
        translated.empty() ? value : translated.c_str(), 512, alignment, VBIND_CENTER);
    label->setFont(mDoExt_getMesgFont());
    label->setFontSize(12.0f, 12.0f);
    label->setCharSpace(0.0f);
    label->setLineSpace(15.0f);
    label->setFontColor(JUtility::TColor(238, 238, 232, 255),
        JUtility::TColor(255, 255, 255, 255));
    if (bounds.getWidth() > 1) fit_localized_label(label, 12.0f);
    return label;
}

// Shared three-choice prompt (Midna, message choices, and similar screens) --

std::array<char, 128> clean_three_select_label(const char* text) {
    std::array<char, 128> cleaned = {};
    if (text == nullptr) {
        return cleaned;
    }

    auto isPadding = [](const unsigned char value) {
        return value == ' ' || value == '\t' || value == '\r' || value == '\n';
    };
    const char* begin = text;
    while (*begin != '\0' && isPadding(static_cast<unsigned char>(*begin))) {
        ++begin;
    }
    // Map Warp confirmation strings are prefixed with an ESC CR[n] command
    // that horizontally positions YES/NO inside the original GameCube pane.
    // The replacement textbox is already centered, so retaining that command
    // shifts the visible word to the right. Remove leading layout commands
    // while preserving the localized text that follows them.
    while (static_cast<unsigned char>(*begin) == 0x1b) {
        const char* commandEnd = std::strchr(begin, ']');
        if (commandEnd == nullptr) {
            break;
        }
        begin = commandEnd + 1;
        while (*begin != '\0' && isPadding(static_cast<unsigned char>(*begin))) {
            ++begin;
        }
    }
    const char* end = begin + std::strlen(begin);
    while (end > begin && isPadding(static_cast<unsigned char>(end[-1]))) {
        --end;
    }

    const std::size_t length = std::min<std::size_t>(
        static_cast<std::size_t>(end - begin), cleaned.size() - 1);
    std::memcpy(cleaned.data(), begin, length);
    cleaned[length] = '\0';
    return cleaned;
}

f32 three_select_label_font_size(JUTFont* font, const char* text,
    const f32 panelWidth) {
    constexpr f32 defaultSize = 13.5f;
    constexpr f32 minimumSize = 9.5f;
    constexpr f32 horizontalPadding = 12.0f;
    if (font == nullptr || text == nullptr || text[0] == '\0' ||
        font->getHeight() <= 0)
    {
        return defaultSize;
    }

    const f32 scale = defaultSize / static_cast<f32>(font->getHeight());
    f32 textWidth = 0.0f;
    for (const unsigned char* cursor =
             reinterpret_cast<const unsigned char*>(text);
         *cursor != 0; ++cursor)
    {
        textWidth += static_cast<f32>(font->getWidth(*cursor)) * scale;
    }

    const f32 availableWidth = panelWidth - horizontalPadding;
    if (textWidth <= availableWidth || textWidth <= 0.0f) {
        return defaultSize;
    }
    return std::max(minimumSize, defaultSize * availableWidth / textWidth);
}

void style_three_select_prompt(dMsgScrn3Select_c* menu) {
    if (menu == nullptr || menu->mpScreen == nullptr) {
        return;
    }

    ResTIMG const* normal = resource_texture(s_midnaChoiceRowResource);
    ResTIMG const* selected = resource_texture(s_midnaChoiceSelectedRowResource);
    if (normal == nullptr || selected == nullptr) {
        return;
    }

    constexpr u64 frameTags[] = {
        MULTI_CHAR('hd_3s0'), MULTI_CHAR('hd_3s1'), MULTI_CHAR('hd_3s2'),
    };
    constexpr u64 labelTags[] = {
        MULTI_CHAR('hd_3t0'), MULTI_CHAR('hd_3t1'), MULTI_CHAR('hd_3t2'),
    };
    const J2DTextBox* firstSource = menu->mpTmSel_c[0] != nullptr ?
        static_cast<J2DTextBox*>(menu->mpTmSel_c[0]->getPanePtr()) : nullptr;
    const std::array<char, 128> firstNativeLabel =
        clean_three_select_label(text_box_string(firstSource));
    const bool isMidnaPrompt =
        std::strstr(firstNativeLabel.data(), "Transform into") != nullptr;
    const bool isTwoChoicePrompt = menu->mSelNum == 2;
    daAlink_c* link = daAlink_getAlinkActorClass();
    const bool isWolf = link != nullptr && link->checkWolf();
    const char* midnaPromptLabels[] = {
        isWolf ? "Transform into human" : "Transform into wolf",
        "Warp",
        "Talk to Midna",
    };
    s_activeThreeSelectCursor = menu->mpSelectCursor;
    s_activeThreeSelectFrame = nullptr;

    for (std::size_t index = 0; index < 3; ++index) {
        J2DPane* row = menu->mpSel_c[index] != nullptr ?
            menu->mpSel_c[index]->getPanePtr() : nullptr;
        J2DTextBox* text = menu->mpTmSel_c[index] != nullptr ?
            static_cast<J2DTextBox*>(menu->mpTmSel_c[index]->getPanePtr()) : nullptr;
        if (row == nullptr || text == nullptr) {
            continue;
        }

        // Remove the five-piece wooden GameCube window and its animated cloud
        // layers. The row/null panes remain intact so all native opening,
        // selection, pointer, and closing behavior continues to work.
        if (menu->mpSelCld_c[index] != nullptr) {
            menu->mpSelCld_c[index]->hide();
        }
        if (menu->mpSelCldr_c[index] != nullptr) {
            menu->mpSelCldr_c[index]->hide();
        }
        if (menu->mpSelCldm_c[index] != nullptr) {
            menu->mpSelCldm_c[index]->hide();
        }
        for (std::size_t part = 0; part < 5; ++part) {
            if (menu->mpSelCldw_c[part][index] != nullptr) {
                menu->mpSelCldw_c[part][index]->hide();
            }
        }

        J2DPane* textParent = text->getParentPane();
        if (textParent == nullptr) {
            continue;
        }
        J2DPicture* frame = as_picture(menu->mpScreen->search(frameTags[index]));
        if (frame == nullptr) {
            const JGeometry::TBox2<f32> textBounds = text->getBounds();
            frame = JKR_NEW J2DPicture(frameTags[index],
                JGeometry::TBox2<f32>(textBounds.i.x - 9.0f,
                    textBounds.i.y - 5.0f, textBounds.f.x + 9.0f,
                    textBounds.f.y + 5.0f), normal, nullptr);
            configure_hd_picture(frame);
            if (J2DPane* first = textParent->getFirstChildPane()) {
                textParent->insertChild(first, frame);
            } else {
                textParent->appendChild(frame);
            }
        }

        // TPHD uses compact, consistent choice panels rather than the full
        // width of the original GameCube text pane. Three-choice labels use
        // the same sibling coordinate space as the frame; two-choice labels
        // are anchored inside the frame below to avoid their extra native
        // width translation.
        const JGeometry::TBox2<f32> textBounds = text->getBounds();
        const f32 panelWidth = s_goldenBugsChoiceDraw ? 212.0f : 156.0f;
        constexpr f32 panelHeight = 34.0f;
        const f32 textCenterX = (textBounds.i.x + textBounds.f.x) * 0.5f;
        const f32 textCenterY = (textBounds.i.y + textBounds.f.y) * 0.5f;
        frame->move(textCenterX - panelWidth * 0.5f,
            textCenterY - panelHeight * 0.5f);
        frame->resize(panelWidth, panelHeight);
        frame->changeTexture(index == menu->mSelNo ? selected : normal, 0);
        configure_hd_picture(frame);
        frame->setAlpha(index == menu->mSelNo ? 255 : 205);
        if (index == menu->mSelNo) {
            s_activeThreeSelectFrame = frame;
        }

        // The native selected-row animation rewrites the original label's
        // transform after the layout pass. Draw an independent label in the
        // same bounds as the HD frame so every state remains truly centered.
        J2DTextBox* label = static_cast<J2DTextBox*>(
            menu->mpScreen->search(labelTags[index]));
        if (label == nullptr) {
            const JGeometry::TBox2<f32> labelBounds = isTwoChoicePrompt ?
                JGeometry::TBox2<f32>(0.0f, 0.0f, panelWidth, panelHeight) :
                JGeometry::TBox2<f32>(textCenterX - panelWidth * 0.5f,
                    textCenterY - panelHeight * 0.5f,
                    textCenterX + panelWidth * 0.5f,
                    textCenterY + panelHeight * 0.5f);
            label = JKR_NEW J2DTextBox(labelTags[index],
                labelBounds,
                nullptr, "", 128, HBIND_CENTER, VBIND_CENTER);
            label->setFont(text->getFont());
            (isTwoChoicePrompt ? static_cast<J2DPane*>(frame) : textParent)
                ->appendChild(label);
        }
        // Two-choice prompts use rows B/C and apply a width-dependent native
        // translation to their original text panes. Keep the replacement
        // label inside the HD frame so it cannot drift independently from the
        // panel. Three-choice prompts retain their sibling
        // geometry.
        J2DPane* desiredLabelParent = isTwoChoicePrompt ?
            static_cast<J2DPane*>(frame) : textParent;
        if (label->getParentPane() != desiredLabelParent) {
            if (J2DPane* currentParent = label->getParentPane()) {
                currentParent->mPaneTree.removeChild(&label->mPaneTree);
            }
            desiredLabelParent->appendChild(label);
        }
        const JGeometry::TBox2<f32> frameBounds = frame->getBounds();
        constexpr f32 labelSpacing = 0.0f;
        // The original GameCube Midna strings include horizontal whitespace
        // used by their right-aligned native panes. Retain the localized words
        // but remove that layout padding before placing them in the centered
        // HD textbox. Ordinary dialogue strings pass through unchanged.
        const std::array<char, 128> nativeLabel =
            clean_three_select_label(text_box_string(text));
        const char* displayLabel = isMidnaPrompt ?
            midnaPromptLabels[index] : nativeLabel.data();

        // Use the full panel width to avoid fractional-width wrapping in J2D.
        // Set bounds and alignment before assigning the label.
        if (isTwoChoicePrompt) {
            label->move(0.0f, 0.0f);
            label->resize(frameBounds.getWidth(), frameBounds.getHeight());
        } else {
            label->move(frameBounds.i.x, frameBounds.i.y);
            label->resize(frameBounds.getWidth(), frameBounds.getHeight());
        }
        label->mFlags = static_cast<u8>((label->mFlags & ~0x0f) |
            (HBIND_CENTER << 2) | VBIND_CENTER);
        const f32 labelFontSize = three_select_label_font_size(
            text->getFont(), displayLabel, frameBounds.getWidth());
        label->setFontSize(labelFontSize, labelFontSize);
        label->setCharSpace(labelSpacing);
        // This renderer is shared by Midna and ordinary dialogue choices.
        // Preserve the live game-owned string instead of applying Midna's
        // three labels globally; the native pane continues to receive each
        // screen's localized message while the independent pane supplies only
        // the HD presentation.
        label->setString(128, displayLabel);
        label->setFontColor(
            index == menu->mSelNo ? JUtility::TColor(246, 246, 240, 255) :
                                    JUtility::TColor(185, 183, 176, 235),
            JUtility::TColor(255, 255, 255, 255));
        label->setAlpha(255);
        label->show();
        // Alpha can be restored by the native row animation later in the
        // draw. A zero font size safely prevents the source label from being
        // rendered without mutating its game-owned string buffer.
        text->setFontSize(0.0f, 0.0f);
        text->setAlpha(0);
        // Hide the duplicate *_tf_f text layer on inactive choices too.
        if (menu->mpTmrSel_c[index] != nullptr) {
            auto* alternateText = static_cast<J2DTextBox*>(
                menu->mpTmrSel_c[index]->getPanePtr());
            if (alternateText != nullptr) {
                alternateText->setFontSize(0.0f, 0.0f);
                alternateText->setAlpha(0);
            }
        }
    }
}

// Dungeon map ---------------------------------------------------------------

constexpr f32 kDmapMapOffsetX = -124.0f;
constexpr f32 kDmapMapOffsetY = 16.0f;
constexpr f32 kDmapFloorScaleX = 1.20f;
constexpr f32 kDmapFloorOffsetX = -215.0f;
constexpr f32 kDmapFloorOffsetY = 13.0f;

// Only relocate native draws. The game retains ownership of the enhanced-map
// setting, event checks, counts, colors, and menu lifecycle.
dMenu_DmapBg_c* s_dmapDrawing = nullptr;

void position_dmap_global_center(J2DPane* pane, f32 x, f32 y) {
    if (pane == nullptr || pane->getParentPane() == nullptr) return;
    CPaneMgr manager;
    const Vec center = manager.getGlobalVtxCenter(pane, false, 0);
    Mtx parent;
    manager.getGlobalVtx(pane->getParentPane(), &parent, 0, false, 0);
    const f32 determinant = parent[0][0] * parent[1][1] -
        parent[0][1] * parent[1][0];
    if (std::abs(determinant) < 0.0001f) return;
    const f32 dx = x - center.x;
    const f32 dy = y - center.y;
    pane->translate(pane->getTranslateX() +
            (parent[1][1] * dx - parent[0][1] * dy) / determinant,
        pane->getTranslateY() +
            (parent[0][0] * dy - parent[1][0] * dx) / determinant);
}

#include "map_responsive_screen.inc"

#include "dungeon_map_screen.inc"

J2DTextBox* fmap_text_source(J2DScreen* screen, const u64* tags,
    std::size_t count) {
    if (screen == nullptr) {
        return nullptr;
    }
    for (std::size_t index = 0; index < count; ++index) {
        auto* text = static_cast<J2DTextBox*>(screen->search(tags[index]));
        const char* value = text_box_string(text);
        if (text != nullptr && value != nullptr && value[0] != '\0') {
            return text;
        }
    }
    return nullptr;
}

void apply_fmap_background(dMenu_Fmap2DBack_c* map) {
    if (map == nullptr || map->mpBackScreen == nullptr || map->mpBackTex == nullptr) {
        return;
    }
    ResTIMG const* background = resource_texture(s_fileSelectBackgroundResource);
    if (background == nullptr) {
        return;
    }

    // mpBackTex is also the native transition dimmer; its draw overrides the
    // texture colours with black. Give the patterned backdrop its own pane.
    auto* screen = map->mpBackScreen;
    if (auto* native = screen->search(MULTI_CHAR('ROOT'))) native->hide();
    auto* picture = as_picture(screen->search(MULTI_CHAR('hd_fbg')));
    if (picture == nullptr) {
        picture = JKR_NEW J2DPicture(MULTI_CHAR('hd_fbg'),
            JGeometry::TBox2<f32>(0, 0, 608, 448), background, nullptr);
        configure_hd_picture(picture);
        screen->appendChild(picture); // Outside the native fixed-size caches.
    }
    const float scale = mDoGph_gInf_c::hudAspectScaleUp;
    picture->resize(mDoGph_gInf_c::getWidthF() / scale, mDoGph_gInf_c::getHeightF());
    picture->move((mDoGph_gInf_c::getMinXF() - mDoGph_gInf_c::getSafeMinXF()) / scale,
        mDoGph_gInf_c::getMinYF());
    picture->setAlpha(static_cast<u8>(255 * std::clamp(map->mAlphaRate, 0.0f, 1.0f)));
    screen->show();
}

void add_fmap_top_overlay(dMenu_Fmap2DTop_c* map) {
    if (map == nullptr || map->mpTitleScreen == nullptr ||
        map->mpTitleScreen->search(MULTI_CHAR('hd_ftop')) != nullptr) {
        return;
    }

    constexpr u64 titleTags[] = {
        MULTI_CHAR('ffont00'), MULTI_CHAR('ffontl0'), MULTI_CHAR('ffontl1'),
        MULTI_CHAR('ffontl2'), MULTI_CHAR('ffontb0'), MULTI_CHAR('ffontb3'),
        MULTI_CHAR('ffontb4'),
    };
    constexpr u64 aTags[] = {
        MULTI_CHAR('font_at1'), MULTI_CHAR('font_at2'), MULTI_CHAR('font_at3'),
        MULTI_CHAR('font_at4'), MULTI_CHAR('font_at5'),
    };
    J2DTextBox* titleSource = fmap_text_source(map->mpTitleScreen,
        titleTags, std::size(titleTags));
    J2DTextBox* promptSource = fmap_text_source(map->mpTitleScreen,
        aTags, std::size(aTags));
    if (titleSource == nullptr || promptSource == nullptr) {
        return;
    }

    JKRHeap* previousHeap = map->mpHeap != nullptr ?
        mDoExt_setCurrentHeap(map->mpHeap) : nullptr;
    auto* group = JKR_NEW J2DPane(MULTI_CHAR('hd_ftop'),
        JGeometry::TBox2<f32>(0.0f, 0.0f, 608.0f, 448.0f));
    map->mpTitleScreen->appendChild(group);

    if (ResTIMG const* frameTexture = resource_texture(s_collectBannerResource)) {
        auto* frame = JKR_NEW J2DPicture(MULTI_CHAR('hd_ftfr'),
            JGeometry::TBox2<f32>(18.0f, 16.0f, 246.0f, 51.0f),
            frameTexture, nullptr);
        configure_hd_picture(frame);
        group->appendChild(frame);
    }
    auto* title = JKR_NEW J2DTextBox(MULTI_CHAR('hd_fttx'),
        JGeometry::TBox2<f32>(30.0f, 17.0f, 234.0f, 50.0f), nullptr,
        "", 64, HBIND_CENTER, VBIND_CENTER);
    title->setFont(titleSource->getFont());
    title->setFontSize(20.0f, 20.0f);
    title->setCharSpace(-0.5f);
    title->setFontColor(JUtility::TColor(242, 242, 235, 255),
        JUtility::TColor(255, 255, 255, 255));
    group->appendChild(title);

    // Use the native control pane only to locate and suppress the old prompt
    // art. The replacement lives on the title screen so it can be anchored to
    // the current widescreen-safe edge without inheriting native animation.
    // Portals is a primary map action in TPHD.  The stock GameCube prompt
    // used a very small Z label here, which made both the translated label
    // and shoulder icon noticeably harder to read than the zoom controls.
    // Keep the row compact, but give it the same visual weight and preserve
    // the wide shoulder-button silhouette instead of squeezing it into a square.
    constexpr f32 fontSizes[] = {10.5f, 10.0f, 11.0f};
    // Shoulder-button resources use a square 64x64 canvas; their wide shell
    // is already composed inside that canvas.  Keep the pane square so the
    // artwork is scaled uniformly instead of flattening it a second time.
    constexpr f32 iconWidths[] = {20.0f, 14.0f, 16.0f};
    constexpr f32 iconHeights[] = {20.0f, 14.0f, 16.0f};
    constexpr f32 centers[] = {12.0f, 34.0f, 60.0f};
    constexpr u64 textTags[] = {
        MULTI_CHAR('hd_fpt0'), MULTI_CHAR('hd_fpt1'), MULTI_CHAR('hd_fpt2'),
    };
    constexpr u64 iconTags[] = {
        MULTI_CHAR('hd_fri0'), MULTI_CHAR('hd_fai1'), MULTI_CHAR('hd_fbi2'),
    };
    ResTIMG const* iconTextures[] = {
        styled_l_button_texture(), menu_face_button_texture(true),
        menu_face_button_texture(false),
    };
    J2DPane* controlAnchor = map->mpContPane->getPanePtr();
    if (controlAnchor == nullptr) {
        if (previousHeap != nullptr) {
            mDoExt_setCurrentHeap(previousHeap);
        }
        return;
    }
    for (J2DPane* child = controlAnchor->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        child->hide();
    }
    constexpr f32 promptWidth = 150.0f;
    constexpr f32 promptHeight = 76.0f;
    auto* promptGroup = JKR_NEW J2DPane(MULTI_CHAR('hd_fctl'),
        JGeometry::TBox2<f32>(0.0f, 0.0f, promptWidth, promptHeight));
    group->appendChild(promptGroup);
    constexpr f32 railX = promptWidth - 8.0f;
    for (std::size_t index = 0; index < std::size(textTags); ++index) {
        auto* text = JKR_NEW J2DTextBox(textTags[index],
            JGeometry::TBox2<f32>(0.0f, centers[index] - 9.0f,
                railX - 12.0f, centers[index] + 9.0f), nullptr, "", 48,
            index == 0 ? HBIND_LEFT : HBIND_RIGHT, VBIND_CENTER);
        text->setFont(promptSource->getFont());
        text->setFontSize(fontSizes[index], fontSizes[index]);
        text->setCharSpace(-0.25f);
        text->setFontColor(JUtility::TColor(238, 238, 232, 255),
            JUtility::TColor(255, 255, 255, 255));
        promptGroup->appendChild(text);

        if (iconTextures[index] != nullptr) {
            const f32 halfIconWidth = iconWidths[index] * 0.5f;
            const f32 halfIconHeight = iconHeights[index] * 0.5f;
            auto* icon = JKR_NEW J2DPicture(iconTags[index],
                JGeometry::TBox2<f32>(railX - halfIconWidth,
                    centers[index] - halfIconHeight, railX + halfIconWidth,
                    centers[index] + halfIconHeight),
                iconTextures[index], nullptr);
            configure_hd_picture(icon);
            promptGroup->appendChild(icon);
        }
    }
    if (previousHeap != nullptr) {
        mDoExt_setCurrentHeap(previousHeap);
    }
}

void position_fmap_prompt_overlay(dMenu_Fmap2DTop_c* map) {
    if (map == nullptr || map->mpTitleScreen == nullptr ||
        map->mpContPane == nullptr) {
        return;
    }
    J2DPane* promptGroup = map->mpTitleScreen->search(MULTI_CHAR('hd_fctl'));
    J2DPane* controlAnchor = map->mpContPane->getPanePtr();
    if (promptGroup == nullptr || controlAnchor == nullptr) {
        return;
    }

    constexpr f32 promptWidth = 150.0f;
    // This hook runs before fMapTopWide(), so the native pane still contains
    // the previous frame's resize transform. Calculate the same right-safe
    // anchor directly for the current frame to prevent the controls jumping
    // while the window is resized.
    constexpr f32 frameRightAnchor = 515.0f;
    constexpr f32 frameTopAnchor = 83.0f;
    promptGroup->move(
        mDoGph_gInf_c::ScaleHUDXRight(frameRightAnchor) - promptWidth,
        frameTopAnchor);
    promptGroup->setAlpha(255);
    promptGroup->show();
    controlAnchor->hide();
}

void apply_fmap_top(dMenu_Fmap2DTop_c* map) {
    if (map == nullptr || map->mpTitleScreen == nullptr) {
        return;
    }
    add_fmap_top_overlay(map);
    update_menu_face_button(map->mpTitleScreen, MULTI_CHAR('hd_fai1'), true);
    update_menu_face_button(map->mpTitleScreen, MULTI_CHAR('hd_fbi2'), false);
    position_fmap_prompt_overlay(map);

    constexpr u64 titleTags[] = {
        MULTI_CHAR('ffont00'), MULTI_CHAR('ffontl0'), MULTI_CHAR('ffontl1'),
        MULTI_CHAR('ffontl2'), MULTI_CHAR('ffontb0'), MULTI_CHAR('ffontb3'),
        MULTI_CHAR('ffontb4'),
    };
    constexpr u64 zTags[] = {
        MULTI_CHAR('font_zt1'), MULTI_CHAR('font_zt2'), MULTI_CHAR('font_zt3'),
        MULTI_CHAR('font_zt4'), MULTI_CHAR('font_zt5'),
    };
    constexpr u64 aTags[] = {
        MULTI_CHAR('font_at1'), MULTI_CHAR('font_at2'), MULTI_CHAR('font_at3'),
        MULTI_CHAR('font_at4'), MULTI_CHAR('font_at5'),
    };
    constexpr u64 bTags[] = {
        MULTI_CHAR('font_bt1'), MULTI_CHAR('font_bt2'), MULTI_CHAR('font_bt3'),
        MULTI_CHAR('font_bt4'), MULTI_CHAR('font_bt5'),
    };
    const u64* sourceTags[] = {zTags, aTags, bTags};
    const std::size_t sourceCounts[] = {
        std::size(zTags), std::size(aTags), std::size(bTags),
    };
    constexpr u64 outputTags[] = {
        MULTI_CHAR('hd_fpt0'), MULTI_CHAR('hd_fpt1'), MULTI_CHAR('hd_fpt2'),
    };
    constexpr u64 iconTags[] = {
        MULTI_CHAR('hd_fri0'), MULTI_CHAR('hd_fai1'), MULTI_CHAR('hd_fbi2'),
    };

    if (auto* output = static_cast<J2DTextBox*>(
            map->mpTitleScreen->search(MULTI_CHAR('hd_fttx')))) {
        if (J2DTextBox* source = fmap_text_source(map->mpTitleScreen,
                titleTags, std::size(titleTags))) {
            output->setString(64, text_box_string(source));
        }
    }
    for (std::size_t index = 0; index < std::size(outputTags); ++index) {
        J2DTextBox* source = fmap_text_source(map->mpTitleScreen,
            sourceTags[index], sourceCounts[index]);
        auto* output = static_cast<J2DTextBox*>(map->mpTitleScreen->search(outputTags[index]));
        J2DPane* icon = map->mpTitleScreen->search(iconTags[index]);
        const char* value = text_box_string(source);
        const bool visible = value != nullptr && value[0] != '\0';
        if (output != nullptr) {
            output->setString(48, visible ? value : "");
            visible ? output->show() : output->hide();
        }
        if (icon != nullptr) {
            visible ? icon->show() : icon->hide();
        }
    }

    map->mpNamePane->hide();
    map->mpSubPane->hide();
    map->mpContPane->hide();
}

#include "overworld_map_screen.inc"

void position_menu_prompt_group(J2DScreen* screen, u64 tag) {
    J2DPane* group = screen != nullptr ? screen->search(tag) : nullptr;
    if (group == nullptr) return;

    f32 parentScaleX = 1.0f;
    f32 parentScaleY = 1.0f;
    for (J2DPane* parent = group->getParentPane(); parent != nullptr;
         parent = parent->getParentPane()) {
        parentScaleX *= parent->getScaleX();
        parentScaleY *= parent->getScaleY();
    }
    if (!std::isfinite(parentScaleX) || !std::isfinite(parentScaleY) ||
        parentScaleX < 0.001f || parentScaleY < 0.001f) return;

#if TARGET_PC
    const f32 right = mDoGph_gInf_c::getSafeMaxXF();
#else
    const f32 right = mDoGph_gInf_c::getMaxXF();
#endif
    const auto layout = file_select_layout::prompt_group_layout(parentScaleX,
        parentScaleY, group->getWidth(), group->getHeight(), right,
        screen->getBounds().i.y);
    // Cancel horizontal stretching while retaining the menu's uniform scale.
    group->scale(layout.scaleX, 1.0f);
    position_dmap_global_center(group, layout.centerX, layout.centerY);
}

#include "options_screen.inc"

#include "file_select_screen.inc"

#include "save_screen.inc"

void replace_collect_button_group(J2DPicture* glyph, ResTIMG const* baseTexture,
    ResTIMG const* decorationTexture, ResTIMG const* replacement) {
    if (glyph == nullptr || baseTexture == nullptr || replacement == nullptr) {
        return;
    }

    J2DPane* parent = glyph->getParentPane();
    if (parent == nullptr) {
        return;
    }

    J2DPicture* button = nullptr;
    for (J2DPane* child = parent->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        J2DPicture* picture = as_picture(child);
        if (picture == nullptr || picture->getTexture(0) == nullptr ||
            picture->getTexture(0)->getTexInfo() != baseTexture) {
            continue;
        }

        button = picture;
        break;
    }
    if (button == nullptr) {
        return;
    }

    const JGeometry::TBox2<f32> buttonBounds = button->getBounds();
    button->changeTexture(replacement, 0);
    button->resize(buttonBounds.getWidth(), buttonBounds.getHeight());
    button->move(buttonBounds.i.x, buttonBounds.i.y);
    button->setTexCoord(button->getTexture(0), BIND15, MIRROR0, false);
    button->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
        JUtility::TColor(255, 255, 255, 255));
    button->setCornerColor(JUtility::TColor(255, 255, 255, 255));
    glyph->hide();

    // TPHD keeps one restrained gold flourish just to the right of each
    // neutral button disc. Remove the GameCube halo's other image layers and
    // refit the long gold curl to that compact footprint. Prompt text panes
    // are not pictures and remain untouched.
    for (J2DPane* child = parent->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        J2DPicture* picture = as_picture(child);
        if (picture == nullptr || picture == button || picture == glyph ||
            picture->getTexture(0) == nullptr) {
            continue;
        }

        ResTIMG const* texture = picture->getTexture(0)->getTexInfo();
        if (texture == decorationTexture) {
            const f32 targetHeight = buttonBounds.getHeight() * 0.82f;
            const f32 sourceHeight = static_cast<f32>(decorationTexture->height);
            const f32 sourceWidth = static_cast<f32>(decorationTexture->width);
            const f32 targetWidth = sourceHeight > 0.0f ?
                std::min(targetHeight * sourceWidth / sourceHeight,
                    buttonBounds.getWidth() * 1.35f) : targetHeight;
            picture->resize(targetWidth, targetHeight);
            picture->move(buttonBounds.f.x - buttonBounds.getWidth() * 0.08f,
                buttonBounds.i.y + (buttonBounds.getHeight() - targetHeight) * 0.5f);
            picture->setCornerColor(JUtility::TColor(255, 255, 255, 255));
            picture->show();
        } else {
            picture->hide();
        }
    }
}

void replace_collect_buttons_in_tree(J2DPane* pane, ResTIMG const* baseTexture,
    ResTIMG const* aGlyphTexture, ResTIMG const* bGlyphTexture,
    ResTIMG const* decorationTexture,
    ResTIMG const* buttonA, ResTIMG const* buttonB) {
    if (pane == nullptr) {
        return;
    }

    if (J2DPicture* picture = as_picture(pane);
        picture != nullptr && picture->getTexture(0) != nullptr) {
        ResTIMG const* texture = picture->getTexture(0)->getTexInfo();
        if (texture == aGlyphTexture) {
            replace_collect_button_group(picture, baseTexture, decorationTexture, buttonA);
        } else if (texture == bGlyphTexture) {
            replace_collect_button_group(picture, baseTexture, decorationTexture, buttonB);
        }
    }

    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        replace_collect_buttons_in_tree(child, baseTexture, aGlyphTexture,
            bGlyphTexture, decorationTexture, buttonA, buttonB);
    }
}

ResTIMG const* dialogue_midna_texture(COutFont_c* outFont) {
    if (use_tphd_midna_binding()) return styled_l_button_texture();
    const int button = midna_native_button();
    if (button == kSdlLeftShoulderButton) return styled_l_button_texture();
    if (button == kSdlRightShoulderButton) return styled_r_button_texture();
    if (button >= 0 && button <= 3) {
        // SDL face positions: South, East, West, North. Custom Midna binds
        // are physical positions, not the game's A/B/X/Y action identifiers.
        constexpr char positions[] = {'B', 'A', 'Y', 'X'};
        const char position = positions[button];
        if (is_universal_layout(button_layout())) return styled_blank_face_button_texture();
        if (is_playstation_layout(button_layout()))
            return playstation_face_button_texture(position);
        constexpr char xbox[] = {'A', 'B', 'X', 'Y'};
        return styled_face_button_texture(uses_xbox_prompts(button_layout()) ? xbox[button] : position);
    }
    if (button >= kSdlDpadUpButton && button <= kSdlDpadRightButton &&
        outFont != nullptr && outFont->mpPane[2] != nullptr &&
        outFont->mpPane[2]->getTexture(0) != nullptr)
        return outFont->mpPane[2]->getTexture(0)->getTexInfo();
    // Native Z or a non-controller custom bind: match the neutral shoulder
    // backing used by the HUD instead of claiming that L/R is the binding.
    int style = uses_dark_buttons(button_style()) ? 1 :
        button_style() == ButtonStyle::Transparent ? 2 : 0;
    if (style != 2 && (uses_xbox_prompts(button_layout()) || is_playstation_layout(button_layout())))
        style += 3;
    return resource_texture(s_blankShoulderResources[style]);
}

void apply_out_font_button_layout(COutFont_c* outFont, bool dialogue = false) {
    if (outFont == nullptr) {
        return;
    }

    // Native action icons share the same presentation mapping as the HUD.
    // Z means Midna in dialogue, but item assignment screens own its meaning.
    const struct {
        int type;
        ResTIMG const* replacement;
    } buttons[] = {
        {0, menu_face_button_texture(true)},
        {1, menu_face_button_texture(false)},
        {3, styled_zl_button_texture()},
        {4, dialogue ? styled_zr_button_texture() : nullptr},
        {5, item_assignment_button_texture(true)},
        {6, item_assignment_button_texture(false)},
        {7, dialogue ? dialogue_midna_texture(outFont) : nullptr},
    };
    for (const auto& button : buttons) {
        J2DPicture* picture = outFont->mpPane[button.type];
        if (picture != nullptr && button.replacement != nullptr) {
            picture->changeTexture(button.replacement, 0);
            set_neutral_picture_colors(picture);
        }
    }
}

void apply_collect_menu_button_layout(dMenu_Collect2D_c* menu) {
    if (menu == nullptr || menu->getIconScreen() == nullptr) {
        return;
    }

    J2DScreen* screen = menu->getIconScreen();
    // The Collection layout does not use the gameplay HUD's pane tags. Locate
    // its A/B groups by the texture resources they contain: each group has a
    // shared round base plus a distinct A or B glyph. This also survives
    // regional layouts whose pane tags differ.
    ResTIMG const* baseTexture = collect_archive_texture("tt_zelda_button_ab_maru.bti");
    ResTIMG const* aGlyphTexture = collect_archive_texture("tt_zelda_button_a_text.bti");
    ResTIMG const* bGlyphTexture = collect_archive_texture("tt_zelda_button_b_text.bti");
    ResTIMG const* decorationTexture = collect_archive_texture("tt_gold_uzu_long2.bti");
    ResTIMG const* buttonA = menu_face_button_texture(true);
    ResTIMG const* buttonB = menu_face_button_texture(false);

    replace_collect_buttons_in_tree(screen, baseTexture, aGlyphTexture,
        bGlyphTexture, decorationTexture, buttonA, buttonB);
    if (menu->mpString != nullptr) {
        apply_out_font_button_layout(menu->mpString->mpOutFont);
    }
    simplify_collect_button_decoration(screen);
    replace_collect_background(menu->mpScreen);
    apply_collect_menu_typography(menu);
}

void apply_collection_target_button(dMenu_Collect2D_c* menu) {
    if (menu == nullptr || menu->mpString == nullptr || menu->mpString->mpOutFont == nullptr) {
        return;
    }
    // Collection has a separate inline-icon renderer from the item wheel.
    // Native L is target/defend, so shield descriptions need ZL/LT/L2 here too.
    constexpr int kTargetButtonType = 3;
    J2DPicture* picture = menu->mpString->mpOutFont->mpPane[kTargetButtonType];
    ResTIMG const* texture = styled_zl_button_texture();
    if (picture != nullptr && texture != nullptr) {
        picture->changeTexture(texture, 0);
        set_neutral_picture_colors(picture);
    }
}

#include "collection_screen.inc"

ResTIMG const* collection_submenu_texture(JKRArchive* archive,
    const char* textureName) {
    return archive != nullptr && textureName != nullptr ?
        static_cast<ResTIMG const*>(archive->getResource('TIMG', textureName)) : nullptr;
}

void apply_collection_submenu_button_layout(J2DScreen* screen,
    JKRArchive* archive, dMsgString_c* strings) {
    if (screen == nullptr || archive == nullptr) {
        return;
    }

    // Letters, Fish Journal, Hidden Skills, and Golden Bugs all instantiate
    // this same prompt layout from their own mounted archive. Match the native
    // A/B glyphs by those archive-local pointers, then install the configured
    // Nintendo, Xbox-swapped, universal, PlayStation, or alternate-style face buttons.
    ResTIMG const* baseTexture = collection_submenu_texture(
        archive, "tt_zelda_button_ab_maru.bti");
    ResTIMG const* aGlyphTexture = collection_submenu_texture(
        archive, "tt_zelda_button_a_text.bti");
    ResTIMG const* bGlyphTexture = collection_submenu_texture(
        archive, "tt_zelda_button_b_text.bti");
    ResTIMG const* decorationTexture = collection_submenu_texture(
        archive, "tt_gold_uzu_long2.bti");

    replace_collect_buttons_in_tree(screen, baseTexture, aGlyphTexture,
        bGlyphTexture, decorationTexture, menu_face_button_texture(true),
        menu_face_button_texture(false));
    simplify_collect_button_decoration(screen);
    if (strings != nullptr) {
        apply_out_font_button_layout(strings->mpOutFont);
    }
}

constexpr f32 kCollectionSubmenuCanvasLeft = -94.0f;
constexpr f32 kCollectionSubmenuCanvasWidth = 796.0f;
constexpr f32 kCollectionSubmenuCanvasHeight = 448.0f;

void fit_collection_submenu_overlay(J2DPane* group, u64 backdropTag,
    u64 upperRuleTag, u64 lowerRuleTag) {
    if (group == nullptr || group->getParentPane() == nullptr) return;
    const CollectionViewport viewport = current_collection_viewport();
    if (viewport.scale < 0.001f) return;

    f32 parentScaleX = 1.0f;
    f32 parentScaleY = 1.0f;
    for (J2DPane* parent = group->getParentPane(); parent != nullptr;
         parent = parent->getParentPane()) {
        parentScaleX *= parent->getScaleX();
        parentScaleY *= parent->getScaleY();
    }
    if (std::fabs(parentScaleX) < 0.001f ||
        std::fabs(parentScaleY) < 0.001f) return;

    group->scale(viewport.scale / parentScaleX,
        viewport.scale / parentScaleY);
    position_dmap_global_center(group,
        viewport.left + kCollectionSubmenuCanvasWidth * viewport.scale * 0.5f,
        viewport.top + kCollectionSubmenuCanvasHeight * viewport.scale * 0.5f);

    // Content follows the safe 796x448 canvas, while the motif and rules
    // continue to cover the physical viewport at narrow and ultrawide ratios.
    const f32 physicalLeft = mDoGph_gInf_c::getMinXF();
    const f32 physicalTop = mDoGph_gInf_c::getMinYF();
    const f32 physicalWidth = mDoGph_gInf_c::getWidthF();
    const f32 physicalHeight = mDoGph_gInf_c::getHeightF();
    const f32 localLeft = kCollectionSubmenuCanvasLeft +
        (physicalLeft - viewport.left) / viewport.scale;
    const f32 localTop = (physicalTop - viewport.top) / viewport.scale;
    if (J2DPane* backdrop = group->search(backdropTag)) {
        backdrop->resize(physicalWidth / viewport.scale,
            physicalHeight / viewport.scale);
        backdrop->move(localLeft, localTop);
    }
    for (const auto [tag, physicalY] : {
             std::pair<u64, f32>{upperRuleTag, physicalTop + 22.0f},
             std::pair<u64, f32>{lowerRuleTag,
                 physicalTop + physicalHeight - 27.0f},
         }) {
        if (J2DPane* rule = group->search(tag)) {
            rule->resize(physicalWidth / viewport.scale,
                4.0f / viewport.scale);
            rule->move(localLeft,
                (physicalY - viewport.top) / viewport.scale);
        }
    }
}

JGeometry::TBox2<f32> collection_submenu_global_bounds(J2DPane* pane) {
    if (pane == nullptr) return {};
    CPaneMgr manager;
    Mtx matrix;
    const Vec topLeft = manager.getGlobalVtx(pane, &matrix, 0, false, 0);
    const Vec bottomRight = manager.getGlobalVtx(pane, &matrix, 3, false, 0);
    return JGeometry::TBox2<f32>(
        std::min(topLeft.x, bottomRight.x),
        std::min(topLeft.y, bottomRight.y),
        std::max(topLeft.x, bottomRight.x),
        std::max(topLeft.y, bottomRight.y));
}

// In-game HUD ---------------------------------------------------------------

void apply_flipped_diamond_positions(dMeter2Draw_c* meter) {
    const bool botw = is_botw_layout(button_layout());
    if ((!botw && button_layout() != ButtonLayout::BayxFlipped &&
            button_layout() != ButtonLayout::SteamDeck &&
            button_layout() != ButtonLayout::PlayStationSwapped &&
            button_layout() != ButtonLayout::PlayStationFlipped) || meter == nullptr ||
        meter->mpScreen == nullptr || meter->mpButtonA == nullptr ||
        meter->mpButtonB == nullptr) return;
    J2DPane* aPicture = meter->mpScreen->search(MULTI_CHAR('a_btn'));
    J2DPane* bPicture = meter->mpScreen->search(MULTI_CHAR('b_btn'));
    if (aPicture == nullptr || bPicture == nullptr) return;

    // Read the current local-to-world transforms, not last frame's draw bounds.
    // restore_archive_face_button_diamond has already restored both groups,
    // so changing layouts repeatedly cannot accumulate this offset.
    const Vec action = meter->mpButtonA->getGlobalVtxCenter(aPicture, false, 0);
    const Vec attack = meter->mpButtonB->getGlobalVtxCenter(bPicture, false, 0);
    if (botw) {
        J2DPane* yPicture = meter->mpScreen->search(MULTI_CHAR('y_btn'));
        if (meter->mpButtonXY[1] == nullptr || yPicture == nullptr) return;
        // Capture all three original centers before moving any subtree.
        const Vec item = meter->mpButtonXY[1]->getGlobalVtxCenter(yPicture, false, 0);
        offset_diamond_group<J2DPane, 3>({pane_ptr(meter->mpButtonA), pane_ptr(meter->mpTextA), nullptr},
            attack.x - action.x, attack.y - action.y);
        offset_diamond_group<J2DPane, 3>({pane_ptr(meter->mpButtonB), pane_ptr(meter->mpTextB),
            pane_ptr(meter->mpItemB)}, item.x - attack.x, item.y - attack.y);
        offset_diamond_group<J2DPane, 5>({pane_ptr(meter->mpButtonXY[1]), pane_ptr(meter->mpTextXY[1]),
            pane_ptr(meter->mpItemXY[1]), pane_ptr(meter->mpLightXY[1]), pane_ptr(meter->mpBTextXY[1])},
            action.x - item.x, action.y - item.y);
        // Counts, oil gauges and combo attachments follow mpItemXY's final bounds.
        // The flipped variant additionally exchanges the North/East items.
        // R and all shoulder prompts remain untouched.
        if (!has_flipped_botw_items(button_layout())) return;
    }
    if (!botw) {
        offset_diamond_group<J2DPane, 3>({pane_ptr(meter->mpButtonA), pane_ptr(meter->mpTextA), nullptr},
            attack.x - action.x, attack.y - action.y);
        offset_diamond_group<J2DPane, 3>({pane_ptr(meter->mpButtonB), pane_ptr(meter->mpTextB),
            pane_ptr(meter->mpItemB)}, action.x - attack.x, action.y - attack.y);
    }
    if (button_layout() == ButtonLayout::PlayStationSwapped) return;
    // Swap complete item groups: West/North for Flipped, East/North for
    // Flipped BOTW. Wolf actions, ammo and lantern draws share these anchors.
    auto* xPicture = meter->mpScreen->search(MULTI_CHAR('x_btn'));
    auto* yPicture = meter->mpScreen->search(MULTI_CHAR('y_btn'));
    if (xPicture == nullptr || yPicture == nullptr ||
        meter->mpButtonXY[0] == nullptr || meter->mpButtonXY[1] == nullptr) return;
    const Vec x = meter->mpButtonXY[0]->getGlobalVtxCenter(xPicture, false, 0);
    const Vec y = meter->mpButtonXY[1]->getGlobalVtxCenter(yPicture, false, 0);
    offset_diamond_group<J2DPane, 5>({pane_ptr(meter->mpButtonXY[0]), pane_ptr(meter->mpTextXY[0]),
        pane_ptr(meter->mpItemXY[0]), pane_ptr(meter->mpLightXY[0]), pane_ptr(meter->mpBTextXY[0])},
        y.x - x.x, y.y - x.y);
    offset_diamond_group<J2DPane, 5>({pane_ptr(meter->mpButtonXY[1]), pane_ptr(meter->mpTextXY[1]),
        pane_ptr(meter->mpItemXY[1]), pane_ptr(meter->mpLightXY[1]), pane_ptr(meter->mpBTextXY[1])},
        x.x - y.x, x.y - y.y);
}

void apply_button_layout_preference(dMeter2Draw_c* meter) {
    if (meter == nullptr) {
        return;
    }

    const ButtonLayout layout = button_layout();
    if (is_botw_layout(layout)) {
        set_face_button_texture(meter, MULTI_CHAR('a_btn'), menu_face_button_texture(true));
        set_face_button_texture(meter, MULTI_CHAR('b_btn'), menu_face_button_texture(false));
        set_face_button_texture(meter, MULTI_CHAR('x_btn'), item_assignment_button_texture(true));
        set_face_button_texture(meter, MULTI_CHAR('y_btn'), item_assignment_button_texture(false));
        return;
    }
    ResTIMG const* buttonA = styled_face_button_texture('A');
    ResTIMG const* buttonB = styled_face_button_texture('B');

    if (layout == ButtonLayout::Nintendo) {
        set_face_button_texture(meter, MULTI_CHAR('a_btn'), buttonA);
        set_face_button_texture(meter, MULTI_CHAR('b_btn'), buttonB);
        set_face_button_texture(meter, MULTI_CHAR('x_btn'), styled_face_button_texture('X'));
        set_face_button_texture(meter, MULTI_CHAR('y_btn'), styled_face_button_texture('Y'));
        return;
    }

    if (layout == ButtonLayout::BayxFlipped || layout == ButtonLayout::SteamDeck) {
        // All four native actions retain their letters; the complete groups
        // move to Xbox's physical positions in apply_flipped_diamond_positions.
        set_face_button_texture(meter, MULTI_CHAR('a_btn'), buttonA);
        set_face_button_texture(meter, MULTI_CHAR('b_btn'), buttonB);
        set_face_button_texture(meter, MULTI_CHAR('x_btn'), styled_face_button_texture('X'));
        set_face_button_texture(meter, MULTI_CHAR('y_btn'), styled_face_button_texture('Y'));
    } else if (layout == ButtonLayout::Universal) {
        ResTIMG const* blank = styled_blank_face_button_texture();
        set_face_button_texture(meter, MULTI_CHAR('a_btn'), blank);
        set_face_button_texture(meter, MULTI_CHAR('b_btn'), blank);
        set_face_button_texture(meter, MULTI_CHAR('x_btn'), blank);
        set_face_button_texture(meter, MULTI_CHAR('y_btn'), blank);
    } else if (layout == ButtonLayout::Xbox) {
        // Keep every action group in its authored location and change only the
        // printed letters: south Attack becomes A, east action becomes B,
        // north becomes Y, and west becomes X.
        set_face_button_texture(meter, MULTI_CHAR('a_btn'), buttonB);
        set_face_button_texture(meter, MULTI_CHAR('b_btn'), buttonA);
        set_face_button_texture(meter, MULTI_CHAR('x_btn'), styled_face_button_texture('Y'));
        set_face_button_texture(meter, MULTI_CHAR('y_btn'), styled_face_button_texture('X'));
    } else if (is_playstation_layout(layout)) {
        set_face_button_texture(meter, MULTI_CHAR('a_btn'),
            menu_face_button_texture(true));
        set_face_button_texture(meter, MULTI_CHAR('b_btn'),
            menu_face_button_texture(false));
        set_face_button_texture(meter, MULTI_CHAR('x_btn'),
            item_assignment_button_texture(true));
        set_face_button_texture(meter, MULTI_CHAR('y_btn'),
            item_assignment_button_texture(false));
    }
}

void shift_action_pane(J2DPane* pane, float deltaX, float deltaY);

void separate_diamond_action_label(dMeter2Draw_c* meter) {
    if (meter == nullptr || meter->mpButtonA == nullptr || meter->mpTextA == nullptr ||
        meter->mpAText[0] == nullptr) return;
    auto* text = static_cast<J2DTextBox*>(meter->mpAText[0]->getPanePtr());
    if (text == nullptr || text->getFont() == nullptr) return;
    CPaneMgr manager;
    Mtx matrix;
    const Vec top = manager.getGlobalVtx(text, &matrix, 0, false, 0);
    const f32 textScale = std::abs(matrix[0][0]);
    J2DTextBox::TFontSize fontSize;
    text->getFontSize(fontSize);
    auto* font = text->getFont();
    if (font->getHeight() <= 0) return;
    f32 width = 0.0f;
    auto* cursor = reinterpret_cast<const unsigned char*>(text_box_string(text));
    bool first = true;
    while (cursor != nullptr && *cursor != 0) {
        unsigned code = *cursor++;
        if (font->isLeadByte(code) && *cursor != 0) code = (code << 8) | *cursor++;
        if (!first) width += text->getCharSpace();
        width += font->getWidth(code) * fontSize.mSizeX / font->getHeight();
        first = false;
    }
    width *= textScale;
    if (width <= 0.0f) return;
    const Vec bottom = manager.getGlobalVtx(text, &matrix, 3, false, 0);
    const f32 binding = text->getHBinding() == HBIND_LEFT ? 0.0f :
        text->getHBinding() == HBIND_RIGHT ? 1.0f : 0.5f;
    const f32 left = top.x + (bottom.x - top.x - width) * binding;
    // The animated parent is larger than the face artwork. Measure the
    // picture itself so its empty parent bounds do not create an oversized gap.
    J2DPane* button = first_picture_pane(meter->mpButtonA->getPanePtr());
    if (button == nullptr) button = meter->mpButtonA->getPanePtr();
    const Vec buttonTop = manager.getGlobalVtx(button, &matrix, 0, false, 0);
    const Vec buttonBottom = manager.getGlobalVtx(button, &matrix, 3, false, 0);
    const f32 canvas = buttonBottom.x - buttonTop.x;
    const f32 faceRight = (buttonTop.x + buttonBottom.x) * 0.5f +
        canvas * action_prompt_layout::kFaceCoverage * 0.5f;
    const f32 faceWidth = canvas * action_prompt_layout::kFaceCoverage;
    const f32 rightLimit = mDoGph_gInf_c::getMaxXF() - faceWidth * 0.30f;
    // Preserve the authored A-label offset on ordinary displays, including
    // larger button diamonds. Allow a pixel for rounded 16:9 viewports.
    const bool ultrawide = mDoGph_gInf_c::getWidthF() >
        mDoGph_gInf_c::getHeightF() * (16.0f / 9.0f) + 1.0f;
    if (!ultrawide && hud_scales().actionText <= 1.001f && left + width <= rightLimit)
        return;
    const f32 desiredLeft = action_prompt_layout::bounded_label_left(left,
        faceRight - faceWidth, faceRight, faceWidth, width, rightLimit);
    const f32 delta = desiredLeft - left;
    if (std::abs(delta) > 0.001f)
        shift_action_pane(meter->mpTextA->getPanePtr(), delta, 0.0f);
}

void restore_archive_face_button_diamond(dMeter2Draw_c* meter) {
    if (meter == nullptr) {
        return;
    }

    restore_archive_pane(meter->mpButtonA);
    restore_archive_pane(meter->mpTextA);
    if (meter->mpTextA != nullptr) {
        constexpr f32 kDefaultATextOffsetX = 22.0f;
        constexpr f32 kEnlargedATextOffsetX = 4.0f;
        const f32 textOffsetX =
            hud_scales().controllerDiamond > 1.001f ? kEnlargedATextOffsetX : kDefaultATextOffsetX;
        meter->mpTextA->paneTrans(textOffsetX, -4.0f);
        meter->mpTextA->scale(meter->mpTextA->getInitScaleX() * 1.25f,
            meter->mpTextA->getInitScaleY() * 1.25f);
    }
    restore_archive_pane(meter->mpButtonB);
    restore_archive_pane(meter->mpItemB);
    restore_archive_pane(meter->mpLightB);
    restore_archive_pane(meter->mpTextB);
    // These small circular textures are enlarged by the widescreen HUD. Force
    // bilinear sampling on every A/B layer so their alpha edges stay smooth.
    enable_linear_filtering(pane_ptr(meter->mpButtonA));
    enable_linear_filtering(pane_ptr(meter->mpButtonB));

    // The archive's separate A/B light panes form long offset streaks once the
    // clean Wii U discs are repositioned. The base discs already include their
    // intended edge shading, so suppress only these obsolete glow layers.
    if (meter->mpScreen != nullptr) {
        if (J2DPane* aLight = meter->mpScreen->search(MULTI_CHAR('a_btn_l'))) {
            aLight->hide();
        }
        if (J2DPane* bLight = meter->mpScreen->search(MULTI_CHAR('b_btn_l'))) {
            bLight->hide();
        }
    }

    // Stock drawing updates leave the B-item art at the former Y-slot anchor.
    // Move only the item layers onto the archive-authored B prompt; the button
    // diamond itself must remain untouched.
    if (meter->mpItemB != nullptr) {
        meter->mpItemB->paneTrans(50.0f, 19.0f);
        meter->mpItemB->scale(meter->mpItemB->getInitScaleX() * 1.9f,
            meter->mpItemB->getInitScaleY() * 1.9f);
        if (J2DPicture* swordPicture = first_picture_pane(meter->mpItemB->getPanePtr())) {
            swordPicture->setMirror(MIRROR0);
        }
        meter->mpItemB->getPanePtr()->rotate(
            meter->mpItemB->getSizeX() * 0.5f,
            meter->mpItemB->getSizeY() * 0.5f,
            ROTATE_Z, 360.0f);
    }
    if (meter->mpLightB != nullptr) {
        // This stock item-light picture retains its original top-right HUD
        // anchor at 100% scale and exposes a clipped sword-shaped remnant at
        // the screen edge. The replacement B disc already supplies its own
        // shading, so the extra item light is both redundant and unsafe to
        // relocate independently of its parent group.
        meter->mpLightB->hide();
        meter->mpLightB->setAlphaRate(0.0f);
    }

    // The B action uses only the primary item picture. The stock meter also
    // owns a dynamically-created secondary picture for layered item artwork;
    // its animation can re-show it at the original GameCube top-right anchor,
    // leaving the lower end of the sword visible through the screen edge.
    if (meter->mpItemBPane != nullptr) {
        meter->mpItemBPane->hide();
        meter->mpItemBPane->setAlpha(0);
    }

    for (int i = 0; i < 2; ++i) {
        restore_archive_pane(meter->mpButtonXY[i]);
        restore_archive_pane(meter->mpItemXY[i]);
        restore_archive_pane(meter->mpLightXY[i]);
        restore_archive_pane(meter->mpTextXY[i]);
        restore_archive_pane(meter->mpBTextXY[i]);
    }

    // Wolf actions use labels instead of equipped-item artwork. The stock
    // GameCube text anchors place Sense and Dig to the left of their prompts;
    // Twilight Princess HD centers each label along the bottom of its prompt.
    if (daPy_py_c::checkNowWolf()) {
        if (meter->mpTextB != nullptr) {
            meter->mpTextB->paneTrans(40.0f, 0.0f);
        }
        if (meter->mpTextXY[0] != nullptr) {
            meter->mpTextXY[0]->paneTrans(50.0f, 7.0f);
            meter->mpTextXY[0]->scale(
                meter->mpTextXY[0]->getInitScaleX() * 0.75f,
                meter->mpTextXY[0]->getInitScaleY() * 0.75f);
        }
        if (meter->mpTextXY[1] != nullptr) {
            meter->mpTextXY[1]->paneTrans(62.0f, 3.0f);
            meter->mpTextXY[1]->scale(
                meter->mpTextXY[1]->getInitScaleX() * 1.30f,
                meter->mpTextXY[1]->getInitScaleY() * 1.30f);
        }
    }

    // The archive leaves the X item art left of its prompt. Recenter only the
    // item pane; the X button and authored diamond geometry stay fixed.
    if (meter->mpItemXY[0] != nullptr) {
        meter->mpItemXY[0]->paneTrans(42.0f, -15.0f);
        meter->mpItemXY[0]->scale(meter->mpItemXY[0]->getInitScaleX() * 1.25f,
            meter->mpItemXY[0]->getInitScaleY() * 1.25f);
    }
    if (meter->mpItemXY[1] != nullptr) {
        // Nudge only the Y-slot item art toward the TPHD position. The Y
        // button backing and every other face-button pane remain authored.
        meter->mpItemXY[1]->paneTrans(45.0f, -7.0f);
        meter->mpItemXY[1]->scale(meter->mpItemXY[1]->getInitScaleX() * 1.25f,
            meter->mpItemXY[1]->getInitScaleY() * 1.25f);
    }
    apply_button_layout_preference(meter);
    apply_flipped_diamond_positions(meter);

    // mpButtonParent scales the complete diamond, including every action-label
    // parent. Counter only those label groups so Diamond Size and Overall HUD
    // Size remain icon controls. Dawnlight can provide finer text overrides.
    const f32 diamondTextCounter = 1.0f / hud_scales().controllerDiamond;
    for (CPaneMgr* text : {meter->mpTextA, meter->mpTextB,
             meter->mpTextXY[0], meter->mpTextXY[1], meter->mpTextXY[2]})
    {
        if (text != nullptr) {
            text->scale(text->getScaleX() * diamondTextCounter,
                text->getScaleY() * diamondTextCounter);
        }
    }
    // These backing/shadow label panes are not passed through
    // restore_archive_pane() above, so use their authored scales directly.
    // Multiplying their live scale here would shrink them again every frame.
    for (CPaneMgr* text : {meter->mpBTextA, meter->mpBTextB,
             meter->mpBTextXY[0], meter->mpBTextXY[1], meter->mpBTextXY[2]})
    {
        if (text != nullptr) {
            text->scale(text->getInitScaleX() * diamondTextCounter,
                text->getInitScaleY() * diamondTextCounter);
        }
    }
    separate_diamond_action_label(meter);
}

void apply_wii_u_item_num_layout(dMeter2Draw_c* meter) {
    if (meter == nullptr || s_wiiUItemNumTransform.active) {
        return;
    }

    s_wiiUItemNumTransform.meter = meter;
    const f32 diamondScale = hud_scales().controllerDiamond;
    for (int i = 0; i < 2; ++i) {
        s_wiiUItemNumTransform.posX[i] = meter->mItemParams[i].num_pos_x;
        s_wiiUItemNumTransform.posY[i] = meter->mItemParams[i].num_pos_y;
        s_wiiUItemNumTransform.scale[i] = meter->mItemParams[i].num_scale;
        // Both assignable item slots place their artwork and ammunition above
        // their corresponding face-button prompt.
        meter->mItemParams[i].num_pos_x =
            (meter->mItemParams[i].num_pos_x + (i == 0 ? 7.0f : -1.0f)) * diamondScale;
        // Wii U places the ammunition count along the lower edge of the item
        // artwork (for example, the bow count overlaps the bottom of the bow).
        meter->mItemParams[i].num_pos_y =
            (meter->mItemParams[i].num_pos_y + (i == 0 ? 1.0f : 6.0f)) * diamondScale;
        meter->mItemParams[i].num_scale *= 0.55f * diamondScale;
    }
    s_wiiUItemNumTransform.active = true;
}

void apply_wii_u_lantern_meter_layout(dMeter2Draw_c* meter, const u8 button) {
    if (meter == nullptr || button >= 2) {
        return;
    }

    // At the TPHD-sized baseline, the stock 0.6 meter is about 115px wide
    // while the Wii U reference is about 67px. The meter screen is centered
    // on its parent origin, so place that origin directly beneath the item.
    constexpr f32 kMeterScale = 0.35f;
    // dKantera_icon_c's setPos() origin sits left of the visible gauge center.
    // The stock widget needs this compensation to center the drawn bar under
    // the item artwork; treating setPos() as the center shifts it left.
    constexpr f32 kMeterOriginCorrectionX = 2.5f;
    // Pull the widget origin upward to account for transparent padding above
    // the visible gauge, leaving the bar immediately below the lantern art.
    constexpr f32 kGapBelowLantern = -1.0f;
    const f32 diamondScale = hud_scales().controllerDiamond;
    const f32 scale = kMeterScale * diamondScale;

    dKantera_icon_c* oilMeter = meter->mpKanteraMeter[button];
    CPaneMgr* item = meter->mpItemXY[button];
    if (oilMeter == nullptr || item == nullptr || item->getPanePtr() == nullptr) {
        return;
    }

    // Run after the native drawKanteraMeter update. At that point the item's
    // global vertices reflect this frame's restored TPHD layout; reading them
    // from the general pre-draw hook uses the previous frame's transform and
    // can leave the bar far to the left when the HUD layout changes.
    const Vec topLeft = item->getPanePtr()->getGlbVtx(0);
    const Vec bottomRight = item->getPanePtr()->getGlbVtx(3);
    const f32 itemCenterX = (topLeft.x + bottomRight.x) * 0.5f;
    oilMeter->setPos(
        itemCenterX + kMeterOriginCorrectionX * diamondScale -
            g_drawHIO.mLanternIconMeterPosX,
        bottomRight.y + kGapBelowLantern * diamondScale -
            g_drawHIO.mLanternIconMeterPosY);
    oilMeter->setScale(scale, scale);
}

void restore_wii_u_item_num_layout(dMeter2Draw_c* meter) {
    if (!s_wiiUItemNumTransform.active || s_wiiUItemNumTransform.meter != meter) {
        return;
    }

    for (int i = 0; i < 2; ++i) {
        meter->mItemParams[i].num_pos_x = s_wiiUItemNumTransform.posX[i];
        meter->mItemParams[i].num_pos_y = s_wiiUItemNumTransform.posY[i];
        meter->mItemParams[i].num_scale = s_wiiUItemNumTransform.scale[i];
    }
    s_wiiUItemNumTransform = {};
}

void apply_wii_u_r_button_art(dMeter2Draw_c* meter, bool dualTop = false) {
    if (!use_mod_item_slot() && !dualTop) return;
    if (meter == nullptr || meter->mpScreen == nullptr) {
        return;
    }

    auto* currentRPicture = as_picture(
        meter->mpScreen->search(MULTI_CHAR('zbtn')));
    if (s_wiiURButtonMeter != meter ||
        s_wiiURButtonPicture != currentRPicture)
    {
        s_wiiURButtonMeter = meter;
        s_wiiURButtonPicture = currentRPicture;
    }

    ResTIMG const* texture = styled_r_button_texture();
    if (texture != nullptr && s_wiiURButtonPicture != nullptr) {
        s_wiiURButtonPicture->changeTexture(texture, 0);
        if (s_wiiURButtonPicture->getTexture(0) != nullptr) {
            s_wiiURButtonPicture->setTexCoord(
                s_wiiURButtonPicture->getTexture(0), BIND15, MIRROR0, false);
        }
        // Scene changes may rebuild this pane at the same address as the old
        // one. Reassert the authored canvas every frame so pointer reuse cannot
        // silently restore the smaller stock Z dimensions.
        resize_pane_around_center(s_wiiURButtonPicture, 64.0f, 64.0f);
    }

    const u8 itemNo = dComIfGp_getSelectItem(kZItemSlot);
    const bool itemRingOpen = s_ringZPrompt.ring != nullptr;
    const bool midnaUsesR = midna_uses_right_shoulder();
    const bool rHudVisible = meter->mpButtonParent != nullptr &&
        meter->mpButtonParent->getPanePtr()->isVisible() &&
        meter->mpButtonParent->getAlphaRate() > 0.01f &&
        (midnaUsesR ||
            (itemNo != dItemNo_NONE_e && itemNo != 0 &&
                !daPy_py_c::checkNowWolf() &&
                (!z_item_menu_or_pause_context() || itemRingOpen)));

    if (rHudVisible) {
        meter->mpButtonXY[2]->show();
        if (s_wiiURButtonPicture != nullptr) {
            s_wiiURButtonPicture->show();
            // mpButtonXY[2] receives the native usable/unusable alpha below.
            // This picture can be that same authored pane, so forcing 255 here
            // would immediately undo the disabled-state fade.
            s_wiiURButtonPicture->setAlpha(midnaUsesR ? 255 :
                meter->mpButtonXY[2]->getAlpha());
        }
        if (midnaUsesR) {
            // Keep the authored R button/pane as the custom-action anchor,
            // but suppress only the third-slot item artwork it used to own.
            meter->mpItemR->hide();
            meter->mpLightXY[2]->hide();
        }
    } else {
        // mpButtonXY[2] also owns the correctly positioned R button. Leave
        // that pane available for Call Midna and hide only its old item.
        meter->mpItemR->hide();
        meter->mpLightXY[2]->hide();
        if (s_wiiURButtonPicture != nullptr) {
            s_wiiURButtonPicture->hide();
        }
    }

    // The Wii U badge includes its own R glyph.  The stock Z prompt is split
    // into a glyph, glow, and action-text pane; its animation can re-show the
    // panes after hide(), so also force their local alpha to zero.  This does
    // not touch zbtn (the R badge), item_r_n, or the assigned item/count.
    constexpr u64 legacyZPanes[] = {
        MULTI_CHAR('z_btn_t'),
        MULTI_CHAR('z_btnl'),
        MULTI_CHAR('z_text_n'),
    };
    for (const u64 tag : legacyZPanes) {
        if (J2DPane* pane = meter->mpScreen->search(tag)) {
            pane->hide();
            pane->setAlpha(0);
            pane->scale(0.0f, 0.0f);
        }
    }
    if (meter->mpTextXY[2] != nullptr) {
        meter->mpTextXY[2]->hide();
        meter->mpTextXY[2]->getPanePtr()->setAlpha(0);
        meter->mpTextXY[2]->scale(0.0f, 0.0f);
    }

    // z_text_n is only the common parent.  The stock renderer retains five
    // independently drawn text/shadow children and can leave those children
    // visible even after the parent has been reused for the R slot.  Clear and
    // collapse every layer directly so the detached dot + "Z" cannot survive
    // a status update or an item-ring transition.
    if (meter->mpBTextXY[2] != nullptr) {
        meter->mpBTextXY[2]->hide();
        meter->mpBTextXY[2]->getPanePtr()->setAlpha(0);
        meter->mpBTextXY[2]->scale(0.0f, 0.0f);
    }
    for (int i = 0; i < 5; ++i) {
        CPaneMgr* textLayer = meter->mpXYText[i][2];
        if (textLayer == nullptr) {
            continue;
        }
        textLayer->hide();
        textLayer->getPanePtr()->setAlpha(0);
        textLayer->scale(0.0f, 0.0f);
        if (auto* textBox = dynamic_cast<J2DTextBox*>(textLayer->getPanePtr())) {
            // These panes remain owned and reused by the stock HUD. Do not
            // shrink their backing buffers to a one-byte empty string: later
            // scene/event updates write native labels back into them, which
            // trips Dusklight's bounded-string check ("Need 6, have 1").
            textBox->setString(64, "");
        }
    }
}

void apply_wii_u_dpad_transform(dMeter2Draw_c* meter) {
    if (!feature_enabled(Feature::DpadShortcuts)) return;
    if (meter == nullptr) {
        return;
    }

    const HudScales scales = hud_scales();
    // Scaling the D-Pad parent also enlarges the vertical distance from its
    // anchor. At 125% that pulls the top of the TPHD stack back into the life
    // meter. Compensate only for the amount above 100%, keeping the established
    // 100% positions unchanged on every platform.
    const f32 dpadAboveOne = std::max(0.0f, scales.dpad - 1.0f);
    const f32 scaledDpadXOffset = dpad_left_anchor_offset(scales.dpad);
    // Leave vertical room when either independently sized cluster grows.
    const f32 scaledDpadYOffset =
        std::max(dpadAboveOne, scales.hearts - 1.0f) * 64.0f;

    // Keep both layouts in the transform tracker so changing compatibility at
    // runtime first restores the archive-authored pose instead of accumulating
    // one preset on top of the other. Follow mode with an explicit custom
    // action uses the legacy D-Pad transform; otherwise the TPHD stack
    // remains the default.
    if (use_legacy_follow_dpad_layout()) {
        apply_hud_pane_transform(HudPaneSlot::DPad,
            meter->mpButtonCrossParent, true, -24.0f + scaledDpadXOffset,
            -307.0f + scaledDpadYOffset,
            1.30f * scales.dpad);
    } else {
        apply_hud_pane_transform(HudPaneSlot::DPad,
            meter->mpButtonCrossParent, true,
            -22.0f + scaledDpadXOffset, -282.0f + scaledDpadYOffset,
            1.96f * scales.dpad);
    }
}

void apply_wii_u_archive_layout_corrections(dMeter2Draw_c* meter) {
    if (meter == nullptr) {
        return;
    }

    const HudScales scales = hud_scales();
    const f32 scale = scales.overall;

    if (meter->mpButtonParent != nullptr) {
        meter->mpButtonParent->scale(
            meter->mpButtonParent->getInitScaleX() * scales.controllerDiamond,
            meter->mpButtonParent->getInitScaleY() * scales.controllerDiamond);
    }

    // The shoulder prompt shares one offset from the diamond in both forms.
    // Both the item button and blank Midna backing use the same 64-unit
    // canvas. Disabling the third item changes ownership, not geometry.
    constexpr f32 shoulderScale = 0.45f;
    apply_hud_pane_transform(HudPaneSlot::ButtonZ, meter->mpButtonXY[2], true,
        31.0f, -4.0f, shoulderScale);
    apply_hud_pane_transform(HudPaneSlot::TextZ, meter->mpTextXY[2], true,
        31.0f, -4.0f, shoulderScale);

    apply_wii_u_dpad_transform(meter);
    apply_hud_pane_transform(HudPaneSlot::Hearts, meter->mpLifeParent, true, -22.0f,
        -19.0f, scales.hearts);
    // Keep the icon, frame, and digit layers on their common animated parent.
    // Moving the three child layers independently makes their stock animation
    // conflict with the layout transform and leaves the rupee icon behind.
    apply_hud_pane_transform(HudPaneSlot::Rupee0, meter->mpRupeeParent[0], false,
        0.0f, 0.0f, 1.0f);
    apply_hud_pane_transform(HudPaneSlot::Rupee1, meter->mpRupeeParent[1], false,
        0.0f, 0.0f, 1.0f);
    apply_hud_pane_transform(HudPaneSlot::Rupee2, meter->mpRupeeParent[2], false,
        0.0f, 0.0f, 1.0f);
    apply_hud_pane_transform(HudPaneSlot::RupeeKey, meter->mpRupeeKeyParent, true,
        20.0f, 8.0f, scale);

    for (CPaneMgr* pane : {meter->mpMagicParent, meter->mpLightDropParent,
             meter->mpSIParent[0], meter->mpSIParent[1], meter->mpKeyParent,
             meter->mpPikariParent})
    {
        if (pane != nullptr) {
            pane->scale(pane->getInitScaleX() * scale, pane->getInitScaleY() * scale);
        }
    }
}

void stabilize_wii_u_rupee_counter(dMeter2Draw_c* meter, bool overlayHidden) {
    if (meter == nullptr || meter->mpScreen == nullptr ||
        meter->mpRupeeKeyParent == nullptr || meter->mpRupeeParent[0] == nullptr)
    {
        return;
    }

    // The archive gives the hundreds pane different geometry and material
    // animation from the tens and ones panes. Hide all authored digit panes;
    // a uniform strip using the same native textures is drawn after the HUD.
    for (int digit = 0; digit < 4; ++digit) {
        if (meter->mpRupeeTexture[digit][0] != nullptr) {
            meter->mpRupeeTexture[digit][0]->hide();
            meter->mpRupeeTexture[digit][0]->setAlpha(0);
            meter->mpRupeeTexture[digit][0]->setAlphaRate(0.0f);
        }
        if (meter->mpRupeeTexture[digit][1] != nullptr) {
            meter->mpRupeeTexture[digit][1]->scale(0.65f, 0.65f);
            meter->mpRupeeTexture[digit][1]->paneTrans(
                g_drawHIO.mRupeeCountPosX,
                g_drawHIO.mRupeeCountPosY + 9.0f);
            meter->mpRupeeTexture[digit][1]->hide();
            meter->mpRupeeTexture[digit][1]->setAlpha(0);
            meter->mpRupeeTexture[digit][1]->setAlphaRate(0.0f);
        }
    }

    const u8 alpha = rupee_counter_alpha(meter->mpRupeeParent[0]->getPanePtr(), overlayHidden);
    // This archive adds a decorative ring pane behind the rupee group. Unlike
    // the matching key pane, the stock initializer never hides it, producing
    // the dark oval to the right of the currency value.
    if (J2DPane* rupeeRing = meter->mpScreen->search(MULTI_CHAR('ju_ring6'))) {
        rupeeRing->hide();
        rupeeRing->setAlpha(0);
    }
    // The two decorative frame parents overlap the number in this archive and
    // can be animated back into view. Disable both decisively.
    for (int frame = 1; frame < 3; ++frame) {
        if (meter->mpRupeeParent[frame] != nullptr) {
            meter->mpRupeeParent[frame]->hide();
        }
    }

    // The archive already assigns the correct HUD rupee artwork to `rupi`.
    // Do not replace it with the similarly named inventory-item texture.
    // Keep just the crisp foreground pane, matching the digit treatment above.
    J2DPicture* shadowRupeeIcon =
        as_picture(meter->mpScreen->search(MULTI_CHAR('rupi_s')));
    J2DPicture* visibleRupeeIcon =
        as_picture(meter->mpScreen->search(MULTI_CHAR('rupi')));
    if (shadowRupeeIcon != nullptr) {
        shadowRupeeIcon->hide();
    }

    if (visibleRupeeIcon != nullptr && meter->mpRupeeTexture[3][1] != nullptr) {
        J2DPane* counterParent = meter->mpRupeeKeyParent->getPanePtr();
        J2DPane* thousandsDigit = meter->mpRupeeTexture[3][1]->getPanePtr();
        if (visibleRupeeIcon->getParentPane() != counterParent) {
            counterParent->appendChild(visibleRupeeIcon);
        }
        // Preserve the texture's native aspect ratio. Forcing this pane into a
        // square visibly deforms the faceted rupee artwork.
        f32 iconWidth = 15.0f;
        constexpr f32 iconHeight = 18.0f;
        if (visibleRupeeIcon->getTexture(0) != nullptr &&
            visibleRupeeIcon->getTexture(0)->getHeight() > 0)
        {
            iconWidth = iconHeight *
                (static_cast<f32>(visibleRupeeIcon->getTexture(0)->getWidth()) /
                 static_cast<f32>(visibleRupeeIcon->getTexture(0)->getHeight()));
        }
        resize_pane_around_center(visibleRupeeIcon, iconWidth, iconHeight);
        // After reparenting, both values are in the counter parent's space.
        // The authored digit origin is shared by all four digits; these offsets
        // place the icon immediately to the left of the visible number.
        visibleRupeeIcon->move(thousandsDigit->getTranslateX() + 87.0f,
            thousandsDigit->getTranslateY() + 46.0f);
        // The icon lives beside the number strip for layout purposes, outside
        // the native animated rupee subgroup. Mirror that subgroup's final
        // alpha without changing its timer, opacity, or the shared key group.
        visibleRupeeIcon->setInfluencedAlpha(false, false);
        visibleRupeeIcon->setAlpha(alpha);
        if (alpha != 0) visibleRupeeIcon->show();
        else visibleRupeeIcon->hide();
    }
}

bool ensure_rupee_digit_textures() {
    ResTIMG* zero = static_cast<ResTIMG*>(dComIfGp_getMain2DArchive()->getResource(
        'TIMG', dMeter2Info_getNumberTextureName(0)));
    if (zero == nullptr) {
        return false;
    }

    for (J2DPicture*& digit : s_rupeeDigitTex) {
        if (digit == nullptr) {
            digit = JKR_NEW J2DPicture(zero);
        }
        if (digit == nullptr) {
            return false;
        }
    }
    return true;
}

int displayed_rupee_count() {
    const auto* meter = dMeter2Info_getMeterClass();
    return meter != nullptr ? static_cast<int>(meter->mRupeeNum) :
        static_cast<int>(dComIfGs_getRupee());
}

void draw_uniform_rupee_digits(dMeter2Draw_c* meter) {
    if (meter == nullptr || meter->mpScreen == nullptr ||
        !ensure_rupee_digit_textures())
    {
        return;
    }

    J2DPicture* icon = as_picture(meter->mpScreen->search(MULTI_CHAR('rupi')));
    if (icon == nullptr || !icon->isVisible() || icon->getAlpha() == 0) {
        return;
    }

    const int value = displayed_rupee_count();
    const int digitCount = value >= 1000 ? 4 : 3;
    int divisor = digitCount == 4 ? 1000 : 100;

    JUtility::TColor black;
    black.set(0, 0, 0, 0);
    JUtility::TColor white;
    white.set(255, 255, 255, 255);
    JUtility::TColor cornerWhite;
    cornerWhite.set(255, 255, 255, 255);

    const f32 scale = hud_scales().rupees;
    const f32 digitSize = rupee_digit_size(scale);
    const f32 digitStep = rupee_digit_step(scale);
    const Vec iconTopLeft = icon->getGlbVtx(0);
    const Vec iconBottomRight = icon->getGlbVtx(3);
    const f32 startX = iconBottomRight.x + rupee_digit_gap(scale);
    const f32 startY = (iconTopLeft.y + iconBottomRight.y - digitSize) * 0.5f;

    int remainder = value;
    for (int index = 0; index < digitCount; ++index) {
        const int number = (remainder / divisor) % 10;
        ResTIMG* texture = static_cast<ResTIMG*>(dComIfGp_getMain2DArchive()->getResource(
            'TIMG', dMeter2Info_getNumberTextureName(number)));
        if (texture != nullptr) {
            J2DPicture* digit = s_rupeeDigitTex[index];
            digit->changeTexture(texture, 0);
            digit->setBlackWhite(black, white);
            digit->setCornerColor(cornerWhite);
            digit->setAlpha(icon->getAlpha());
            digit->draw(startX + digitStep * index, startY, digitSize, digitSize,
                false, false, false);
        }
        remainder %= divisor;
        divisor = std::max(1, divisor / 10);
    }
}

bool draw_companion_symbol(void* args, void* retval, char action);
bool draw_companion_shoulder_label(void* args, void* retval, bool left);

int s_companionTransformDepth = 0;

HookAction before_companion_transform(ModContext*, void*, void*, void*) {
    if (s_dualScreenHost.active()) ++s_companionTransformDepth;
    return HOOK_CONTINUE;
}

void after_companion_transform(ModContext*, void*, void*, void*) {
    if (s_companionTransformDepth > 0) --s_companionTransformDepth;
}

HookAction before_companion_transform_face(ModContext*, void* args, void* retval, void*) {
    if (s_companionTransformDepth == 0) return HOOK_CONTINUE;
    const auto* link = daAlink_getAlinkActorClass();
    if (s_companionWolfBlend == nullptr && link == nullptr) return HOOK_CONTINUE;
    const bool wolf = s_companionWolfBlend != nullptr ? *s_companionWolfBlend > 0.5f :
        link->checkWolf();
    // Keep the original Link texture and its texture-pack replacement.
    mods::arg_ref<bool>(args, 0) = wolf;
    if (!wolf) return HOOK_CONTINUE;
    const auto* texture = resource_texture(s_companionWolfPortraitResource);
    if (texture == nullptr) return HOOK_CONTINUE;
    *static_cast<const ResTIMG**>(retval) = texture;
    return HOOK_SKIP_ORIGINAL;
}

enum class CompanionPrompt { None, Item, Midna, Face };
CompanionPrompt s_companionPrompt = CompanionPrompt::None;
int s_companionSlot = -1;
int s_companionLabelChars = 0;

HookAction before_companion_backdrop(ModContext*, void* args, void*, void*) {
    if (!s_dualScreenHost.active()) return HOOK_CONTINUE;
    const auto* texture = resource_texture(s_collectBackgroundResource);
    if (texture == nullptr) return HOOK_CONTINUE;
    const f32 width = mods::arg<f32>(args, 0);
    const f32 height = mods::arg<f32>(args, 1);
    if (width <= 0.0f || height <= 0.0f) return HOOK_CONTINUE;
    if (s_companionBackdrop == nullptr) s_companionBackdrop = JKR_NEW J2DPicture(texture);
    if (s_companionBackdrop == nullptr) return HOOK_CONTINUE;
    configure_hd_picture(s_companionBackdrop);
    s_companionBackdrop->draw(0.0f, 0.0f, width, height, false, false, false);
    dComIfGp_getCurrentGrafPort()->setup2D();
    return HOOK_SKIP_ORIGINAL;
}



HookAction before_companion_circle(ModContext*, void* args, void*, void*) {
    const int index = mods::arg<int>(args, 1);
    if (!s_dualScreenHost.active() || index < 2 || index > 3) return HOOK_CONTINUE;
    const auto* texture = styled_blank_face_button_texture();
    if (texture == nullptr) return HOOK_CONTINUE;
    auto*& picture = s_companionFaceBackings[index - 2];
    if (picture == nullptr) picture = JKR_NEW J2DPicture(texture);
    if (picture == nullptr) return HOOK_CONTINUE;
    picture->changeTexture(texture, 0);
    picture->setTexCoord(picture->getTexture(0), BIND15, MIRROR0, false);
    set_neutral_picture_colors(picture);
    picture->setAlpha(255);
    const f32 x = mods::arg<f32>(args, 2);
    const f32 y = mods::arg<f32>(args, 3);
    const f32 size = mods::arg<f32>(args, 4);
    picture->draw(x, y, size, size, false, false, false);
    dComIfGp_getCurrentGrafPort()->setup2D();
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_companion_face_labels(ModContext*, void*, void*, void*) {
    if (s_dualScreenHost.active()) s_companionPrompt = CompanionPrompt::Face;
    return HOOK_CONTINUE;
}

HookAction before_companion_slots(ModContext*, void*, void*, void*) {
    if (!s_dualScreenHost.active()) return HOOK_CONTINUE;
    if (s_companionWolfBlend != nullptr && *s_companionWolfBlend > 0.5f)
        return HOOK_CONTINUE;
    s_companionPrompt = CompanionPrompt::Item;
    s_companionSlot = -1;
    return HOOK_CONTINUE;
}

HookAction before_companion_midna(ModContext*, void*, void*, void*) {
    if (s_dualScreenHost.active()) s_companionPrompt = CompanionPrompt::Midna;
    return HOOK_CONTINUE;
}

void after_companion_prompt(ModContext*, void*, void*, void*) {
    s_companionPrompt = CompanionPrompt::None;
    s_companionLabelChars = 0;
}

bool draw_companion_shoulder(void* args, const bool midna) {
    const ResTIMG* texture = resource_texture(s_blankShoulderResources[0]);
    if (texture == nullptr || texture->width == 0) return false;
    auto*& picture = s_companionShoulders[midna ? 0 : 1];
    if (picture == nullptr) picture = JKR_NEW J2DPicture(texture);
    if (picture == nullptr) return false;
    picture->changeTexture(texture, 0);
    picture->setTexCoord(picture->getTexture(0), BIND15, MIRROR0, false);
    set_neutral_picture_colors(picture);
    const f32 x0 = mods::arg<f32>(args, 0);
    const f32 y0 = mods::arg<f32>(args, 1);
    const f32 x1 = mods::arg<f32>(args, 2);
    const f32 y1 = mods::arg<f32>(args, 3);
    const f32 width = (x1 - x0) * 0.75f;
    const f32 height = width * texture->height / texture->width;
    picture->setAlpha(255);
    picture->draw((x0 + x1 - width) * 0.5f, (y0 + y1 - height) * 0.5f,
        width, height, midna, false, false);
    dComIfGp_getCurrentGrafPort()->setup2D();
    return true;
}

HookAction before_companion_plate(ModContext*, void* args, void*, void*) {
    if (s_companionPrompt == CompanionPrompt::Midna) {
        s_companionLabelChars = 1;
        if (draw_companion_shoulder(args, true)) return HOOK_SKIP_ORIGINAL;
    } else if (s_companionPrompt == CompanionPrompt::Item) {
        ++s_companionSlot;
        s_companionLabelChars = s_companionSlot == 0 ? 1 : 2;
        if (s_companionSlot == 0 && draw_companion_shoulder(args, false))
            return HOOK_SKIP_ORIGINAL;
    }
    return HOOK_CONTINUE;
}

HookAction before_companion_composite(ModContext*, void* args, void*, void*) {
    if (s_companionPrompt != CompanionPrompt::Midna) return HOOK_CONTINUE;
    auto& x = mods::arg_ref<f32>(args, 1);
    auto& y = mods::arg_ref<f32>(args, 2);
    auto& width = mods::arg_ref<f32>(args, 3);
    auto& height = mods::arg_ref<f32>(args, 4);
    constexpr f32 portraitScale = 0.80f;
    x += width * (1.0f - portraitScale) * 0.5f;
    y += height * (1.0f - portraitScale) * 0.5f;
    width *= portraitScale;
    height *= portraitScale;
    return HOOK_CONTINUE;
}

bool companion_prompt_character(void* args, void* retval) {
    auto& character = mods::arg_ref<int>(args, 5);
    if (s_companionPrompt == CompanionPrompt::Face && (character == 'X' || character == 'Y')) {
        if (is_universal_layout(button_layout())) {
            *static_cast<f32*>(retval) = 0.0f;
            return true;
        }
        if (is_playstation_layout(button_layout()))
            return draw_companion_symbol(args, retval, static_cast<char>(character));
        character = face_letter_for_action(button_layout(), static_cast<char>(character));
        return false;
    }
    if (s_companionLabelChars == 0) return false;
    const int expected = s_companionPrompt == CompanionPrompt::Midna ? 'Z' : 'I';
    if (character != expected) {
        s_companionLabelChars = 0;
        return false;
    }
    --s_companionLabelChars;
    if (s_companionPrompt == CompanionPrompt::Midna)
        return draw_companion_shoulder_label(args, retval, true);
    else if (s_companionSlot == 0)
        return draw_companion_shoulder_label(args, retval, false);
    else {
        *static_cast<f32*>(retval) = 0.0f;
        return true;
    }
    return false;
}

HookAction before_companion_item_hold(ModContext*, void* args, void* retval, void*) {
    if (!s_dualScreenHost.active() || mods::arg<int>(args, 0) != static_cast<int>(DusklightActionBind::UseSlotItem1) ||
        mods::arg<u32>(args, 1) != PAD_1) return HOOK_CONTINUE;
    *static_cast<bool*>(retval) = !s_inputGate.blocked() &&
        physical_button_held(kSdlRightShoulderButton);
    return HOOK_SKIP_ORIGINAL;
}

bool draw_companion_symbol(void* args, void* retval, char action) {
    const int style = button_style() == ButtonStyle::PlayStationColors ? 1 : 0;
    const auto* texture = resource_texture(s_companionSymbolResources[style][
        companion_face_symbol_index(button_layout(), action)]);
    if (texture == nullptr) return false;
    if (s_companionSymbol == nullptr) s_companionSymbol = JKR_NEW J2DPicture(texture);
    if (s_companionSymbol == nullptr) return false;
    s_companionSymbol->changeTexture(texture, 0);
    configure_hd_picture(s_companionSymbol);
    auto* font = mods::arg<JUTResFont*>(args, 0);
    s_companionSymbol->setAlpha(font->mColor1.a);
    const f32 size = mods::arg<f32>(args, 4) * 1.2f;
    s_companionSymbol->draw(mods::arg<f32>(args, 1),
        mods::arg<f32>(args, 2) - size, size, size, false, false, false);
    if (auto* context = mods::arg<FontDrawContext*>(args, 7)) context->isTextureLoaded = false;
    dComIfGp_getCurrentGrafPort()->setup2D();
    *static_cast<f32*>(retval) = size;
    return true;
}

bool draw_companion_shoulder_label(void* args, void* retval, bool left) {
    const char* label = companion_shoulder_label(button_layout(), left);
    if (label[1] == '\0') {
        mods::arg_ref<int>(args, 5) = label[0];
        return false;
    }
    auto* font = mods::arg<JUTResFont*>(args, 0);
    f32 advance = 0.0f;
    for (const char* glyph = label; *glyph != '\0'; ++glyph) {
        advance += ResFontDrawCharHook::g_orig(font,
            mods::arg<f32>(args, 1) + advance, mods::arg<f32>(args, 2),
            mods::arg<f32>(args, 3), mods::arg<f32>(args, 4), *glyph,
            mods::arg<bool>(args, 6) || glyph != label,
            mods::arg<FontDrawContext*>(args, 7));
    }
    *static_cast<f32*>(retval) = advance;
    return true;
}

HookAction before_companion_equip_hint(ModContext*, void* args, void*, void*) {
    if (!s_dualScreenHost.active()) return HOOK_CONTINUE;
    const char* text = mods::arg<const char*>(args, 5);
    if (text == nullptr || std::strcmp(text, "Drag an item onto X or Y to equip") != 0)
        return HOOK_CONTINUE;
    static char hint[128];
    const auto layout = button_layout();
    if (is_universal_layout(layout))
        std::snprintf(hint, sizeof(hint), "Drag an item onto a button or the touch slot to equip");
    else
        std::snprintf(hint, sizeof(hint), "Drag an item onto %s, %s, %s, or the touch slot to equip",
            companion_item_label(layout, 'X'), companion_item_label(layout, 'Y'),
            companion_shoulder_label(layout, false));
    mods::arg_ref<const char*>(args, 5) = hint;
    const f32 size = mods::arg<f32>(args, 2);
    const f32 maxWidth = mods::arg<f32>(args, 3);
    if (s_companionMeasureText != nullptr && size > 0.0f && maxWidth > 0.0f) {
        const f32 width = s_companionMeasureText(size, hint);
        if (width > maxWidth)
            mods::arg_ref<f32>(args, 2) = size * maxWidth / width;
    }
    return HOOK_CONTINUE;
}

HookAction before_companion_midna_trigger(ModContext*, void* args, void* retval, void*) {
    if (!s_dualScreenHost.active()) return HOOK_CONTINUE;
    const auto* link = mods::arg<const daAlink_c*>(args, 0);
    const BOOL native = MidnaTalkTriggerHook::g_orig != nullptr && link != nullptr ?
        MidnaTalkTriggerHook::g_orig(link) : FALSE;
    *static_cast<BOOL*>(retval) = !s_inputGate.blocked() && (s_fixedMidnaTrig || native);
    return HOOK_SKIP_ORIGINAL;
}

void draw_wolf_icon(CPaneMgr* button, J2DPicture* icon, const WolfIconLayout& layout) {
    if (!daPy_py_c::checkNowWolf() || button == nullptr || icon == nullptr) {
        return;
    }

    J2DPane* pane = button->getPanePtr();
    const f32 alphaRate = button->getAlphaRate();
    if (pane == nullptr || !pane->isVisible() || alphaRate <= 0.01f) {
        return;
    }

    const Vec topLeft = pane->getGlbVtx(0);
    const Vec bottomRight = pane->getGlbVtx(3);
    const f32 centerX = (topLeft.x + bottomRight.x) * 0.5f;
    const f32 centerY = (topLeft.y + bottomRight.y) * 0.5f;
    const f32 scale = hud_scales().controllerDiamond;

    icon->setAlpha(static_cast<u8>(layout.opacity * alphaRate));
    icon->draw(centerX + layout.offsetX * scale, centerY + layout.offsetY * scale,
        layout.size * scale, layout.size * scale, false, false, false);
}

void draw_wolf_action_icons(dMeter2Draw_c* meter) {
    if (meter == nullptr || (wolf_touch_icons_active() && touch_controls_active())) {
        return;
    }

    draw_wolf_icon(meter->mpButtonXY[0], s_senseIconPicture, kSenseIconLayout);
    draw_wolf_icon(meter->mpButtonXY[1], s_digIconPicture, kDigIconLayout);
    draw_wolf_icon(meter->mpButtonB, s_attackIconPicture, kAttackIconLayout);
}

#include "companion_item_reader.inc"

void draw_tphd_map_icon(dMeter2Draw_c* meter) {
    if (!feature_enabled(Feature::DpadShortcuts)) return;
    if (touch_controls_active()) {
        return;
    }
    const bool fixedTphdBindings =
        controller_compatibility() == ControllerCompatibility::FixedTphd;
    if (meter == nullptr || meter->mpScreen == nullptr ||
        s_tphdMapIconPicture == nullptr || meter->mpButtonCrossParent == nullptr)
    {
        return;
    }

    J2DPane* crossParent = meter->mpButtonCrossParent->getPanePtr();
    if (crossParent == nullptr || !crossParent->isVisible() ||
        meter->mpButtonCrossParent->getAlphaRate() <= 0.01f)
    {
        return;
    }

    constexpr u64 dpadTags[] = {
        MULTI_CHAR('juji_001'), MULTI_CHAR('juji_002'),
        MULTI_CHAR('juji_003'), MULTI_CHAR('juji_004'),
    };
    bool haveBounds = false;
    f32 left = 0.0f;
    f32 top = 0.0f;
    f32 right = 0.0f;
    f32 bottom = 0.0f;
    for (const u64 tag : dpadTags) {
        J2DPane* piece = meter->mpScreen->search(tag);
        if (piece == nullptr || !piece->isVisible()) {
            continue;
        }
        const Vec pieceTopLeft = piece->getGlbVtx(0);
        const Vec pieceBottomRight = piece->getGlbVtx(3);
        if (!haveBounds) {
            left = pieceTopLeft.x;
            top = pieceTopLeft.y;
            right = pieceBottomRight.x;
            bottom = pieceBottomRight.y;
            haveBounds = true;
        } else {
            left = std::min(left, pieceTopLeft.x);
            top = std::min(top, pieceTopLeft.y);
            right = std::max(right, pieceBottomRight.x);
            bottom = std::max(bottom, pieceBottomRight.y);
        }
    }
    if (!haveBounds || right <= left || bottom <= top) {
        return;
    }

    if (playstation_dpad_enabled()) {
        auto* picture = s_playStationDpadPictures[uses_dark_buttons(button_style()) ? 1 : 0];
        if (picture != nullptr) {
            dComIfGp_getCurrentGrafPort()->setup2D();
            picture->setAlpha(meter->mpButtonCrossParent->getAlpha());
            constexpr f32 dpadScale = 0.85f;
            const f32 width = (right - left) * dpadScale;
            const f32 height = (bottom - top) * dpadScale;
            picture->draw((left + right - width) * 0.5f, (top + bottom - height) * 0.5f,
                width, height, false, false, false);
        }
    }
    const auto mapControls = active_map_masks();
    if (mapControls.map == 0) return;
    const DpadDirection mapDirection = combined_map_control() || fixedTphdBindings ?
        DpadDirection::Up : follow_dpad_layout().map;

    // TPHD's parchment is almost as wide as the cross. Its lower edge sits
    // across the upper stem instead of floating above it. Deriving both size
    // and position from the rendered cross keeps that overlap invariant while
    // Dusklight changes aspect ratio or HUD scale.
    const f32 crossWidth = right - left;
    const f32 crossHeight = bottom - top;
    const f32 iconWidth = crossWidth * 0.88f;
    const f32 iconHeight = iconWidth * (104.0f / 128.0f);
    f32 iconX = (left + right - iconWidth) * 0.5f;
    f32 iconY = top - iconHeight + crossHeight * 0.27f;
    if (mapDirection == DpadDirection::Right) {
        iconX = right - crossWidth * 0.05f;
        iconY = (top + bottom - iconHeight) * 0.5f;
    }
    const f32 alphaRate = meter->mpButtonCrossParent->getAlphaRate();
    s_tphdMapIconPicture->setAlpha(static_cast<u8>(255.0f * alphaRate));
    s_tphdMapIconPicture->draw(iconX, iconY, iconWidth, iconHeight,
        false, false, false);
}


void align_dpad_labels(dMeter2Draw_c* meter) {
    if (meter == nullptr || meter->mpScreen == nullptr || meter->mpTextI == nullptr) return;
    // Follow mode moves this action to Right when Down is reserved for Midna.
    // Leave that separate right-side label alone.
    if (controller_compatibility() == ControllerCompatibility::FollowDusklight &&
        follow_dpad_layout().midna == DpadDirection::Down) return;

    auto* text = meter->mpScreen->search(MULTI_CHAR('cont_ju4'));
    if (text == nullptr) return;
    constexpr u64 crossTags[] = {MULTI_CHAR('juji_001'), MULTI_CHAR('juji_002'),
        MULTI_CHAR('juji_003'), MULTI_CHAR('juji_004')};
    f32 left = 0, right = 0, bottom = 0;
    bool haveBounds = false;
    Mtx matrix;
    for (const auto tag : crossTags) {
        auto* piece = meter->mpScreen->search(tag);
        if (piece == nullptr) continue;
        for (u8 corner = 0; corner < 4; ++corner) {
            // Recompose from this frame's local transforms. getGlbVtx() on
            // the J2D pane itself still contains last frame's draw transform.
            const Vec point = meter->mpTextI->getGlobalVtx(piece, &matrix, corner, false, 0);
            if (!std::isfinite(point.x) || !std::isfinite(point.y)) return;
            if (!haveBounds) { left = right = point.x; bottom = point.y; haveBounds = true; }
            else { left = std::min(left, point.x); right = std::max(right, point.x);
                bottom = std::max(bottom, point.y); }
        }
    }
    if (!haveBounds || right <= left) return;
    const Vec textTopLeft = meter->mpTextI->getGlobalVtx(text, &matrix, 0, false, 0);
    const Vec textTopRight = meter->mpTextI->getGlobalVtx(text, &matrix, 1, false, 0);
    const auto delta = collection_dpad_offset(left, right, bottom,
        textTopLeft.x, textTopRight.x, textTopLeft.y);
    if (!std::isfinite(delta.x) || !std::isfinite(delta.y)) return;
    // Move the complete text subtree once, preserving both centered lines and
    // all four outline copies. The helper converts to parent-local units.
    offset_diamond_group(std::array<J2DPane*, 1>{meter->mpTextI->getPanePtr()}, delta.x, delta.y);
    // Keep the horizontal clearance beside the cross, but lower the complete
    // Minimap row to its optical center. Its canonical transform is restored
    // by apply_wii_u_dpad_style before every application, preventing drift.
    if (meter->mpTextM != nullptr &&
        !(controller_compatibility() == ControllerCompatibility::FollowDusklight &&
          follow_dpad_layout().midna == DpadDirection::Right)) {
        offset_diamond_group(std::array<J2DPane*, 1>{meter->mpTextM->getPanePtr()},
            0.0f, minimap_dpad_optical_offset(right - left));
    }
}

void apply_wii_u_dpad_style(dMeter2Draw_c* meter) {
    if (!feature_enabled(Feature::DpadShortcuts)) return;
    if (meter == nullptr || meter->mpScreen == nullptr) {
        return;
    }

    if (touch_controls_active()) {
        if (meter->mpButtonCrossParent != nullptr) {
            meter->mpButtonCrossParent->setAlpha(0);
            meter->mpButtonCrossParent->hide();
        }
        return;
    }

    const u8 hudAlpha = meter->mpLifeParent != nullptr ?
        meter->mpLifeParent->getAlpha() : 255;
    if (meter->mpButtonCrossParent != nullptr) {
        // The stock D-Pad begins its own entrance animation before the rest of
        // the gameplay HUD. TPHD brings the cluster in as one unit, so borrow
        // the hearts' common HUD fade while retaining the cross's own anchor.
        meter->mpButtonCrossParent->setAlpha(hudAlpha);
        if (hudAlpha == 0) {
            meter->mpButtonCrossParent->hide();
        } else {
            meter->mpButtonCrossParent->show();
        }
    }

    // Recolor the stock D-Pad without changing its artwork or geometry. Its
    // texture uses black as the transparent endpoint, so that endpoint must
    // retain zero alpha or the full rectangular texture becomes visible.
    constexpr u64 dpadTags[] = {
        MULTI_CHAR('juji_001'), MULTI_CHAR('juji_002'),
        MULTI_CHAR('juji_003'), MULTI_CHAR('juji_004'),
    };
    const bool blackPro = uses_dark_buttons(button_style());
    for (const u64 tag : dpadTags) {
        if (J2DPane* piece = meter->mpScreen->search(tag)) {
            if (hudAlpha == 0) {
                piece->hide();
            } else {
                piece->show();
            }
            // The individual directions carry stock pulse animation. TPHD
            // presents them as one steady white cross; retain only the common
            // parent's HUD fade.
            const bool customDpad = playstation_dpad_enabled() &&
                s_playStationDpadPictures[blackPro ? 1 : 0] != nullptr;
            piece->setAlpha(customDpad ? 0 : 255);
            if (J2DPicture* picture = as_picture(piece)) {
                picture->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
                    blackPro ? JUtility::TColor(112, 117, 124, 255)
                             : JUtility::TColor(255, 255, 255, 255));
            }
        }
    }

    // These four panes are the GameCube orange direction markers. The Wii U
    // presentation uses the clean white cross without those surrounding arrows.
    constexpr u64 arrowTags[] = {
        MULTI_CHAR('yaji_00'), MULTI_CHAR('yaji_01'),
        MULTI_CHAR('yaji_02'), MULTI_CHAR('yaji_03'),
    };
    for (const u64 tag : arrowTags) {
        if (J2DPane* arrow = meter->mpScreen->search(tag)) {
            arrow->hide();
        }
    }

    // These are the separate GameCube backing/glow panes. They become an
    // oversized offset shadow when the clean white cross is enlarged.
    constexpr u64 dpadBackingTags[] = {
        MULTI_CHAR('ju_ring1'), MULTI_CHAR('ju_ring2'),
        MULTI_CHAR('ju_ring3'), MULTI_CHAR('ju_ring4'),
    };
    for (const u64 tag : dpadBackingTags) {
        if (J2DPane* backing = meter->mpScreen->search(tag)) {
            backing->hide();
        }
    }

    // Keep the font these layered text panes were authored for so their outline
    // copies stay registered. A compact group scale gives the lighter Wii U
    // presentation without creating separated black shadows.
    const bool legacyFollowLayout = use_legacy_follow_dpad_layout();
    // The TPHD icon comparison calls for a 1.96 fixed-layout cross. Counter
    // that parent change here so the authored text remains unchanged.
    const f32 textScale = (legacyFollowLayout ? 0.42f : 0.248f) /
        hud_scales().dpad;
    if (meter->mpTextI != nullptr) {
        meter->mpTextI->scale(textScale, textScale);
        // In Follow mode, mirror the user's Call Midna assignment. The stock
        // Collection/Save row is above the cross; move it below only while Midna is not
        // assigned to D-Pad Down.
        const f32 upperRowOffsetY = legacyFollowLayout ? 15.0f : 8.0f;
        const f32 lowerRowOffsetY = legacyFollowLayout ? 46.0f : 42.0f;
        meter->mpTextI->paneTrans(0.0f,
            midna_uses_dpad_down() ? upperRowOffsetY : lowerRowOffsetY);
    }
    if (meter->mpTextM != nullptr) {
        const auto controls = active_map_masks();
        const bool rightLabel = (!controls.combined && (controls.minimap & PAD_BUTTON_RIGHT) != 0) ||
            (controller_compatibility() == ControllerCompatibility::FollowDusklight &&
             follow_dpad_layout().midna == DpadDirection::Down);
        meter->mpTextM->scale(rightLabel ? textScale : 0.0f, rightLabel ? textScale : 0.0f);
        // TPHD places the full "Minimap" label immediately to the right of
        // the cross.  Do not pull this group back over the D-Pad.
        meter->mpTextM->paneTrans(
            legacyFollowLayout ? -11.0f : -13.0f,
            legacyFollowLayout ? 0.0f : 1.5f);
    }
    const bool followMidnaOwnsDown =
        controller_compatibility() == ControllerCompatibility::FollowDusklight &&
        follow_dpad_layout().midna == DpadDirection::Down;
    constexpr u64 textTags[] = {
        MULTI_CHAR('cont_ju0'), MULTI_CHAR('cont_ju1'), MULTI_CHAR('cont_ju2'),
        MULTI_CHAR('cont_ju3'), MULTI_CHAR('cont_ju4'), MULTI_CHAR('cont_ju5'),
        MULTI_CHAR('cont_ju6'), MULTI_CHAR('cont_ju7'), MULTI_CHAR('cont_ju8'),
        MULTI_CHAR('cont_ju9'),
    };
    constexpr u64 actionTextTags[] = {
        MULTI_CHAR('cont_at1'), MULTI_CHAR('cont_at2'), MULTI_CHAR('cont_at3'),
        MULTI_CHAR('cont_at4'), MULTI_CHAR('cont_at'),
    };
    const bool swappedMenus = s_dualScreenHost.active() || swap_menu_buttons();
    const auto collectionLabelText = swappedMenus ?
        collection_shortcut_label(localized_label(MenuLabel::Collection), localized_label(MenuLabel::Save)) :
        localized_label(MenuLabel::Items);
    const auto minimapLabelText = localized_label(MenuLabel::Minimap);
    for (int layer = 0; layer < 5; ++layer) {
        auto* actionText = static_cast<J2DTextBox*>(
            meter->mpScreen->search(actionTextTags[layer]));
        if (actionText == nullptr) {
            continue;
        }

        J2DTextBox::TFontSize actionFontSize;
        actionText->getFontSize(actionFontSize);
        for (const int destination : {layer, layer + 5}) {
            auto* text = static_cast<J2DTextBox*>(
                meter->mpScreen->search(textTags[destination]));
            if (text == nullptr) {
                continue;
            }
            text->setFont(actionText->getFont());
            text->setFontSize(actionFontSize);
            text->setCharSpace(actionText->getCharSpace());
            text->setLineSpace(actionText->getLineSpace());
            // With Midna on Down, Left remains a deliberately unlabeled
            // minimap toggle and the existing right-side group labels the menu.
            const bool collectionLabel = destination < 5 || followMidnaOwnsDown;
            const char* label = collectionLabel ? collectionLabelText.c_str() : minimapLabelText.c_str();
            const char* currentLabel = text_box_string(text);
            if (currentLabel == nullptr || std::strcmp(currentLabel, label) != 0) {
                text->setString(512, label);
            }
            if (!collectionLabel) {
                // Restore the unchanged Minimap row after a live Follow-mode
                // binding change moves Collection/Save back below the cross.
                constexpr f32 originalX[] = {2, 2, 1, 1, 3};
                constexpr f32 originalY[] = {-10, -11, -9, -11, -9};
                text->resize(96.0f, 22.0f);
                text->mFlags = static_cast<u8>((text->mFlags & ~0x0f) |
                    (HBIND_LEFT << 2) | VBIND_CENTER);
                text->move(originalX[layer], originalY[layer]);
                continue;
            }
            // Lay out every outline copy identically, retaining its authored
            // one-unit offset. Top binding keeps the first line in the old
            // Items position; the second line extends down, away from the cross.
            constexpr f32 outlineX[] = {1, -1, -1, 1, 0};
            constexpr f32 outlineY[] = {1, -1, 1, -1, 0};
            const f32 lineSpace = actionFontSize.mSizeY * 1.25f;
            const f32 width = std::max(120.0f, copy_title_text_width(text->getFont(),
                collectionLabelText.substr(0, collectionLabelText.find('\n')).c_str(),
                actionFontSize.mSizeX, text->getCharSpace()) + 8.0f);
            text->setLineSpace(lineSpace);
            text->resize(width, (swappedMenus ? lineSpace : 0.0f) + actionFontSize.mSizeY + 4.0f);
            text->mFlags = static_cast<u8>((text->mFlags & ~0x0f) |
                (HBIND_CENTER << 2) | VBIND_TOP);
            // Canonical local placement before aligning the entire label group
            // to the cross. The legacy group's own center is not the cross center.
            const f32 parentWidth = text->getParentPane() != nullptr ?
                text->getParentPane()->getWidth() : 44.0f;
            text->move((destination < 5 ? (parentWidth - width) * 0.5f : 3.0f) + outlineX[layer],
                -10.0f + outlineY[layer]);
        }
    }

    align_dpad_labels(meter);

    // A Follow-mode Midna assignment on Right gives that direction wholly to
    // Midna. Up then owns the combined parchment control, so the standalone
    // Minimap label must not remain underneath her icon.
    if (meter->mpTextI != nullptr) {
        if (followMidnaOwnsDown) {
            meter->mpTextI->hide();
        } else {
            meter->mpTextI->show();
        }
    }
    if (meter->mpTextM != nullptr) {
        const bool midnaOwnsRight =
            controller_compatibility() == ControllerCompatibility::FollowDusklight &&
            follow_dpad_layout().midna == DpadDirection::Right;
        if (midnaOwnsRight) {
            meter->mpTextM->hide();
        } else {
            meter->mpTextM->show();
        }
    }
}

void apply_hud_backing_visibility(dMeter2Draw_c* meter) {
    if (meter == nullptr || meter->mpUzu == nullptr) {
        return;
    }

    // `uzu_n` is not a standalone flourish in this archive: it contains a
    // complete, static copy of the old face-button cluster. At reduced HUD
    // scales that copy becomes visible at the stock top-right anchor. Keep the
    // authored replacement diamond and suppress this legacy composite.
    meter->mpUzu->hide();
    meter->mpUzu->setAlphaRate(0.0f);
}

void apply_wii_u_minimap_layout(dMeterMap_c* map) {
    if (map == nullptr) {
        return;
    }

    s_wiiUMinimapTransform = {
        .map = map,
        .drawPosX = map->mDrawPosX,
        .drawPosY = map->mDrawPosY,
        .sizeW = map->mSizeW,
        .sizeH = map->mSizeH,
        .active = true,
    };

    const f32 originalHeight = map->mSizeH;
    const f32 scale = minimap_multiplier(hud_scales().minimap);
    map->mSizeW *= scale;
    map->mSizeH *= scale;
    // Preserve the original bottom-left anchor while shrinking the minimap.
    map->mDrawPosX -= 22.0f;
    map->mDrawPosY += originalHeight - map->mSizeH + 12.0f;
}

void restore_wii_u_minimap_layout(dMeterMap_c* map) {
    if (!s_wiiUMinimapTransform.active || s_wiiUMinimapTransform.map != map) {
        s_wiiUMinimapTransform = {};
        return;
    }

    map->mDrawPosX = s_wiiUMinimapTransform.drawPosX;
    map->mDrawPosY = s_wiiUMinimapTransform.drawPosY;
    map->mSizeW = s_wiiUMinimapTransform.sizeW;
    map->mSizeH = s_wiiUMinimapTransform.sizeH;
    s_wiiUMinimapTransform = {};
}

// Item wheel and R-slot HUD -------------------------------------------------

J2DPane* item_wheel_z_anchor(J2DScreen* screen) {
    return screen != nullptr ? screen->search(MULTI_CHAR('r_btn_n')) : nullptr;
}

void apply_item_wheel_z_offset(Vec& pos) {
    pos.x += 5.0f;
    pos.y -= 5.0f;
}

ResTIMG const* ring_assignment_face_texture(const bool xButton) {
    return item_assignment_button_texture(xButton);
}

void style_ring_assignment_face_buttons(dMenu_Ring_c* ring) {
    if (ring == nullptr || ring->mpScreen == nullptr || ring->mPlayerIsWolf) {
        return;
    }

    // These archive groups contain several decorative picture children and
    // their visible button is not consistently the first child.  Hide the
    // complete native shapes; draw_ring_z_prompt renders deterministic,
    // standalone circular replacements at these groups' authored centers.
    if (J2DPane* xButton = ring->mpScreen->search(MULTI_CHAR('x_btn_n'))) {
        xButton->hide();
    }
    if (J2DPane* yButton = ring->mpScreen->search(MULTI_CHAR('y_btn_n'))) {
        yButton->hide();
    }
}

void hide_picture_descendants(J2DPane* pane) {
    if (pane == nullptr) {
        return;
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane())
    {
        if (child->getTypeID() == 18) {
            child->hide();
            child->setAlpha(0);
        }
        hide_picture_descendants(child);
    }
}

void style_ring_combo_prompt(dMenu_Ring_c* ring) {
    if (!use_mod_item_slot()) return;
    if (ring == nullptr || ring->mpScreen == nullptr) {
        return;
    }

    // gr_n owns the bottom-right Bow & Arrow Combo/Combo OFF prompt.  Keep
    // its authored text layers and remove only the GameCube R-wedge art; the
    // custom overlay below supplies the TPHD ZL label in the same location.
    hide_picture_descendants(ring->mpScreen->search('gr_n'));
}

void style_ring_direct_select_prompt(dMenu_Ring_c* ring) {
    if (!use_mod_item_slot()) return;
    if (ring == nullptr || ring->mpScreen == nullptr) {
        return;
    }
    // Verified in ringres.arc: l_btn is the base, l_btn_l the shine, and
    // l_txt the separate L glyph. Do not touch the adjacent + or stick panes.
    auto* picture = as_picture(ring->mpScreen->search(MULTI_CHAR('l_btn')));
    ResTIMG const* texture = styled_zl_button_texture();
    if (picture == nullptr || texture == nullptr) {
        return;
    }
    // Direct Select checks logical GameCube L, i.e. the left trigger in the
    // TPHD layout: ZL / Xbox LT / PlayStation L2 (not the Midna shoulder).
    const f32 width = picture->getBounds().getWidth();
    set_menu_face_button_texture(ring->mpScreen, MULTI_CHAR('l_btn'), texture);
    resize_pane_around_center(picture, width, width);
    set_neutral_picture_colors(picture);
    for (u64 tag : {MULTI_CHAR('l_btn_l'), MULTI_CHAR('l_txt')}) {
        if (auto* layer = as_picture(ring->mpScreen->search(tag))) {
            layer->setCornerColor(JUtility::TColor(255, 255, 255, 0));
        }
    }
}

void destroy_ring_z_prompt(dMenu_Ring_c* ring) {
    if (s_ringZPrompt.ring != ring) {
        return;
    }

    JKR_DELETE(s_ringZPrompt.button);
    s_ringZPrompt.button = nullptr;
    JKR_DELETE(s_ringZPrompt.buttonX);
    s_ringZPrompt.buttonX = nullptr;
    JKR_DELETE(s_ringZPrompt.buttonY);
    s_ringZPrompt.buttonY = nullptr;
    JKR_DELETE(s_ringZPrompt.buttonR);
    s_ringZPrompt.buttonR = nullptr;
    s_ringZPrompt.comboZL = nullptr;
    JKR_DELETE(s_ringZPrompt.screen);
    s_ringZPrompt.screen = nullptr;
    s_ringZPrompt.ring = nullptr;
}

void create_ring_z_prompt(dMenu_Ring_c* ring) {
    if (!use_mod_item_slot()) return;
    destroy_ring_z_prompt(s_ringZPrompt.ring);
    if (ring == nullptr || ring->mPlayerIsWolf || ring->mpScreen == nullptr) {
        return;
    }

    style_ring_assignment_face_buttons(ring);

    J2DPane* anchor = item_wheel_z_anchor(ring->mpScreen);
    if (anchor != nullptr) {
        anchor->translate(anchor->getTranslateX() + 40.0f, anchor->getTranslateY() + 11.0f);
        anchor->hide();
    }

    J2DScreen* screen = JKR_NEW J2DScreen();
    if (screen == nullptr) {
        return;
    }
    if (!screen->setPriority("zelda_game_image.blo", 0x20000,
            dComIfGp_getMain2DArchive())) {
        JKR_DELETE(screen);
        return;
    }

    dPaneClass_showNullPane(screen);
    hide_pane_tree(screen->search('ROOT'));

    J2DPane* zButtonPane = screen->search(MULTI_CHAR('zbtn_n'));
    if (zButtonPane == nullptr) {
        JKR_DELETE(screen);
        return;
    }
    show_pane_parents(zButtonPane);
    show_pane_tree(zButtonPane);

    CPaneMgr* button = JKR_NEW CPaneMgr(screen, MULTI_CHAR('zbtn_n'), 2, nullptr);
    if (button == nullptr) {
        JKR_DELETE(screen);
        return;
    }
    button->setAlphaRate(1.0f);
    button->show();

    J2DPicture* buttonX = nullptr;
    J2DPicture* buttonY = nullptr;
    J2DPicture* buttonR = nullptr;
    if (ResTIMG const* texture = ring_assignment_face_texture(true)) {
        buttonX = JKR_NEW J2DPicture(texture);
    }
    if (ResTIMG const* texture = ring_assignment_face_texture(false)) {
        buttonY = JKR_NEW J2DPicture(texture);
    }
    if (ResTIMG const* texture = styled_r_button_texture()) {
        buttonR = JKR_NEW J2DPicture(texture);
    }

    const char* comboLabel = item_combo_button_label(button_layout());
    auto* comboZL = JKR_NEW J2DTextBox(MULTI_CHAR('hd_czl'),
        JGeometry::TBox2<f32>(516.0f, 384.0f, 552.0f, 411.0f), nullptr,
        comboLabel, 4, HBIND_CENTER, VBIND_CENTER);
    if (comboZL != nullptr) {
        comboZL->setFont(mDoExt_getMesgFont());
        comboZL->setFontSize(16.0f, 16.0f);
        comboZL->setFontColor(JUtility::TColor(245, 245, 240, 255),
            JUtility::TColor(255, 255, 255, 255));
        screen->appendChild(comboZL);
        comboZL->hide();
    }

    style_ring_combo_prompt(ring);
    s_ringZPrompt = {
        .ring = ring,
        .screen = screen,
        .button = button,
        .buttonX = buttonX,
        .buttonY = buttonY,
        .buttonR = buttonR,
        .comboZL = comboZL,
    };
}

void draw_ring_z_prompt(dMenu_Ring_c* ring) {
    if (!use_mod_item_slot()) return;
    if (s_ringZPrompt.ring != ring || s_ringZPrompt.screen == nullptr ||
        ring == nullptr || ring->mpScreen == nullptr ||
        !show_ring_assignment_prompts(ring->mPlayerIsWolf,
            ring->mpItemExplain != nullptr ? ring->mpItemExplain->getStatus() : 0))
    {
        return;
    }

    J2DPane* anchor = item_wheel_z_anchor(ring->mpScreen);
    if (anchor == nullptr) {
        return;
    }

    CPaneMgr paneMgr;
    Vec pos = paneMgr.getGlobalVtxCenter(anchor, true, 0);
    pos.x += ring->mCenterPosX;
    pos.y += ring->mCenterPosY;
    apply_item_wheel_z_offset(pos);

    // The native combo group still owns the localized message and controls
    // its visibility. Draw the configured ZL/LT/L2 badge independently so the
    // original GameCube wedge can remain hidden without another layout screen.
    const bool comboVisible = ring->mpTextParent[4] != nullptr &&
        ring->mpTextParent[4]->isVisible();
    if (s_ringZPrompt.comboZL != nullptr) {
        refresh_item_combo_label(s_ringZPrompt.comboZL,
            text_box_string(s_ringZPrompt.comboZL), button_layout());
        s_ringZPrompt.comboZL->setAlpha(static_cast<u8>(
            std::clamp(ring->mAlphaRate, 0.0f, 1.0f) * 255.0f));
        if (comboVisible) {
            s_ringZPrompt.comboZL->show();
        } else {
            s_ringZPrompt.comboZL->hide();
        }
    }

    if (s_ringZPrompt.button != nullptr) {
        s_ringZPrompt.button->hide();
        s_ringZPrompt.button->setAlphaRate(0.0f);
        s_ringZPrompt.button->scale(0.0f, 0.0f);
        if (J2DPane* pane = s_ringZPrompt.button->getPanePtr()) {
            hide_pane_tree(pane);
            pane->setAlpha(0);
            pane->scale(0.0f, 0.0f);
        }
    }
    s_ringZPrompt.screen->draw(0.0f, 0.0f, dComIfGp_getCurrentGrafPort());

    // Ring coordinates render at roughly twice window size; 24 units matches
    // the native face-button prompts.
    constexpr f32 kFaceButtonSize = 24.0f;
    for (const auto& button : {
             std::pair{s_ringZPrompt.buttonX, true},
             std::pair{s_ringZPrompt.buttonY, false}}) {
        if (button.first != nullptr) {
            if (ResTIMG const* texture = item_assignment_button_texture(button.second)) {
                button.first->changeTexture(texture, 0);
            }
        }
    }
    const auto drawFaceButton = [&](J2DPicture* picture, const u64 anchorTag,
                                    const f32 offsetX) {
        J2DPane* faceAnchor = ring->mpScreen->search(anchorTag);
        if (picture == nullptr || faceAnchor == nullptr) {
            return;
        }

        CPaneMgr facePaneMgr;
        Vec facePos = facePaneMgr.getGlobalVtxCenter(faceAnchor, true, 0);
        facePos.x += ring->mCenterPosX;
        facePos.y += ring->mCenterPosY;
        facePos.x += offsetX;
        picture->setAlpha(static_cast<u8>(std::clamp(ring->mAlphaRate, 0.0f, 1.0f) * 255.0f));
        picture->draw(facePos.x - kFaceButtonSize * 0.5f,
            facePos.y - kFaceButtonSize * 0.5f,
            kFaceButtonSize, kFaceButtonSize, false, false, false);
    };
    drawFaceButton(s_ringZPrompt.buttonX, MULTI_CHAR('x_btn_n'), -4.0f);
    drawFaceButton(s_ringZPrompt.buttonY, MULTI_CHAR('y_btn_n'), 0.0f);

    // Refresh the shoulder art when layout/style changes with the ring open.
    if (s_ringZPrompt.buttonR != nullptr) {
        if (ResTIMG const* texture = styled_r_button_texture()) {
            s_ringZPrompt.buttonR->changeTexture(texture, 0);
        }
    }

    // The third assignment target is R.  Do not reuse the helper screen's
    // GameCube Z pane here: keeping that pane collapsed is what prevents the
    // detached white orb and standalone Z from returning.
    if (s_ringZPrompt.buttonR != nullptr && !midna_uses_right_shoulder()) {
        J2DPane* rAnchor = ring->mpScreen->search(MULTI_CHAR('r_btn_n'));
        if (rAnchor != nullptr) {
            CPaneMgr rPaneMgr;
            Vec rPos = rPaneMgr.getGlobalVtxCenter(rAnchor, true, 0);
            rPos.x += ring->mCenterPosX;
            rPos.y += ring->mCenterPosY;
            // Leave a small visual gap after X while correcting the inherited
            // vertical shift from the native third-slot pane.
            rPos.x += 12.0f;
            rPos.y -= 10.0f;
            constexpr f32 kRButtonHeight = 20.0f;
            f32 rButtonWidth = 38.0f;
            if (JUTTexture* texture = s_ringZPrompt.buttonR->getTexture(0)) {
                if (ResTIMG const* image = texture->getTexInfo();
                    image != nullptr && image->height != 0) {
                    rButtonWidth = kRButtonHeight *
                        static_cast<f32>(image->width) /
                        static_cast<f32>(image->height);
                }
            }
            s_ringZPrompt.buttonR->setAlpha(static_cast<u8>(
                std::clamp(ring->mAlphaRate, 0.0f, 1.0f) * 255.0f));
            s_ringZPrompt.buttonR->draw(rPos.x - rButtonWidth * 0.5f,
                rPos.y - kRButtonHeight * 0.5f,
                rButtonWidth, kRButtonHeight, false, false, false);
        }
    }
}

bool pane_current_global_bounds(J2DPane* pane, f32& left, f32& top, f32& right, f32& bottom) {
    if (pane == nullptr) {
        return false;
    }

    CPaneMgr manager;
    Mtx mtx;
    for (u8 i = 0; i < 4; ++i) {
        Vec vtx = manager.getGlobalVtx(pane, &mtx, i, false, 0);
        if (!std::isfinite(vtx.x) || !std::isfinite(vtx.y)) return false;
        if (i == 0) {
            left = right = vtx.x;
            top = bottom = vtx.y;
            continue;
        }
        if (vtx.x < left) {
            left = vtx.x;
        }
        if (vtx.x > right) {
            right = vtx.x;
        }
        if (vtx.y < top) {
            top = vtx.y;
        }
        if (vtx.y > bottom) {
            bottom = vtx.y;
        }
    }
    return true;
}

bool add_pane_current_global_bounds(J2DPane* pane, f32& left, f32& top, f32& right,
    f32& bottom, bool& hasBounds) {
    f32 paneLeft;
    f32 paneTop;
    f32 paneRight;
    f32 paneBottom;
    if (!pane_current_global_bounds(pane, paneLeft, paneTop, paneRight, paneBottom)) {
        return false;
    }

    if (!hasBounds) {
        left = paneLeft;
        top = paneTop;
        right = paneRight;
        bottom = paneBottom;
        hasBounds = true;
        return true;
    }

    left = std::min(left, paneLeft);
    right = std::max(right, paneRight);
    top = std::min(top, paneTop);
    bottom = std::max(bottom, paneBottom);
    return true;
}

bool is_hud_bow_combo(const u8 itemNo) {
    return itemNo == dItemNo_BOMB_ARROW_e || itemNo == dItemNo_HAWK_ARROW_e;
}

void arrange_hud_bow_combo_layers(const u8 itemNo, J2DPicture* primaryPicture,
    J2DPicture* secondaryPicture) {
    if (primaryPicture == nullptr || secondaryPicture == nullptr) {
        return;
    }

    J2DPane* primaryParent = primaryPicture->getParentPane();
    if (primaryParent == nullptr) {
        return;
    }

    // The stock loader makes the second picture a child of the first, which
    // forces the bow layer to draw over the attachment. Make both pictures
    // siblings and insert the bow immediately before the attachment instead.
    // This changes only pane order; the live texture buffers remain untouched.
    if (secondaryPicture->getParentPane() == primaryPicture) {
        J2DPane* commonParent = primaryPicture->getParentPane();
        auto* primaryTree =
            const_cast<JSUTree<J2DPane>*>(primaryPicture->getPaneTree());
        auto* secondaryTree =
            const_cast<JSUTree<J2DPane>*>(secondaryPicture->getPaneTree());
        if (primaryTree->removeChild(secondaryTree)) {
            commonParent->insertChild(primaryPicture, secondaryPicture);
        }
    }

    if (secondaryPicture->getParentPane() != primaryPicture->getParentPane()) {
        return;
    }

    sync_detached_item_alpha<J2DPane>(primaryPicture, secondaryPicture);

    // As siblings, the two pictures no longer inherit one another's geometry.
    // Keep their centers and authored HUD scale identical, then reduce only
    // the attachment by 40 percent for a combo.
    const f32 centerX = primaryPicture->getTranslateX();
    const f32 centerY = primaryPicture->getTranslateY();
    secondaryPicture->resize(primaryPicture->getWidth(), primaryPicture->getHeight());
    // Both pictures now share the same parent and base position. Adjusting by
    // their translation delta avoids J2DPane::move re-applying the parent's
    // non-zero layout origin, which displaced the bow to the left at 75% HUD
    // scale.
    secondaryPicture->add(centerX - secondaryPicture->getTranslateX(),
        centerY - secondaryPicture->getTranslateY());
    secondaryPicture->rotate(primaryPicture->getWidth() * 0.5f,
        primaryPicture->getHeight() * 0.5f, ROTATE_Z,
        primaryPicture->getRotateZ());

    const f32 authoredScaleX = primaryPicture->getScaleX();
    const f32 authoredScaleY = primaryPicture->getScaleY();
    secondaryPicture->scale(authoredScaleX, authoredScaleY);
    if (is_hud_bow_combo(itemNo)) {
        primaryPicture->scale(authoredScaleX * 0.6f, authoredScaleY * 0.6f);
    }
}

void fix_xy_hud_bow_combo_layering(dMeter2Draw_c* meter) {
    if (meter == nullptr) {
        return;
    }

    for (int i = 0; i < 2; ++i) {
        if (meter->mpItemXY[i] == nullptr || meter->mpItemXYPane[i] == nullptr) {
            continue;
        }
        const u8 itemNo = dComIfGp_getSelectItem(i);
        arrange_hud_bow_combo_layers(itemNo,
            static_cast<J2DPicture*>(meter->mpItemXY[i]->getPanePtr()),
            meter->mpItemXYPane[i]);
    }

    // The R-slot layout is rebuilt every frame, so its two combo pictures
    // need the same final alignment after layout_z_hud_item() has run. Doing
    // this here also keeps the result stable when the HUD scale changes.
    if (use_mod_item_slot() &&
        meter->mpItemR != nullptr && meter->mpItemXYPane[2] != nullptr) {
        const u8 itemNo = dComIfGp_getSelectItem(kZItemSlot);
        arrange_hud_bow_combo_layers(itemNo,
            static_cast<J2DPicture*>(meter->mpItemR->getPanePtr()),
            meter->mpItemXYPane[2]);
    }
}

void change_z_hud_item_texture(dMeter2Draw_c* meter, const u8 itemNo) {
    if (s_zHudItemMeter != meter) {
        s_zHudItemMeter = meter;
        s_zHudLastItem = dItemNo_NONE_e;
    }

    const u8 textureItem = hud_texture_item(itemNo);
    // Scene changes can reuse the meter address but replace its pictures.
    // Check the texture attachment even when the item and meter pointer match.
    auto* primaryPicture =
        static_cast<J2DPicture*>(meter->mpItemR->getPanePtr());
    JUTTexture* primaryTexture =
        primaryPicture != nullptr ? primaryPicture->getTexture(0) : nullptr;
    const bool textureStillAttached =
        primaryTexture != nullptr &&
        primaryTexture->getTexInfo() == z_hud_item_tex(s_zHudItemTexPage, 0);
    if (s_zHudLastItem == textureItem && textureStillAttached) {
        return;
    }

    s_zHudItemTexPage ^= 1;
    ResTIMG* primary = z_hud_item_tex(s_zHudItemTexPage, 0);
    ResTIMG* secondary = z_hud_item_tex(s_zHudItemTexPage, 1);
    const s32 textureCount =
        dMeter2Info_readItemTexture(textureItem, primary,
            primaryPicture, secondary,
            meter->mpItemXYPane[2], nullptr, nullptr, nullptr, nullptr, -1);
    if (textureCount <= 1) {
        meter->mpItemXYPane[2]->hide();
    } else {
        meter->mpItemXYPane[2]->show();
    }
    const f32 textureScale = g_drawHIO.mItemScaleAdjustON ?
        g_drawHIO.mItemScalePercent / 100.0f :
        dItem_data::getTexScale(textureItem) / 100.0f;
    meter->field_0x6c4[2] =
        textureScale * ((primary->width * meter->mpItemR->getInitSizeX()) / 48.0f);
    meter->field_0x6d0[2] =
        textureScale * ((primary->height * meter->mpItemR->getInitSizeY()) / 48.0f);
    meter->field_0x6ac[2] = (meter->mpItemR->getInitSizeX() - meter->field_0x6c4[2]) * 0.5f;
    meter->field_0x6b8[2] = (meter->mpItemR->getInitSizeY() - meter->field_0x6d0[2]) * 0.5f;
    meter->mpItemR->resize(meter->field_0x6c4[2], meter->field_0x6d0[2]);
    meter->mpItemXYPane[2]->resize(meter->field_0x6c4[2], meter->field_0x6d0[2]);
    arrange_hud_bow_combo_layers(itemNo,
        static_cast<J2DPicture*>(meter->mpItemR->getPanePtr()), meter->mpItemXYPane[2]);
    s_zHudLastItem = textureItem;
}

void layout_z_hud_item(dMeter2Draw_c* meter, const u8 itemNo) {
    meter->setItemParamZ(hud_layout_item(itemNo));
    meter->mpItemR->getPanePtr()->rotate(meter->mpItemR->getSizeX() * 0.5f,
        meter->mpItemR->getSizeY() * 0.5f, ROTATE_Z,
        meter->mItemParams[dMeter2Draw_c::SELECT_Z_e].rotation);

    const HudTransform& hudTransform = kRItemTransform;
    const HudItemLayout& buttonLayout = kRItemLayout;
    const f32 hudScale = hudTransform.scale;
    const f32 itemScale = buttonLayout.itemScale;
    const f32 itemOffsetX = buttonLayout.itemOffsetX;
    const f32 itemOffsetY = buttonLayout.itemOffsetY;

    constexpr f32 iconScale = 1.0f;
    meter->mpItemR->scale(g_drawHIO.mButtonZItemScale * hudScale * itemScale * iconScale,
        g_drawHIO.mButtonZItemScale * hudScale * itemScale * iconScale);
    meter->mpItemR->paneTrans(g_drawHIO.mButtonZItemPosX + meter->field_0x6ac[2] +
            itemOffsetX + hudTransform.offsetX,
        g_drawHIO.mButtonZItemPosY + meter->field_0x6b8[2] + itemOffsetY +
            hudTransform.offsetY);

    meter->mpLightXY[2]->scale(
        g_drawHIO.mButtonZItemBaseScale * hudScale * itemScale * iconScale,
        g_drawHIO.mButtonZItemBaseScale * hudScale * itemScale * iconScale);
    meter->mpLightXY[2]->paneTrans(g_drawHIO.mButtonZItemBasePosX + itemOffsetX +
            hudTransform.offsetX,
        g_drawHIO.mButtonZItemBasePosY + itemOffsetY + hudTransform.offsetY);
}

bool is_z_lantern_item(const u8 itemNo) {
    return itemNo == dItemNo_KANTERA_e || itemNo == dItemNo_KANTERA2_e;
}

bool z_item_has_ammo(const u8 itemNo) {
    switch (itemNo) {
    case dItemNo_NORMAL_BOMB_e:
    case dItemNo_WATER_BOMB_e:
    case dItemNo_POKE_BOMB_e:
    case dItemNo_BOMB_ARROW_e:
    case dItemNo_BOW_e:
    case dItemNo_LIGHT_ARROW_e:
    case dItemNo_ARROW_LV1_e:
    case dItemNo_ARROW_LV2_e:
    case dItemNo_ARROW_LV3_e:
    case dItemNo_HAWK_ARROW_e:
    case dItemNo_PACHINKO_e:
    case dItemNo_BEE_CHILD_e:
        return true;
    default:
        return false;
    }
}

bool item_ammo_values(const u8 itemNo, const u8 slot, u8& itemNum, u8& itemMax) {
    if (!z_item_has_ammo(itemNo)) {
        return false;
    }

    switch (itemNo) {
    case dItemNo_BOW_e:
    case dItemNo_LIGHT_ARROW_e:
    case dItemNo_ARROW_LV1_e:
    case dItemNo_ARROW_LV2_e:
    case dItemNo_ARROW_LV3_e:
    case dItemNo_HAWK_ARROW_e:
        itemNum = static_cast<u8>(dComIfGs_getArrowNum());
        itemMax = static_cast<u8>(dComIfGs_getArrowMax());
        return true;
    case dItemNo_BOMB_ARROW_e: {
        itemNum = static_cast<u8>(std::max<s16>(0, dComIfGp_getSelectItemNum(slot)));
        itemMax = static_cast<u8>(std::max(0, dComIfGp_getSelectItemMaxNum(slot)));
        itemNum = std::min(itemNum, static_cast<u8>(dComIfGs_getArrowNum()));
        itemMax = std::max(itemMax, static_cast<u8>(dComIfGs_getArrowMax()));
        return true;
    }
    case dItemNo_PACHINKO_e:
        itemNum = static_cast<u8>(dComIfGs_getPachinkoNum());
        itemMax = static_cast<u8>(dComIfGs_getPachinkoMax());
        return true;
    default:
        itemNum = static_cast<u8>(std::max<s16>(0, dComIfGp_getSelectItemNum(slot)));
        itemMax = static_cast<u8>(std::max(0, dComIfGp_getSelectItemMaxNum(slot)));
        return true;
    }
}

bool z_item_ammo_values(const u8 itemNo, u8& itemNum, u8& itemMax) {
    return item_ammo_values(itemNo, kZItemSlot, itemNum, itemMax);
}

void refresh_face_arrow_counts(dMeter2Draw_c* meter) {
    if (meter == nullptr || daPy_py_c::checkNowWolf()) return;
    for (u8 slot = 0; slot < 2; ++slot) {
        const u8 item = dComIfGp_getSelectItem(slot);
        switch (item) {
        case dItemNo_BOW_e: case dItemNo_LIGHT_ARROW_e:
        case dItemNo_ARROW_LV1_e: case dItemNo_ARROW_LV2_e:
        case dItemNo_ARROW_LV3_e: case dItemNo_HAWK_ARROW_e:
        case dItemNo_BOMB_ARROW_e: {
            u8 count = 0, maximum = 0;
            if (item_ammo_values(item, slot, count, maximum))
                meter->setItemNum(slot, count, maximum);
            break;
        }
        default: break;
        }
    }
}

bool ensure_z_item_num_textures() {
    if (s_zItemNumTex[0] != nullptr && s_zItemNumTex[1] != nullptr &&
        s_zItemNumTex[2] != nullptr)
    {
        return true;
    }

    ResTIMG* timg = static_cast<ResTIMG*>(dComIfGp_getMain2DArchive()->getResource(
        'TIMG', dMeter2Info_getNumberTextureName(0)));
    if (timg == nullptr) {
        return false;
    }

    for (int i = 0; i < 3; ++i) {
        if (s_zItemNumTex[i] == nullptr) {
            s_zItemNumTex[i] = JKR_NEW J2DPicture(timg);
        }
        if (s_zItemNumTex[i] == nullptr) {
            return false;
        }
    }
    return true;
}

void set_z_item_num_textures(u8 itemNum, const u8 itemMax) {
    if (!ensure_z_item_num_textures()) {
        return;
    }

    if (itemNum > itemMax) {
        itemNum = itemMax;
    }

    JUtility::TColor black;
    JUtility::TColor white;
    if (itemNum == itemMax) {
        black.set(30, 30, 30, 0);
        white.set(255, 200, 50, 255);
    } else if (itemNum == 0) {
        black.set(30, 30, 30, 0);
        white.set(180, 180, 180, 255);
    } else {
        black.set(0, 0, 0, 0);
        white.set(255, 255, 255, 255);
    }

    for (J2DPicture* digit : s_zItemNumTex) {
        digit->setBlackWhite(black, white);
    }

    auto set_digit = [](const int index, const int digit) {
        ResTIMG* timg = static_cast<ResTIMG*>(dComIfGp_getMain2DArchive()->getResource(
            'TIMG', dMeter2Info_getNumberTextureName(digit)));
        if (timg != nullptr) {
            s_zItemNumTex[index]->changeTexture(timg, 0);
        }
    };

    if (itemNum < 100) {
        set_digit(0, itemNum / 10);
        set_digit(1, itemNum % 10);
        s_zItemNumTex[2]->hide();
    } else {
        set_digit(0, itemNum / 100);
        itemNum %= 100;
        set_digit(1, itemNum / 10);
        set_digit(2, itemNum % 10);
        s_zItemNumTex[2]->show();
    }
}

bool third_slot_action_available(daAlink_c* link, u8 itemNo) {
    if (link == nullptr || link->checkWolf() || itemNo == 0 ||
        itemNo == dItemNo_NONE_e) return false;
    // Query eligibility without starting the action or changing equipment.
    // This includes water, vehicle, ground, room and item-specific limits.
    // An already-readied item has no new equip action; native input scanning
    // must still be allowed to keep its current action available.
    return link->checkNewItemChange(kZItemSlot) != 0 ||
        (link->mEquipItem == itemNo && link->mSelectItemId == kZItemSlot &&
            link->checkReadyItem());
}

bool third_slot_native_usable(daAlink_c* link, u8 itemNo) {
    if (link == nullptr || link->checkWolf()) return false;
    return third_slot_item_usable(itemNo, dItemNo_NONE_e,
        link->mUseButtonFlags, daAlink_c::BTN_Z,
        link->checkCastleTownUseItem(itemNo), third_slot_action_available(link, itemNo));
}

void update_z_hud_item_alpha(dMeter2Draw_c* meter, bool usable) {
    const f32 buttonAlpha =
        g_drawHIO.mButtonZAlpha * (g_drawHIO.mParentAlpha * g_drawHIO.mMainHUDButtonsAlpha);
    const f32 parentAlpha = meter->mpButtonParent->getAlphaRate();
    u8 itemAlpha = meter->mpItemR->getInitAlpha();
    u8 itemBaseAlpha = clamp_hud_alpha(
        g_drawHIO.mButtonZItemBaseAlpha * (buttonAlpha * meter->mpLightXY[2]->getInitAlpha()));
    u8 buttonBaseAlpha = clamp_hud_alpha(255.0f * buttonAlpha);

    if (!usable)
    {
        itemAlpha = g_drawHIO.mButtonXYItemDimAlpha;
        itemBaseAlpha = g_drawHIO.mButtonXYItemDimAlpha;
        buttonBaseAlpha = g_drawHIO.mButtonXYBaseDimAlpha;
    }

    meter->mpItemR->setAlpha(clamp_hud_alpha(static_cast<f32>(itemAlpha) * parentAlpha));
    // Combo layering moves the bow picture out of mpItemR's child tree.
    // It must now receive the same fade explicitly; inheriting it while
    // still nested would instead apply the disabled opacity twice.
    sync_detached_item_alpha<J2DPane>(
        meter->mpItemR->getPanePtr(), meter->mpItemXYPane[2]);
    meter->mpLightXY[2]->setAlpha(clamp_hud_alpha(static_cast<f32>(itemBaseAlpha) * parentAlpha));
    meter->mpButtonXY[2]->setAlpha(clamp_hud_alpha(static_cast<f32>(buttonBaseAlpha) * parentAlpha));
}

void draw_z_ammo(dMeter2Draw_c* meter, const u8 itemNo, const f32 itemAlphaRate) {
    u8 itemNum = 0;
    u8 itemMax = 0;
    if (!z_item_ammo_values(itemNo, itemNum, itemMax) || itemMax == 0 ||
        !ensure_z_item_num_textures())
    {
        return;
    }

    set_z_item_num_textures(itemNum, itemMax);

    const HudTransform& hudTransform = kRItemTransform;
    const HudItemLayout& buttonLayout = kRItemLayout;
    const f32 itemScale = buttonLayout.itemScale;
    const f32 ammoScale = hudTransform.scale * itemScale * buttonLayout.ammoScale;
    const f32 digitSize = meter->mItemParams[dMeter2Draw_c::SELECT_Z_e].num_scale *
        16.0f * ammoScale * hud_scales().controllerDiamond;

    const JGeometry::TBox2<f32>& itemBounds = meter->mpItemR->getPanePtr()->getGlbBounds();
    const int digitCount = itemNum >= 100 ? 3 : 2;
    const f32 countX = itemBounds.f.x - digitSize * digitCount;
    // Android's high-density HUD transform leaves the custom digits visibly
    // farther below the R-item artwork than the desktop renderer does. Keep
    // the desktop placement intact and compensate in the same logical J2D
    // coordinate space so the correction scales with Android resolutions.
#if defined(__ANDROID__)
    constexpr f32 platformAmmoOffsetY = -8.0f;
#else
    constexpr f32 platformAmmoOffsetY = 0.0f;
#endif
    const f32 countY = itemBounds.f.y - digitSize * 0.65f + platformAmmoOffsetY;
    const u8 alpha = clamp_hud_alpha(itemAlphaRate * 255.0f);

    for (int i = 0; i < 3; ++i) {
        if (i == 2 && itemNum < 100) {
            continue;
        }
        s_zItemNumTex[i]->setAlpha(alpha);
        s_zItemNumTex[i]->draw(countX + digitSize * i, countY,
            digitSize, digitSize, false, false, false);
    }
}

void draw_z_oil_meter(dMeter2Draw_c* meter, const u8 itemNo, const f32 itemAlphaRate) {
    const bool lanternComboActive =
        dComIfGs_getMixItemIndex(kZItemSlot) == SLOT_4 &&
        dComIfGs_getItem(dComIfGs_getSelectItemIndex(kZItemSlot), false) == dItemNo_KANTERA_e;

    if ((!is_z_lantern_item(itemNo) && !lanternComboActive) || dComIfGs_getMaxOil() == 0) {
        return;
    }

    if (s_zOilMeter == nullptr) {
        s_zOilMeter = JKR_NEW dKantera_icon_c();
    }
    if (s_zOilMeter == nullptr) {
        return;
    }

    const HudTransform& hudTransform = kRItemTransform;
    const HudItemLayout& buttonLayout = kRItemLayout;
    const f32 itemScale = buttonLayout.itemScale;
    Vec vtx0 = meter->mpItemR->getPanePtr()->getGlbVtx(0);
    Vec vtx3 = meter->mpItemR->getPanePtr()->getGlbVtx(3);

    constexpr f32 kMeterScale = 0.35f;
    // dKantera_icon_c's origin is left of its visible gauge center.
    constexpr f32 kMeterOriginCorrectionX = 2.5f;
    constexpr f32 kGapBelowLantern = -1.0f;
    const f32 diamondScale = hud_scales().controllerDiamond;
    const f32 scale = kMeterScale * hudTransform.scale * itemScale * diamondScale;
    const f32 itemCenterX = (vtx0.x + vtx3.x) * 0.5f;
    s_zOilMeter->setPos(
        itemCenterX + kMeterOriginCorrectionX * hudTransform.scale * itemScale * diamondScale -
            g_drawHIO.mLanternIconMeterPosX,
        vtx3.y + kGapBelowLantern * hudTransform.scale * itemScale * diamondScale -
            g_drawHIO.mLanternIconMeterPosY);
    s_zOilMeter->setScale(scale, scale);
    s_zOilMeter->setNowGauge(dComIfGs_getMaxOil(), dComIfGs_getOil());
    s_zOilMeter->setAlphaRate(itemAlphaRate);
    s_zOilMeter->drawSelf();
}

void draw_z_hud_item_meters(dMeter2Draw_c* meter) {
    if (!use_mod_item_slot()) return;
    if (meter == nullptr || meter->mpItemR == nullptr ||
        meter->mpButtonParent == nullptr || daPy_py_c::checkNowWolf())
    {
        return;
    }
    if (!meter->mpButtonParent->getPanePtr()->isVisible()) {
        return;
    }

    const u8 itemNo = dComIfGp_getSelectItem(kZItemSlot);
    if (itemNo == dItemNo_NONE_e || itemNo == 0 || !meter->mpItemR->isVisible()) {
        return;
    }

    const f32 itemAlphaRate = static_cast<f32>(meter->mpItemR->getAlpha()) / 255.0f;
    if (itemAlphaRate <= 0.0f) {
        return;
    }

    draw_z_ammo(meter, itemNo, itemAlphaRate);
    draw_z_oil_meter(meter, itemNo, itemAlphaRate);
}

void update_z_hud_item(dMeter2Draw_c* meter) {
    if (!use_mod_item_slot()) return;
    if (meter == nullptr || meter->mpItemR == nullptr ||
        meter->mpLightXY[2] == nullptr || meter->mpButtonXY[2] == nullptr ||
        meter->mpItemXYPane[2] == nullptr)
    {
        return;
    }

    if (midna_uses_right_shoulder()) {
        // An explicit Follow-Dusklight Call Midna assignment owns physical R.
        // Preserve the third-slot data for any separately mapped logical Z
        // control, but do not advertise R or draw its item as a second action.
        J2DPane* itemParent = meter->mpScreen != nullptr ?
            meter->mpScreen->search(MULTI_CHAR('item_r_n')) : nullptr;
        if (itemParent != nullptr) {
            itemParent->hide();
        }
        meter->mpButtonXY[2]->hide();
        meter->mpItemR->hide();
        meter->mpLightXY[2]->hide();
        return;
    }

    if (daPy_py_c::checkNowWolf()) {
        // The stock HUD reuses these panes while Link transforms. Reload both
        // item layers when the human HUD returns, even if the selected item did
        // not change.
        s_zHudLastItem = dItemNo_NONE_e;
        return;
    }

    if (meter->mpTextXY[2] != nullptr) {
        meter->mpTextXY[2]->hide();
    }

    const u8 itemNo = dComIfGp_getSelectItem(kZItemSlot);
    J2DPane* itemParent = meter->mpScreen != nullptr ?
        meter->mpScreen->search(MULTI_CHAR('item_r_n')) : nullptr;
    if (itemNo == dItemNo_NONE_e || itemNo == 0) {
        if (itemParent != nullptr) {
            itemParent->hide();
        }
        meter->mpItemR->hide();
        meter->mpLightXY[2]->hide();
        return;
    }

    if (itemParent != nullptr) {
        itemParent->show();
    }
    meter->mpItemR->show();
    // TPHD's third assignment has no item halo. Midna's separate icon and
    // the first two item slots retain their own native lighting.
    meter->mpLightXY[2]->hide();
    change_z_hud_item_texture(meter, itemNo);
    layout_z_hud_item(meter, itemNo);
    update_z_hud_item_alpha(meter, s_zHudItemUsable);
}

void style_native_midna_backing(dMeter2Draw_c* meter) {
    if (use_mod_item_slot()) return;
    if (meter == nullptr || meter->mpScreen == nullptr || meter->mpButtonMidona == nullptr) return;
    auto* button = as_picture(meter->mpScreen->search(MULTI_CHAR('zbtn')));
    auto* parent = meter->mpButtonMidona->getPanePtr();
    auto* cap = as_picture(meter->mpScreen->search(MULTI_CHAR('hd_mcap')));
    int style = uses_dark_buttons(button_style()) ? 1 :
        button_style() == ButtonStyle::Transparent ? 2 : 0;
    if (style != 2 && (uses_xbox_prompts(button_layout()) || is_playstation_layout(button_layout())))
        style += 3;
    const auto* texture = resource_texture(s_blankShoulderResources[style]);
    if (button == nullptr || texture == nullptr) return;
    button->changeTexture(texture, 0);
    button->setTexCoord(button->getTexture(0), BIND15, MIRROR0, false);
    set_neutral_picture_colors(button);
    resize_pane_around_center(button, 64.0f, 64.0f);
    // Custom Midna bindings can fade the native Z prompt independently of
    // the portrait. Use it only as an anchor; the blank backing inherits
    // Midna's own visibility and alpha instead.
    button->setAlpha(0);
    constexpr float capSize = 64.0f;
    if (cap == nullptr) {
        cap = JKR_NEW J2DPicture(MULTI_CHAR('hd_mcap'),
            JGeometry::TBox2<f32>(0, 0, capSize, capSize), texture, nullptr);
        // Keep custom artwork out of Midna's native animated subtree.
        auto* hudParent = parent->getParentPane();
        if (hudParent == nullptr) { delete cap; return; }
        hudParent->insertChild(parent, cap);
        cap->setInfluencedAlpha(true, true);
    }
    cap->changeTexture(texture, 0);
    cap->setAlpha(parent->getAlpha());
    if (touch_controls_active() || !parent->isVisible()) cap->hide();
    else cap->show();
}

void align_native_midna_hud(dMeter2Draw_c* meter) {
    if (use_mod_item_slot()) return;
    if (meter == nullptr || meter->mpScreen == nullptr ||
        meter->mpButtonMidona == nullptr || meter->mpButtonXY[2] == nullptr) return;

    auto* midnaPane = meter->mpButtonMidona->getPanePtr();
    auto* portrait = first_picture_pane(midnaPane);
    auto* button = meter->mpScreen->search(MULTI_CHAR('zbtn'));
    if (portrait == nullptr || button == nullptr) return;

    // Keep native ownership, visibility, and bindings. Only center the portrait
    // over the native shoulder prompt in the replacement HUD artwork. Restore
    // the native pose first so repeated draws cannot accumulate an offset.
    constexpr float portraitScale = 0.70f;
    meter->mpButtonMidona->scale(g_drawHIO.mMidnaIconScale * portraitScale,
        g_drawHIO.mMidnaIconScale * portraitScale);
    meter->mpButtonMidona->paneTrans(g_drawHIO.mMidnaIconPosX, g_drawHIO.mMidnaIconPosY);
    const Vec face = meter->mpButtonMidona->getGlobalVtxCenter(portrait, false, 0);
    const Vec shoulder = meter->mpButtonXY[2]->getGlobalVtxCenter(button, false, 0);
    offset_diamond_group<J2DPane, 1>({meter->mpButtonMidona->getPanePtr()},
        shoulder.x - face.x, shoulder.y - face.y);
    if (auto* cap = meter->mpScreen->search(MULTI_CHAR('hd_mcap'))) {
        // Match the real R picture's world size, independent of Midna's scale
        // and despite the cap living under a different parent.
        float scaleX = 1.0f, scaleY = 1.0f;
        for (auto* pane = button; pane != nullptr; pane = pane->getParentPane()) {
            scaleX *= pane->getScaleX();
            scaleY *= pane->getScaleY();
        }
        for (auto* pane = cap->getParentPane(); pane != nullptr; pane = pane->getParentPane()) {
            scaleX /= std::max(0.01f, std::abs(pane->getScaleX()));
            scaleY /= std::max(0.01f, std::abs(pane->getScaleY()));
        }
        cap->resize(button->getWidth(), button->getHeight());
        cap->scale(scaleX, scaleY);
        cap->move(0.0f, 0.0f);
        const Vec capCenter = meter->mpButtonMidona->getGlobalVtxCenter(cap, false, 0);
        // The cap shares the R anchor exactly; lift only the portrait to leave
        // the cap's lower edge visible.
        offset_diamond_group<J2DPane, 1>({cap},
            shoulder.x - capCenter.x, shoulder.y - capCenter.y);
        offset_diamond_group<J2DPane, 1>({midnaPane}, 0.0f, -6.0f);
    }
}

void position_midna_hud(dMeter2Draw_c* meter, bool dualTop = false) {
    if (!use_mod_item_slot() && !dualTop) return;
    if (meter == nullptr || meter->mpScreen == nullptr) {
        return;
    }

    J2DPane* midnaPane = meter->mpScreen->search(MULTI_CHAR('midona_n'));
    if (midnaPane == nullptr) {
        return;
    }

    if (touch_controls_active() || z_item_menu_or_pause_context() || !midna_unlocked()) {
        set_pane_tree_alpha_visible(midnaPane, false, 0);
        return;
    }

    const bool fixedTphdBindings =
        controller_compatibility() == ControllerCompatibility::FixedTphd;
    const int configuredButton = fixedTphdBindings || dualTop ?
        PAD_NATIVE_BUTTON_INVALID : midna_native_button();
    // Follow mode means explicit Dusklight custom actions override the TPHD
    // defaults. An unassigned custom action therefore keeps Call Midna on L.
    const int nativeButton = configuredButton == PAD_NATIVE_BUTTON_INVALID ?
        kSdlLeftShoulderButton : configuredButton;

    const bool legacyFollowLayout = !dualTop && use_legacy_follow_dpad_layout();
    J2DPane* anchorPane = nullptr;
    f32 positionX = 8.0f;
    f32 positionY = -34.0f;
    constexpr f32 dpadVisualScale = 1.96f;
    f32 parentScale = dpadVisualScale;
    bool ignoreAnchorAlpha = false;

    if (nativeButton == kSdlLeftShoulderButton) {
        // Share the aspect-ratio-aware D-Pad anchor so resizing cannot move
        // Midna independently. Disable inherited alpha below so the D-Pad's
        // stock pulse/fade still cannot hide the fixed L prompt.
        anchorPane = meter->mpScreen->search(MULTI_CHAR('juji_n'));
        positionX = 8.0f;
        // TPHD leaves a compact but visible gap between the bottom of the
        // combined Midna/L badge and the map parchment.
        positionY = -30.0f;
        parentScale = dpadVisualScale;
        ignoreAnchorAlpha = true;
    } else if (nativeButton == kSdlRightShoulderButton &&
        meter->mpButtonXY[2] != nullptr)
    {
        // Parent to the native R pane to inherit its aspect-ratio transform.
        anchorPane = meter->mpButtonXY[2]->getPanePtr();
        positionX = 0.0f;
        positionY = -30.0f;
        parentScale = 0.45f;
    } else {
        anchorPane = meter->mpScreen->search(MULTI_CHAR('juji_n'));
        if (legacyFollowLayout) {
            // Place Midna on the direction owned by the live Dusklight action
            // instead of collapsing every non-Down assignment onto Up.
            switch (dpad_direction_for_native_button(nativeButton)) {
            case DpadDirection::Up:
                positionX = 8.0f;
                positionY = -21.0f;
                break;
            case DpadDirection::Down:
                positionX = 8.0f;
                positionY = 25.0f;
                break;
            case DpadDirection::Left:
                positionX = -19.0f;
                positionY = 2.0f;
                break;
            case DpadDirection::Right:
                positionX = 35.0f;
                positionY = 2.0f;
                break;
            default:
                positionX = 8.0f;
                positionY = -21.0f;
                break;
            }
            parentScale = 1.30f;
        } else {
            positionY = midna_uses_dpad_down() ? 25.0f : -34.0f;
        }
    }

    if (anchorPane == nullptr) {
        return;
    }

    if (!feature_enabled(Feature::DpadShortcuts) &&
        nativeButton != kSdlRightShoulderButton) {
        parentScale = std::max(0.01f, std::abs(anchorPane->getScaleY()));
        // The native ITEMS row occupies the space above MAP. Keep Midna
        // above both rows instead of using the compact TPHD stack offset.
        positionX = 8.0f;
        positionY = -65.0f;
    }

    if (midnaPane->getParentPane() != anchorPane) {
        anchorPane->appendChild(midnaPane);
    }
    set_pane_influenced_alpha_tree(midnaPane, !ignoreAnchorAlpha);

    // Counter the selected anchor's parent scaling so Midna retains a stable
    // visual size when HUD Size or the D-Pad scale changes.
    const f32 midnaVisualScale = legacyFollowLayout &&
        nativeButton != kSdlLeftShoulderButton &&
        nativeButton != kSdlRightShoulderButton ? 0.95f : 0.90f;
    const f32 scale = g_drawHIO.mMidnaIconScale *
        (midnaVisualScale / parentScale);
    midnaPane->scale(scale, scale);
    midnaPane->move(positionX, positionY);

    const u8 anchorAlpha = ignoreAnchorAlpha && meter->mpLifeParent != nullptr ?
        meter->mpLifeParent->getAlpha() : anchorPane->getAlpha();
    set_pane_tree_alpha_visible(midnaPane,
        anchorPane->isVisible() && anchorAlpha > 0,
        anchorAlpha);
}

void update_midna_shoulder_badge(dMeter2Draw_c* meter, bool dualTop = false) {
    if (!use_mod_item_slot() && !dualTop) return;
    if (meter == nullptr || meter->mpScreen == nullptr) {
        return;
    }

    constexpr u64 badgeTag = MULTI_CHAR('hd_mbtn');
    J2DPane* existingBadge = meter->mpScreen->search(badgeTag);
    if (touch_controls_active() || !midna_unlocked() || z_item_menu_or_pause_context() ||
        s_fileSelectScreenActive)
    {
        if (existingBadge != nullptr) {
            existingBadge->hide();
        }
        return;
    }

    const bool fixedTphdBindings =
        controller_compatibility() == ControllerCompatibility::FixedTphd;
    const int configuredButton = fixedTphdBindings || dualTop ?
        PAD_NATIVE_BUTTON_INVALID : midna_native_button();
    const int nativeButton = configuredButton == PAD_NATIVE_BUTTON_INVALID ?
        kSdlLeftShoulderButton : configuredButton;
    // R uses the archive-authored R picture in its native pane. The synthetic
    // shoulder badge is needed only for the new L presentation.
    ResTIMG const* texture = nativeButton == kSdlLeftShoulderButton ?
        styled_l_button_texture() : nullptr;
    J2DPane* midnaPane = meter->mpScreen->search(MULTI_CHAR('midona_n'));
    if (texture == nullptr || midnaPane == nullptr || !midnaPane->isVisible() ||
        midnaPane->getAlpha() == 0)
    {
        if (existingBadge != nullptr) {
            existingBadge->hide();
        }
        return;
    }

    auto* badge = as_picture(existingBadge);
    // In TPHD the L disc is the backing silhouette for Midna's portrait and
    // remains slightly larger than her visible mask. Keep its size independent
    // from Midna's pane so enlarging the portrait cannot bury the assignment.
    // This texture contains a wide rendered shoulder-button silhouette inside
    // its nominal pane; 35 local units yields a backing roughly as wide as the
    // map parchment instead of stretching into a full-width white bar.
    constexpr f32 badgeSize = 35.0f;
    constexpr f32 effectiveMidnaScale = 0.90f;
    const f32 localSize = badgeSize / effectiveMidnaScale;
    // Child coordinates must not include Midna's position in the D-pad pane:
    // getBounds() includes that translation and would apply it a second time.
    // Preserve the established badge alignment from the TPHD (8, -30) pose,
    // but express it relative to Midna's size so both move as one unit.
    const f32 localOffsetY = 26.0f / effectiveMidnaScale - 30.0f;
    const f32 centerX = midnaPane->getWidth() * 0.5f + 8.0f -
        (7.5f / effectiveMidnaScale);
    const f32 centerY = midnaPane->getHeight() * 0.5f;

    if (badge == nullptr) {
        badge = JKR_NEW J2DPicture(badgeTag,
            JGeometry::TBox2<f32>(
                centerX - localSize * 0.5f,
                centerY + localOffsetY - localSize * 0.5f,
                centerX + localSize * 0.5f,
                centerY + localOffsetY + localSize * 0.5f),
            texture, nullptr);
        if (badge == nullptr) {
            return;
        }

        // Make the cap Midna's first child. The stock Midna picture children
        // then draw afterward, placing her artwork above the overlapping cap.
        if (J2DPane* firstChild = midnaPane->getFirstChildPane()) {
            midnaPane->insertChild(firstChild, badge);
        } else {
            midnaPane->appendChild(badge);
        }
        badge->setInfluencedAlpha(true, true);
    } else {
        badge->changeTexture(texture, 0);
        badge->resize(localSize, localSize);
        badge->move(centerX - localSize * 0.5f,
            centerY + localOffsetY - localSize * 0.5f);
    }

    badge->setAlpha(255);
    badge->show();
}

bool z_item_menu_or_pause_context() {
    const u8 windowStatus = dMeter2Info_getWindowStatus();
    return windowStatus != 0 || dMeter2Info_getPauseStatus() != 0 || dComIfGp_isPauseFlag() ||
           dComIfGp_event_runCheck() || dMeter2Info_isShopTalkFlag() ||
           dMsgObject_isTalkNowCheck();
}

bool menu_overlay_hides_rupees() {
    // Unlike the Collection object's resource lifetime, these flags remain
    // asserted for the full pause menu and every nested Save dialog.
    return dMeter2Info_getWindowStatus() != 0 ||
        dMeter2Info_getPauseStatus() != 0 || dComIfGp_isPauseFlag();
}

bool midna_unlocked() {
    const daAlink_c* link = daAlink_getAlinkActorClass();
    return (link != nullptr && link->checkWolf()) || dComIfGs_getTransformStatus() != 0 ||
           dComIfGs_isEventBit(0x0520) || dComIfGs_isEventBit(0x0510) ||
           dComIfGs_isEventBit(0x0501) || dComIfGs_isEventBit(0x0640) ||
           dComIfGs_isEventBit(0x0504) || dComIfGs_isEventBit(0x0502);
}

bool bow_mix_item(u8 itemNo) {
    switch (itemNo) {
    case dItemNo_NORMAL_BOMB_e:
    case dItemNo_WATER_BOMB_e:
    case dItemNo_POKE_BOMB_e:
    case dItemNo_HAWK_EYE_e:
        return true;
    default:
        return false;
    }
}

u8 combine_select_item(u8 playItem, u8 mixSlot) {
    if (mixSlot == dItemNo_NONE_e) {
        return playItem;
    }

    u8 saveItem = dComIfGs_getItem(mixSlot, false);
    if (saveItem == dItemNo_BOW_e) {
        saveItem = playItem;
        playItem = dItemNo_BOW_e;
    } else if (saveItem == dItemNo_FISHING_ROD_1_e) {
        saveItem = playItem;
        playItem = dItemNo_FISHING_ROD_1_e;
    }

    if (playItem == dItemNo_BOW_e) {
        switch (saveItem) {
        case dItemNo_NORMAL_BOMB_e:
        case dItemNo_WATER_BOMB_e:
        case dItemNo_POKE_BOMB_e:
            return dItemNo_BOMB_ARROW_e;
        case dItemNo_HAWK_EYE_e:
            return dItemNo_HAWK_ARROW_e;
        default:
            break;
        }
    } else if (playItem == dItemNo_FISHING_ROD_1_e) {
        switch (saveItem) {
        case dItemNo_BEE_CHILD_e:
            return dItemNo_BEE_ROD_e;
        case dItemNo_WORM_e:
            return dItemNo_WORM_ROD_e;
        case dItemNo_ZORAS_JEWEL_e:
            return dItemNo_JEWEL_ROD_e;
        default:
            break;
        }
    }

    return playItem;
}

u8 resolved_select_item(int index) {
    const u8 slot = dComIfGs_getSelectItemIndex(index);
    if (slot == dItemNo_NONE_e) {
        return dItemNo_NONE_e;
    }

    return combine_select_item(dComIfGs_getItem(slot, false), dComIfGs_getMixItemIndex(index));
}

void sync_play_select_item(int index) {
    if (index != kZItemSlot) {
        return;
    }

    g_dComIfG_gameInfo.play.setSelectItem(index, resolved_select_item(index));
}

void refresh_ring_z_assignment_texture(dMenu_Ring_c* ring) {
    if (ring == nullptr || ring->field_0x674[kZItemSlot] == 0) {
        return;
    }

    // Native setJumpItem() passes field_0x6b4[2] directly to setSelectItem().
    // That field is an inventory slot index, unlike the item ID supplied for
    // X/Y, so the third-slot flight animation can display an unrelated item.
    // Reload only the active Z/R animation with the resolved item ID.
    const u8 item = resolved_select_item(kZItemSlot);
    if (item != dItemNo_NONE_e && item != 0) {
        ring->setSelectItem(kZItemSlot, item);
    }
}

int find_select_button(daAlink_c* link, int itemNo) {
    if (link == nullptr) {
        return kSelectItemNotFound;
    }

    for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
        if (link->checkGroupItem(itemNo, resolved_select_item(i))) {
            return i;
        }
    }
    return kSelectItemNotFound;
}

bool item_needs_z_valid_button(int itemNo) {
    // Native checkItemSetButton uses 2 for "not assigned", not a third slot.
    // Link's execute checks this after drawing the sword and extinguishes a
    // hanging lantern if it appears unassigned. Let the existing R-slot hook
    // report a valid native button; do not force the lantern's light flags.
    return itemNo == dItemNo_HVY_BOOTS_e || itemNo == dItemNo_SPINNER_e ||
        itemNo == dItemNo_KANTERA_e;
}

bool z_heavy_boots_selected(daAlink_c* link) {
    return link != nullptr &&
           link->checkGroupItem(dItemNo_HVY_BOOTS_e, resolved_select_item(kZItemSlot));
}

bool z_heavy_boots_held(daAlink_c* link) {
    return link != nullptr && (link->mItemButton & daAlink_c::BTN_Z) != 0;
}

bool z_heavy_boots_input_locked(daAlink_c* link) {
    return s_zHeavyBootsGuardLink == link && s_zHeavyBootsWaitRelease;
}

bool z_heavy_boots_forced_off_context(daAlink_c* link) {
    if (link == nullptr) {
        return true;
    }

    if (link->checkWolf() || link->checkEventRun() || link->checkDeadHP() ||
        link->checkCanoeRide() || link->checkHorseRide() || link->checkBoardRide() ||
        link->checkSpinnerRide())
    {
        return true;
    }

    switch (link->mProcID) {
    case daAlink_c::PROC_DIVE_JUMP:
    case daAlink_c::PROC_SMALL_JUMP:
    case daAlink_c::PROC_CANOE_RIDE:
    case daAlink_c::PROC_CANOE_JUMP_RIDE:
    case daAlink_c::PROC_CANOE_GETOFF:
    case daAlink_c::PROC_HORSE_RIDE:
    case daAlink_c::PROC_HORSE_GETOFF:
    case daAlink_c::PROC_BOARD_RIDE:
    case daAlink_c::PROC_SPINNER_READY:
        return true;
    default:
        return false;
    }
}

void clear_z_heavy_boots_input_lock() {
    s_zHeavyBootsGuardLink = nullptr;
    s_zHeavyBootsManualToggleOff = false;
    s_zHeavyBootsWaitRelease = false;
    s_zHeavyBootsGuardFrames = 0;
}

void lock_z_heavy_boots_input(daAlink_c* link, bool manualToggleOff) {
    s_zHeavyBootsGuardLink = link;
    s_zHeavyBootsManualToggleOff = manualToggleOff;
    s_zHeavyBootsWaitRelease = true;
    s_zHeavyBootsGuardFrames = manualToggleOff ? 24 : 0;
}

void tick_z_heavy_boots_guard(daAlink_c* link) {
    if (s_zHeavyBootsGuardLink == nullptr) {
        s_zHeavyBootsWaitRelease = false;
        s_zHeavyBootsGuardFrames = 0;
        return;
    }

    if (s_zHeavyBootsGuardLink != link || !s_zHeavyBootsWaitRelease) {
        return;
    }

    if (s_zHeavyBootsManualToggleOff) {
        if (s_zHeavyBootsGuardFrames != 0) {
            --s_zHeavyBootsGuardFrames;
        } else {
            clear_z_heavy_boots_input_lock();
        }
        return;
    }

    if (!z_heavy_boots_held(link)) {
        clear_z_heavy_boots_input_lock();
    }
}

u8 cursor_for_slot(dMenu_Ring_c* ring, u8 slot) {
    return slot == dItemNo_NONE_e ? dItemNo_NONE_e : ring->getCursorPos(slot);
}

void sync_ring_fields(dMenu_Ring_c* ring) {
    ring->mXButtonSlot = cursor_for_slot(ring, dComIfGs_getSelectItemIndex(SELECT_ITEM_X));
    ring->mYButtonSlot = cursor_for_slot(ring, dComIfGs_getSelectItemIndex(SELECT_ITEM_Y));
    ring->field_0x6ac = cursor_for_slot(ring, dComIfGs_getSelectItemIndex(kZItemSlot));
    for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
        ring->field_0x6b4[i] = dComIfGs_getSelectItemIndex(i);
        ring->field_0x6b8[i] = dComIfGs_getMixItemIndex(i);
    }
}

void store_select_slots(const std::array<u8, kExtendedSelectItemCount>& slots,
    const std::array<u8, kExtendedSelectItemCount>& mixes) {
    for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
        dComIfGs_setMixItemIndex(i, mixes[i]);
        dComIfGs_setSelectItemIndex(i, slots[i]);
        sync_play_select_item(i);
    }
}

bool z_mix_item_on(dMenu_Ring_c* ring) {
    if (ring == nullptr || ring->mPlayerIsWolf ||
        dComIfGs_getItem(ring->mItemSlots[ring->mCurrentSlot], false) == dItemNo_NONE_e)
    {
        return false;
    }

    if (!bow_mix_item(dComIfGs_getItem(ring->mItemSlots[ring->mCurrentSlot], false))) {
        return false;
    }

    return (dComIfGs_getSelectItemIndex(kZItemSlot) == SLOT_4 &&
               dComIfGs_getMixItemIndex(kZItemSlot) == dItemNo_NONE_e) ||
           dComIfGs_getMixItemIndex(kZItemSlot) == SLOT_4;
}

bool z_mix_item_off(dMenu_Ring_c* ring) {
    return ring != nullptr && !ring->mPlayerIsWolf &&
           dComIfGs_getItem(ring->mItemSlots[ring->mCurrentSlot], false) != dItemNo_NONE_e &&
           dComIfGs_getMixItemIndex(kZItemSlot) == SLOT_4 &&
           ring->mItemSlots[ring->mCurrentSlot] == dComIfGs_getSelectItemIndex(kZItemSlot);
}

bool set_z_mix_item(dMenu_Ring_c* ring) {
    if (!z_mix_item_on(ring) && !z_mix_item_off(ring)) {
        return false;
    }

    for (int i = 0; i < MAX_SELECT_ITEM; ++i) {
        ring->setSelectItemForce(i);
    }

    std::array<u8, kExtendedSelectItemCount> slots = {
        dComIfGs_getSelectItemIndex(SELECT_ITEM_X),
        dComIfGs_getSelectItemIndex(SELECT_ITEM_Y),
        dComIfGs_getSelectItemIndex(kZItemSlot),
    };
    std::array<u8, kExtendedSelectItemCount> mixes = {
        dComIfGs_getMixItemIndex(SELECT_ITEM_X),
        dComIfGs_getMixItemIndex(SELECT_ITEM_Y),
        dComIfGs_getMixItemIndex(kZItemSlot),
    };

    if (z_mix_item_off(ring)) {
        Z2GetAudioMgr()->seStart(Z2SE_SY_ITEM_COMBINE_OFF, nullptr, 0, 0, 1.0f, 1.0f,
            -1.0f, -1.0f, 0);
        slots[kZItemSlot] = SLOT_4;
        mixes[kZItemSlot] = dItemNo_NONE_e;
        ring->field_0x6cb = dComIfGs_getSelectItemIndex(kZItemSlot);
        ring->field_0x6cd = kZItemSlot;
    } else {
        Z2GetAudioMgr()->seStart(Z2SE_SY_ITEM_COMBINE_ON, nullptr, 0, 0, 1.0f, 1.0f,
            -1.0f, -1.0f, 0);
        slots[kZItemSlot] = ring->mItemSlots[ring->mCurrentSlot];
        mixes[kZItemSlot] = SLOT_4;
        ring->field_0x6cd = dItemNo_NONE_e;

        for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
            if (i == kZItemSlot) {
                continue;
            }
            if (slots[i] == slots[kZItemSlot]) {
                slots[i] = dItemNo_NONE_e;
                mixes[i] = dItemNo_NONE_e;
            }
        }
    }

    store_select_slots(slots, mixes);
    sync_ring_fields(ring);
    ring->field_0x6ac = cursor_for_slot(ring, slots[kZItemSlot]);
    ring->field_0x6b3 = kZItemSlot;
    ring->field_0x674[kZItemSlot] = 1;
    ring->setJumpItem(false);
    refresh_ring_z_assignment_texture(ring);
    return true;
}

void assign_current_item(dMenu_Ring_c* ring, u8 targetSlot) {
    const u8 selectedSlot = ring->mItemSlots[ring->mCurrentSlot];
    std::array<u8, kExtendedSelectItemCount> slots = {
        dComIfGs_getSelectItemIndex(SELECT_ITEM_X),
        dComIfGs_getSelectItemIndex(SELECT_ITEM_Y),
        dComIfGs_getSelectItemIndex(kZItemSlot),
    };
    std::array<u8, kExtendedSelectItemCount> mixes = {
        dComIfGs_getMixItemIndex(SELECT_ITEM_X),
        dComIfGs_getMixItemIndex(SELECT_ITEM_Y),
        dComIfGs_getMixItemIndex(kZItemSlot),
    };

    u8 sourceSlot = dItemNo_NONE_e;
    bool selectedWasMixItem = false;
    for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
        if (i == targetSlot) {
            continue;
        }
        if (slots[i] == selectedSlot) {
            sourceSlot = i;
            break;
        }
        if (mixes[i] == selectedSlot) {
            sourceSlot = i;
            selectedWasMixItem = true;
            break;
        }
    }

    const u8 oldTargetSlot = slots[targetSlot];
    const u8 oldTargetMix = mixes[targetSlot];
    const bool targetAlreadyHeldSelected = oldTargetSlot == selectedSlot;

    slots[targetSlot] = selectedSlot;
    mixes[targetSlot] = dItemNo_NONE_e;

    if (sourceSlot != dItemNo_NONE_e) {
        if (targetAlreadyHeldSelected) {
            if (selectedWasMixItem) {
                mixes[sourceSlot] = dItemNo_NONE_e;
            } else {
                slots[sourceSlot] = dItemNo_NONE_e;
                mixes[sourceSlot] = dItemNo_NONE_e;
            }
        } else {
            slots[sourceSlot] = oldTargetSlot;
            mixes[sourceSlot] = oldTargetSlot == dItemNo_NONE_e ? dItemNo_NONE_e : oldTargetMix;
        }
    }

    for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
        if (i == targetSlot || i == sourceSlot) {
            continue;
        }
        if (slots[i] == selectedSlot) {
            slots[i] = dItemNo_NONE_e;
            mixes[i] = dItemNo_NONE_e;
        } else if (mixes[i] == selectedSlot) {
            mixes[i] = dItemNo_NONE_e;
        }
    }

    store_select_slots(slots, mixes);
    sync_ring_fields(ring);
    ring->field_0x6b3 = targetSlot;
    ring->field_0x674[targetSlot] = 1;
    ring->setJumpItem(true);
    refresh_ring_z_assignment_texture(ring);
}

bool item_assign_allowed(dMenu_Ring_c* ring) {
    if (ring == nullptr) {
        return false;
    }

    const u8 item = dComIfGs_getItem(ring->mItemSlots[ring->mCurrentSlot], false);
    return ring->mStatus == dMenu_Ring_c::STATUS_WAIT &&
           ring->mOldStatus != dMenu_Ring_c::STATUS_EXPLAIN_FORCE &&
           ring->mOldStatus != dMenu_Ring_c::STATUS_EXPLAIN &&
           ring->mpItemExplain->getStatus() == 0 &&
           !ring->mPlayerIsWolf &&
           item != dItemNo_NONE_e;
}

u8 vanilla_assign_target() {
    if (mDoCPd_c::getTrigX(PAD_1)) {
        return SELECT_ITEM_X;
    }
    if (mDoCPd_c::getTrigY(PAD_1)) {
        return SELECT_ITEM_Y;
    }
    return dItemNo_NONE_e;
}

void capture_vanilla_assign(dMenu_Ring_c* ring) {
    s_pendingAssign = {};
    const u8 targetSlot = vanilla_assign_target();
    if (!item_assign_allowed(ring) || targetSlot == dItemNo_NONE_e) {
        return;
    }

    s_pendingAssign = {
        .ring = ring,
        .targetSlot = targetSlot,
        .selectedSlot = ring->mItemSlots[ring->mCurrentSlot],
        .oldTargetSlot = dComIfGs_getSelectItemIndex(targetSlot),
        .oldTargetMix = dComIfGs_getMixItemIndex(targetSlot),
        .active = true,
    };
}

void rotate_pending_duplicate(dMenu_Ring_c* ring) {
    if (!s_pendingAssign.active || s_pendingAssign.ring != ring) {
        s_pendingAssign = {};
        return;
    }

    std::array<u8, kExtendedSelectItemCount> slots = {
        ring->field_0x6b4[SELECT_ITEM_X],
        ring->field_0x6b4[SELECT_ITEM_Y],
        dComIfGs_getSelectItemIndex(kZItemSlot),
    };
    std::array<u8, kExtendedSelectItemCount> mixes = {
        ring->field_0x6b8[SELECT_ITEM_X],
        ring->field_0x6b8[SELECT_ITEM_Y],
        dComIfGs_getMixItemIndex(kZItemSlot),
    };

    const u8 targetSlot = s_pendingAssign.targetSlot;
    const u8 selectedSlot = s_pendingAssign.selectedSlot;
    u8 sourceSlot = dItemNo_NONE_e;
    bool selectedWasMixItem = false;
    for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
        if (i == targetSlot) {
            continue;
        }
        if (slots[i] == selectedSlot) {
            sourceSlot = i;
            break;
        }
        if (mixes[i] == selectedSlot) {
            sourceSlot = i;
            selectedWasMixItem = true;
            break;
        }
    }

    if (sourceSlot != dItemNo_NONE_e) {
        if (s_pendingAssign.oldTargetSlot == selectedSlot) {
            if (selectedWasMixItem) {
                mixes[sourceSlot] = dItemNo_NONE_e;
            } else {
                slots[sourceSlot] = dItemNo_NONE_e;
                mixes[sourceSlot] = dItemNo_NONE_e;
            }
        } else {
            slots[sourceSlot] = s_pendingAssign.oldTargetSlot;
            mixes[sourceSlot] =
                s_pendingAssign.oldTargetSlot == dItemNo_NONE_e ? dItemNo_NONE_e :
                                                                  s_pendingAssign.oldTargetMix;
        }
    }

    for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
        if (i == targetSlot || i == sourceSlot) {
            continue;
        }
        if (slots[i] == selectedSlot) {
            slots[i] = dItemNo_NONE_e;
            mixes[i] = dItemNo_NONE_e;
        } else if (mixes[i] == selectedSlot) {
            mixes[i] = dItemNo_NONE_e;
        }
    }

    store_select_slots(slots, mixes);
    sync_ring_fields(ring);
    ring->field_0x674[targetSlot] = 1;
    if (sourceSlot != dItemNo_NONE_e) {
        ring->field_0x674[sourceSlot] = 1;
    }
    refresh_ring_z_assignment_texture(ring);
    s_pendingAssign = {};
}

// Native item lookup uses 2 as its "not assigned" sentinel. During the
// bait eligibility check only, 3 is a virtual read-only alias for the Z slot.
bool s_baitLookupScope = false;
constexpr int kBaitRodAlias = 3;
struct ThirdSlotTalk {
    dEvt_order_c* order = nullptr;
    daAlink_c* player = nullptr;
    fopAc_ac_c* target = nullptr;
    u8 item = dItemNo_NONE_e;
};
ThirdSlotTalk s_thirdSlotTalk;

#include "third_slot_cutscene.inc"

HookAction before_get_select_item(ModContext*, void* args, void* retval, void*) {
    const int index = mods::arg<int>(args, 0);
    if (s_baitLookupScope && index == kBaitRodAlias) {
        *static_cast<u8*>(retval) = resolved_select_item(kZItemSlot);
        return HOOK_SKIP_ORIGINAL;
    }
    if (index != kZItemSlot) {
        return HOOK_CONTINUE;
    }

    *static_cast<u8*>(retval) = resolved_select_item(index);
    return HOOK_SKIP_ORIGINAL;
}

void after_set_select_item(ModContext*, void* args, void*, void*) {
    sync_play_select_item(mods::arg<int>(args, 0));
}

void update_dpad_shortcuts(interface_of_controller_pad& pad, bool gameplayShortcuts) {
    const bool fixedMapAvailable = use_tphd_dpad_map_bindings() && gameplayShortcuts;
    const auto mapControls = active_map_masks();
    const u32 mapMask = mapControls.map;
    const u32 minimapMask = mapControls.minimap;
    const u32 originalPressed = pad.mPressedButtonFlags;
    const bool combinedMapAndMinimap = mapControls.combined;
    const bool touchItemsTriggered = s_touchInput.items_triggered() &&
        (originalPressed & PAD_BUTTON_UP) != 0;
    s_combinedMapMinimapTrig = fixedMapAvailable &&
        combinedMapAndMinimap && (originalPressed & mapMask) != 0 &&
        !(touchItemsTriggered && (mapMask & PAD_BUTTON_UP) != 0);
    s_fixedOpenMapTrig = fixedMapAvailable && !combinedMapAndMinimap &&
        (originalPressed & mapMask) != 0 &&
        !(touchItemsTriggered && (mapMask & PAD_BUTTON_UP) != 0);
    s_fixedToggleMinimapTrig = fixedMapAvailable && !combinedMapAndMinimap &&
        (originalPressed & minimapMask) != 0 &&
        !(touchItemsTriggered && (minimapMask & PAD_BUTTON_UP) != 0);

    // The fixed TPHD actions above consume these directions during gameplay.
    // Remove the original GameCube directions so Up cannot also open the item
    // ring and Left/Right cannot leak into unrelated native handling.
    // Preserve native behavior if Dusklight's virtual-action API is ever
    // unavailable instead of leaving the physical directions inert.
    if (fixedMapAvailable) {
        u32 consumedMapMask = mapMask | minimapMask;
        if (s_touchInput.items_held()) {
            consumedMapMask &= ~PAD_BUTTON_UP;
        }
        pad.mButtonFlags &= ~consumedMapMask;
        pad.mPressedButtonFlags &= ~consumedMapMask;
    }
}

void after_pad_read(ModContext*, void*, void*, void*) {
    if (s_dualScreenHost.owns_item_slots()) {
        update_input_gate();
        const bool held = physical_button_held(kSdlLeftShoulderButton);
        s_fixedMidnaTrig = held && !s_fixedMidnaHeld && !s_inputGate.blocked();
        s_fixedMidnaHeld = held;
        auto& pad = mDoCPd_c::getCpadInfo(PAD_1);
        update_dpad_shortcuts(pad, s_dualScreenHost.active() && gameplay_shortcuts_active(
            daAlink_getAlinkActorClass() != nullptr, s_fileSelectScreenActive,
            z_item_menu_or_pause_context(), s_inputGate.blocked()));
        if (!s_dualScreenHost.active() || s_inputGate.blocked()) return;
        const u32 shoulders = game_button_mask_for_native(kSdlLeftShoulderButton) |
            game_button_mask_for_native(kSdlRightShoulderButton);
        pad.mButtonFlags &= ~shoulders;
        pad.mPressedButtonFlags &= ~shoulders;
        // A profile can map shoulders and triggers to the same logical input.
        const auto restoreTrigger = [&](u32 mask, int axis, bool& previous,
            f32& analog, u8& holdLock, u8& trigLock) {
            if ((shoulders & mask) == 0) return;
            const bool down = physical_axis_held(axis);
            const bool triggered = down && !previous;
            previous = down;
            analog = down ? 1.0f : 0.0f;
            holdLock = down;
            trigLock = triggered;
            if (down) pad.mButtonFlags |= mask;
            if (triggered) pad.mPressedButtonFlags |= mask;
        };
        restoreTrigger(PAD_TRIGGER_L, kSdlLeftTriggerAxis, s_fixedZlHeld,
            pad.mTriggerLeft, pad.mHoldLockL, pad.mTrigLockL);
        restoreTrigger(PAD_TRIGGER_R, kSdlRightTriggerAxis, s_fixedZrHeld,
            pad.mTriggerRight, pad.mHoldLockR, pad.mTrigLockR);
        return;
    }
    update_input_gate();
    auto& pad = mDoCPd_c::getCpadInfo(PAD_1);
    // Observe accepted virtual L before Fixed bindings rebuild logical L
    // from physical ZL. A physical shoulder alone cannot create a touch edge.
    s_mapTouchPortals.observe(s_touchInput.l_held(),
        (pad.mButtonFlags & PAD_TRIGGER_L) != 0,
        !s_inputGate.blocked() && dMeter2Info_getWindowStatus() == 4);
    if (s_inputGate.blocked()) {
        s_fixedMidnaHeld = s_fixedMidnaTrig = false;
        s_rightShoulderHeld = s_rightShoulderTrig = false;
        s_fixedZlHeld = s_fixedZlTrig = false;
        s_fixedZrHeld = s_fixedZrTrig = false;
        s_fixedOpenMapTrig = s_fixedToggleMinimapTrig = false;
        s_combinedMapMinimapTrig = false;
        s_touchMidnaTrig = false;
        return;
    }
    const bool fixedTphdBindings =
        controller_compatibility() == ControllerCompatibility::FixedTphd;

    const bool gameplayShortcuts = gameplay_shortcuts_active(
        daAlink_getAlinkActorClass() != nullptr, s_fileSelectScreenActive,
        z_item_menu_or_pause_context(), s_inputGate.blocked());
    const bool fixedMidnaAvailable = use_tphd_midna_binding() && gameplayShortcuts;
    // Touch controls retain Dusklight's native GameCube semantics. Z calls
    // Midna, while L remains available to its Hold/Switch/Hybrid targeting
    // implementation.
    if (gameplayShortcuts) {
        s_touchMidnaTrig = s_touchInput.z_triggered();
    } else {
        s_touchMidnaTrig = false;
    }

    // Capture the translated trigger bits before suppressing their GameCube
    // behavior. Dusklight's touch-controls pass clears virtual action binds
    // later in this frame, so the map hook consumes these canonical triggers
    // directly instead of racing that synchronization.
    update_dpad_shortcuts(pad, gameplayShortcuts);

    if (!use_mod_item_slot()) return;

    const bool leftShoulderHeld = fixedMidnaAvailable &&
        physical_button_held(kSdlLeftShoulderButton);
    s_fixedMidnaTrig = leftShoulderHeld && !s_fixedMidnaHeld;
    s_fixedMidnaHeld = leftShoulderHeld;

    // Fixed mode owns physical L outright during gameplay. Remove whatever
    // logical button the active profile assigned to that shoulder before the
    // TPHD ZL/ZR reconstruction below restores the two physical triggers.
    if (fixedMidnaAvailable) {
        u32 fixedMidnaMask =
            game_button_mask_for_native(kSdlLeftShoulderButton);
        if (!feature_enabled(Feature::DpadShortcuts))
            fixedMidnaMask &= ~(PAD_BUTTON_UP | PAD_BUTTON_DOWN | PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT);
        pad.mButtonFlags &= ~fixedMidnaMask;
        pad.mPressedButtonFlags &= ~fixedMidnaMask;
    }

    // Read R/R1 as a physical shoulder button rather than copying all logical
    // GameCube R input into the item slot. This keeps the shoulder item and
    // the ZR trigger distinct even when a profile maps both through related
    // GameCube shoulder controls.
    const bool physicalRightShoulderHeld =
        physical_button_held(kSdlRightShoulderButton);
    const bool rightShoulderHeld =
        physicalRightShoulderHeld && !midna_uses_right_shoulder();
    s_rightShoulderTrig = rightShoulderHeld && !s_rightShoulderHeld;
    s_rightShoulderHeld = rightShoulderHeld;

    const bool physicalZlAxisHeld = physical_axis_held(kSdlLeftTriggerAxis);
    const bool physicalZlHeld = fixedTphdBindings && physicalZlAxisHeld;
    s_fixedZlTrig = physicalZlHeld && !s_fixedZlHeld;
    s_fixedZlHeld = physicalZlHeld;

    const bool physicalZrHeld = physical_axis_held(kSdlRightTriggerAxis);
    s_fixedZrTrig = physicalZrHeld && !s_fixedZrHeld;
    s_fixedZrHeld = physicalZrHeld;

    // Fixed mode reconstructs logical L and R from the two physical trigger
    // axes. The shoulder buttons can therefore never masquerade as ZL/ZR,
    // regardless of the active Dusklight controller profile.
    if (fixedTphdBindings) {
        pad.mButtonFlags &= ~(PAD_TRIGGER_L | PAD_TRIGGER_R);
        pad.mPressedButtonFlags &= ~(PAD_TRIGGER_L | PAD_TRIGGER_R);
        pad.mTriggerLeft = 0.0f;
        pad.mTriggerRight = 0.0f;
        pad.mHoldLockL = false;
        pad.mTrigLockL = false;
        pad.mHoldLockR = false;
        pad.mTrigLockR = false;

        if (physicalZlHeld) {
            pad.mButtonFlags |= PAD_TRIGGER_L;
            pad.mTriggerLeft = 1.0f;
            pad.mHoldLockL = true;
            if (s_fixedZlTrig) {
                pad.mPressedButtonFlags |= PAD_TRIGGER_L;
                pad.mTrigLockL = true;
            }
        }
        if (physicalZrHeld) {
            pad.mButtonFlags |= PAD_TRIGGER_R;
            pad.mTriggerRight = 1.0f;
            pad.mHoldLockR = true;
            if (s_fixedZrTrig) {
                pad.mPressedButtonFlags |= PAD_TRIGGER_R;
                pad.mTrigLockR = true;
            }
        }

    }

    // In Follow mode physical R is reserved either for the mod's third-item
    // shortcut or for an explicit Call Midna assignment. Remove any logical
    // GameCube R translated from that same shoulder in both cases. A true ZR
    // trigger remains logical R and is still available to combo actions.
    if (!fixedTphdBindings && physicalRightShoulderHeld) {
        pad.mButtonFlags &= ~PAD_TRIGGER_R;
        pad.mPressedButtonFlags &= ~PAD_TRIGGER_R;
        pad.mTriggerRight = 0.0f;
        pad.mHoldLockR = false;
        pad.mTrigLockR = false;
    }

    // Restore logical R from the physical trigger after shoulder suppression.
    // Preserve both held and pressed state for aiming and combo actions.
    if (!fixedTphdBindings && physicalZrHeld) {
        pad.mButtonFlags |= PAD_TRIGGER_R;
        pad.mTriggerRight = 1.0f;
        pad.mHoldLockR = true;
        if (s_fixedZrTrig) {
            pad.mPressedButtonFlags |= PAD_TRIGGER_R;
            pad.mTrigLockR = true;
        }
    }

    // Dusklight's touch Z is its native Midna button. Keep that virtual input
    // out of the mod's third-item path; a simultaneously held physical right
    // shoulder continues to provide the configured GameCube Z assignment.
    if (s_touchInput.z_held() && !physicalRightShoulderHeld) {
        pad.mButtonFlags &= ~PAD_TRIGGER_Z;
        pad.mPressedButtonFlags &= ~PAD_TRIGGER_Z;
    }

}

HookAction before_meter_map_ctrl_show(ModContext*, void* args, void*, void*) {
    auto* map = mods::arg<dMeterMap_c*>(args, 0);
    if (map == nullptr || !use_tphd_dpad_map_bindings())
    {
        return HOOK_CONTINUE;
    }

    // Dusklight has already sampled custom actions before this hook runs. If
    // Follow mode assigned Midna to a D-Pad direction, consume the original
    // map controller for that trigger frame so the same physical press cannot
    // also fall through to the GameCube map key handler.
    const bool followMidnaDpadTrigger =
        controller_compatibility() == ControllerCompatibility::FollowDusklight &&
        follow_dpad_layout().midna != DpadDirection::None &&
        midna_action_triggered();

    const bool openMap = s_fixedOpenMapTrig;
    const bool toggleMinimap = s_fixedToggleMinimapTrig;
    const bool combinedMapMinimap = s_combinedMapMinimapTrig;
    s_fixedOpenMapTrig = false;
    s_fixedToggleMinimapTrig = false;
    s_combinedMapMinimapTrig = false;

    const u8 mapStatus = dMeter2Info_getMapStatus();
    const bool idleMapState = mapStatus == 0 || mapStatus == 1;
    const bool resolvedOpenMap = openMap || (combinedMapMinimap && mapStatus == 1);
    const bool resolvedToggleMinimap = toggleMinimap ||
        (combinedMapMinimap && mapStatus == 0);
    if (resolvedOpenMap && !map->isEventRunCheck() && idleMapState &&
        !dMeter2Info_isSub2DStatus(1) &&
        (dMeterMap_c::isFmapScreen() || dMeterMap_c::isDmapScreen()))
    {
        dMeter2Info_setMapStatus(2);
        dMeter2Info_setMapKeyDirection(0x400);
        Z2GetAudioMgr()->seStart(Z2SE_SY_MAP_OPEN_S, nullptr, 0, 0,
            1.0f, 1.0f, -1.0f, -1.0f, 0);
        dMeter2Info_set2DVibration();
    } else if (resolvedToggleMinimap && !map->isEventRunCheck() && idleMapState &&
        dMeterMap_c::isEnableDispMapAndMapDispSizeTypeNo())
    {
        if (map->isDispPosInsideFlg()) {
            map->setDispPosOutsideFlg_SE_On();
            Z2GetAudioMgr()->seStart(Z2SE_SY_MAP_CLOSE_S, nullptr, 0, 0,
                1.0f, 1.0f, -1.0f, -1.0f, 0);
            dMeter2Info_setMapStatus(0);
        } else {
            map->setDispPosInsideFlg_SE_On();
            Z2GetAudioMgr()->seStart(Z2SE_SY_MAP_OPEN_S, nullptr, 0, 0,
                1.0f, 1.0f, -1.0f, -1.0f, 0);
            dMeter2Info_set2DVibration();
            dMeter2Info_setMapStatus(1);
        }
    }

    // Skip native dispatch for consumed inputs; otherwise a custom Open Map
    // binding can also fire when this hook handles the minimap shortcut.
    bool releasedNativeMap = false;
    if (s_getActionBindButton != nullptr && s_getActionBindTrig != nullptr &&
        dMeter2Info_getPauseStatus() == 0) {
        const auto released = active_map_masks().released;
        for (auto action : {DusklightActionBind::OpenMapScreen, DusklightActionBind::ToggleMinimap}) {
            const auto boundDirection = game_button_for_dpad_direction(
                dpad_direction_for_native_button(s_getActionBindButton(action, PAD_1)));
            releasedNativeMap |= (boundDirection & released) != 0 &&
                s_getActionBindTrig(action, PAD_1);
        }
    }
    return (openMap || toggleMinimap || combinedMapMinimap ||
        followMidnaDpadTrigger || releasedNativeMap) ?
        HOOK_SKIP_ORIGINAL : HOOK_CONTINUE;
}

void after_set_stick_data(ModContext*, void* args, void*, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    if (link == nullptr || s_inputGate.blocked() || z_item_menu_or_pause_context()) {
        return;
    }

    // Physical R is normally the mod's injected third-item shortcut. An
    // explicit Follow-Dusklight Midna-on-R assignment reserves that shoulder
    // for Midna for the full hold, not only its trigger frame.
    if (midna_uses_right_shoulder() &&
        physical_button_held(kSdlRightShoulderButton))
    {
        link->mItemTrigger &= ~daAlink_c::BTN_Z;
        link->mItemButton &= ~daAlink_c::BTN_Z;
        return;
    }

    // A dedicated Dusklight Call Midna binding takes precedence only when it
    // shares GameCube Z with the third item. Other Midna bindings must not
    // disturb the independently mapped item input.
    if (midna_action_triggered() &&
        (midna_game_button_mask() & PAD_TRIGGER_Z) != 0)
    {
        link->mItemTrigger &= ~daAlink_c::BTN_Z;
        link->mItemButton &= ~daAlink_c::BTN_Z;
        return;
    }

    if (s_rightShoulderTrig) {
        link->mItemTrigger |= daAlink_c::BTN_Z;
    }
    if (s_rightShoulderHeld) {
        link->mItemButton |= daAlink_c::BTN_Z;
    }
}

void after_collect_create(ModContext*, void* args, void*, void*) {
    s_activeCollectMenu = mods::arg<dMenu_Collect2D_c*>(args, 0);
    s_collectTitleFrame = nullptr;
    s_collectSaveFrame = nullptr;
    s_collectOptionsFrame = nullptr;
    s_collectTopRule = nullptr;
    s_collectBottomRule = nullptr;
    s_collectTopRuleInner = nullptr;
    s_collectBottomRuleInner = nullptr;
    s_collectTitleLabel = nullptr;
    s_collectLayoutReady = false;
    apply_collect_menu_button_layout(s_activeCollectMenu);
    create_collection_screen(s_activeCollectMenu);
    if (s_collectionScreen.root != nullptr) {
        apply_collection_screen(s_activeCollectMenu);
        return;
    }
    // The native desktop widescreen pass can still rewrite the title
    // container once immediately after creation. Keep the replacement hidden
    // until before_collect_draw has anchored its final rendered bounds, so the
    // title never flashes at the authored GameCube position for one frame.
    if (s_collectTitleFrame != nullptr) {
        s_collectTitleFrame->hide();
    }
    if (s_collectTitleLabel != nullptr) {
        s_collectTitleLabel->hide();
    }
}

void ensure_letters_overlay(dMenu_Letter_c* menu);

void after_letter_create(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Letter_c*>(args, 0);
    if (menu != nullptr) {
        apply_collection_submenu_button_layout(menu->mpIconScreen,
            menu->mpArchive, menu->mpString);
        ensure_letters_overlay(menu);
    }
}

void fit_fish_artwork(J2DPane* pane, f32 x, f32 y, f32 width, f32 height) {
    auto* picture = as_picture(pane);
    const auto* texture = picture != nullptr ? picture->getTexture(0) : nullptr;
    const auto* info = texture != nullptr ? texture->getTexInfo() : nullptr;
    if (info == nullptr || info->width == 0 || info->height == 0) return;
    const f32 scale = std::min(width / info->width, height / info->height);
    const f32 fittedWidth = info->width * scale;
    const f32 fittedHeight = info->height * scale;
    pane->resize(fittedWidth, fittedHeight);
    pane->move(x + (width - fittedWidth) * 0.5f,
        y + (height - fittedHeight) * 0.5f);
}

void ensure_fish_journal_overlay(dMenu_Fishing_c* menu);

void after_fishing_create(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Fishing_c*>(args, 0);
    if (menu != nullptr) {
        apply_collection_submenu_button_layout(menu->mpIconScreen,
            menu->mpArchive, menu->mpString);
        // Some builds invoke the virtual draw wrapper without entering the
        // separately hooked _draw symbol. Build the overlay while _create is
        // definitely active; subsequent move callbacks refresh it.
        ensure_fish_journal_overlay(menu);
    }
}

struct FishJournalState {
    dMenu_Fishing_c* menu = nullptr;
    int selected = 0;
    u8 missingTextureWarningMask = 0;
};

FishJournalState s_fishJournal;

// Save-data order is Hyrule Bass, Hylian Loach, Hylian Pike, Ordon Catfish,
// Reekfish and Greengill. TPHD presents them as three fixed book rows:
// Greengill / Hyrule Bass, Ordon Catfish / Reekfish, Pike / Loach.
constexpr int kFishBookSlots[MAX_FINDABLE_FISHES] = {1, 5, 4, 2, 3, 0};

int next_caught_fish(int selected, int direction) {
    for (int step = 1; step <= MAX_FINDABLE_FISHES; ++step) {
        const int index = (selected + direction * step + MAX_FINDABLE_FISHES * 2) %
            MAX_FINDABLE_FISHES;
        if (dComIfGs_getFishNum(index) != 0) return index;
    }
    return selected;
}

int caught_fish_in_direction(int selected, int dx, int dy) {
    if (selected < 0 || selected >= MAX_FINDABLE_FISHES) return selected;
    const int selectedSlot = kFishBookSlots[selected];
    const int selectedColumn = selectedSlot & 1;
    const int selectedRow = selectedSlot >> 1;
    int best = selected;
    int bestPrimary = 100;
    int bestSecondary = 100;
    for (int index = 0; index < MAX_FINDABLE_FISHES; ++index) {
        if (index == selected || dComIfGs_getFishNum(index) == 0) continue;
        const int slot = kFishBookSlots[index];
        const int columnDelta = (slot & 1) - selectedColumn;
        const int rowDelta = (slot >> 1) - selectedRow;
        const int primary = dx != 0 ? columnDelta * dx : rowDelta * dy;
        if (primary <= 0) continue;
        const int secondary = dx != 0 ? std::abs(rowDelta) : std::abs(columnDelta);
        if (primary < bestPrimary ||
            (primary == bestPrimary && secondary < bestSecondary)) {
            best = index;
            bestPrimary = primary;
            bestSecondary = secondary;
        }
    }
    return best;
}

void ensure_fish_journal_overlay(dMenu_Fishing_c* menu) {
    if (menu == nullptr || menu->mpScreen == nullptr || menu->mpArchive == nullptr) return;
    if (s_fishJournal.menu != menu) {
        s_fishJournal = {menu, next_caught_fish(-1, 1)};
    }
    J2DPane* group = menu->mpScreen->search(MULTI_CHAR('hd_fjov'));
    if (group == nullptr) {
        group = JKR_NEW J2DPane(MULTI_CHAR('hd_fjov'),
            JGeometry::TBox2<f32>(0.0f, 0.0f, 608.0f,
                kCollectionSubmenuCanvasHeight));
        menu->mpScreen->appendChild(group);

        if (ResTIMG const* background = resource_texture(s_collectBackgroundResource)) {
            auto* backdrop = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjbg'),
                JGeometry::TBox2<f32>(0.0f, 0.0f, 608.0f, 448.0f),
                background, nullptr);
            configure_hd_picture(backdrop);
            group->appendChild(backdrop);
        }
        if (ResTIMG const* rule = resource_texture(s_fishJournalRuleResource)) {
            auto* upperRule = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjru'),
                JGeometry::TBox2<f32>(0.0f, 22.0f, 608.0f, 26.0f), rule, nullptr);
            configure_hd_picture(upperRule);
            group->appendChild(upperRule);
            auto* lowerRule = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjrl'),
                JGeometry::TBox2<f32>(0.0f, 421.0f, 608.0f, 425.0f), rule, nullptr);
            configure_hd_picture(lowerRule);
            group->appendChild(lowerRule);
        }
        if (ResTIMG const* parchment = resource_texture(s_collectParchmentResource)) {
            auto* book = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjbk'),
                JGeometry::TBox2<f32>(-58.0f, 32.0f, 666.0f, 416.0f),
                parchment, nullptr);
            configure_hd_picture(book);
            group->appendChild(book);
        }
        if (ResTIMG const* seam = resource_texture(s_fishJournalSeamResource)) {
            auto* bookSeam = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjsm'),
                JGeometry::TBox2<f32>(296.0f, 44.0f, 312.0f, 405.0f),
                seam, nullptr);
            configure_hd_picture(bookSeam);
            group->appendChild(bookSeam);
        }
        if (ResTIMG const* banner = resource_texture(s_collectBannerResource)) {
            auto* titleBanner = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjbn'),
                JGeometry::TBox2<f32>(-56.0f, 16.0f, 188.0f, 55.0f),
                banner, nullptr);
            configure_hd_picture(titleBanner);
            group->appendChild(titleBanner);
            auto* title = JKR_NEW J2DTextBox(MULTI_CHAR('hd_fjtt'),
                JGeometry::TBox2<f32>(-46.0f, 23.0f, 178.0f, 59.0f), nullptr,
                localized_label(MenuLabel::FishJournal).c_str(), 512, HBIND_CENTER, VBIND_CENTER);
            title->setFont(mDoExt_getMesgFont());
            title->setFontSize(20.0f, 20.0f);
            title->setCharSpace(0.0f);
            title->setFontColor(JUtility::TColor(245, 245, 238, 255),
                JUtility::TColor(255, 255, 255, 255));
            group->appendChild(title);
        }
        if (ResTIMG const* flourish = resource_texture(s_fileSelectPromptFlourishResource)) {
            // Align the flourish with the prompt buttons.
            auto* backFlourish = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjbf'),
                JGeometry::TBox2<f32>(612.5f, 12.0f, 684.5f, 78.0f),
                flourish, nullptr);
            backFlourish->setTexCoord(backFlourish->getTexture(0),
                BIND15, MIRROR0, false);
            backFlourish->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
                JUtility::TColor(255, 255, 255, 255));
            backFlourish->setCornerColor(
                JUtility::TColor(255, 255, 255, 220));
            group->appendChild(backFlourish);
            auto* nameFlourish = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjnf'),
                JGeometry::TBox2<f32>(320.0f, 76.0f, 342.0f, 100.0f),
                flourish, nullptr);
            configure_hd_picture(nameFlourish);
            nameFlourish->setAlpha(170);
            group->appendChild(nameFlourish);
        }
        if (ResTIMG const* button = menu_face_button_texture(true)) {
            auto* actionButton = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjab'),
                JGeometry::TBox2<f32>(634.0f, 17.0f, 666.0f, 49.0f),
                button, nullptr);
            configure_hd_picture(actionButton);
            group->appendChild(actionButton);
        }
        if (ResTIMG const* button = menu_face_button_texture(false)) {
            auto* backButton = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjbb'),
                JGeometry::TBox2<f32>(622.0f, 40.0f, 654.0f, 72.0f),
                button, nullptr);
            configure_hd_picture(backButton);
            group->appendChild(backButton);
            group->appendChild(make_hd_prompt_label(MULTI_CHAR('hd_fjbt'),
                JGeometry::TBox2<f32>(549.0f, 44.0f, 618.0f, 68.0f),
                "Back"));
        }
        if (ResTIMG const* selection = resource_texture(s_fishJournalSelectionResource)) {
            auto* selectionCorners = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjsc'),
                JGeometry::TBox2<f32>(15.0f, 85.0f, 160.0f, 153.0f),
                selection, nullptr);
            configure_hd_picture(selectionCorners);
            group->appendChild(selectionCorners);
        }

        auto makeText = [group](u64 tag, const JGeometry::TBox2<f32>& bounds,
                            const char* value, f32 size,
                            J2DTextBoxHBinding alignment = HBIND_LEFT) {
            auto* text = JKR_NEW J2DTextBox(tag, bounds, nullptr, value, 96,
                alignment, VBIND_CENTER);
            text->setFont(mDoExt_getSubFont());
            text->setFontSize(size, size);
            text->setFontColor(JUtility::TColor(83, 56, 21, 255),
                JUtility::TColor(125, 86, 31, 255));
            group->appendChild(text);
        };
        if (ResTIMG const* divider = resource_texture(s_fishJournalDividerResource)) {
            auto* detailDivider = JKR_NEW J2DPicture(MULTI_CHAR('hd_fjdv'),
                JGeometry::TBox2<f32>(340.0f, 164.0f, 602.0f, 190.0f),
                divider, nullptr);
            configure_hd_picture(detailDivider);
            group->appendChild(detailDivider);
        }
        if (ResTIMG const* backing = resource_texture(s_fishJournalRecordValueResource)) {
            for (int row = 0; row < 2; ++row) {
                auto* valueBacking = JKR_NEW J2DPicture(
                    MULTI_CHAR('hd_fjv0') + row,
                    JGeometry::TBox2<f32>(492.0f, 307.0f + row * 25.0f,
                        548.0f, 329.0f + row * 25.0f), backing, nullptr);
                configure_hd_picture(valueBacking);
                group->appendChild(valueBacking);
            }
        }
        makeText(MULTI_CHAR('hd_fjnm'), {345.0f, 78.0f, 602.0f, 102.0f}, "", 17.0f);
        makeText(MULTI_CHAR('hd_fjrh'), {340.0f, 190.0f, 602.0f, 214.0f}, "Remarks", 15.0f);
        makeText(MULTI_CHAR('hd_fjrt'), {347.0f, 216.0f, 602.0f, 258.0f},
            "A record of this catch.", 12.0f);
        makeText(MULTI_CHAR('hd_fjrm'), {340.0f, 278.0f, 602.0f, 302.0f}, "Records", 15.0f);
        makeText(MULTI_CHAR('hd_fjcl'), {347.0f, 307.0f, 460.0f, 329.0f},
            "No. Caught", 11.5f);
        makeText(MULTI_CHAR('hd_fjcv'), {494.0f, 307.0f, 546.0f, 329.0f},
            "", 11.5f, HBIND_CENTER);
        makeText(MULTI_CHAR('hd_fjcu'), {548.0f, 307.0f, 585.0f, 329.0f},
            "fish", 11.5f);
        makeText(MULTI_CHAR('hd_fjsl'), {347.0f, 332.0f, 460.0f, 354.0f},
            "Largest", 11.5f);
        makeText(MULTI_CHAR('hd_fjsv'), {494.0f, 332.0f, 546.0f, 354.0f},
            "", 11.5f, HBIND_CENTER);
        makeText(MULTI_CHAR('hd_fjsu'), {548.0f, 332.0f, 585.0f, 354.0f},
            "in.", 11.5f);
    }

    // Native fish art is copied into the replacement journal as a fallback. A texture can
    // still be unavailable during the first create callback on some builds,
    // so construct unresolved species lazily instead of permanently omitting
    // them after one failed lookup. Once created, these panes are reused.
    for (int index = 0; index < MAX_FINDABLE_FISHES; ++index) {
        const u64 detailTag = MULTI_CHAR('hd_fd00') + index;
        const u64 listTag = MULTI_CHAR('hd_fl00') + index;
        const u64 nameTag = MULTI_CHAR('hd_fn00') + index;
        if (group->search(detailTag) != nullptr &&
            group->search(listTag) != nullptr &&
            group->search(nameTag) != nullptr) {
            continue;
        }

        J2DPicture* source = nullptr;
        f32 area = 0.0f;
        if (menu->mpFishParts[0][index] != nullptr) {
            find_largest_picture(
                menu->mpFishParts[0][index]->getPanePtr(), source, area);
        }
        JUTTexture* texture = source != nullptr ? source->getTexture(0) : nullptr;
        ResTIMG const* info = texture != nullptr ? texture->getTexInfo() : nullptr;
        if (const auto* artwork = resource_texture(s_fishArtworkResources[index])) {
            info = artwork;
        }
        if (info == nullptr) {
            const u8 warningBit = static_cast<u8>(1u << index);
            if (dComIfGs_getFishNum(index) != 0 &&
                (s_fishJournal.missingTextureWarningMask & warningBit) == 0) {
                char warning[96];
                std::snprintf(warning, sizeof(warning),
                    "Fish Journal texture unavailable for species %d; retrying",
                    index);
                svc_log->warn(mod_ctx, warning);
                s_fishJournal.missingTextureWarningMask |= warningBit;
            }
            continue;
        }

        if (group->search(detailTag) == nullptr) {
            auto* detail = JKR_NEW J2DPicture(detailTag,
                JGeometry::TBox2<f32>(430.0f, 103.0f, 540.0f, 163.0f),
                info, nullptr);
            configure_hd_picture(detail);
            group->appendChild(detail);
        }
        const f32 top = 96.0f;
        if (group->search(listTag) == nullptr) {
            auto* listPicture = JKR_NEW J2DPicture(listTag,
                JGeometry::TBox2<f32>(72.0f, top, 151.0f, top + 35.0f),
                info, nullptr);
            configure_hd_picture(listPicture);
            group->appendChild(listPicture);
        }
        if (group->search(nameTag) == nullptr) {
            auto* listName = JKR_NEW J2DTextBox(nameTag,
                JGeometry::TBox2<f32>(45.0f, top + 33.0f,
                    178.0f, top + 52.0f), nullptr, "", 96,
                HBIND_CENTER, VBIND_CENTER);
            listName->setFont(mDoExt_getSubFont());
            listName->setFontSize(10.5f, 10.5f);
            listName->setFontColor(JUtility::TColor(83, 56, 21, 255),
                JUtility::TColor(125, 86, 31, 255));
            group->appendChild(listName);
        }
    }
    group->show();

    fit_collection_submenu_overlay(group, MULTI_CHAR('hd_fjbg'),
        MULTI_CHAR('hd_fjru'), MULTI_CHAR('hd_fjrl'));

    // Hide the native icon screen behind the replacement prompts.
    if (menu->mpIconScreen != nullptr) menu->mpIconScreen->hide();

    // Replace the oversized native title hierarchy. The custom banner is
    // anchored to the widescreen book instead of the original 4:3 panel.
    if (J2DPane* nativeTitle = collect_title_container(menu->mpScreen)) {
        nativeTitle->hide();
    }

    // The native journal repeats every fish's icon, name, rules and record
    // fields in a static GameCube grid. The HD journal uses a compact caught-
    // fish list plus one selected detail page, so none of those native rows
    // should remain visible beneath the replacement content.
    for (int info = 0; info < 2; ++info) {
        if (menu->mpFishInfoParent[info] != nullptr)
            menu->mpFishInfoParent[info]->getPanePtr()->hide();
    }

    for (int index = 0; index < MAX_FINDABLE_FISHES; ++index) {
        const bool caught = dComIfGs_getFishNum(index) != 0;
        // TPHD keeps species in stable book slots rather than collapsing them
        // into the GameCube list order. The complete journal reference fixes
        // every species to this two-column, three-row page.
        const int slot = kFishBookSlots[index];
        const int column = slot & 1;
        const int row = slot >> 1;
        const f32 listLeft = -22.0f + column * 190.0f;
        const f32 listTop = 95.0f + row * 80.0f;
        if (menu->mpFishParent[index] != nullptr) {
            menu->mpFishParent[index]->getPanePtr()->hide();
        }
        for (int part = 0; part < 6; ++part)
            if (menu->mpFishParts[part][index] != nullptr)
                menu->mpFishParts[part][index]->getPanePtr()->hide();
        auto* listName = static_cast<J2DTextBox*>(
            group->search(MULTI_CHAR('hd_fn00') + index));
        if (listName != nullptr && menu->mpFishNameString[index] != nullptr) {
            listName->setString(96, text_box_string(menu->mpFishNameString[index]));
            listName->resize(125.0f, 19.0f);
            listName->move(listLeft - 20.0f, listTop + 36.0f);
            listName->setFontColor(
                index == s_fishJournal.selected ? JUtility::TColor(184, 124, 22, 255) :
                    JUtility::TColor(83, 56, 21, 255),
                index == s_fishJournal.selected ? JUtility::TColor(241, 190, 55, 255) :
                    JUtility::TColor(125, 86, 31, 255));
            if (caught) listName->show(); else listName->hide();
        }
        if (J2DPane* listPicture = group->search(MULTI_CHAR('hd_fl00') + index)) {
            fit_fish_artwork(listPicture, listLeft, listTop, 85.0f, 38.0f);
            if (caught) listPicture->show(); else listPicture->hide();
        }
        if (index == s_fishJournal.selected) {
            if (J2DPane* selection = group->search(MULTI_CHAR('hd_fjsc'))) {
                selection->resize(128.0f, 88.0f);
                selection->move(listLeft - 21.0f, listTop - 29.0f);
                selection->show();
            }
        }
        if (J2DPane* detail = group->search(MULTI_CHAR('hd_fd00') + index)) {
            fit_fish_artwork(detail, 430.0f, 103.0f, 110.0f, 60.0f);
            if (caught && index == s_fishJournal.selected) detail->show();
            else detail->hide();
        }
    }
    const int selected = s_fishJournal.selected;
    auto* name = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_fjnm')));
    auto* caughtValue = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_fjcv')));
    auto* sizeValue = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_fjsv')));
    if (name != nullptr && menu->mpFishNameString[selected] != nullptr)
        name->setString(96, text_box_string(menu->mpFishNameString[selected]));
    if (caughtValue != nullptr) {
        char value[32];
        std::snprintf(value, sizeof(value), "%u",
            dComIfGs_getFishNum(selected));
        caughtValue->setString(32, value);
    }
    if (sizeValue != nullptr) {
        char value[32];
        std::snprintf(value, sizeof(value), "%u",
            dComIfGs_getFishSize(selected));
        sizeValue->setString(32, value);
    }
    update_menu_face_button(menu->mpScreen, MULTI_CHAR('hd_fjab'), true);
    update_menu_face_button(menu->mpScreen, MULTI_CHAR('hd_fjbb'), false);
}

void after_fishing_move(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Fishing_c*>(args, 0);
    if (menu == nullptr || s_fishJournal.menu != menu) return;
    // STControl already includes the D-pad. Always consume its initial trigger
    // so a raw press cannot leave a second move pending on the following frame.
    const bool up = menu->mpStick != nullptr ? menu->mpStick->checkUpTrigger() :
        mDoCPd_c::getTrigUp(PAD_1);
    const bool down = menu->mpStick != nullptr ? menu->mpStick->checkDownTrigger() :
        mDoCPd_c::getTrigDown(PAD_1);
    const bool left = menu->mpStick != nullptr ? menu->mpStick->checkLeftTrigger() :
        mDoCPd_c::getTrigLeft(PAD_1);
    const bool right = menu->mpStick != nullptr ? menu->mpStick->checkRightTrigger() :
        mDoCPd_c::getTrigRight(PAD_1);
    if (up) {
        s_fishJournal.selected = caught_fish_in_direction(
            s_fishJournal.selected, 0, -1);
    } else if (down) {
        s_fishJournal.selected = caught_fish_in_direction(
            s_fishJournal.selected, 0, 1);
    } else if (left) {
        s_fishJournal.selected = caught_fish_in_direction(
            s_fishJournal.selected, -1, 0);
    } else if (right) {
        s_fishJournal.selected = caught_fish_in_direction(
            s_fishJournal.selected, 1, 0);
    }

#if TARGET_PC
    if (s_menuPointerBeginContext != nullptr && s_menuPointerState != nullptr &&
        s_menuPointerSetHoverTarget != nullptr && s_menuPointerConsumeClick != nullptr) {
        s_menuPointerBeginContext(dusk::menu_pointer::Context::Collection);
    }
    const dusk::menu_pointer::State* pointer = s_menuPointerState != nullptr ?
        &s_menuPointerState() : nullptr;
    if (pointer != nullptr && pointer->valid && menu->mpScreen != nullptr) {
        J2DPane* group = menu->mpScreen->search(MULTI_CHAR('hd_fjov'));
        if (group == nullptr) return;
        for (int index = 0; index < MAX_FINDABLE_FISHES; ++index) {
            if (dComIfGs_getFishNum(index) == 0) continue;
            J2DPane* fish = group->search(MULTI_CHAR('hd_fl00') + index);
            if (fish == nullptr || !fish->isVisible()) continue;
            const JGeometry::TBox2<f32> bounds =
                collection_submenu_global_bounds(fish);
            constexpr f32 padding = 14.0f;
            if (pointer->x < bounds.i.x - padding || pointer->x > bounds.f.x + padding ||
                pointer->y < bounds.i.y - padding || pointer->y > bounds.f.y + padding) {
                continue;
            }
            s_menuPointerSetHoverTarget(
                static_cast<dusk::menu_pointer::TargetId>(0x500 + index));
            if (s_fishJournal.selected != index ||
                s_menuPointerConsumeClick()) {
                s_fishJournal.selected = index;
            }
            break;
        }
    }
#endif
    // setHIO(false) is the final native operation in _move and may restore the
    // authored fish transforms, so reapply the HD layout afterward.
    ensure_fish_journal_overlay(menu);
}

struct LettersOverlayState {
    dMenu_Letter_c* menu = nullptr;
    int letter = -1;
    int contentPage = 1;
    int contentPages = 1;
    int scrollOffset = 0;
    int selectedSlot = 0;
    bool leftShoulderHeld = false;
    bool rightShoulderHeld = false;
    bool dpadUpHeld = false;
    bool dpadDownHeld = false;
};

LettersOverlayState s_lettersOverlay;

struct HiddenSkillInputState {
    dMenu_Skill_c* menu = nullptr;
    bool dpadUpHeld = false;
    bool dpadDownHeld = false;
    int selected = 0; // Extended menu selection never enters native seven-element arrays.
};

HiddenSkillInputState s_hiddenSkillInput;

int letters_visible_count(const dMenu_Letter_c* menu) {
    if (menu == nullptr) return 0;
    return std::max(0, std::min(6,
        static_cast<int>(menu->m_letter_num) - s_lettersOverlay.scrollOffset));
}

int selected_letter_index(const dMenu_Letter_c* menu) {
    if (menu == nullptr || letters_visible_count(menu) == 0) return -1;
    const int slot = s_lettersOverlay.selectedSlot;
    if (slot < 0 || slot >= menu->m_letter_num) return -1;
    const int letter = static_cast<int>(menu->field_0x3ac[slot]) - 1;
    return letter >= 0 ? letter : -1;
}

JGeometry::TBox2<f32> letter_row_bounds(int index) {
    const f32 top = 68.0f + static_cast<f32>(index) * 49.0f;
    return JGeometry::TBox2<f32>(-43.0f, top, 170.0f, top + 43.0f);
}

void position_letters_cursor(dMenu_Letter_c* menu, J2DPane* group) {
    if (menu == nullptr || group == nullptr || menu->mpDrawCursor == nullptr) return;
    J2DPane* frame = group->search(MULTI_CHAR('hd_lr00') + menu->mIndex);
    if (frame == nullptr) return;
    // The submenu root is uniformly scaled at narrow aspect ratios.  The
    // cursor lives outside that root, so it must use the row's rendered global
    // bounds instead of its wider authored bounds.
    position_cursor_outside_frame(menu->mpDrawCursor, frame, 4.0f, 3.0f);
}

void ensure_letters_overlay(dMenu_Letter_c* menu) {
    if (menu == nullptr || menu->mpBaseScreen == nullptr || menu->mpArchive == nullptr ||
        menu->mpString == nullptr) return;
    J2DPane* group = menu->mpBaseScreen->search(MULTI_CHAR('hd_ltov'));
    if (group == nullptr) {
        group = JKR_NEW J2DPane(MULTI_CHAR('hd_ltov'),
            JGeometry::TBox2<f32>(0.0f, 0.0f, 608.0f,
                kCollectionSubmenuCanvasHeight));
        menu->mpBaseScreen->appendChild(group);

        auto addPicture = [group](u64 tag, const JGeometry::TBox2<f32>& bounds,
                              ResTIMG const* texture, u8 alpha = 255) -> J2DPicture* {
            if (texture == nullptr) return nullptr;
            auto* picture = JKR_NEW J2DPicture(tag, bounds, texture, nullptr);
            configure_hd_picture(picture);
            picture->setAlpha(alpha);
            group->appendChild(picture);
            return picture;
        };

        addPicture(MULTI_CHAR('hd_ltbg'),
            JGeometry::TBox2<f32>(0.0f, 0.0f, 608.0f, 448.0f),
            resource_texture(s_collectBackgroundResource));
        addPicture(MULTI_CHAR('hd_ltru'),
            JGeometry::TBox2<f32>(0.0f, 22.0f, 608.0f, 26.0f),
            resource_texture(s_fishJournalRuleResource));
        addPicture(MULTI_CHAR('hd_ltrl'),
            JGeometry::TBox2<f32>(0.0f, 421.0f, 608.0f, 425.0f),
            resource_texture(s_fishJournalRuleResource));
        addPicture(MULTI_CHAR('hd_ltbk'),
            JGeometry::TBox2<f32>(205.0f, 55.0f, 652.0f, 414.0f),
            resource_texture(s_collectParchmentResource));
        addPicture(MULTI_CHAR('hd_ltc1'),
            JGeometry::TBox2<f32>(219.0f, 67.0f, 279.0f, 127.0f),
            resource_texture(s_lettersCornerResource), 188);
        if (J2DPicture* corner = addPicture(MULTI_CHAR('hd_ltc2'),
                JGeometry::TBox2<f32>(578.0f, 342.0f, 638.0f, 402.0f),
                resource_texture(s_lettersCornerResource), 188)) {
            corner->rotate(30.0f, 30.0f, ROTATE_Z, 180.0f);
        }
        addPicture(MULTI_CHAR('hd_ltbn'),
            JGeometry::TBox2<f32>(-56.0f, 16.0f, 188.0f, 55.0f),
            resource_texture(s_collectBannerResource));

        addPicture(MULTI_CHAR('hd_ltsa'),
            JGeometry::TBox2<f32>(-74.0f, 72.0f, -50.0f, 96.0f),
            resource_texture(s_lettersScrollArrowResource));
        if (J2DPicture* bottomArrow = addPicture(MULTI_CHAR('hd_ltsb'),
                JGeometry::TBox2<f32>(-74.0f, 356.0f, -50.0f, 380.0f),
                resource_texture(s_lettersScrollArrowResource))) {
            bottomArrow->rotate(12.0f, 12.0f, ROTATE_Z, 180.0f);
        }
        // Each stop is a complete rail-plus-indicator texture. This avoids
        // the backend bug that misprojects narrow standalone picture panes.
        for (int stop = 0; stop <= 10; ++stop) {
            addPicture(MULTI_CHAR('hd_lu00') + stop,
                JGeometry::TBox2<f32>(-70.0f, 104.0f, -54.0f, 348.0f),
                resource_texture(s_lettersScrollStateResources[stop]));
        }

        auto* title = JKR_NEW J2DTextBox(MULTI_CHAR('hd_lttt'),
            JGeometry::TBox2<f32>(-46.0f, 23.0f, 178.0f, 59.0f), nullptr,
            localized_label(MenuLabel::Letters).c_str(), 512, HBIND_CENTER, VBIND_CENTER);
        title->setFont(mDoExt_getMesgFont());
        title->setFontSize(20.0f, 20.0f);
        title->setCharSpace(0.0f);
        title->setFontColor(JUtility::TColor(245, 245, 238, 255),
            JUtility::TColor(255, 255, 255, 255));
        group->appendChild(title);

        ResTIMG const* rowTexture = resource_texture(s_collectMenuButtonResource);
        ResTIMG const* envelopeTexture = collection_submenu_texture(
            menu->mpArchive, "ni_item_icon_letter.bti");
        for (int index = 0; index < 6; ++index) {
            const auto bounds = letter_row_bounds(index);
            addPicture(MULTI_CHAR('hd_lr00') + index, bounds, rowTexture);
            addPicture(MULTI_CHAR('hd_le00') + index,
                JGeometry::TBox2<f32>(bounds.i.x + 12.0f, bounds.i.y + 5.0f,
                    bounds.i.x + 50.0f, bounds.i.y + 39.0f), envelopeTexture);
            auto* subject = JKR_NEW J2DTextBox(MULTI_CHAR('hd_ls00') + index,
                JGeometry::TBox2<f32>(bounds.i.x + 52.0f, bounds.i.y + 3.0f,
                    bounds.f.x - 5.0f, bounds.i.y + 23.0f), nullptr,
                "", 128, HBIND_LEFT, VBIND_CENTER);
            subject->setFont(mDoExt_getMesgFont());
            subject->setFontSize(12.0f, 12.0f);
            group->appendChild(subject);
            auto* sender = JKR_NEW J2DTextBox(MULTI_CHAR('hd_ln00') + index,
                JGeometry::TBox2<f32>(bounds.i.x + 58.0f, bounds.i.y + 22.0f,
                    bounds.f.x - 8.0f, bounds.f.y - 2.0f), nullptr,
                "", 96, HBIND_RIGHT, VBIND_CENTER);
            sender->setFont(mDoExt_getMesgFont());
            sender->setFontSize(10.5f, 10.5f);
            group->appendChild(sender);
        }

        auto* body = JKR_NEW J2DTextBox(MULTI_CHAR('hd_ltbx'),
            JGeometry::TBox2<f32>(226.0f, 91.0f, 584.0f, 373.0f), nullptr,
            "", 2048, HBIND_LEFT, VBIND_TOP);
        body->setFont(mDoExt_getMesgFont());
        body->setFontSize(14.0f, 14.0f);
        body->setLineSpace(23.0f);
        body->setFontColor(JUtility::TColor(75, 48, 18, 255),
            JUtility::TColor(116, 78, 29, 255));
        group->appendChild(body);
        auto* page = JKR_NEW J2DTextBox(MULTI_CHAR('hd_ltpg'),
            JGeometry::TBox2<f32>(395.0f, 377.0f, 492.0f, 402.0f), nullptr,
            "", 32, HBIND_CENTER, VBIND_CENTER);
        page->setFont(mDoExt_getMesgFont());
        page->setFontSize(10.0f, 10.0f);
        page->setFontColor(JUtility::TColor(104, 74, 36, 255),
            JUtility::TColor(142, 101, 48, 255));
        group->appendChild(page);
        addPicture(MULTI_CHAR('hd_ltpl'),
            JGeometry::TBox2<f32>(371.0f, 377.0f, 395.0f, 401.0f),
            styled_l_button_texture());
        addPicture(MULTI_CHAR('hd_ltpr'),
            JGeometry::TBox2<f32>(492.0f, 377.0f, 516.0f, 401.0f),
            styled_r_button_texture());

        addPicture(MULTI_CHAR('hd_ltfl'),
            JGeometry::TBox2<f32>(612.5f, 12.0f, 684.5f, 78.0f),
            resource_texture(s_fileSelectPromptFlourishResource), 220);
        addPicture(MULTI_CHAR('hd_ltab'),
            JGeometry::TBox2<f32>(634.0f, 17.0f, 666.0f, 49.0f),
            menu_face_button_texture(true));
        addPicture(MULTI_CHAR('hd_ltbb'),
            JGeometry::TBox2<f32>(622.0f, 40.0f, 654.0f, 72.0f),
            menu_face_button_texture(false));
        group->appendChild(make_hd_prompt_label(MULTI_CHAR('hd_ltbt'),
            JGeometry::TBox2<f32>(549.0f, 44.0f, 618.0f, 68.0f),
            "Back"));
    }

    if (s_lettersOverlay.menu != menu) {
        s_lettersOverlay = {};
        s_lettersOverlay.menu = menu;
    }
    const int letterCount = static_cast<int>(menu->m_letter_num);
    if (letterCount > 0) {
        s_lettersOverlay.selectedSlot = std::clamp(
            s_lettersOverlay.selectedSlot, 0, letterCount - 1);
        const int maxOffset = std::max(0, letterCount - 6);
        s_lettersOverlay.scrollOffset = std::clamp(
            s_lettersOverlay.scrollOffset, 0, maxOffset);
        if (s_lettersOverlay.selectedSlot < s_lettersOverlay.scrollOffset) {
            s_lettersOverlay.scrollOffset = s_lettersOverlay.selectedSlot;
        } else if (s_lettersOverlay.selectedSlot >= s_lettersOverlay.scrollOffset + 6) {
            s_lettersOverlay.scrollOffset = s_lettersOverlay.selectedSlot - 5;
        }
        menu->mIndex = static_cast<u8>(
            s_lettersOverlay.selectedSlot - s_lettersOverlay.scrollOffset);
    } else {
        s_lettersOverlay.selectedSlot = 0;
        s_lettersOverlay.scrollOffset = 0;
        menu->mIndex = 0;
    }
    // Native Letter code treats this byte as a six-item page index. The HD
    // journal owns its continuous scroll window instead, so never expose a
    // synthetic page to native draw/teardown paths.
    menu->field_0x36f = 0;

    for (int parent = 0; parent < 3; ++parent) {
        if (menu->mpParent[parent] != nullptr) menu->mpParent[parent]->hide();
    }
    if (menu->mpIconScreen != nullptr) menu->mpIconScreen->hide();

    fit_collection_submenu_overlay(group, MULTI_CHAR('hd_ltbg'),
        MULTI_CHAR('hd_ltru'), MULTI_CHAR('hd_ltrl'));

    const int visible = letters_visible_count(menu);
    if (visible > 0 && menu->mIndex >= visible) menu->mIndex = visible - 1;
    for (int index = 0; index < 6; ++index) {
        J2DPane* framePane = group->search(MULTI_CHAR('hd_lr00') + index);
        auto* frame = as_picture(framePane);
        J2DPane* envelope = group->search(MULTI_CHAR('hd_le00') + index);
        auto* subject = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_ls00') + index));
        auto* sender = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_ln00') + index));
        if (index >= visible) {
            if (framePane != nullptr) framePane->hide();
            if (envelope != nullptr) envelope->hide();
            if (subject != nullptr) subject->hide();
            if (sender != nullptr) sender->hide();
            continue;
        }
        if (framePane != nullptr) framePane->show();
        if (envelope != nullptr) envelope->show();
        if (subject != nullptr) subject->show();
        if (sender != nullptr) sender->show();
        const int slot = s_lettersOverlay.scrollOffset + index;
        const int letter = static_cast<int>(menu->field_0x3ac[slot]) - 1;
        if (letter >= 0) {
            // getString can otherwise preserve a wrapped second line from the
            // preceding row contents when the subject changes.
            if (subject != nullptr) subject->setString(128, "");
            if (sender != nullptr) sender->setString(96, "");
            menu->mpString->getString(dMenu_Letter::getLetterSubject(letter),
                subject, nullptr, nullptr, nullptr, 0);
            menu->mpString->getString(dMenu_Letter::getLetterName(letter),
                sender, nullptr, nullptr, nullptr, 0);
        }
        const bool selected = index == menu->mIndex;
        if (frame != nullptr) {
            frame->setBlackWhite(
                selected ? JUtility::TColor(35, 35, 22, 255) : JUtility::TColor(5, 5, 3, 255),
                selected ? JUtility::TColor(226, 224, 185, 255) : JUtility::TColor(112, 112, 75, 255));
        }
        if (subject != nullptr) subject->setFontColor(
            selected ? JUtility::TColor(250, 249, 235, 255) : JUtility::TColor(190, 188, 168, 255),
            selected ? JUtility::TColor(255, 255, 245, 255) : JUtility::TColor(225, 222, 198, 255));
        if (sender != nullptr) sender->setFontColor(
            selected ? JUtility::TColor(218, 209, 167, 255) : JUtility::TColor(155, 151, 126, 255),
            selected ? JUtility::TColor(238, 229, 188, 255) : JUtility::TColor(185, 181, 151, 255));
    }

    const int letter = selected_letter_index(menu);
    if (letter != s_lettersOverlay.letter) {
        s_lettersOverlay.letter = letter;
        s_lettersOverlay.contentPage = 1;
        s_lettersOverlay.contentPages = 1;
    }
    auto* body = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_ltbx')));
    auto* page = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_ltpg')));
    if (letter >= 0 && body != nullptr) {
        constexpr int lineMax = 12;
        menu->mpString->getStringPage(dMenu_Letter::getLetterText(letter),
            s_lettersOverlay.contentPage - 1, lineMax, body,
            nullptr, nullptr, nullptr, 0);
        s_lettersOverlay.contentPages = std::max<int>(1, menu->mpString->getPageMax(lineMax));
        s_lettersOverlay.contentPage = std::min(
            s_lettersOverlay.contentPage, s_lettersOverlay.contentPages);
        dComIfGs_onLetterReadFlag(letter);
    }
    if (page != nullptr) {
        if (s_lettersOverlay.contentPages > 1) {
            char pages[24];
            SAFE_SPRINTF(pages, "Page %d/%d", s_lettersOverlay.contentPage,
                s_lettersOverlay.contentPages);
            page->setString(24, pages);
            page->show();
        } else {
            page->hide();
        }
    }
    for (const auto [tag, texture] : {
             std::pair<u64, ResTIMG const*>{MULTI_CHAR('hd_ltpl'), styled_l_button_texture()},
             std::pair<u64, ResTIMG const*>{MULTI_CHAR('hd_ltpr'), styled_r_button_texture()},
         }) {
        if (J2DPicture* prompt = as_picture(group->search(tag))) {
            if (texture != nullptr) prompt->changeTexture(texture, 0);
            if (s_lettersOverlay.contentPages > 1) prompt->show();
            else prompt->hide();
        }
    }
    const bool showScrollbar = letterCount > 6;
    for (const u64 tag : {MULTI_CHAR('hd_ltsa'), MULTI_CHAR('hd_ltsb')}) {
        if (J2DPane* pane = group->search(tag)) {
            if (showScrollbar) pane->show();
            else pane->hide();
        }
    }
    const int maxOffset = std::max(0, letterCount - 6);
    const int activeStop = maxOffset > 0 ? std::clamp(
        (s_lettersOverlay.scrollOffset * 10 + maxOffset / 2) / maxOffset,
        0, 10) : 0;
    for (int stop = 0; stop <= 10; ++stop) {
        if (J2DPane* thumb = group->search(MULTI_CHAR('hd_lu00') + stop)) {
            if (showScrollbar && stop == activeStop) thumb->show();
            else thumb->hide();
        }
    }
    update_menu_face_button(menu->mpBaseScreen, MULTI_CHAR('hd_ltab'), true);
    update_menu_face_button(menu->mpBaseScreen, MULTI_CHAR('hd_ltbb'), false);
    position_letters_cursor(menu, group);
}

HookAction before_letter_wait_move(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Letter_c*>(args, 0);
    if (menu == nullptr) return HOOK_CONTINUE;
    const bool leftShoulderHeld = physical_button_held(kSdlLeftShoulderButton);
    const bool rightShoulderHeld = physical_button_held(kSdlRightShoulderButton);
    const bool leftShoulderTrig = leftShoulderHeld &&
        !s_lettersOverlay.leftShoulderHeld;
    const bool rightShoulderTrig = rightShoulderHeld &&
        !s_lettersOverlay.rightShoulderHeld;
    const bool dpadUpHeld = mDoCPd_c::getHoldUp(PAD_1) != 0;
    const bool dpadDownHeld = mDoCPd_c::getHoldDown(PAD_1) != 0;
    const bool dpadUpTrig = dpadUpHeld && !s_lettersOverlay.dpadUpHeld;
    const bool dpadDownTrig = dpadDownHeld && !s_lettersOverlay.dpadDownHeld;
    s_lettersOverlay.leftShoulderHeld = leftShoulderHeld;
    s_lettersOverlay.rightShoulderHeld = rightShoulderHeld;
    s_lettersOverlay.dpadUpHeld = dpadUpHeld;
    s_lettersOverlay.dpadDownHeld = dpadDownHeld;
    if (mDoGph_gInf_c::getFader()->getStatus() == 1) {
        if (mDoCPd_c::getTrigB(PAD_1)) {
            menu->mpDrawCursor->offPlayAnime(0);
            menu->mStatus = 3;
        } else if (leftShoulderTrig &&
                   s_lettersOverlay.contentPage > 1) {
            --s_lettersOverlay.contentPage;
            Z2GetAudioMgr()->seStart(Z2SE_SY_LETTER_NEXT_PAGE, nullptr, 0, 0,
                1.0f, 1.0f, -1.0f, -1.0f, 0);
        } else if (rightShoulderTrig &&
                   s_lettersOverlay.contentPage < s_lettersOverlay.contentPages) {
            ++s_lettersOverlay.contentPage;
            Z2GetAudioMgr()->seStart(Z2SE_SY_LETTER_NEXT_PAGE, nullptr, 0, 0,
                1.0f, 1.0f, -1.0f, -1.0f, 0);
        } else {
            const bool up = dpadUpTrig || (!dpadUpHeld &&
                menu->mpStick != nullptr && menu->mpStick->checkUpTrigger());
            const bool down = dpadDownTrig || (!dpadDownHeld &&
                menu->mpStick != nullptr && menu->mpStick->checkDownTrigger());
            int next = s_lettersOverlay.selectedSlot;
            if (up && next > 0) --next;
            if (down && next + 1 < menu->m_letter_num) ++next;
            if (next != s_lettersOverlay.selectedSlot) {
                s_lettersOverlay.selectedSlot = next;
                if (next < s_lettersOverlay.scrollOffset) {
                    s_lettersOverlay.scrollOffset = next;
                } else if (next >= s_lettersOverlay.scrollOffset + 6) {
                    s_lettersOverlay.scrollOffset = next - 5;
                }
                s_lettersOverlay.letter = -1;
                Z2GetAudioMgr()->seStart(Z2SE_SY_CURSOR_ITEM, nullptr, 0, 0,
                    1.0f, 1.0f, -1.0f, -1.0f, 0);
            }
        }
    }
    return HOOK_SKIP_ORIGINAL;
}

void after_letter_move(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Letter_c*>(args, 0);
    if (menu == nullptr) return;
    ensure_letters_overlay(menu);
#if TARGET_PC
    if (s_menuPointerBeginContext == nullptr || s_menuPointerState == nullptr ||
        s_menuPointerSetHoverTarget == nullptr || s_menuPointerConsumeClick == nullptr) return;
    s_menuPointerBeginContext(dusk::menu_pointer::Context::Collection);
    const auto& pointer = s_menuPointerState();
    if (!pointer.valid) return;
    const int visible = letters_visible_count(menu);
    for (int index = 0; index < visible; ++index) {
        J2DPane* row = menu->mpBaseScreen != nullptr ?
            menu->mpBaseScreen->search(MULTI_CHAR('hd_lr00') + index) : nullptr;
        const auto bounds = collection_submenu_global_bounds(row);
        if (pointer.x < bounds.i.x || pointer.x > bounds.f.x ||
            pointer.y < bounds.i.y || pointer.y > bounds.f.y) continue;
        s_menuPointerSetHoverTarget(
            static_cast<dusk::menu_pointer::TargetId>(0x800 + index));
        const int selectedSlot = s_lettersOverlay.scrollOffset + index;
        if (s_lettersOverlay.selectedSlot != selectedSlot) {
            s_lettersOverlay.selectedSlot = selectedSlot;
            s_lettersOverlay.letter = -1;
        }
        s_menuPointerConsumeClick();
        ensure_letters_overlay(menu);
        break;
    }
#endif
}

constexpr u32 kHiddenSkillDescriptionIds[7] = {
    1716, 1715, 1717, 1718, 1719, 1720, 1721,
};

constexpr const char* kHiddenSkillPanelPaths[7] = {
    "menu/hidden-skills/ending-blow.bti",
    "menu/hidden-skills/shield-attack.bti",
    "menu/hidden-skills/back-slice.bti",
    "menu/hidden-skills/helm-splitter.bti",
    "menu/hidden-skills/mortal-draw.bti",
    "menu/hidden-skills/jump-strike.bti",
    "menu/hidden-skills/great-spin.bti",
};

constexpr const char* kLettersScrollStatePaths[11] = {
    "menu/letters-scroll-state-0.bti",
    "menu/letters-scroll-state-1.bti",
    "menu/letters-scroll-state-2.bti",
    "menu/letters-scroll-state-3.bti",
    "menu/letters-scroll-state-4.bti",
    "menu/letters-scroll-state-5.bti",
    "menu/letters-scroll-state-6.bti",
    "menu/letters-scroll-state-7.bti",
    "menu/letters-scroll-state-8.bti",
    "menu/letters-scroll-state-9.bti",
    "menu/letters-scroll-state-10.bti",
};

// Essentials 2.8.4 publishes no Skills service. Its observable contract is one
// extra getSkillNum() entry plus localized message overrides 1730/1731. Its
// eighth selection is private and its draw hook clones native row six. Do not
// call its private symbols or put index seven into the game's arrays.
unsigned hidden_skill_native_count() {
    constexpr u32 events[] = {339, 338, 340, 341, 342, 343, 344};
    unsigned count = 0;
    for (const u32 event : events)
        count += dComIfGs_isEventBit(dSv_event_flag_c::saveBitLabels[event]) ? 1 : 0;
    return count;
}

bool hidden_skill_essentials_entry(dMenu_Skill_c* menu) {
    if (menu == nullptr || menu->mpArchive == nullptr || menu->mpMenuScreen == nullptr ||
        svc_host == nullptr || svc_host->get_service == nullptr) return false;
    const unsigned native = hidden_skill_native_count();
    if (menu->getSkillNum() != native + 1 || menu->mTotalSkillNum != native + 1)
        return false; // Unknown additions retain the native fallback.
    const void* service = nullptr;
    if (svc_host->get_service(mod_ctx, "com.dusklight.twilit_essentials.collection",
            1, 0, &service) != MOD_OK || service == nullptr) return false;
    // Resolve through the host message system, including Essentials' localization.
    if (menu->mpString == nullptr) return false;
    auto* probe = static_cast<J2DTextBox*>(menu->mpMenuScreen->search(MULTI_CHAR('hd_hsep')));
    if (probe == nullptr) {
        probe = JKR_NEW J2DTextBox(MULTI_CHAR('hd_hsep'),
            JGeometry::TBox2<f32>(0, 0, 608, 40), nullptr, "", 256,
            HBIND_LEFT, VBIND_TOP);
        probe->setFont(mDoExt_getMesgFont());
        probe->setFontSize(13.5f, 13.5f);
        probe->hide();
        menu->mpMenuScreen->appendChild(probe);
        menu->mpString->getString(1730, probe, nullptr, nullptr, nullptr, 0);
    }
    return text_box_string(probe)[0] != '\0';
}

int hidden_skill_visible_count(dMenu_Skill_c* menu) {
    return hidden_skill_essentials_entry(menu) ? hidden_skill_native_count() + 1 :
        std::min<int>(menu->mSkillNum, 7);
}

int hidden_skill_selected(dMenu_Skill_c* menu) {
    return hidden_skill_essentials_entry(menu) ?
        std::clamp(s_hiddenSkillInput.selected, 0, hidden_skill_visible_count(menu) - 1) :
        std::min<int>(menu->mIndex, 6);
}

JGeometry::TBox2<f32> hidden_skill_row_bounds(int index, int count) {
    const f32 pitch = count > 7 ? 41.0f : 47.0f;
    const f32 top = 63.0f + static_cast<f32>(index) * pitch;
    return JGeometry::TBox2<f32>(-82.0f, top, 178.0f, top + pitch - 5.0f);
}

ResTIMG const* hidden_skill_inline_icon_texture(COutFont_c* outFont, u8 type) {
    switch (type) {
    case 0: return menu_face_button_texture(true);
    case 1: return menu_face_button_texture(false);
    case 3: return styled_zl_button_texture();
    case 4: return styled_r_button_texture();
    case 5: return item_assignment_button_texture(true);
    case 6: return item_assignment_button_texture(false);
    case 7: return styled_r_button_texture();
    default:
        break;
    }
    if (outFont == nullptr || type >= 70 || outFont->mpPane[type] == nullptr ||
        outFont->mpPane[type]->getTexture(0) == nullptr) {
        return nullptr;
    }
    return outFont->mpPane[type]->getTexture(0)->getTexInfo();
}

void update_hidden_skill_inline_icons(dMenu_Skill_c* menu, J2DPane* group,
    J2DTextBox* description) {
    constexpr int kInlineIconCount = 12;
    for (int index = 0; index < kInlineIconCount; ++index) {
        if (J2DPane* pane = group->search(MULTI_CHAR('hd_hx00') + index)) pane->hide();
    }
    if (menu == nullptr || menu->mpString == nullptr ||
        menu->mpString->mpOutFont == nullptr || description == nullptr) return;

    COutFont_c* outFont = menu->mpString->mpOutFont;
    const auto textBounds = description->getBounds();
    int visibleIndex = 0;
    for (COutFontSet_c* icon : outFont->mpOfs) {
        if (visibleIndex >= kInlineIconCount) break;
        if (icon == nullptr || icon->getTextBoxPtr() != description ||
            icon->getType() == 0x47) continue;
        ResTIMG const* texture = hidden_skill_inline_icon_texture(outFont, icon->getType());
        auto* picture = as_picture(group->search(MULTI_CHAR('hd_hx00') + visibleIndex));
        if (picture == nullptr || texture == nullptr) continue;

        const f32 x = textBounds.i.x + icon->getPosX();
        const f32 y = textBounds.i.y + icon->getPosY();
        picture->move(x, y);
        picture->resize(icon->getSizeX(), icon->getSizeY());
        picture->changeTexture(texture, 0);
        set_neutral_picture_colors(picture);
        picture->setAlpha(icon->getAlpha());
        picture->show();
        ++visibleIndex;
    }
}

void position_hidden_skill_cursor(dMenu_Skill_c* menu, J2DPane* group) {
    if (menu == nullptr || group == nullptr || menu->mpDrawCursor == nullptr) return;
    J2DPane* frame = group->search(MULTI_CHAR('hd_hs00') + hidden_skill_selected(menu));
    if (frame == nullptr) return;
    position_cursor_outside_frame(menu->mpDrawCursor, frame, 4.0f, 3.0f);
}

// Compare the host/mod count with the save's native unlocks, rather than
// testing only for an eighth skill: an added skill can appear before all seven
// original skills have been learned. The fallback is latched to this screen's
// lifetime so another mod can own paging, descriptions, cursor and input.
bool hidden_skills_use_native_menu(dMenu_Skill_c* menu) {
    // Like native _draw(), check the archive before reading screen pointers:
    // the constructor leaves them uninitialized while the archive mounts.
    if (menu == nullptr || menu->mpArchive == nullptr) return false;
    if (menu->mpMenuScreen == nullptr) return false;
    constexpr u64 fallbackTag = MULTI_CHAR('hd_hsfb');
    if (menu->mpMenuScreen->search(fallbackTag) != nullptr) return true;
    if (hidden_skill_essentials_entry(menu)) return false;
    constexpr u32 nativeEvents[] = {339, 338, 340, 341, 342, 343, 344};
    unsigned nativeCount = 0;
    for (const u32 event : nativeEvents)
        nativeCount += dComIfGs_isEventBit(dSv_event_flag_c::saveBitLabels[event]) ? 1 : 0;
    if (menu->getSkillNum() <= nativeCount && menu->mTotalSkillNum <= nativeCount)
        return false;

    auto* marker = JKR_NEW J2DPane(fallbackTag,
        JGeometry::TBox2<f32>(0, 0, 0, 0));
    marker->hide();
    menu->mpMenuScreen->appendChild(marker);
    if (auto* overlay = menu->mpMenuScreen->search(MULTI_CHAR('hd_hsov'))) {
        overlay->hide();
        if (menu->mpParent != nullptr) menu->mpParent->show();
        if (menu->mpIconScreen != nullptr) menu->mpIconScreen->show();
        if (menu->mpLetterParent[6] != nullptr) menu->mpLetterParent[6]->show();
        // Native process 0 is the list; reading states deliberately have no A label.
        if (menu->mProcess == 0) menu->setAButtonString(0x40C);
        if (menu->mIndex < 7 && menu->mpLetterParent[menu->mIndex] != nullptr &&
            menu->mpDrawCursor != nullptr)
            menu->setCursorPos();
    }
    s_hiddenSkillInput = {};
    return true;
}

void ensure_hidden_skills_overlay(dMenu_Skill_c* menu) {
    if (menu == nullptr || menu->mpArchive == nullptr) return;
    if (hidden_skills_use_native_menu(menu)) return;
    if (menu == nullptr || menu->mpMenuScreen == nullptr || menu->mpArchive == nullptr) return;
    const bool extended = hidden_skill_essentials_entry(menu);
    const int count = hidden_skill_visible_count(menu);
    J2DPane* group = menu->mpMenuScreen->search(MULTI_CHAR('hd_hsov'));
    if (group == nullptr) {
        group = JKR_NEW J2DPane(MULTI_CHAR('hd_hsov'),
            JGeometry::TBox2<f32>(0.0f, 0.0f, 608.0f,
                kCollectionSubmenuCanvasHeight));
        menu->mpMenuScreen->appendChild(group);

        auto addPicture = [group](u64 tag, const JGeometry::TBox2<f32>& bounds,
                              ResTIMG const* texture, u8 alpha = 255) -> J2DPicture* {
            if (texture == nullptr) return nullptr;
            auto* picture = JKR_NEW J2DPicture(tag, bounds, texture, nullptr);
            configure_hd_picture(picture);
            picture->setAlpha(alpha);
            group->appendChild(picture);
            return picture;
        };

        addPicture(MULTI_CHAR('hd_hsbg'),
            JGeometry::TBox2<f32>(0.0f, 0.0f, 608.0f, 448.0f),
            resource_texture(s_collectBackgroundResource));
        addPicture(MULTI_CHAR('hd_hsru'),
            JGeometry::TBox2<f32>(0.0f, 22.0f, 608.0f, 26.0f),
            resource_texture(s_fishJournalRuleResource));
        addPicture(MULTI_CHAR('hd_hsrl'),
            JGeometry::TBox2<f32>(0.0f, 421.0f, 608.0f, 425.0f),
            resource_texture(s_fishJournalRuleResource));
        addPicture(MULTI_CHAR('hd_hsbk'),
            JGeometry::TBox2<f32>(193.0f, 32.0f, 654.0f, 416.0f),
            resource_texture(s_collectParchmentResource));
        addPicture(MULTI_CHAR('hd_hsdt'),
            JGeometry::TBox2<f32>(229.0f, 48.0f, 590.0f, 68.0f),
            resource_texture(s_fishJournalDividerResource), 135);
        addPicture(MULTI_CHAR('hd_hsdb'),
            JGeometry::TBox2<f32>(229.0f, 385.0f, 590.0f, 405.0f),
            resource_texture(s_fishJournalDividerResource), 90);
        addPicture(MULTI_CHAR('hd_hsbn'),
            JGeometry::TBox2<f32>(-56.0f, 16.0f, 188.0f, 55.0f),
            resource_texture(s_collectBannerResource));

        auto* title = JKR_NEW J2DTextBox(MULTI_CHAR('hd_hstt'),
            JGeometry::TBox2<f32>(-46.0f, 23.0f, 178.0f, 59.0f), nullptr,
            localized_label(MenuLabel::Skills).c_str(), 512, HBIND_CENTER, VBIND_CENTER);
        title->setFont(mDoExt_getMesgFont());
        title->setFontSize(20.0f, 20.0f);
        title->setCharSpace(0.0f);
        title->setFontColor(JUtility::TColor(245, 245, 238, 255),
            JUtility::TColor(255, 255, 255, 255));
        group->appendChild(title);

        ResTIMG const* rowTexture = resource_texture(s_collectMenuButtonResource);
        ResTIMG const* scrollTexture = menu->field_0x94[0] != nullptr &&
            menu->field_0x94[0]->getTexture(0) != nullptr ?
            menu->field_0x94[0]->getTexture(0)->getTexInfo() : nullptr;
        for (int index = 0; index < 8; ++index) {
            const auto bounds = hidden_skill_row_bounds(index, count);
            addPicture(MULTI_CHAR('hd_hs00') + index, bounds, rowTexture);
            addPicture(MULTI_CHAR('hd_hi00') + index,
                JGeometry::TBox2<f32>(bounds.i.x + 13.0f, bounds.i.y + 5.0f,
                    bounds.i.x + 43.0f, bounds.f.y - 5.0f), scrollTexture);
            auto* ordinal = JKR_NEW J2DTextBox(MULTI_CHAR('hd_ho00') + index,
                JGeometry::TBox2<f32>(bounds.i.x + 51.0f, bounds.i.y + 3.0f,
                    bounds.f.x - 5.0f, bounds.i.y + 20.0f), nullptr,
                "", 96, HBIND_LEFT, VBIND_CENTER);
            ordinal->setFont(mDoExt_getMesgFont());
            ordinal->setFontSize(11.0f, 11.0f);
            group->appendChild(ordinal);
            auto* name = JKR_NEW J2DTextBox(MULTI_CHAR('hd_hn00') + index,
                JGeometry::TBox2<f32>(bounds.i.x + 61.0f, bounds.i.y + 18.0f,
                    bounds.f.x - 5.0f, bounds.f.y - 2.0f), nullptr,
                "", 96, HBIND_LEFT, VBIND_CENTER);
            name->setFont(mDoExt_getMesgFont());
            name->setFontSize(13.5f, 13.5f);
            group->appendChild(name);
        }

        addPicture(MULTI_CHAR('hd_hsim'),
            JGeometry::TBox2<f32>(247.0f, 72.0f, 575.0f, 272.0f),
            resource_texture(s_hiddenSkillPanelResources[0]));
        auto* detailName = JKR_NEW J2DTextBox(MULTI_CHAR('hd_hsdn'),
            JGeometry::TBox2<f32>(248.0f, 278.0f, 582.0f, 316.0f), nullptr,
            "", 96, HBIND_LEFT, VBIND_CENTER);
        detailName->setFont(mDoExt_getMesgFont());
        detailName->setFontSize(21.0f, 21.0f);
        detailName->setFontColor(JUtility::TColor(91, 58, 19, 255),
            JUtility::TColor(132, 88, 28, 255));
        group->appendChild(detailName);
        auto* description = JKR_NEW J2DTextBox(MULTI_CHAR('hd_hsds'),
            JGeometry::TBox2<f32>(250.0f, 321.0f, 583.0f, 397.0f), nullptr,
            "", 1024, HBIND_LEFT, VBIND_TOP);
        description->setFont(mDoExt_getMesgFont());
        description->setFontSize(12.0f, 12.0f);
        description->setLineSpace(16.0f);
        description->setFontColor(JUtility::TColor(83, 56, 21, 255),
            JUtility::TColor(125, 86, 31, 255));
        group->appendChild(description);
        for (int index = 0; index < 12; ++index) {
            if (J2DPicture* icon = addPicture(MULTI_CHAR('hd_hx00') + index,
                    JGeometry::TBox2<f32>(0.0f, 0.0f, 16.0f, 16.0f),
                    menu_face_button_texture(true))) {
                icon->hide();
            }
        }

        addPicture(MULTI_CHAR('hd_hsfl'),
            JGeometry::TBox2<f32>(612.5f, 12.0f, 684.5f, 78.0f),
            resource_texture(s_fileSelectPromptFlourishResource), 220);
        addPicture(MULTI_CHAR('hd_hsab'),
            JGeometry::TBox2<f32>(634.0f, 17.0f, 666.0f, 49.0f),
            menu_face_button_texture(true));
        addPicture(MULTI_CHAR('hd_hsbb'),
            JGeometry::TBox2<f32>(622.0f, 40.0f, 654.0f, 72.0f),
            menu_face_button_texture(false));
        group->appendChild(make_hd_prompt_label(MULTI_CHAR('hd_hsbt'),
            JGeometry::TBox2<f32>(549.0f, 44.0f, 618.0f, 68.0f),
            "Back"));
    }

    if (menu->mpParent != nullptr) menu->mpParent->hide();
    // Essentials draws this pane directly from its cursor hook, ignoring the parent.
    if (extended && menu->mpLetterParent[6] != nullptr) menu->mpLetterParent[6]->hide();
    if (menu->mpIconScreen != nullptr) menu->mpIconScreen->hide();
    menu->setAButtonString(0);

    fit_collection_submenu_overlay(group, MULTI_CHAR('hd_hsbg'),
        MULTI_CHAR('hd_hsru'), MULTI_CHAR('hd_hsrl'));

    for (int index = 0; index < 8; ++index) {
        const bool unlocked = index < count;
        J2DPane* framePane = group->search(MULTI_CHAR('hd_hs00') + index);
        auto* frame = as_picture(framePane);
        J2DPane* icon = group->search(MULTI_CHAR('hd_hi00') + index);
        auto* ordinal = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_ho00') + index));
        auto* name = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_hn00') + index));
        if (unlocked) {
            if (framePane != nullptr) framePane->show();
            if (icon != nullptr) icon->show();
            if (ordinal != nullptr) {
                if (extended) {
                    menu->mpString->getString(index == count - 1 ? 1707 : (index == 6 ? 1732 : 1701 + index),
                        ordinal, nullptr, nullptr, nullptr, 0);
                } else {
                    ordinal->setString(96, text_box_string(menu->mpFTagPicture[index][0]));
                }
                ordinal->show();
            }
            if (name != nullptr) {
                if (extended && index == count - 1) {
                    menu->mpString->getString(1730, name, nullptr, nullptr, nullptr, 0);
                } else {
                    name->setString(96, text_box_string(menu->mpFTagPicture[index][2]));
                }
                name->show();
            }
            const bool selected = index == hidden_skill_selected(menu);
            if (frame != nullptr) {
                frame->setBlackWhite(
                    selected ? JUtility::TColor(35, 35, 22, 255) : JUtility::TColor(5, 5, 3, 255),
                    selected ? JUtility::TColor(226, 224, 185, 255) : JUtility::TColor(112, 112, 75, 255));
            }
            const JUtility::TColor dark = selected ?
                JUtility::TColor(245, 244, 225, 255) : JUtility::TColor(190, 188, 168, 255);
            const JUtility::TColor light = selected ?
                JUtility::TColor(255, 255, 245, 255) : JUtility::TColor(225, 222, 198, 255);
            if (ordinal != nullptr) ordinal->setFontColor(dark, light);
            if (name != nullptr) name->setFontColor(dark, light);
        } else {
            if (framePane != nullptr) framePane->hide();
            if (icon != nullptr) icon->hide();
            if (ordinal != nullptr) ordinal->hide();
            if (name != nullptr) name->hide();
        }
    }

    const int selected = hidden_skill_selected(menu);
    const bool extraSelected = extended && selected == count - 1;
    if (auto* image = as_picture(group->search(MULTI_CHAR('hd_hsim')))) {
        if (extraSelected) {
            image->hide(); // No borrowed or misleading vanilla skill artwork.
        } else if (ResTIMG const* texture = resource_texture(s_hiddenSkillPanelResources[selected])) {
            image->changeTexture(texture, 0);
            image->show();
        }
    }
    if (auto* name = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_hsdn')))) {
        name->move(248.0f, extraSelected ? 104.0f : 278.0f);
        if (extraSelected) menu->mpString->getString(1730, name, nullptr, nullptr, nullptr, 0);
        else name->setString(96, text_box_string(menu->mpFTagPicture[selected][2]));
    }
    if (auto* description = static_cast<J2DTextBox*>(group->search(MULTI_CHAR('hd_hsds')))) {
        description->move(250.0f, extraSelected ? 152.0f : 321.0f);
        description->resize(333.0f, extraSelected ? 220.0f : 76.0f);
        menu->mpString->getString(extraSelected ? 1731 : kHiddenSkillDescriptionIds[selected],
            description, nullptr, nullptr, nullptr, 0);
        update_hidden_skill_inline_icons(menu, group, description);
    }
    update_menu_face_button(menu->mpMenuScreen, MULTI_CHAR('hd_hsab'), true);
    update_menu_face_button(menu->mpMenuScreen, MULTI_CHAR('hd_hsbb'), false);
    position_hidden_skill_cursor(menu, group);
}

HookAction before_skill_wait_move(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Skill_c*>(args, 0);
    if (menu == nullptr || menu->mpArchive == nullptr) return HOOK_CONTINUE;
    if (hidden_skills_use_native_menu(menu)) return HOOK_CONTINUE;
    if (menu == nullptr) return HOOK_CONTINUE;
    if (s_hiddenSkillInput.menu != menu) {
        s_hiddenSkillInput = {};
        s_hiddenSkillInput.menu = menu;
    }
    const bool dpadUpHeld = mDoCPd_c::getHoldUp(PAD_1) != 0;
    const bool dpadDownHeld = mDoCPd_c::getHoldDown(PAD_1) != 0;
    const bool dpadUpTrig = dpadUpHeld && !s_hiddenSkillInput.dpadUpHeld;
    const bool dpadDownTrig = dpadDownHeld && !s_hiddenSkillInput.dpadDownHeld;
    s_hiddenSkillInput.dpadUpHeld = dpadUpHeld;
    s_hiddenSkillInput.dpadDownHeld = dpadDownHeld;
    if (mDoGph_gInf_c::getFader()->getStatus() == 1) {
        if (mDoCPd_c::getTrigB(PAD_1)) {
            menu->mpDrawCursor->offPlayAnime(0);
            menu->mStatus = 3;
        } else {
            const bool extended = hidden_skill_essentials_entry(menu);
            const int selected = hidden_skill_selected(menu);
            int next = selected;
            const bool up = dpadUpTrig || (!dpadUpHeld &&
                menu->mpStick != nullptr && menu->mpStick->checkUpTrigger());
            const bool down = dpadDownTrig || (!dpadDownHeld &&
                menu->mpStick != nullptr && menu->mpStick->checkDownTrigger());
            if (up && next > 0) --next;
            if (down && next + 1 < hidden_skill_visible_count(menu)) ++next;
            if (next != selected) {
                if (extended) s_hiddenSkillInput.selected = next;
                else {
                    menu->mIndex = static_cast<u8>(next);
                    menu->changeActiveColor();
                }
                Z2GetAudioMgr()->seStart(Z2SE_SY_CURSOR_ITEM, nullptr, 0, 0,
                    1.0f, 1.0f, -1.0f, -1.0f, 0);
            }
        }
    }
    return HOOK_SKIP_ORIGINAL;
}

// Own the extended menu input above wait_move: this avoids competing with
// Essentials' private eighth-row selection and is independent of hook order.
HookAction before_skill_move(ModContext* ctx, void* args, void* result, void* user) {
    auto* menu = mods::arg<dMenu_Skill_c*>(args, 0);
    if (!hidden_skill_essentials_entry(menu) || hidden_skills_use_native_menu(menu))
        return HOOK_CONTINUE;
    before_skill_wait_move(ctx, args, result, user);
    return HOOK_SKIP_ORIGINAL;
}

void after_skill_create(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Skill_c*>(args, 0);
    s_hiddenSkillInput = {};
    s_hiddenSkillInput.menu = menu;
    if (menu == nullptr || menu->mpArchive == nullptr) return;
    if (hidden_skills_use_native_menu(menu)) return;
    if (menu != nullptr) {
        apply_collection_submenu_button_layout(menu->mpIconScreen,
            menu->mpArchive, menu->mpString);
        ensure_hidden_skills_overlay(menu);
    }
}

void after_skill_move(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Skill_c*>(args, 0);
    if (menu == nullptr || menu->mpArchive == nullptr) return;
    if (hidden_skills_use_native_menu(menu)) return;
    if (menu == nullptr) return;
    ensure_hidden_skills_overlay(menu);
#if TARGET_PC
    if (s_menuPointerBeginContext == nullptr || s_menuPointerState == nullptr ||
        s_menuPointerSetHoverTarget == nullptr || s_menuPointerConsumeClick == nullptr) return;
    s_menuPointerBeginContext(dusk::menu_pointer::Context::Collection);
    const auto& pointer = s_menuPointerState();
    if (!pointer.valid) return;
    for (int index = 0; index < hidden_skill_visible_count(menu); ++index) {
        J2DPane* row = menu->mpMenuScreen != nullptr ?
            menu->mpMenuScreen->search(MULTI_CHAR('hd_hs00') + index) : nullptr;
        const auto bounds = collection_submenu_global_bounds(row);
        if (pointer.x < bounds.i.x || pointer.x > bounds.f.x ||
            pointer.y < bounds.i.y || pointer.y > bounds.f.y) continue;
        s_menuPointerSetHoverTarget(
            static_cast<dusk::menu_pointer::TargetId>(0x700 + index));
        if (hidden_skill_selected(menu) != index) {
            if (hidden_skill_essentials_entry(menu)) s_hiddenSkillInput.selected = index;
            else {
                menu->mIndex = static_cast<u8>(index);
                menu->changeActiveColor();
            }
        }
        s_menuPointerConsumeClick();
        break;
    }
#endif
}

constexpr const char* kGoldenBugTextureNames[MAX_INSECT_NUM] = {
    "ari_osu_00.bti", "ari_mesu_00.bti",
    "kagero_osu_00.bti", "kagero_mesu_00.bti",
    "kabuto_osu_00.bti", "kabuto_mesu_00.bti",
    "kamakiri_osu_00.bti", "kamakiri_mesu_00.bti",
    "kuwagata_osu_00.bti", "kuwagata_mesu_00.bti",
    "dangomushi_osu_00.bti", "dangomushi_mesu_00.bti",
    "chocho_osu_00.bti", "chocho_mesu_00.bti",
    "tentomushi_osu_00.bti", "tentomushi_mesu_00.bti",
    "katatumuri_osu_00.bti", "katatumuri_mesu_00.bti",
    "nanahushi_osu_00.bti", "nanahushi_mesu_00.bti",
    "batta_osu_00.bti", "batta_mesu_00.bti",
    "tonbo_osu_00.bti", "tonbo_mesu_00.bti",
};

constexpr const char* kGoldenBugSpecies[12] = {
    "ant", "dayfly", "beetle",
    "mantis", "stag beetle", "pill bug",
    "butterfly", "ladybug", "snail",
    "phasmid", "grasshopper", "dragonfly",
};

JGeometry::TBox2<f32> golden_bug_slot_bounds(int index) {
    // Center the complete six-column grid between the parchment's left edge
    // and the details divider.  Keeping this offset in the shared bounds
    // helper moves the art, cursor anchors, native hit panes, and pointer hit
    // targets together.
    constexpr f32 centersX[6] = {-4.0f, 60.0f, 144.0f, 208.0f, 292.0f, 356.0f};
    constexpr f32 centersY[4] = {123.0f, 199.0f, 275.0f, 351.0f};
    const f32 x = centersX[index % 6];
    const f32 y = centersY[index / 6];
    return JGeometry::TBox2<f32>(x - 24.0f, y - 24.0f, x + 24.0f, y + 24.0f);
}

void position_golden_bug_cursor(dMenu_Insect_c* menu, J2DPane* group) {
    if (menu == nullptr || group == nullptr || menu->mpDrawCursor == nullptr) return;
    const int selected = menu->field_0xf4 + menu->field_0xf5 * 6;
    J2DPane* frame = group->search(MULTI_CHAR('hd_gs00') + selected);
    if (frame == nullptr) return;
    // The cursor corner pictures contain transparent inner bearings. Pull
    // their anchors slightly inside the slot bounds so the visible yellow
    // strokes nearly touch the frame, as they do in TPHD.
    position_cursor_outside_frame(menu->mpDrawCursor, frame, -3.0f, -3.0f);
}

HookAction before_insect_wait_move(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Insect_c*>(args, 0);
    if (menu == nullptr) return HOOK_CONTINUE;

    // Agitha's gift-selection mode depends on the native A-button detail
    // transition to open the Give/Don't Give prompt and report the selected
    // insect back to the event.  Only suppress that transition for the
    // ordinary collection journal.
    if (menu->field_0xf6 == 1) return HOOK_CONTINUE;

    // Golden Bugs is now a single-page journal. Preserve native close and
    // directional navigation, but deliberately omit the old A-button detail
    // transition because the details are already visible on the page.
    if (mDoGph_gInf_c::getFader()->getStatus() == 1) {
        if (mDoCPd_c::getTrigB(PAD_1) || menu->field_0xf7 == 0) {
            if (mDoCPd_c::getTrigB(PAD_1) && menu->field_0xf6 == 1) {
                dMeter2Info_setInsectSelectType(0);
            }
            menu->mStatus = 3;
            menu->mpDrawCursor->offPlayAnime(0);
        } else {
            menu->cursorMove();
        }
    }
    return HOOK_SKIP_ORIGINAL;
}

void ensure_golden_bugs_overlay(dMenu_Insect_c* menu) {
    if (menu == nullptr || menu->mpScreen == nullptr || menu->mpArchive == nullptr) {
        return;
    }

    J2DPane* group = menu->mpScreen->search(MULTI_CHAR('hd_gbov'));
    if (group == nullptr) {
        group = JKR_NEW J2DPane(MULTI_CHAR('hd_gbov'),
            JGeometry::TBox2<f32>(0.0f, 0.0f, 608.0f,
                kCollectionSubmenuCanvasHeight));
        menu->mpScreen->appendChild(group);

        auto addPicture = [group](u64 tag, const JGeometry::TBox2<f32>& bounds,
                              ResTIMG const* texture, u8 alpha = 255) -> J2DPicture* {
            if (texture == nullptr) return nullptr;
            auto* picture = JKR_NEW J2DPicture(tag, bounds, texture, nullptr);
            configure_hd_picture(picture);
            picture->setAlpha(alpha);
            group->appendChild(picture);
            return picture;
        };

        addPicture(MULTI_CHAR('hd_gbbg'),
            JGeometry::TBox2<f32>(0.0f, 0.0f, 608.0f, 448.0f),
            resource_texture(s_collectBackgroundResource));
        addPicture(MULTI_CHAR('hd_gbru'),
            JGeometry::TBox2<f32>(0.0f, 22.0f, 608.0f, 26.0f),
            resource_texture(s_fishJournalRuleResource));
        addPicture(MULTI_CHAR('hd_gbrl'),
            JGeometry::TBox2<f32>(0.0f, 421.0f, 608.0f, 425.0f),
            resource_texture(s_fishJournalRuleResource));
        addPicture(MULTI_CHAR('hd_gbbk'),
            JGeometry::TBox2<f32>(-58.0f, 32.0f, 666.0f, 416.0f),
            resource_texture(s_collectParchmentResource));
        addPicture(MULTI_CHAR('hd_gbbn'),
            JGeometry::TBox2<f32>(-56.0f, 16.0f, 188.0f, 55.0f),
            resource_texture(s_collectBannerResource));

        auto* title = JKR_NEW J2DTextBox(MULTI_CHAR('hd_gbtt'),
            JGeometry::TBox2<f32>(-46.0f, 23.0f, 178.0f, 59.0f), nullptr,
            localized_label(MenuLabel::GoldenBugs).c_str(), 512, HBIND_CENTER, VBIND_CENTER);
        title->setFont(mDoExt_getMesgFont());
        title->setFontSize(20.0f, 20.0f);
        title->setCharSpace(0.0f);
        title->setFontColor(JUtility::TColor(245, 245, 238, 255),
            JUtility::TColor(255, 255, 255, 255));
        group->appendChild(title);

        ResTIMG const* frameTexture = resource_texture(s_collectEquipmentFrameResource);
        ResTIMG const* agithaTexture = collection_submenu_texture(menu->mpArchive, "ageha_01.bti");
        // TPHD joins every male/female pair with a small ornamental band.
        // Insert these first so the slot frames mask the ends and the band
        // reads as one continuous paired control instead of a loose divider.
        for (int row = 0; row < 4; ++row) {
            for (int pair = 0; pair < 3; ++pair) {
                const int leftIndex = row * 6 + pair * 2;
                const JGeometry::TBox2<f32> left = golden_bug_slot_bounds(leftIndex);
                const JGeometry::TBox2<f32> right = golden_bug_slot_bounds(leftIndex + 1);
                const f32 centerY = (left.i.y + left.f.y) * 0.5f;
                if (J2DPicture* band = addPicture(
                        MULTI_CHAR('hd_gc00') + row * 3 + pair,
                        JGeometry::TBox2<f32>(left.f.x - 3.0f, centerY - 8.0f,
                            right.i.x + 3.0f, centerY + 8.0f),
                        resource_texture(s_goldenBugConnectorResource), 225)) {
                    band->setBlackWhite(JUtility::TColor(55, 35, 13, 255),
                        JUtility::TColor(139, 96, 43, 255));
                }
            }
        }
        for (int index = 0; index < MAX_INSECT_NUM; ++index) {
            const JGeometry::TBox2<f32> bounds = golden_bug_slot_bounds(index);
            if (J2DPicture* frame = addPicture(MULTI_CHAR('hd_gs00') + index,
                    bounds, frameTexture)) {
                frame->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
                    JUtility::TColor(112, 78, 35, 255));
            }
            const JGeometry::TBox2<f32> iconBounds(
                bounds.i.x + 4.0f, bounds.i.y + 4.0f,
                bounds.f.x - 4.0f, bounds.f.y - 4.0f);
            addPicture(MULTI_CHAR('hd_gi00') + index, iconBounds,
                collection_submenu_texture(menu->mpArchive,
                    kGoldenBugTextureNames[index]));
            addPicture(MULTI_CHAR('hd_ga00') + index,
                JGeometry::TBox2<f32>(bounds.i.x - 8.0f, bounds.i.y - 10.0f,
                    bounds.i.x + 16.0f, bounds.i.y + 14.0f), agithaTexture);
        }

        addPicture(MULTI_CHAR('hd_gbdv'),
            JGeometry::TBox2<f32>(402.0f, 88.0f, 408.0f, 340.0f),
            resource_texture(s_fishJournalSeamResource), 115);
        addPicture(MULTI_CHAR('hd_gbic'),
            JGeometry::TBox2<f32>(472.0f, 92.0f, 536.0f, 156.0f),
            collection_submenu_texture(menu->mpArchive,
                kGoldenBugTextureNames[0]));
        addPicture(MULTI_CHAR('hd_gbdr'),
            JGeometry::TBox2<f32>(432.0f, 194.0f, 574.0f, 218.0f),
            resource_texture(s_fishJournalDividerResource), 190);

        auto* name = JKR_NEW J2DTextBox(MULTI_CHAR('hd_gbnm'),
            JGeometry::TBox2<f32>(448.0f, 158.0f, 582.0f, 192.0f), nullptr,
            "", 64, HBIND_LEFT, VBIND_CENTER);
        name->setFont(mDoExt_getSubFont());
        name->setFontSize(18.0f, 18.0f);
        name->setFontColor(JUtility::TColor(91, 58, 19, 255),
            JUtility::TColor(132, 88, 28, 255));
        group->appendChild(name);
        addPicture(MULTI_CHAR('hd_gbsm'),
            JGeometry::TBox2<f32>(420.0f, 159.0f, 448.0f, 187.0f),
            resource_texture(s_goldenBugMaleResource));
        addPicture(MULTI_CHAR('hd_gbsf'),
            JGeometry::TBox2<f32>(420.0f, 159.0f, 448.0f, 187.0f),
            resource_texture(s_goldenBugFemaleResource));

        auto* description = JKR_NEW J2DTextBox(MULTI_CHAR('hd_gbds'),
            JGeometry::TBox2<f32>(420.0f, 224.0f, 592.0f, 328.0f), nullptr,
            "", 512, HBIND_LEFT, VBIND_TOP);
        description->setFont(mDoExt_getMesgFont());
        description->setFontSize(11.5f, 11.5f);
        description->setLineSpace(15.0f);
        description->setFontColor(JUtility::TColor(83, 56, 21, 255),
            JUtility::TColor(125, 86, 31, 255));
        group->appendChild(description);

        addPicture(MULTI_CHAR('hd_gbfl'),
            JGeometry::TBox2<f32>(612.5f, 12.0f, 684.5f, 78.0f),
            resource_texture(s_fileSelectPromptFlourishResource), 220);
        addPicture(MULTI_CHAR('hd_gbab'),
            JGeometry::TBox2<f32>(634.0f, 17.0f, 666.0f, 49.0f),
            menu_face_button_texture(true));
        addPicture(MULTI_CHAR('hd_gbbb'),
            JGeometry::TBox2<f32>(622.0f, 40.0f, 654.0f, 72.0f),
            menu_face_button_texture(false));
        group->appendChild(make_hd_prompt_label(MULTI_CHAR('hd_gbbt'),
            JGeometry::TBox2<f32>(549.0f, 44.0f, 618.0f, 68.0f),
            "Back"));

        // Agitha's gift flow keeps the journal visible and places its question
        // below the bug grid, matching TPHD instead of opening the centered
        // GameCube description card over the collection.
        addPicture(MULTI_CHAR('hd_gbqp'),
            JGeometry::TBox2<f32>(16.0f, 386.0f, 374.0f, 434.0f),
            resource_texture(s_midnaChoiceRowResource), 238);
        auto* question = JKR_NEW J2DTextBox(MULTI_CHAR('hd_gbqt'),
            JGeometry::TBox2<f32>(36.0f, 390.0f, 360.0f, 430.0f), nullptr,
            "Give this bug?", 48, HBIND_LEFT, VBIND_CENTER);
        question->setFont(mDoExt_getMesgFont());
        question->setFontSize(15.0f, 15.0f);
        question->setCharSpace(0.0f);
        question->setFontColor(JUtility::TColor(246, 246, 240, 255),
            JUtility::TColor(255, 255, 255, 255));
        group->appendChild(question);

        auto* confirm = make_hd_prompt_label(MULTI_CHAR('hd_gbat'),
            JGeometry::TBox2<f32>(540.0f, 21.0f, 630.0f, 45.0f),
            "Confirm", HBIND_RIGHT);
        group->appendChild(confirm);
    }

    // The HD replacement owns the base screen and prompt cluster. Native
    // explanation overlays still draw normally after A is pressed.
    if (menu->mpParent != nullptr) menu->mpParent->hide();
    if (menu->mpIconScreen != nullptr) menu->mpIconScreen->hide();

    fit_collection_submenu_overlay(group, MULTI_CHAR('hd_gbbg'),
        MULTI_CHAR('hd_gbru'), MULTI_CHAR('hd_gbrl'));

    const int selected = menu->field_0xf4 + menu->field_0xf5 * 6;
    for (int index = 0; index < MAX_INSECT_NUM; ++index) {
        const bool caught = menu->isGetInsect(index % 6, index / 6);
        const bool given = menu->isGiveInsect(index % 6, index / 6);
        if (J2DPane* icon = group->search(MULTI_CHAR('hd_gi00') + index)) {
            caught ? icon->show() : icon->hide();
        }
        if (J2DPane* marker = group->search(MULTI_CHAR('hd_ga00') + index)) {
            given ? marker->show() : marker->hide();
        }
        if (menu->mpINSParent[index] != nullptr) {
            J2DPane* hitPane = menu->mpINSParent[index]->getPanePtr();
            if (hitPane != nullptr) {
                const auto bounds = golden_bug_slot_bounds(index);
                hitPane->resize(bounds.getWidth(), bounds.getHeight());
                hitPane->move(bounds.i.x, bounds.i.y);
            }
        }
    }

    const bool selectedCaught = menu->isGetInsect(menu->field_0xf4, menu->field_0xf5);
    J2DPicture* detailIcon = as_picture(group->search(MULTI_CHAR('hd_gbic')));
    auto* detailName = static_cast<J2DTextBox*>(
        group->search(MULTI_CHAR('hd_gbnm')));
    auto* description = static_cast<J2DTextBox*>(
        group->search(MULTI_CHAR('hd_gbds')));
    J2DPane* maleSymbol = group->search(MULTI_CHAR('hd_gbsm'));
    J2DPane* femaleSymbol = group->search(MULTI_CHAR('hd_gbsf'));
    if (selectedCaught) {
        ResTIMG const* selectedTexture = collection_submenu_texture(menu->mpArchive,
            kGoldenBugTextureNames[selected]);
        if (detailIcon != nullptr && selectedTexture != nullptr) {
            detailIcon->changeTexture(selectedTexture, 0);
            detailIcon->show();
        }
        if (detailName != nullptr) {
            detailName->setString(64, kGoldenBugSpecies[(selected / 2)]);
            detailName->show();
        }
        const bool female = (selected & 1) != 0;
        if (maleSymbol != nullptr) female ? maleSymbol->hide() : maleSymbol->show();
        if (femaleSymbol != nullptr) female ? femaleSymbol->show() : femaleSymbol->hide();
        if (description != nullptr && menu->mpString != nullptr) {
            menu->mpString->getString(menu->getInsectItemID(menu->field_0xf4,
                    menu->field_0xf5) + 0x265,
                description, nullptr, nullptr, nullptr, 0);
            description->show();
        }
        if (J2DPane* divider = group->search(MULTI_CHAR('hd_gbdr'))) divider->show();
    } else {
        if (detailIcon != nullptr) detailIcon->hide();
        if (detailName != nullptr) detailName->hide();
        if (maleSymbol != nullptr) maleSymbol->hide();
        if (femaleSymbol != nullptr) femaleSymbol->hide();
        if (description != nullptr) description->hide();
        if (J2DPane* divider = group->search(MULTI_CHAR('hd_gbdr'))) divider->hide();
    }

    const bool giftMode = menu->field_0xf6 == 1;
    const bool selectedAlreadyGiven = menu->isGiveInsect(
        menu->field_0xf4, menu->field_0xf5);
    const bool confirmationVisible = giftMode && !selectedAlreadyGiven &&
        menu->field_0xf3 != 0;
    const u8 confirmationAlpha = menu->mpExpParent != nullptr ?
        static_cast<u8>(std::clamp(menu->mpExpParent->getAlphaRate(), 0.0f, 1.0f) *
            255.0f) : 255;
    for (const u64 tag : {MULTI_CHAR('hd_gbqp'), MULTI_CHAR('hd_gbqt')}) {
        if (J2DPane* pane = group->search(tag)) {
            if (confirmationVisible) {
                pane->setAlpha(confirmationAlpha);
                pane->show();
            } else {
                pane->hide();
            }
        }
    }
    for (const u64 tag : {MULTI_CHAR('hd_gbab'), MULTI_CHAR('hd_gbat')}) {
        if (J2DPane* pane = group->search(tag)) {
            giftMode ? pane->show() : pane->hide();
        }
    }

    update_menu_face_button(menu->mpScreen, MULTI_CHAR('hd_gbab'), true);
    update_menu_face_button(menu->mpScreen, MULTI_CHAR('hd_gbbb'), false);
    menu->setAButtonString(0);
    position_golden_bug_cursor(menu, group);
}

void after_insect_create(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Insect_c*>(args, 0);
    if (menu != nullptr) {
        apply_collection_submenu_button_layout(menu->mpIconScreen,
            menu->mpArchive, menu->mpString);
        ensure_golden_bugs_overlay(menu);
    }
}

void after_insect_move(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Insect_c*>(args, 0);
    if (menu == nullptr) return;
    ensure_golden_bugs_overlay(menu);

#if TARGET_PC
    if (s_menuPointerBeginContext == nullptr || s_menuPointerState == nullptr ||
        s_menuPointerSetHoverTarget == nullptr || s_menuPointerConsumeClick == nullptr) {
        return;
    }
    s_menuPointerBeginContext(dusk::menu_pointer::Context::Collection);
    const dusk::menu_pointer::State& pointer = s_menuPointerState();
    if (!pointer.valid || menu->mpScreen == nullptr) return;
    J2DPane* group = menu->mpScreen->search(MULTI_CHAR('hd_gbov'));
    if (group == nullptr) return;
    for (int index = 0; index < MAX_INSECT_NUM; ++index) {
        J2DPane* slot = group->search(MULTI_CHAR('hd_gs00') + index);
        const auto bounds = collection_submenu_global_bounds(slot);
        constexpr f32 padding = 6.0f;
        if (pointer.x < bounds.i.x - padding || pointer.x > bounds.f.x + padding ||
            pointer.y < bounds.i.y - padding || pointer.y > bounds.f.y + padding) {
            continue;
        }
        s_menuPointerSetHoverTarget(
            static_cast<dusk::menu_pointer::TargetId>(0x600 + index));
        if (menu->field_0xf4 != index % 6 || menu->field_0xf5 != index / 6) {
            menu->field_0xf4 = index % 6;
            menu->field_0xf5 = index / 6;
            position_golden_bug_cursor(menu, group);
            menu->setAButtonString(0);
        }
        s_menuPointerConsumeClick();
        break;
    }
#endif
}

void after_collect_move(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Collect2D_c*>(args, 0);
    if (s_collectionScreen.root != nullptr) {
        apply_collection_screen(menu);
        return;
    }
    refresh_collect_menu_frames(menu);

}

#if defined(_WIN32)
void after_collect_wide(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Collect2D_c*>(args, 0);
    if (s_collectionScreen.root != nullptr) {
        apply_collection_screen(menu);
        return;
    }
    if (menu == nullptr || menu != s_activeCollectMenu ||
        menu->mpScreen == nullptr) {
        return;
    }

    // menuCollectWide() is Windows' final layout reset before mpScreen draws.
    // Anchor and reveal the replacement here so neither initial entry nor a
    // return from Letters/Fish Journal can render its pre-widescreen position.
    anchor_collect_title_panel();
    if (s_collectTitleFrame != nullptr) {
        s_collectTitleFrame->show();
    }
    if (s_collectTitleLabel != nullptr) {
        s_collectTitleLabel->show();
    }
    s_collectLayoutReady = true;
}
#endif

HookAction before_collect_draw(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Collect2D_c*>(args, 0);
    apply_collection_target_button(menu);
    if (s_collectionScreen.root != nullptr) {
        apply_collection_screen(menu);
        refresh_collect_prompt_width(menu->getIconScreen());
        return HOOK_CONTINUE;
    }
    if (menu != nullptr && menu->mpScreen != nullptr) {
        // Native Collection animation restores the stone rails after _move.
        // Reassert the exact replacement immediately before it is rendered.
        style_collect_edge_rules(menu->mpScreen);
        refresh_collect_prompt_width(menu->getIconScreen());
#if defined(_WIN32)
        // The post-menuCollectWide hook below will reveal these only after the
        // final Windows transform has been applied for this exact frame.
        if (s_collectTitleFrame != nullptr) {
            s_collectTitleFrame->hide();
        }
        if (s_collectTitleLabel != nullptr) {
            s_collectTitleLabel->hide();
        }
#else
        anchor_collect_title_panel();
        if (!s_collectLayoutReady) {
            if (s_collectTitleFrame != nullptr) {
                s_collectTitleFrame->show();
            }
            if (s_collectTitleLabel != nullptr) {
                s_collectTitleLabel->show();
            }
            s_collectLayoutReady = true;
        }
#endif
    }
    return HOOK_CONTINUE;
}

HookAction before_letter_draw(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Letter_c*>(args, 0);
    ensure_letters_overlay(menu);
    refresh_collect_prompt_width(menu != nullptr ? menu->mpIconScreen : nullptr);
    return HOOK_CONTINUE;
}

HookAction before_fishing_draw(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Fishing_c*>(args, 0);
    ensure_fish_journal_overlay(menu);
    refresh_collect_prompt_width(menu != nullptr ? menu->mpIconScreen : nullptr);
    return HOOK_CONTINUE;
}

HookAction before_skill_draw(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Skill_c*>(args, 0);
    if (menu == nullptr || menu->mpArchive == nullptr) return HOOK_CONTINUE;
    if (hidden_skills_use_native_menu(menu)) return HOOK_CONTINUE;
    ensure_hidden_skills_overlay(menu);
    refresh_collect_prompt_width(menu != nullptr ? menu->mpIconScreen : nullptr);
    return HOOK_CONTINUE;
}

bool golden_bugs_explanation_active(const dMenu_Insect_c* menu) {
    return menu != nullptr && menu->field_0xf6 == 1 && menu->field_0xf3 != 0;
}

HookAction before_golden_bugs_screen_draw(ModContext*, void* args, void*, void*) {
    auto* screen = mods::arg<J2DScreen*>(args, 0);
    if (golden_bugs_explanation_active(s_activeGoldenBugsDrawMenu) &&
        screen == s_activeGoldenBugsDrawMenu->mpExpScreen)
    {
        // The replacement journal already owns the icon, identity, and body
        // copy.  Suppress only the old centered description screen; the
        // native Yes/No controller remains alive and is drawn separately.
        return HOOK_SKIP_ORIGINAL;
    }
    return HOOK_CONTINUE;
}

HookAction before_insect_draw(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Insect_c*>(args, 0);
    s_activeGoldenBugsDrawMenu = menu;
    ensure_golden_bugs_overlay(menu);
    refresh_collect_prompt_width(menu != nullptr ? menu->mpIconScreen : nullptr);

    // dMenu_Insect draws a second full-screen black veil behind its native
    // description card.  Temporarily zero only the draw-time alpha so the
    // TPHD journal remains bright; restore it immediately afterward because
    // the native open/close state machine still uses this value.
    if (golden_bugs_explanation_active(menu) && menu->mpExpParent != nullptr) {
        s_goldenBugsExplainAlpha = menu->mpExpParent->getAlphaRate();
        s_goldenBugsExplainAlphaSuppressed = true;
        menu->mpExpParent->setAlphaRate(0.0f);
    }
    return HOOK_CONTINUE;
}

void after_insect_draw(ModContext*, void*, void*, void*) {
    if (s_goldenBugsExplainAlphaSuppressed &&
        s_activeGoldenBugsDrawMenu != nullptr &&
        s_activeGoldenBugsDrawMenu->mpExpParent != nullptr)
    {
        s_activeGoldenBugsDrawMenu->mpExpParent->setAlphaRate(
            s_goldenBugsExplainAlpha);
    }
    s_goldenBugsExplainAlpha = 0.0f;
    s_goldenBugsExplainAlphaSuppressed = false;
    s_goldenBugsChoiceDraw = false;
    s_activeGoldenBugsDrawMenu = nullptr;
}

HookAction before_select_cursor_draw(ModContext*, void* args, void*, void*) {
    auto* cursor = mods::arg<dSelect_cursor_c*>(args, 0);
    if (s_activeFileSelect != nullptr &&
        cursor == s_activeFileSelect->mSelIcon) {
        // dSelect_cursor_c::draw() runs update() internally. Reapply the
        // action-panel footprint at the final draw boundary so that update
        // cannot restore the archive's oversized corner spacing.
        position_file_select_cursor(s_activeFileSelect);
    }
    if (cursor == s_activeThreeSelectCursor &&
        s_activeThreeSelectFrame != nullptr) {
        position_cursor_outside_frame(cursor, s_activeThreeSelectFrame,
            s_goldenBugsChoiceDraw ? 0.5f : 4.0f,
            s_goldenBugsChoiceDraw ? 0.5f : 3.0f);
    }
    if (s_activeCollectMenu != nullptr &&
        cursor == s_activeCollectMenu->mpDrawCursor) {
        if (s_collectionScreen.root != nullptr) {
            position_collection_cursor(s_activeCollectMenu);
            return HOOK_CONTINUE;
        }
        // This is the final point before the cursor's four panes render;
        // Collection's animation has already finished moving them here.
        position_collect_footer_cursor(s_activeCollectMenu);
    }
    return HOOK_CONTINUE;
}

HookAction before_three_select_draw(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMsgScrn3Select_c*>(args, 0);
    s_goldenBugsChoiceDraw =
        golden_bugs_explanation_active(s_activeGoldenBugsDrawMenu) &&
        s_activeGoldenBugsDrawMenu != nullptr &&
        menu == s_activeGoldenBugsDrawMenu->mpSelect_c;
    if (s_goldenBugsChoiceDraw &&
        menu == s_activeGoldenBugsDrawMenu->mpSelect_c)
    {
        // Place both Agitha choices directly beneath the persistent right-side
        // details, using the same logical 608x448 canvas as the journal.
        menu->translate(g_drawHIO.mInsectListScreen.mConfirmOptionPosX_4x3 + 550.0f,
            g_drawHIO.mInsectListScreen.mConfirmOptionPosY_4x3 + 187.0f);
    }
    style_three_select_prompt(menu);
    return HOOK_CONTINUE;
}

void refresh_item_bank_cursor(dSelect_cursor_c* cursor);

void after_select_cursor_update(ModContext*, void* args, void*, void*) {
    auto* cursor = mods::arg<dSelect_cursor_c*>(args, 0);
    style_fmap_portal(cursor);
    refresh_item_bank_cursor(cursor);
    if (s_activeFileSelect != nullptr &&
        cursor == s_activeFileSelect->mSelIcon) {
        position_file_select_cursor(s_activeFileSelect);
    }
    // draw() calls update() internally; adjusting before draw would be undone.
    position_dmap_floor_cursor(cursor);
    if (s_activeCollectMenu != nullptr &&
        cursor == s_activeCollectMenu->mpDrawCursor) {
        if (s_collectionScreen.root != nullptr) {
            position_collection_cursor(s_activeCollectMenu);
            return;
        }
        // update() is the last operation that applies the cursor animation
        // and rewrites its corner transforms. Correct the footer geometry
        // only after that work is complete.
        position_collect_footer_cursor(s_activeCollectMenu);
    }
}

HookAction before_fmap_move(ModContext*, void*, void*, void*) {
    // L/LB/L1 is the physical shoulder, not GameCube L (the ZL trigger).
    // Replace native Z only within map input processing, then restore it.
    interface_of_controller_pad& pad = mDoCPd_c::getCpadInfo(PAD_1);
    s_mapPortalHeldOriginal = pad.mButtonFlags;
    s_mapPortalPressedOriginal = pad.mPressedButtonFlags;
    s_mapPortalInputActive = true;
    const bool touchPressed = s_mapTouchPortals.take_pressed();
    pad.mButtonFlags = map_portal_buttons(pad.mButtonFlags, PAD_TRIGGER_Z,
        s_mapLeftHeld || s_mapTouchPortals.held());
    pad.mPressedButtonFlags = map_portal_buttons(pad.mPressedButtonFlags,
        PAD_TRIGGER_Z, s_mapLeftPressed || touchPressed);
    return HOOK_CONTINUE;
}

void after_fmap_move(ModContext*, void*, void*, void*) {
    if (!s_mapPortalInputActive) return;
    auto& pad = mDoCPd_c::getCpadInfo(PAD_1);
    pad.mButtonFlags = restore_menu_shortcut_buttons(pad.mButtonFlags,
        s_mapPortalHeldOriginal, PAD_TRIGGER_Z);
    pad.mPressedButtonFlags = restore_menu_shortcut_buttons(pad.mPressedButtonFlags,
        s_mapPortalPressedOriginal, PAD_TRIGGER_Z);
    s_mapPortalInputActive = false;
}

HookAction before_fmap_draw(ModContext*, void* args, void*, void*) {
    // Prompt strings are rewritten as map zoom state changes, so mirror the
    // current values immediately before every field-map draw.
    auto* map = mods::arg<dMenu_Fmap_c*>(args, 0);
    if (map != nullptr) {
        JKRHeap* previous = map->mpDraw2DTop != nullptr && map->mpDraw2DTop->mpHeap != nullptr ?
            mDoExt_setCurrentHeap(map->mpDraw2DTop->mpHeap) : nullptr;
        apply_fmap_background(map->mpDraw2DBack);
        style_fmap_frame(map->mpDraw2DBack);
        apply_fmap_top(map->mpDraw2DTop);
        refine_fmap_top(map->mpDraw2DTop);
        if (previous != nullptr) mDoExt_setCurrentHeap(previous);
    }
    return HOOK_CONTINUE;
}

struct FmapExplainPaneState {
    J2DPane* pane = nullptr;
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 scaleX = 1.0f;
    f32 scaleY = 1.0f;
};

struct FmapExplainDrawState {
    dMsgScrnExplain_c* screen = nullptr;
    std::array<FmapExplainPaneState, 6> panes{};
};

FmapExplainDrawState s_fmapExplainDraw{};

HookAction before_fmap_explain_draw(ModContext*, void* args, void*, void*) {
    auto* screen = mods::arg<dMsgScrnExplain_c*>(args, 0);
    auto* map = dMenu_Fmap_c::MyClass;
    if (screen == nullptr || map == nullptr || map->mpDraw2DTop == nullptr ||
        map->mpDraw2DTop->mpScrnExplain != screen ||
        s_fmapExplainDraw.screen != nullptr) {
        return HOOK_CONTINUE;
    }

    // The map explanation uses its own renderer, separate from normal Talk
    // dialogue. Scale all three text layers around the same global anchor so
    // coloured runs, glow and shadow keep their native alignment.
    constexpr f32 kTphdWarpTextScale = 0.76f;
    CPaneMgr* managers[] = {
        screen->mpTm_c[0], screen->mpTm_c[1],
        screen->mpTmr_c[0], screen->mpTmr_c[1],
        screen->mpMg_c[0], screen->mpMg_c[1],
    };
    CPaneMgr centerManager;
    J2DPane* anchorPane = screen->mpTm_c[0] != nullptr ?
        screen->mpTm_c[0]->getPanePtr() : nullptr;
    if (anchorPane == nullptr) return HOOK_CONTINUE;
    const Vec anchor = centerManager.getGlobalVtxCenter(anchorPane, false, 0);

    s_fmapExplainDraw.screen = screen;
    for (std::size_t i = 0; i < std::size(managers); ++i) {
        J2DPane* pane = managers[i] != nullptr ? managers[i]->getPanePtr() : nullptr;
        if (pane == nullptr) continue;
        auto& saved = s_fmapExplainDraw.panes[i];
        saved = {pane, pane->getTranslateX(), pane->getTranslateY(),
            pane->getScaleX(), pane->getScaleY()};
        const Vec center = centerManager.getGlobalVtxCenter(pane, false, 0);
        pane->scale(saved.scaleX * kTphdWarpTextScale,
            saved.scaleY * kTphdWarpTextScale);
        const Vec resized = centerManager.getGlobalVtxCenter(pane, false, 0);
        pane->translate(saved.x + anchor.x + (center.x - anchor.x) * kTphdWarpTextScale - resized.x,
            saved.y + anchor.y + (center.y - anchor.y) * kTphdWarpTextScale - resized.y);
    }
    return HOOK_CONTINUE;
}

void after_fmap_explain_draw(ModContext*, void* args, void*, void*) {
    auto* screen = mods::arg<dMsgScrnExplain_c*>(args, 0);
    if (s_fmapExplainDraw.screen != screen) return;
    for (const auto& saved : s_fmapExplainDraw.panes) {
        if (saved.pane == nullptr) continue;
        saved.pane->scale(saved.scaleX, saved.scaleY);
        saved.pane->translate(saved.x, saved.y);
    }
    s_fmapExplainDraw = {};
}

void hide_minimap_on_combined_close();

HookAction before_fmap_next_status(ModContext*, void* args, void*, void*) {
    s_fmapCloseInjected = false;
    auto* map = mods::arg<dMenu_Fmap_c*>(args, 0);
    if (map == s_fmapInputScope && s_fmapBackTriggered &&
        !s_inputGate.blocked() && fmap_accepts_back(map)) {
        auto& pad = mDoCPd_c::getCpadInfo(PAD_1);
        s_fmapCloseOriginalTrig = pad.mPressedButtonFlags;
        // Invoke the native map-close path only at its status check, AFTER
        // cursor movement. It owns the close sound, slide and minimap restore.
        pad.mPressedButtonFlags |= PAD_BUTTON_LEFT;
        if (combined_map_control()) hide_minimap_on_combined_close();
        s_fmapCloseInjected = true;
    }
    return HOOK_CONTINUE;
}

void after_fmap_next_status(ModContext*, void*, void*, void*) {
    if (s_fmapCloseInjected) {
        auto& pad = mDoCPd_c::getCpadInfo(PAD_1);
        pad.mPressedButtonFlags = restore_menu_shortcut_buttons(pad.mPressedButtonFlags,
            s_fmapCloseOriginalTrig, PAD_BUTTON_LEFT);
    }
    s_fmapCloseInjected = false;
    s_fmapCloseOriginalTrig = 0;
}

HookAction before_dmap_next_status(ModContext*, void* args, void* retval, void*) {
    auto* map = mods::arg<dMenu_Dmap_c*>(args, 0);
    if (map != nullptr && map == s_dmapInputScope && s_dmapBackTriggered &&
        !s_inputGate.blocked() && !map->isKeyCheck()) {
        // Use native close/minimap restoration, including its sound and animation.
        if (combined_map_control()) hide_minimap_on_combined_close();
        *static_cast<u8*>(retval) = 1;
        return HOOK_SKIP_ORIGINAL;
    }
    return HOOK_CONTINUE;
}

HookAction before_dmap_draw(ModContext*, void* args, void*, void*) {
    auto* map = mods::arg<dMenu_Dmap_c*>(args, 0);
    if (map != nullptr) {
        apply_dmap_hd_layout(map->mpDrawBg);
    }
    return HOOK_CONTINUE;
}

HookAction before_dmap_bg_draw(ModContext*, void* args, void*, void*) {
    s_dmapDrawing = mods::arg<dMenu_DmapBg_c*>(args, 0);
    begin_compact_dmap(s_dmapDrawing);
    return HOOK_CONTINUE;
}

void after_dmap_wide(ModContext*, void* args, void*, void*) {
    auto* map = mods::arg<dMenu_DmapBg_c*>(args, 0);
    if (map != s_dmapDrawing) return;
    extend_dmap_background(map);
    if (!s_compactDmap.active) return;
    compact_dmap_attachments(map);
    if (auto* hint = map->mBaseScreen->search(MULTI_CHAR('hd_dbak'))) {
        remember_compact_pane(hint);
        add_dmap_back_hint(map, s_compactDmap.scale);
    }
}

void after_dmap_bg_draw(ModContext*, void*, void*, void*) {
    restore_compact_dmap();
    s_dmapDrawing = nullptr;
}

HookAction before_dmap_poe_icon_draw(ModContext*, void* args, void*, void*) {
    before_fmap_picture(mods::arg<J2DPicture*>(args, 0));
    if (auto* fmap = s_fmapTopDrawing;
        fmap != nullptr && mods::arg<J2DPicture*>(args, 0) == fmap->mpPoeCountIcon) {
        const float size = map_responsive_layout::scale(608 * mDoGph_gInf_c::hudAspectScaleUp);
        mods::arg_ref<f32>(args, 1) = fmap->mTransX + mDoGph_gInf_c::getSafeMinXF() +
            608 * mDoGph_gInf_c::hudAspectScaleUp * 0.78f -
            overworld_map_layout::poeIconToText * size;
        mods::arg_ref<f32>(args, 2) = overworld_map_layout::poeY - 16 * size;
        mods::arg_ref<f32>(args, 3) = 30 * size;
        mods::arg_ref<f32>(args, 4) = 30 * size;
    }
    auto* map = s_dmapDrawing;
    if (map != nullptr && mods::arg<J2DPicture*>(args, 0) == map->mpPoeCountIcon) {
        mods::arg_ref<f32>(args, 1) = map->field_0xd94 + compact_dmap_x(408.0f);
        mods::arg_ref<f32>(args, 2) = map->field_0xd98 + compact_dmap_y(91.0f);
        mods::arg_ref<f32>(args, 3) = 30.0f * s_compactDmap.scale;
        mods::arg_ref<f32>(args, 4) = 30.0f * s_compactDmap.scale;
    }
    return HOOK_CONTINUE;
}

HookAction before_dmap_poe_text_draw(ModContext*, void* args, void*, void*) {
    if (auto* fmap = s_fmapTopDrawing;
        fmap != nullptr && mods::arg<J2DTextBox*>(args, 0) == fmap->mpPoeCountPane) {
        mods::arg_ref<f32>(args, 1) += mDoGph_gInf_c::getSafeMinXF() +
            608 * mDoGph_gInf_c::hudAspectScaleUp * 0.78f - mDoGph_gInf_c::ScaleHUDXRight(485);
        mods::arg_ref<f32>(args, 2) +=
            overworld_map_layout::poeY + overworld_map_layout::poeTextYOffset - 380;
    }
    auto* map = s_dmapDrawing;
    if (map != nullptr && mods::arg<J2DTextBox*>(args, 0) == map->mpPoeCountPane) {
        // Keep the native one-pixel shadow offset and menu slide translation.
        mods::arg_ref<f32>(args, 1) += 439.0f - mDoGph_gInf_c::ScaleHUDXLeft(80.0f);
        mods::arg_ref<f32>(args, 2) += map->field_0xd98 + 114.0f - 410.0f;
        if (s_compactDmap.active) {
            mods::arg_ref<f32>(args, 1) = map->field_0xd94 +
                compact_dmap_x(mods::arg<f32>(args, 1) - map->field_0xd94);
            mods::arg_ref<f32>(args, 2) = map->field_0xd98 +
                compact_dmap_y(mods::arg<f32>(args, 2) - map->field_0xd98);
        }
    }
    return HOOK_CONTINUE;
}

HookAction before_collect_delete(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Collect2D_c*>(args, 0);
    if (s_activeCollectMenu == menu) {
        s_collectionScreen = {};
        s_collectionModelScope = nullptr;
        s_activeCollectMenu = nullptr;
        s_collectTitleFrame = nullptr;
        s_collectSaveFrame = nullptr;
        s_collectOptionsFrame = nullptr;
        s_collectTopRule = nullptr;
        s_collectBottomRule = nullptr;
        s_collectTopRuleInner = nullptr;
        s_collectBottomRuleInner = nullptr;
        s_collectTitleLabel = nullptr;
    }
    return HOOK_CONTINUE;
}

void after_option_create(ModContext*, void* args, void*, void*) {
    apply_option_hd_style(mods::arg<dMenu_Option_c*>(args, 0));
}

void after_brightness_check_screen_set(ModContext*, void* args, void*, void*) {
    style_brightness_check_screen(mods::arg<dBrightCheck_c*>(args, 0));
}

HookAction before_option_move(ModContext*, void*, void*, void*) {
    // The original display submenu is bound to GameCube Z. after_pad_read
    // maps the physical ZR trigger to logical GameCube R while isolating the
    // separate R/R1 shoulder. Translate that ZR action only for Options;
    // gameplay's R-item mapping remains untouched.
    interface_of_controller_pad& pad = mDoCPd_c::getCpadInfo(PAD_1);
    if ((pad.mButtonFlags & PAD_TRIGGER_R) != 0) {
        pad.mButtonFlags |= PAD_TRIGGER_Z;
    }
    if ((pad.mPressedButtonFlags & PAD_TRIGGER_R) != 0) {
        pad.mPressedButtonFlags |= PAD_TRIGGER_Z;
    }
    return HOOK_CONTINUE;
}

dMenu_Option_c* s_drawingOptionMenu = nullptr;

HookAction before_option_vibration_move(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Option_c*>(args, 0);
    if (menu == nullptr || menu->field_0x3f3 != 5 || menu->mpStick == nullptr)
        return HOOK_CONTINUE;
    // Trigger checks mutate repeat timers. Probe Up on a copy so the native
    // handler still receives it when Down is not handled here.
    STControl probe = *menu->mpStick;
    if (!probe.checkUpTrigger() && menu->mpStick->checkDownTrigger()) {
        // Sound follows Rumble in both regional selection tables. Let _move
        // detect this transition and run the native sound_init afterward.
        ++menu->field_0x3ef;
        return HOOK_SKIP_ORIGINAL;
    }
    return HOOK_CONTINUE;
}

HookAction before_option_screen_draw(ModContext*, void* args, void*, void*) {
    if (s_drawingOptionMenu != nullptr &&
        mods::arg<J2DScreen*>(args, 0) == s_drawingOptionMenu->mpBackScreen) {
        // Native _draw has now presented all animations, including the warning.
        apply_option_hd_style(s_drawingOptionMenu);
    }
    return HOOK_CONTINUE;
}

HookAction before_option_draw(ModContext*, void* args, void*, void*) {
    // The native option animation recalculates row, arrow, and cursor
    // positions during movement. Reassert the HD presentation immediately
    // before drawing without touching its values or state machine.
    s_drawingOptionMenu = mods::arg<dMenu_Option_c*>(args, 0);
    ++s_descenderCorrectionDrawDepth;
    return HOOK_CONTINUE;
}

void after_option_draw(ModContext*, void*, void*, void*) {
    s_drawingOptionMenu = nullptr;
    if (s_descenderCorrectionDrawDepth > 0) {
        --s_descenderCorrectionDrawDepth;
    }
}

HookAction before_brightness_check_draw(ModContext*, void*, void*, void*) {
    ++s_descenderCorrectionDrawDepth;
    return HOOK_CONTINUE;
}

void after_brightness_check_draw(ModContext*, void*, void*, void*) {
    if (s_descenderCorrectionDrawDepth > 0) {
        --s_descenderCorrectionDrawDepth;
    }
}

HookAction before_res_font_draw_char(ModContext*, void* args, void* retval, void*) {
    if (companion_prompt_character(args, retval)) return HOOK_SKIP_ORIGINAL;
    if (draw_font_override(args, retval, ResFontDrawCharHook::g_orig)) {
        return HOOK_SKIP_ORIGINAL;
    }
    if (s_descenderCorrectionDrawDepth > 0) {
        const int glyph = mods::arg<int>(args, 5);
        if (glyph == 'g') {
            mods::arg_ref<f32>(args, 2) += 2.0f;
        } else if (glyph == 'p') {
            mods::arg_ref<f32>(args, 2) += 1.0f;
        }
    }
    return HOOK_CONTINUE;
}

HookAction before_option_draw_arrows(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_Option_c*>(args, 0);
    if (menu == nullptr || menu->mpMeterHaihai == nullptr ||
        menu->mpShadowScreen == nullptr) {
        return HOOK_SKIP_ORIGINAL;
    }

    const u8 selected = menu->getSelectType();
    constexpr u64 frameTags[] = {
        MULTI_CHAR('hd_orf0'), MULTI_CHAR('hd_orf1'), MULTI_CHAR('hd_orf2'),
    };
    J2DPane* frame = selected < 3 ?
        menu->mpShadowScreen->search(frameTags[selected]) : nullptr;
    if (frame != nullptr && menu->field_0x3f3 == 5 && !option_confirmation_active(menu)) {
        const auto& bounds = frame->getGlbBounds();
        constexpr f32 arrowGap = 16.0f;
        const f32 left = bounds.i.x - arrowGap;
        const f32 right = bounds.f.x + arrowGap;
        const f32 centerY = (bounds.i.y + bounds.f.y) * 0.5f;
        menu->mpMeterHaihai->_execute(0);
        menu->mpMeterHaihai->drawHaihai(
            dMeterHaihai_c::DIR_LEFT_e | dMeterHaihai_c::DIR_RIGHT_e,
            (left + right) * 0.5f, centerY, right - left, 0.0f);
    }
    return HOOK_SKIP_ORIGINAL;
}

void after_file_select_create(ModContext*, void* args, void*, void*) {
    s_activeFileSelect = mods::arg<dFile_select_c*>(args, 0);
    s_fileSelectScreenActive = true;
    s_fileSelectYesNoLayoutReady = false;
    // Avoid allocating custom panes during native scene construction.
    // The first draw must run the complete pass, including one-time prompt
    // sizing and removal of the native decorative textures.
    s_fileSelectStylePending = true;
}

void after_file_select_draw(ModContext*, void* args, void*, void*) {
    // Apply layout after _draw updates animations and widescreen transforms,
    // but before the queued screens render.
    auto* menu = mods::arg<dFile_select_c*>(args, 0);
    if (s_fileSelectStylePending && menu != nullptr && menu->fileSel.Scr != nullptr) {
        apply_file_select_hd_style(menu);
        s_fileSelectStylePending = false;
    }
    s_fileSelectScreenActive = true;
    if (menu->mDataSelProc == dFile_select_c::DATASELPROC_NEXT_MODE_WAIT &&
        menu->mIsSelectEnd)
    {
        // The next Meter draw belongs to gameplay, not File Selection.
        s_fileSelectScreenActive = false;
        s_activeFileSelect = nullptr;
    }
    // Dusklight's Reset command reconstructs several archive panes without
    // constructing a new dFile_select_c. Reapply only idempotent styling here
    // so the reset path cannot restore native lines, panels, or row artwork.
    replace_file_select_background(menu);
    replace_file_select_prompt(menu->mAbtnPane,
        menu_face_button_texture(true), MULTI_CHAR('hd_fsab'));
    replace_file_select_prompt(menu->mBbtnPane,
        menu_face_button_texture(false), MULTI_CHAR('hd_fsbb'));
    remove_file_select_stonework(menu);
    remove_file_select_decorative_bands(menu);
    simplify_file_select_rows(menu);
    simplify_file_select_numbers(menu);
    clear_file_select_prompt_panel(menu->mModoruTxtPane);
    clear_file_select_prompt_panel(menu->mKetteiTxtPane);
    add_file_select_title_rules(menu);
    add_file_select_back_label(menu);
    add_file_select_prompt_flourish(menu);
    style_file_select_dynamic_text(menu);
    update_file_select_row_selection(menu);
    style_file_select_metadata(menu);
    position_file_select_prompts(menu);
    add_file_select_detail_frame(menu);
    style_file_select_action_buttons(menu);
    style_copy_destination_screen(menu);
    position_file_select_cursor(menu);
    // Copy and Erase confirmations share File Selection's native Yes/No
    // screen. Restore the cached local translations after the native choice
    // animation has run so neither button can slide during selection changes.
    style_copy_destination_yes_no(menu,
        file_select_confirmation_active(menu));
}

HookAction before_file_select_main_draw(ModContext*, void*, void*, void*) {
    // File Selection queues this screen for a later draw. Keep the descender
    // correction active while that queued screen renders so titles such as
    // "Quest Log" use the same baseline as the other updated menus.
    ++s_descenderCorrectionDrawDepth;
    return HOOK_CONTINUE;
}

void after_file_select_main_draw(ModContext*, void*, void*, void*) {
    if (s_descenderCorrectionDrawDepth > 0) {
        --s_descenderCorrectionDrawDepth;
    }
}

HookAction before_file_select_action_draw(ModContext*, void*, void*, void*) {
    // File Selection queues the three-action screen after its own _draw pass.
    // Reset can mutate visibility while assembling that queue, so make the
    // final show/hide and collapse decision immediately before Scr3m draws.
    if (s_activeFileSelect != nullptr) {
        style_file_select_action_buttons(s_activeFileSelect);
    }
    return HOOK_CONTINUE;
}

void after_save_menu_screen_set(ModContext*, void* args, void*, void*) {
    s_activeSaveMenu = mods::arg<dMenu_save_c*>(args, 0);
    apply_save_menu_hd_style(s_activeSaveMenu);
}

HookAction before_save_menu_delete(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_save_c*>(args, 0);
    if (s_activeSaveMenu == menu) {
        s_activeSaveMenu = nullptr;
    }
    return HOOK_CONTINUE;
}

HookAction before_save_menu_draw(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_save_c*>(args, 0);
    if (menu != nullptr && menu->mSaveSel.Scr != nullptr) {
        // Save-menu animations continue to drive the original selection and
        // prompt layers. Reassert only the visual overrides before queuing the
        // screen for draw; save state and input remain entirely native.
        simplify_save_menu_rows(menu);
        hide_save_menu_stonework(menu);
        update_save_menu_row_selection(menu);
        style_save_select_title(menu);
        style_save_menu_prompts(menu);
        add_save_menu_fixed_prompts(menu);
        style_save_menu_yes_no_buttons(menu);
    }
    return HOOK_CONTINUE;
}

void after_save_menu_wide(ModContext*, void* args, void*, void*) {
    auto* menu = mods::arg<dMenu_save_c*>(args, 0);
    if (menu == nullptr) {
        return;
    }
    // menuSaveWide applies the save layout's aspect transform immediately
    // before it is queued for drawing. Position the shared HD prompt cluster
    // and cursor afterward so they use the same final coordinate space as
    // File Selection.
    position_save_menu_prompts(menu);
    update_save_menu_row_selection(menu);
    style_save_menu_metadata(menu);
    style_save_select_title(menu);
    if (menu->mSelIcon == nullptr) {
        return;
    }

    J2DPane* cursorTarget = nullptr;
    if (menu->mHeaderTxtType == 1 && menu->mYesNoCursor < 2) {
        constexpr u64 yesNoFrameTags[] = {
            MULTI_CHAR('hd_sno'), MULTI_CHAR('hd_syes'),
        };
        J2DPane* group = menu->mpNoYes[menu->mYesNoCursor] != nullptr ?
            menu->mpNoYes[menu->mYesNoCursor]->getPanePtr() : nullptr;
        cursorTarget = group != nullptr ?
            group->search(yesNoFrameTags[menu->mYesNoCursor]) : nullptr;
    } else {
        const std::size_t selected = menu->mSelectedFile;
        cursorTarget = selected < 3 ? save_menu_row_picture(menu, selected) : nullptr;
    }

    if (cursorTarget != nullptr) {
        if (menu->mHeaderTxtType == 1) {
            // The stock cursor hugs the exact target bounds. TPHD's compact
            // action buttons instead leave the corner ornaments clearly
            // outside the frame, as on File Selection's Start button.
            position_cursor_outside_frame(menu->mSelIcon, cursorTarget);
        } else {
            const auto& bounds = cursorTarget->getGlbBounds();
            menu->mSelIcon->setPos((bounds.i.x + bounds.f.x) * 0.5f,
                (bounds.i.y + bounds.f.y) * 0.5f, cursorTarget, true);
        }
    }
}

HookAction before_save_dlst_draw(ModContext*, void* args, void*, void*) {
    auto* drawList = mods::arg<dDlst_MenuSave_c*>(args, 0);
    if (s_activeSaveMenu != nullptr &&
        drawList == &s_activeSaveMenu->mSaveSel) {
        // This is the final call before J2DScreen::draw, after all save-menu
        // animation and widescreen transforms have updated global bounds.
        replace_save_menu_background(s_activeSaveMenu);
        simplify_save_menu_rows(s_activeSaveMenu);
        hide_save_menu_stonework(s_activeSaveMenu);
        update_save_menu_row_selection(s_activeSaveMenu);
        style_save_menu_metadata(s_activeSaveMenu);
        style_save_select_title(s_activeSaveMenu);
        style_save_menu_prompts(s_activeSaveMenu);
        add_save_menu_fixed_prompts(s_activeSaveMenu);
        position_save_menu_prompts(s_activeSaveMenu);
        style_save_menu_yes_no_buttons(s_activeSaveMenu);
    }
    return HOOK_CONTINUE;
}

void after_meter_move_button_cross(ModContext*, void* args, void*, void*) {
    if (s_dualScreenHost.active()) return;
    auto* meter = mods::arg<dMeter2_c*>(args, 0);
    if (meter == nullptr || meter->getMeterDrawPtr() == nullptr) {
        return;
    }

    // The original GameCube HUD animates the D-Pad toward the minimap whenever the map is
    // visible. Redrawing at the stationary base coordinates reproduces Twilight HD's independent
    // D-Pad layout while preserving alpha animation and any additional pane transforms.
    meter->getMeterDrawPtr()->drawButtonCross(g_drawHIO.mButtonCrossOFFPosX, 0.0f);
}

#include "item_bank_screen.inc"

void after_ring_create(ModContext*, void* args, void*, void*) {
    create_ring_z_prompt(mods::arg<dMenu_Ring_c*>(args, 0));
    create_item_bank(mods::arg<dMenu_Ring_c*>(args, 0));
}

HookAction before_menu_ring_delete(ModContext*, void*, void*, void*) {
    destroy_item_bank();
    destroy_ring_z_prompt(s_ringZPrompt.ring);
    return HOOK_CONTINUE;
}

HookAction before_ring_draw(ModContext*, void* args, void*, void*) {
    auto* ring = mods::arg<dMenu_Ring_c*>(args, 0);
    if (uses_item_bank(ring)) {
        draw_item_bank(ring);
        return HOOK_SKIP_ORIGINAL;
    }
    style_ring_direct_select_prompt(mods::arg<dMenu_Ring_c*>(args, 0));
    return HOOK_CONTINUE;
}

void after_ring_draw(ModContext*, void* args, void*, void*) {
    auto* ring = mods::arg<dMenu_Ring_c*>(args, 0);
    if (uses_item_bank(ring)) return;
    draw_ring_z_prompt(ring);
}

HookAction before_item_explain_draw(ModContext*, void* args, void*, void*) {
    s_activeItemExplanation = mods::arg<dMenu_ItemExplain_c*>(args, 0);
    auto* menu = s_activeItemExplanation;
    if (menu != nullptr && menu->mpBackTex != nullptr) {
        // The native card uses a 150/255 black dimmer. Match the Items menu's
        // lighter treatment: 40% opacity (approximately 60% transparent),
        // while retaining the stock opening/closing fade progression.
        const f32 openAmount = 1.0f - std::clamp(menu->getAlphaRatio(), 0.0f, 1.0f);
        menu->mpBackTex->setAlpha(static_cast<u8>(102.0f * openAmount));
    }
    style_item_explain_card(menu);
    s_itemHelpDrawText = menu != nullptr && menu->mpInfoText != nullptr ?
        static_cast<J2DTextBox*>(menu->mpInfoText->getPanePtr()) : nullptr;
    if (s_itemHelpDrawText != nullptr) {
        s_itemHelpDrawText->getFontSize(s_itemHelpOriginalFont);
        s_itemHelpOriginalSpacing = s_itemHelpDrawText->getCharSpace();
        if (s_itemHelpFitOwner != menu->mpInfoString || s_itemHelpFitMessage != menu->field_0xc8 ||
            menu->field_0xc8 != menu->field_0xd0) {
            s_itemHelpFitOwner = menu->mpInfoString;
            s_itemHelpFitMessage = menu->field_0xc8;
            s_itemHelpFitScale = 1.0f;
        }
        apply_item_help_fit();
    }
    apply_item_explain_button_layout(s_activeItemExplanation);
    return HOOK_CONTINUE;
}

void after_item_explain_draw(ModContext*, void*, void*, void*) {
    if (s_itemHelpDrawText != nullptr) {
        s_itemHelpDrawText->setFontSize(s_itemHelpOriginalFont);
        s_itemHelpDrawText->setCharSpace(s_itemHelpOriginalSpacing);
        s_itemHelpDrawText = nullptr;
    }
    s_activeItemExplanation = nullptr;
}

void after_ring_set_mix_message(ModContext*, void* args, void*, void*) {
    style_ring_combo_prompt(mods::arg<dMenu_Ring_c*>(args, 0));
}

void hide_legacy_overlay_z(dMeterButton_c* buttons) {
    if (!use_mod_item_slot()) return;
    if (buttons == nullptr) {
        return;
    }

    // Dusklight maps the third item assignment to R.  The independent
    // emphasis-button overlay can otherwise recreate its stock Z glow and
    // glyph after the item HUD and ring have already been styled, so collapse
    // the complete Z group at both update and draw boundaries.
    if (buttons->mpButtonZ != nullptr) {
        buttons->mpButtonZ->hide();
        buttons->mpButtonZ->setAlphaRate(0.0f);
        buttons->mpButtonZ->scale(0.0f, 0.0f);
        if (J2DPane* pane = buttons->mpButtonZ->getPanePtr()) {
            pane->hide();
            pane->setAlpha(0);
            pane->scale(0.0f, 0.0f);
        }
    }
    if (buttons->mpButtonScreen == nullptr) {
        return;
    }

    constexpr u64 overlayZPanes[] = {
        MULTI_CHAR('zbtn_n'),
        MULTI_CHAR('zbtn'),
        MULTI_CHAR('z_btnl'),
        MULTI_CHAR('z_btn_t'),
    };
    for (const u64 tag : overlayZPanes) {
        if (J2DPane* pane = buttons->mpButtonScreen->search(tag)) {
            pane->hide();
            pane->setAlpha(0);
            pane->scale(0.0f, 0.0f);
        }
    }
}

void capture_context_r_pictures(J2DPane* pane, J2DPicture* buttonBase) {
    if (pane == nullptr) {
        return;
    }

    if (pane != buttonBase && as_picture(pane) != nullptr &&
        s_contextRPictureStateCount < s_contextRPictureStates.size())
    {
        s_contextRPictureStates[s_contextRPictureStateCount++] = {
            pane, pane->isVisible(),
        };
    }

    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane())
    {
        capture_context_r_pictures(child, buttonBase);
    }
}

void suppress_context_button_layers(J2DPane* pane, J2DPicture* buttonBase) {
    if (pane == nullptr) {
        return;
    }

    // The native Y consists of a base, a separate letter, and a glow. Only
    // suppress picture artwork inside its button group, never the group's
    // visibility/alpha or the separate action text. Vertex alpha also leaves
    // a replacement nested beneath a stock picture free to fade normally.
    if (J2DPicture* picture = as_picture(pane);
        picture != nullptr && picture != buttonBase)
    {
        picture->setCornerColor(JUtility::TColor(255, 255, 255, 0));
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane())
    {
        suppress_context_button_layers(child, buttonBase);
    }
}

void apply_context_y_button_layout(dMeterButton_c* buttons) {
    if (buttons == nullptr || buttons->mpButtonScreen == nullptr ||
        buttons->mpButtonY == nullptr)
    {
        return;
    }

    J2DPicture* picture = as_picture(
        buttons->mpButtonScreen->search(MULTI_CHAR('y_btn')));
    ResTIMG const* texture = item_assignment_button_texture(false);
    if (picture == nullptr || texture == nullptr) {
        // Keep the native prompt intact if replacement resources are absent.
        return;
    }

    // Wolf Link's emphasized Dig prompt is not the regular HUD's Y pane.
    // Use its native action position: Nintendo Y, Xbox X, PlayStation square,
    // or Universal blank, with the same Silver/Black Pro artwork selector.
    const JGeometry::TBox2<f32> bounds = picture->getBounds();
    set_menu_face_button_texture(
        buttons->mpButtonScreen, MULTI_CHAR('y_btn'), texture);
    // The GameCube button is oval; the replacement icon needs a square canvas.
    // Retain its width (used by the game's prompt spacing) and its center.
    // This is idempotent across execute/draw hooks and layout/style changes.
    const f32 diameter = bounds.getWidth();
    picture->resize(diameter, diameter);
    picture->move(bounds.i.x,
        bounds.i.y + (bounds.getHeight() - diameter) * 0.5f);
    set_neutral_picture_colors(picture);
    suppress_context_button_layers(buttons->mpButtonY->getPanePtr(), picture);
}

struct ContextBTextures {
    J2DPicture* base = nullptr;
    const ResTIMG* original = nullptr;
    std::array<const ResTIMG*, 16> layers{};
    std::size_t count = 0;
    std::array<J2DPicture*, 8> compositeBases{};
    std::size_t compositeCount = 0;
};
ContextBTextures s_contextBTextures;

void after_context_button_create(ModContext*, void*, void*, void*) {
    s_contextBTextures = {};
}

HookAction before_context_button_delete(ModContext*, void*, void*, void*) {
    s_contextBTextures = {};
    return HOOK_CONTINUE;
}

void capture_context_b_layers(J2DPane* pane) {
    if (pane == nullptr) return;
    auto& state = s_contextBTextures;
    if (auto* picture = as_picture(pane); picture != nullptr && picture != state.base &&
        picture->getTexture(0) != nullptr && state.count < state.layers.size()) {
        state.layers[state.count++] = picture->getTexture(0)->getTexInfo();
    }
    for (auto* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) capture_context_b_layers(child);
}

void style_context_b_composite(J2DPane* pane, const ResTIMG* replacement) {
    if (pane == nullptr) return;
    auto& state = s_contextBTextures;
    if (auto* picture = as_picture(pane); picture != nullptr && picture->getTexture(0) != nullptr) {
        const auto* texture = picture->getTexture(0)->getTexInfo();
        bool isBase = false;
        for (std::size_t i = 0; i < state.compositeCount; ++i)
            isBase |= state.compositeBases[i] == picture;
        if (!isBase && texture == state.original && state.compositeCount < state.compositeBases.size()) {
            state.compositeBases[state.compositeCount++] = picture;
            isBase = true;
        }
        if (isBase) {
            picture->changeTexture(replacement, 0);
            picture->setTexCoord(picture->getTexture(0), BIND15, MIRROR0, false);
            set_neutral_picture_colors(picture);
        } else {
            for (std::size_t i = 0; i < state.count; ++i) {
                if (texture == state.layers[i]) {
                    picture->setCornerColor(JUtility::TColor(255, 255, 255, 0));
                    break;
                }
            }
        }
    }
    for (auto* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) style_context_b_composite(child, replacement);
}

void apply_context_b_button_layout(dMeterButton_c* buttons) {
    auto* picture = as_picture(buttons->mpButtonScreen->search(MULTI_CHAR('b_btn')));
    const auto* replacement = menu_face_button_texture(false);
    if (picture == nullptr || picture->getTexture(0) == nullptr || replacement == nullptr ||
        buttons->mpButtonB == nullptr) return;
    auto& state = s_contextBTextures;
    if (state.base != picture) {
        state = {};
        state.base = picture;
        state.original = picture->getTexture(0)->getTexInfo();
        capture_context_b_layers(buttons->mpButtonB->getPanePtr());
    }
    // Pull uses a separate stick + B group. Match only the B textures, leaving
    // the stick, direction arrow, plus sign, and group animation untouched.
    if (buttons->mpButton3DB != nullptr)
        style_context_b_composite(buttons->mpButton3DB->getPanePtr(), replacement);
    set_menu_face_button_texture(buttons->mpButtonScreen, MULTI_CHAR('b_btn'), replacement);
    set_neutral_picture_colors(picture);
    suppress_context_button_layers(buttons->mpButtonB->getPanePtr(), picture);
}

void apply_context_button_layout(dMeterButton_c* buttons) {
    if (buttons == nullptr || buttons->mpButtonScreen == nullptr) {
        return;
    }

    apply_context_y_button_layout(buttons);

    apply_context_b_button_layout(buttons);

    // Context actions (Open, Let go, Pick up, Speak, and so on) are drawn by
    // a separate emphasis-button layout instead of the regular meter HUD.
    // Keep its A picture on the same layout/style path as every other confirm
    // prompt: Nintendo shows A, Xbox shows B, and Universal is blank.
    ResTIMG const* actionTexture = menu_face_button_texture(true);
    set_menu_face_button_texture(
        buttons->mpButtonScreen, MULTI_CHAR('a_btn1'), actionTexture);

    constexpr u64 actionPictures[] = {
        MULTI_CHAR('a_btn1'),
    };
    for (const u64 tag : actionPictures) {
        if (J2DPicture* picture =
                as_picture(buttons->mpButtonScreen->search(tag)))
        {
            picture->setBlackWhite(JUtility::TColor(0, 0, 0, 0),
                JUtility::TColor(255, 255, 255, 255));
            picture->setCornerColor(
                JUtility::TColor(255, 255, 255, 255));
        }
    }

    // Hide the native glow and letter beneath the complete replacement button.
    // Keep the parent animation; suppress these layers just before drawing.
    constexpr u64 stockActionLayers[] = {
        MULTI_CHAR('a_btn_l1'),
        MULTI_CHAR('a_btn_t'),
    };
    for (const u64 tag : stockActionLayers) {
        if (J2DPane* pane = buttons->mpButtonScreen->search(tag)) {
            pane->hide();
            pane->setAlpha(0);
        }
    }

    // TPHD maps the original GameCube contextual R action to ZR. This covers
    // aiming as well as world interactions such as Push and Pull, while item
    // assignment prompts remain on their separate R-specific layout path.
    J2DPicture* rButton = as_picture(
        buttons->mpButtonScreen->search(MULTI_CHAR('r_btn_b')));
    if (s_contextRButtonScreen != buttons->mpButtonScreen) {
        s_contextRButtonScreen = buttons->mpButtonScreen;
        s_contextRButtonTexture =
            rButton != nullptr && rButton->getTexture(0) != nullptr ?
                rButton->getTexture(0)->getTexInfo() : nullptr;
        s_contextRButtonReplaced = false;
        s_contextRPictureStateCount = 0;
    }

    const bool contextualRAction =
        buttons->field_0x4be[0] == dMeterButton_c::BUTTON_R_e ||
        buttons->field_0x4be[1] == dMeterButton_c::BUTTON_R_e;
    if (rButton != nullptr && contextualRAction) {
        if (!s_contextRButtonReplaced && buttons->mpButtonR != nullptr) {
            s_contextRPictureStateCount = 0;
            capture_context_r_pictures(
                buttons->mpButtonR->getPanePtr(), rButton);
        }
        if (ResTIMG const* zrTexture = styled_zr_button_texture()) {
            set_menu_face_button_texture(
                buttons->mpButtonScreen, MULTI_CHAR('r_btn_b'), zrTexture);
            set_neutral_picture_colors(rButton);
            s_contextRButtonReplaced = true;
        }
        for (std::size_t index = 0;
             index < s_contextRPictureStateCount; ++index)
        {
            if (s_contextRPictureStates[index].pane != nullptr) {
                s_contextRPictureStates[index].pane->hide();
            }
        }
    } else if (s_contextRButtonReplaced) {
        set_menu_face_button_texture(buttons->mpButtonScreen,
            MULTI_CHAR('r_btn_b'), s_contextRButtonTexture);
        for (std::size_t index = 0;
             index < s_contextRPictureStateCount; ++index)
        {
            ContextRPictureState& state = s_contextRPictureStates[index];
            if (state.pane != nullptr) {
                state.visible ? state.pane->show() : state.pane->hide();
            }
        }
        s_contextRPictureStateCount = 0;
        s_contextRButtonReplaced = false;
    }

}

void hide_ring_stock_z_prompt(dMeter2Draw_c* meter) {
    if (!use_mod_item_slot()) return;
    if (meter == nullptr || s_ringZPrompt.ring == nullptr) {
        return;
    }

    // The obsolete Z label has five independently drawn text layers.  Its
    // separate button/glow draw is already suppressed by the meter-button
    // hooks above.  Do not hide mpButtonXY[2] here: that pane also owns the
    // assigned third-slot item and its light, which now represent R.
    for (int i = 0; i < 5; ++i) {
        CPaneMgr* textLayer = meter->mpXYText[i][2];
        if (textLayer == nullptr || textLayer->getPanePtr() == nullptr) {
            continue;
        }
        auto* text = static_cast<J2DTextBox*>(textLayer->getPanePtr());
        text->setString(64, "");
        hide_pane_tree(textLayer->getPanePtr());
        textLayer->setAlphaRate(0.0f);
    }
}

struct ActionTextDrawState {
    J2DTextBox* text = nullptr;
    J2DTextBox::TFontSize font{};
    float charSpace = 0;
};
std::array<ActionTextDrawState, 10> s_actionTextDrawState{};

struct ActionPromptDrawState {
    J2DPane* buttonGroup = nullptr;
    J2DPane* textGroup = nullptr;
    J2DPane* scalePane = nullptr;
    float buttonX = 0, buttonY = 0, textX = 0, textY = 0;
    float scalePaneX = 0, scalePaneY = 0, scaleX = 1, scaleY = 1;
};
std::array<ActionPromptDrawState, 2> s_actionPromptDrawStates{};

void restore_action_prompt_draw() {
    for (auto& state : s_actionPromptDrawStates) {
        if (state.scalePane != nullptr) {
            state.scalePane->scale(state.scaleX, state.scaleY);
            state.scalePane->translate(state.scalePaneX, state.scalePaneY);
            if (state.buttonGroup != state.scalePane) {
                state.buttonGroup->translate(state.buttonX, state.buttonY);
            }
            state.textGroup->translate(state.textX, state.textY);
        }
        state = {};
    }
}

void shift_action_pane(J2DPane* pane, float dx, float dy) {
    if (pane == nullptr || pane->getParentPane() == nullptr) return;
    CPaneMgr manager;
    Mtx parent;
    manager.getGlobalVtx(pane->getParentPane(), &parent, 0, false, 0);
    const float determinant = parent[0][0] * parent[1][1] - parent[0][1] * parent[1][0];
    if (std::abs(determinant) < 0.0001f) return;
    pane->translate(pane->getTranslateX() +
            (parent[1][1] * dx - parent[0][1] * dy) / determinant,
        pane->getTranslateY() +
            (parent[0][0] * dy - parent[1][0] * dx) / determinant);
}

struct RupeeIconDrawState {
    J2DPicture* icon = nullptr;
    float x = 0, y = 0, scaleX = 1, scaleY = 1;
};
RupeeIconDrawState s_rupeeIconDrawState{};

void scale_rupee_icon_for_draw(dMeter2Draw_c* meter) {
    if (meter == nullptr || meter->mpScreen == nullptr) return;
    auto* icon = as_picture(meter->mpScreen->search(MULTI_CHAR('rupi')));
    if (icon == nullptr || !icon->isVisible() || icon->getAlpha() == 0) return;
    const auto scales = hud_scales();
    if (scales.overall == 1.0f && scales.rupees == 1.0f) return;
    s_rupeeIconDrawState = {icon, icon->getTranslateX(), icon->getTranslateY(),
        icon->getScaleX(), icon->getScaleY()};
    CPaneMgr manager;
    Mtx matrix;
    const Vec originalBR = manager.getGlobalVtx(icon, &matrix, 3, false, 0);
    const int digits = displayed_rupee_count() >= 1000 ? 4 : 3;
    const float right = rupee_icon_right(originalBR.x, digits, scales.rupees);
    const float factor = rupee_icon_multiplier(scales.overall, scales.rupees);
    icon->scale(s_rupeeIconDrawState.scaleX * factor, s_rupeeIconDrawState.scaleY * factor);
    const Vec resizedBR = manager.getGlobalVtx(icon, &matrix, 3, false, 0);
    // Keep the counter's right edge and the icon's bottom fixed as it grows.
    shift_action_pane(icon, right - resizedBR.x, originalBR.y - resizedBR.y);
}

void restore_rupee_icon_draw() {
    const auto& state = s_rupeeIconDrawState;
    if (state.icon != nullptr) {
        state.icon->scale(state.scaleX, state.scaleY);
        state.icon->translate(state.x, state.y);
    }
    s_rupeeIconDrawState = {};
}

void arrange_action_prompt_for_draw(dMeterButton_c* buttons) {
    if (buttons == nullptr || buttons->mpButtonScreen == nullptr) return;
    bool arrangedA = false;
    bool arrangedR = false;
    for (int row = 0; row < 2; ++row) {
        // TPHD presents contextual A and ZR prompts to the left of their
        // labels. The bottle-use prompt is an item silhouette instead of a
        // controller glyph, but follows the same compact action-row sizing.
        // Keep B, fishing and the upper-right controller diamond on their
        // existing layout paths.
        const auto button = buttons->field_0x4be[row];
        const bool isA = button == dMeterButton_c::BUTTON_A_e;
        const bool isR = button == dMeterButton_c::BUTTON_R_e;
        const bool isBottle = button == dMeterButton_c::BUTTON_BIN_e;
        if ((!isA && !isR && !isBottle) || (isA && arrangedA) || (isR && arrangedR) ||
            buttons->mpText[row] == nullptr || buttons->mTextScale[row] <= 0) continue;
        CPaneMgr* buttonManager = isA ? buttons->mpButtonA :
            isR ? buttons->mpButtonR : buttons->mpButtonBin;
        const u64 pictureTag = isA ? MULTI_CHAR('a_btn1') : MULTI_CHAR('r_btn_b');
        auto* buttonGroup = buttonManager != nullptr ? buttonManager->getPanePtr() : nullptr;
        auto* picture = isBottle ? nullptr :
            as_picture(buttons->mpButtonScreen->search(pictureTag));
        J2DPane* scalePane = isBottle ? buttonGroup : picture;
        if (scalePane == nullptr || buttonGroup == nullptr) continue;
        auto* text = buttons->mpTextBox[row * 5];
        auto* textGroup = buttons->mpText[row]->getPanePtr();
        if (text == nullptr || textGroup == nullptr || buttons->field_0x29c[row] <= 0) continue;

        CPaneMgr manager;
        Mtx matrix;
        const Vec textTL = manager.getGlobalVtx(text, &matrix, 0, false, 0);
        const float nativeWidth = buttons->field_0x29c[row] *
            matrix[0][0] / buttons->mTextScale[row];
        const Vec textBR = manager.getGlobalVtx(text, &matrix, 3, false, 0);
        const Vec iconTL = manager.getGlobalVtx(scalePane, &matrix, 0, false, 0);
        const Vec iconBR = manager.getGlobalVtx(scalePane, &matrix, 3, false, 0);
        const float canvasWidth = iconBR.x - iconTL.x;
        const float canvasHeight = iconBR.y - iconTL.y;
        if (canvasWidth <= 0 || canvasHeight <= 0 || nativeWidth <= 0) return;
        const float textWidth = nativeWidth * action_text_multiplier(hud_scales().actionText);
        const float binding = text->getHBinding() == HBIND_LEFT ? 0.0f :
            text->getHBinding() == HBIND_RIGHT ? 1.0f : 0.5f;
        const float nativeLeft = textTL.x + (textBR.x - textTL.x - nativeWidth) * binding;
        const float scaledLeft = textTL.x + (textBR.x - textTL.x - textWidth) * binding;
        const Vec iconCenter{(iconTL.x + iconBR.x) * 0.5f,
            (iconTL.y + iconBR.y) * 0.5f, 0};
        // Preserve the native row's animated center and vertical placement.
        float scale = isA ? action_prompt_layout::kButtonScale :
            action_prompt_layout::kTriggerScale;
        float coverage = isA ? action_prompt_layout::kFaceCoverage :
            action_prompt_layout::kTriggerCoverage;
        if (isBottle) {
            // Match visible silhouettes: the A texture has wider transparent
            // margins than the bottle, so pane heights are not comparable.
            auto* aPicture = as_picture(
                buttons->mpButtonScreen->search(MULTI_CHAR('a_btn1')));
            if (aPicture == nullptr) continue;
            const Vec aTL = manager.getGlobalVtx(aPicture, &matrix, 0, false, 0);
            const Vec aBR = manager.getGlobalVtx(aPicture, &matrix, 3, false, 0);
            const float targetHeight = (aBR.y - aTL.y) *
                action_prompt_layout::kButtonScale *
                action_prompt_layout::kFaceCoverage *
                action_prompt_layout::kBottleScale;
            scale = targetHeight / canvasHeight;
            coverage = 1.0f;
        }
        // The stock R pane is much wider than it is tall. The replacement ZR
        // texture is a square canvas containing a naturally wide trigger cap;
        // correct the pane aspect before scaling or that cap is stretched a
        // second time and appears oversized/squashed.
        const float scaleX = isR ? scale * canvasHeight / canvasWidth : scale;
        const float visibleWidth = canvasWidth * scaleX * coverage;
        const float center = (nativeLeft + iconCenter.x +
            canvasWidth * coverage * 0.5f) * 0.5f;
        const auto layout = action_prompt_layout::arrange_visible(
            center, visibleWidth, textWidth);
        auto& state = s_actionPromptDrawStates[row];
        state = {buttonGroup, textGroup, scalePane,
            buttonGroup->getTranslateX(), buttonGroup->getTranslateY(),
            textGroup->getTranslateX(), textGroup->getTranslateY(),
            scalePane->getTranslateX(), scalePane->getTranslateY(),
            scalePane->getScaleX(), scalePane->getScaleY()};
        // Scale the picture, not its animated parent: repeat-press pulses and
        // native fades keep working, and the Action Text slider stays text-only.
        // The bottle group itself is the visual pane, so it is scaled directly.
        scalePane->scale(state.scaleX * scaleX, state.scaleY * scale);
        const Vec resizedCenter = manager.getGlobalVtxCenter(scalePane, false, 0);
        shift_action_pane(scalePane,
            iconCenter.x - resizedCenter.x, iconCenter.y - resizedCenter.y);
        shift_action_pane(buttonGroup, layout.buttonCenter - iconCenter.x, 0);
        shift_action_pane(textGroup, layout.textLeft - scaledLeft, 0);
        isA ? arrangedA = true : arrangedR = true;
    }
}

void restore_action_text_draw() {
    for (auto& state : s_actionTextDrawState) {
        if (state.text != nullptr) {
            state.text->setFontSize(state.font);
            state.text->setCharSpace(state.charSpace);
        }
        state = {};
    }
}

void scale_action_text_for_draw(dMeterButton_c* buttons) {
    if (buttons == nullptr) return;
    const float factor = action_text_multiplier(hud_scales().actionText);
    // Two action labels, each with four outline copies. Scale every layer,
    // not the button icons or the separate floating-message text screen.
    for (std::size_t i = 0; i < s_actionTextDrawState.size(); ++i) {
        auto* text = buttons->mpTextBox[i];
        if (text == nullptr) continue;
        auto& state = s_actionTextDrawState[i];
        state.text = text;
        text->getFontSize(state.font);
        state.charSpace = text->getCharSpace();
        text->setFontSize(state.font.mSizeX * factor, state.font.mSizeY * factor);
        text->setCharSpace(state.charSpace * factor);
    }
}

void after_meter_button_draw(ModContext*, void*, void*, void*) {
    // Leave native text measurement, prompt transitions and other renderers
    // untouched, and prevent scale accumulation over consecutive frames.
    restore_action_text_draw();
    restore_action_prompt_draw();
}

HookAction before_meter_button_draw(ModContext*, void* args, void*, void*) {
    auto* buttons = mods::arg<dMeterButton_c*>(args, 0);
    apply_context_button_layout(buttons);
    hide_legacy_overlay_z(buttons);
    if (s_ringZPrompt.ring != nullptr) {
        // The ring supplies X/Y/R prompts. Skip the duplicate emphasis pass,
        // whose draw() would re-show the native Z glow after pane styling.
        return HOOK_SKIP_ORIGINAL;
    }
    scale_action_text_for_draw(buttons);
    arrange_action_prompt_for_draw(buttons);
    return HOOK_CONTINUE;
}

HookAction before_meter_button_execute(ModContext*, void* args, void*, void*) {
    // _execute arguments are: this, flags, A, B, R, Z, ... . The mod uses R
    // for this assignment globally, so never request the obsolete Z prompt.
    mods::arg_ref<bool>(args, 5) = false;
    return HOOK_CONTINUE;
}

void after_meter_button_execute(ModContext*, void* args, void*, void*) {
    auto* buttons = mods::arg<dMeterButton_c*>(args, 0);
    apply_context_button_layout(buttons);
    hide_legacy_overlay_z(buttons);
}

#include "dual_screen_hud.inc"

dMeter2Draw_c* s_pendingMeterDraw = nullptr;

HookAction before_meter_draw(ModContext*, void* args, void*, void*) {
    s_pendingMeterDraw = mods::arg<dMeter2Draw_c*>(args, 0);
    return HOOK_CONTINUE;
}

HookAction before_meter_screen_draw(ModContext*, void* args, void*, void*) {
    auto* screen = mods::arg<J2DScreen*>(args, 0);
    auto* meter = s_pendingMeterDraw;
    if (meter == nullptr || screen != meter->mpScreen) {
        return HOOK_CONTINUE;
    }
    // Prepare after dMeter2Draw_c::draw updates animations, before panes and
    // item counts render.
    s_pendingMeterDraw = nullptr;
    refresh_face_arrow_counts(meter);
    if (s_dualScreenHost.active()) {
        apply_button_layout_preference(meter);
        if (meter->mpButtonCrossParent != nullptr) {
            meter->mpButtonCrossParent->show();
            if (feature_enabled(Feature::DpadShortcuts)) {
                meter->drawButtonCross(g_drawHIO.mButtonCrossOFFPosX, 0.0f);
                hud_pane_state(HudPaneSlot::DPad) = {};
                apply_wii_u_dpad_transform(meter);
                apply_wii_u_dpad_style(meter);
            }
        }
        prepare_dual_screen_top_hud(meter);
        apply_hud_backing_visibility(meter);
        return HOOK_CONTINUE;
    }
    refresh_native_face_button_items_for_touch_transition(meter);
    update_z_hud_item(meter);
    restore_archive_face_button_diamond(meter);
    // Archive restoration resets the primary item-picture scale. Apply combo
    // geometry immediately afterward so the attachment remains 40% smaller
    // and the nested bow retains its full authored size for this draw.
    fix_xy_hud_bow_combo_layering(meter);
    align_action_text_shadow_layers(meter);
    apply_wii_u_r_button_art(meter);
    apply_wii_u_item_num_layout(meter);
    // The bundled main2D.arc supplies the Wii U prompt art and its native pane
    // geometry. Applying the older synthetic round-button and relocation pass
    // here would overwrite those resources and move the panes twice.
    apply_wii_u_archive_layout_corrections(meter);
    const bool hideRupees = menu_overlay_hides_rupees() ||
        s_activeCollectMenu != nullptr ||
        (s_activeSaveMenu != nullptr && s_activeSaveMenu->mDisplayMenu);
    stabilize_wii_u_rupee_counter(meter, hideRupees);
    scale_rupee_icon_for_draw(meter);
    apply_wii_u_dpad_style(meter);
    style_native_midna_backing(meter);
    align_native_midna_hud(meter);
    position_midna_hud(meter);
    update_midna_shoulder_badge(meter);
    apply_hud_backing_visibility(meter);
    if (use_mod_item_slot() && meter->mpLightXY[2] != nullptr) {
        // Run after all native/restored HUD styling, including form changes.
        meter->mpLightXY[2]->hide();
        meter->mpLightXY[2]->setAlpha(0);
    }
    hide_ring_stock_z_prompt(meter);
    return HOOK_CONTINUE;
}

void after_meter_draw_kantera_meter(ModContext*, void* args, void*, void*) {
    if (s_dualScreenHost.active()) return;
    apply_wii_u_lantern_meter_layout(
        mods::arg<dMeter2Draw_c*>(args, 0), mods::arg<u8>(args, 1));
}

void after_meter_draw(ModContext*, void* args, void*, void*) {
    auto* meter = mods::arg<dMeter2Draw_c*>(args, 0);
    if (s_dualScreenHost.active()) {
        if (dual_screen_show_dpad()) draw_tphd_map_icon(meter);
        draw_dual_screen_top_hud(meter);
        restore_dual_screen_top_pose();
        return;
    }
    s_pendingMeterDraw = nullptr;
    restore_wii_u_item_num_layout(meter);
    draw_z_hud_item_meters(meter);
    if (!menu_overlay_hides_rupees() && s_activeCollectMenu == nullptr &&
        (s_activeSaveMenu == nullptr || !s_activeSaveMenu->mDisplayMenu)) {
        draw_uniform_rupee_digits(meter);
    }
    restore_rupee_icon_draw();
    draw_wolf_action_icons(meter);
    draw_tphd_map_icon(meter);
    if (s_touchControlsActiveFrames != 0) {
        --s_touchControlsActiveFrames;
    }
}

void after_meter_draw_button_z(ModContext*, void* args, void*, void*) {
    auto* meter = mods::arg<dMeter2Draw_c*>(args, 0);
    if (meter == nullptr || meter->mpTextXY[2] == nullptr) {
        return;
    }

    // The stock Z update can run after the general HUD preparation and
    // re-show its detached "Z" action label.  Dusklight presents this third
    // item as R, so suppress the native label at the point where it is
    // authored.  When the item ring is open, keep the R badge and its assigned
    // item visible at the same third-slot target used by X and Y.
    meter->mpTextXY[2]->hide();
    meter->mpTextXY[2]->getPanePtr()->setAlpha(0);
    meter->mpTextXY[2]->scale(0.0f, 0.0f);
    apply_wii_u_r_button_art(meter);
    if (s_ringZPrompt.ring != nullptr) {
        update_z_hud_item(meter);
        hide_ring_stock_z_prompt(meter);
    }
}

HookAction before_meter_draw_button_z(ModContext*, void* args, void*, void*) {
    if (s_ringZPrompt.ring != nullptr) {
        // The item ring supplies its own Y/X/R assignment row.  The stock Z
        // action renderer is the owner of the detached glow + "Z" at upper
        // right, and hiding its panes after the call is too late on some
        // frames.  Suppress that draw pass completely while the ring is open.
        auto* meter = mods::arg<dMeter2Draw_c*>(args, 0);
        hide_ring_stock_z_prompt(meter);
        return HOOK_SKIP_ORIGINAL;
    }
    return HOOK_CONTINUE;
}

HookAction before_meter_gauge_screen(ModContext*, void* args, void*, void*) {
    const u8 type = mods::arg<u8>(args, 1);
    s_gaugeDraw = {};
    if (type == 1 || type == 2) {
        s_gaugeDraw.meter = mods::arg<dMeter2Draw_c*>(args, 0);
    }
    return HOOK_CONTINUE;
}

HookAction before_gauge_screen_draw(ModContext*, void* args, void*, void*) {
    auto* screen = mods::arg<J2DScreen*>(args, 0);
    if (s_activeCollectMenu != nullptr && screen == s_activeCollectMenu->mpScreen) {
        apply_collection_screen(s_activeCollectMenu);
    }
    if (s_activeCollectMenu != nullptr && screen == s_activeCollectMenu->getIconScreen()) {
        apply_collection_prompts(s_activeCollectMenu);
    }
    if (s_dualScreenHost.active()) return HOOK_CONTINUE;
    auto* meter = s_gaugeDraw.meter;
    if (meter == nullptr || screen != meter->mpKanteraScreen ||
        meter->mpMagicParent == nullptr || s_gaugeDraw.pane != nullptr) {
        return HOOK_CONTINUE;
    }

    // The native pass has now applied the correct oil/oxygen fill, animation,
    // opacity and user HUD scale. Adjust only the parent at its final draw.
    J2DPane* pane = meter->mpMagicParent->getPanePtr();
    if (pane == nullptr) return HOOK_CONTINUE;
    s_gaugeDraw.pane = pane;
    s_gaugeDraw.x = pane->getTranslateX();
    s_gaugeDraw.y = pane->getTranslateY();
    s_gaugeDraw.scaleX = pane->getScaleX();
    s_gaugeDraw.scaleY = pane->getScaleY();
    const f32 scale = hud_scales().overall;
    pane->scale(s_gaugeDraw.scaleX * scale, s_gaugeDraw.scaleY * scale);

    f32 left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;
    bool hasBounds = false;
    // The 115-unit m_w_l_n/m_w_r_n containers have asymmetric empty space
    // around their 26-unit ornament pictures. Centering those containers puts
    // the visible meter 12 local units left of center (~20 px at 1080p).
    // Measure the four actual ornament pictures and the fixed bar base, not
    // the shrinking mm_00 fill or the offset drop-shadow pictures.
    constexpr u64 frameTags[] = {
        MULTI_CHAR('mw_ll'), MULTI_CHAR('mw_lu'),
        MULTI_CHAR('mw_rl'), MULTI_CHAR('mw_ru'), MULTI_CHAR('mm_base'),
    };
    bool completeFrame = true;
    for (u64 tag : frameTags) {
        completeFrame &= add_pane_current_global_bounds(screen->search(tag),
            left, top, right, bottom, hasBounds);
    }
    if (completeFrame && hasBounds) {
        const MeterOffset delta = top_meter_offset(
            mDoGph_gInf_c::getSafeMinXF(), mDoGph_gInf_c::getSafeMaxXF(),
            mDoGph_gInf_c::getSafeMinYF(), left, top, right, bottom);
        offset_diamond_group(std::array<J2DPane*, 1>{pane}, delta.x, delta.y);
    }
    return HOOK_CONTINUE;
}

void after_meter_gauge_screen(ModContext*, void*, void*, void*) {
    // Oil and oxygen share this screen. Restore its native pose between
    // passes, so they cannot inherit each other's transforms or drift.
    if (s_gaugeDraw.pane != nullptr) {
        s_gaugeDraw.pane->scale(s_gaugeDraw.scaleX, s_gaugeDraw.scaleY);
        s_gaugeDraw.pane->translate(s_gaugeDraw.x, s_gaugeDraw.y);
    }
    s_gaugeDraw = {};
}

void hide_other_howl_pictures(J2DPane* pane, J2DPicture* button) {
    if (pane == nullptr) return;
    if (J2DPicture* picture = as_picture(pane); picture != nullptr && picture != button) {
        picture->hide();
    }
    for (J2DPane* child = pane->getFirstChildPane(); child != nullptr;
         child = child->getNextChildPane()) {
        hide_other_howl_pictures(child, button);
    }
}

HookAction before_horse_spur_draw(ModContext*, void* args, void*, void*) {
    auto* spurs = mods::arg<dMeterHakusha_c*>(args, 0);
    if (spurs == nullptr || spurs->mpButtonA == nullptr) return HOOK_CONTINUE;
    J2DPane* group = spurs->mpButtonA->getPanePtr();
    J2DPicture* button = first_picture_pane(group);
    ResTIMG const* texture = menu_face_button_texture(true);
    if (button != nullptr && texture != nullptr) {
        // The spur bar has its own button screen, separate from the main HUD.
        button->changeTexture(texture, 0);
        button->setTexCoord(button->getTexture(0), BIND15, MIRROR0, false);
        set_neutral_picture_colors(button);
        hide_other_pictures(group, button);
        button->show();
    }
    return HOOK_CONTINUE;
}

#include "dialogue_text_screen.inc"

HookAction before_message_object_draw(ModContext*, void* args, void*, void*) {
    auto* messageObject = mods::arg<dMsgObject_c*>(args, 0);
    auto* itemScreen = messageObject != nullptr ?
        dynamic_cast<dMsgScrnItem_c*>(messageObject->getScrnDrawPtrLocal()) : nullptr;
    if (itemScreen != nullptr) {
        // dMsgObject renders/parses text before the screen's own draw method.
        // Establish the smaller font metrics here so line wrapping and inline
        // X/Y/R coordinates are generated correctly, not corrected afterward.
        style_item_get_text(itemScreen, messageObject->mpRefer);
        apply_item_get_assignment_buttons(itemScreen);
    }
    return HOOK_CONTINUE;
}

HookAction before_message_screen_draw(ModContext*, void* args, void*, void*) {
    auto* messageScreen = mods::arg<dMsgScrnBase_c*>(args, 0);
    // Cover every message-screen subclass, not just conversations and item
    // cards. Item-assignment-specific replacements below take precedence.
    if (messageScreen != nullptr)
        apply_out_font_button_layout(messageScreen->mpOutFont,
            dynamic_cast<dMsgScrnItem_c*>(messageScreen) == nullptr);
    if (auto* talk = dynamic_cast<dMsgScrnTalk_c*>(messageScreen)) {
        // Hero's Shade skill lessons and other live dialogue use this separate
        // out-font instance for inline A/B controls. Keep those glyphs on the
        // same profile-aware Nintendo/Xbox/PlayStation/Universal path as menus
        // and item cards instead of retaining the stock green GameCube art.
        apply_out_font_button_layout(talk->mpOutFont);
    }
    auto* itemScreen = dynamic_cast<dMsgScrnItem_c*>(messageScreen);
    if (itemScreen != nullptr) {
        // Hidden-skill completion cards use the item-acquisition screen, but
        // their instructions contain ordinary A and targeting out-font types
        // rather than only the X/Y/R assignment icons used by dungeon items.
        apply_out_font_button_layout(itemScreen->mpOutFont);
        begin_item_prompt_font();
    }
    style_item_get_text(itemScreen);
    apply_item_get_assignment_buttons(itemScreen);
    lift_item_get_assignment_icons(itemScreen);
    scale_dialogue_for_draw(messageScreen);
    auto* howl = dynamic_cast<dMsgScrnHowl_c*>(messageScreen);
    if (howl == nullptr || howl->mpButtonIcon[1] == nullptr) return HOOK_CONTINUE;
    J2DPane* group = howl->mpButtonIcon[1]->getPanePtr();
    J2DPicture* button = first_picture_pane(group);
    ResTIMG const* texture = menu_face_button_texture(true);
    if (button != nullptr && texture != nullptr) {
        button->changeTexture(texture, 0);
        button->setTexCoord(button->getTexture(0), BIND15, MIRROR0, false);
        set_neutral_picture_colors(button);
        hide_other_howl_pictures(group, button);
        button->show();
    }
    return HOOK_CONTINUE;
}

void after_meter_midna_alpha(ModContext*, void* args, void*, void*) {
    position_midna_hud(mods::arg<dMeter2Draw_c*>(args, 0));
}

HookAction before_meter_draw_button_cross(ModContext*, void* args, void*, void*) {
    if (s_dualScreenHost.active()) return HOOK_CONTINUE;
    // Both simulation and presentation update the native cross. Keep its
    // established minimap-off anchor in both paths; Midna shares this anchor.
    mods::arg_ref<f32>(args, 1) = g_drawHIO.mButtonCrossOFFPosX;
    mods::arg_ref<f32>(args, 2) = 0.0f;
    return HOOK_CONTINUE;
}

void after_meter_draw_button_cross(ModContext*, void* args, void*, void*) {
    if (s_dualScreenHost.active()) return;
    auto* meter = mods::arg<dMeter2Draw_c*>(args, 0);
    // Dusklight recomputes this pane from the live user HUD scale whenever the
    // viewport/aspect changes. Reapply the TPHD icon-only sizing immediately
    // after that native refresh so 16:9 cannot restore the smaller archive
    // scale. Discard the transform tracker's old snapshot first: this call has
    // just established a fresh native base pose, even when the resulting
    // values happen to resemble the previously tracked pose. The text
    // counter-scale remains inside apply_wii_u_dpad_style().
    hud_pane_state(HudPaneSlot::DPad) = {};
    apply_wii_u_dpad_transform(meter);
    apply_wii_u_dpad_style(meter);
    position_midna_hud(meter);
    update_midna_shoulder_badge(meter);
}

HookAction before_meter_map_draw(ModContext*, void* args, void*, void*) {
    if (s_dualScreenHost.active()) return HOOK_CONTINUE;
    apply_wii_u_minimap_layout(mods::arg<dMeterMap_c*>(args, 0));
    return HOOK_CONTINUE;
}

void after_meter_map_draw(ModContext*, void* args, void*, void*) {
    restore_wii_u_minimap_layout(mods::arg<dMeterMap_c*>(args, 0));
}

HookAction before_ring_set_active_cursor(ModContext*, void* args, void*, void*) {
    auto* ring = mods::arg<dMenu_Ring_c*>(args, 0);
    if (ring == nullptr) {
        s_pendingAssign = {};
        return HOOK_CONTINUE;
    }

    const bool comboTriggered =
        controller_compatibility() == ControllerCompatibility::FixedTphd ?
            s_fixedZlTrig : mDoCPd_c::getTrigL(PAD_1);
    if (comboTriggered) {
        s_pendingAssign = {};
        if (item_assign_allowed(ring)) {
            if (!set_z_mix_item(ring)) {
                for (int i = 0; i < MAX_SELECT_ITEM; ++i) {
                    ring->setSelectItemForce(i);
                }
                ring->setMixItem();
            }
        } else {
            Z2GetAudioMgr()->seStart(Z2SE_SYS_ERROR, nullptr, 0, 0, 1.0f, 1.0f,
                -1.0f, -1.0f, 0);
        }
        return HOOK_SKIP_ORIGINAL;
    }

    if (!s_rightShoulderTrig && !mDoCPd_c::getTrigZ(PAD_1)) {
        capture_vanilla_assign(ring);
        return HOOK_CONTINUE;
    }

    s_pendingAssign = {};
    if (item_assign_allowed(ring)) {
        assign_current_item(ring, kZItemSlot);
        if (ring->mpItemExplain->getStatus() == 0) {
            ring->setStatus(dMenu_Ring_c::STATUS_WAIT);
            ring->stick_wait_init();
        }
    } else {
        Z2GetAudioMgr()->seStart(Z2SE_SYS_ERROR, nullptr, 0, 0, 1.0f, 1.0f, -1.0f, -1.0f, 0);
    }

    return HOOK_SKIP_ORIGINAL;
}

void after_ring_set_active_cursor(ModContext*, void* args, void*, void*) {
    rotate_pending_duplicate(mods::arg<dMenu_Ring_c*>(args, 0));
}

HookAction before_ring_is_mix_item_on(ModContext*, void* args, void* retval, void*) {
    auto* ring = mods::arg<dMenu_Ring_c*>(args, 0);
    if (!z_mix_item_on(ring)) {
        return HOOK_CONTINUE;
    }

    *static_cast<bool*>(retval) = true;
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_ring_is_mix_item_off(ModContext*, void* args, void* retval, void*) {
    auto* ring = mods::arg<dMenu_Ring_c*>(args, 0);
    if (!z_mix_item_off(ring)) {
        return HOOK_CONTINUE;
    }

    *static_cast<bool*>(retval) = true;
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_midna_talk_trigger(ModContext*, void* args, void* retval, void*) {
    if (!feature_enabled(Feature::DpadShortcuts) &&
        (game_button_mask_for_native(midna_native_button()) &
            (PAD_BUTTON_UP | PAD_BUTTON_DOWN | PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT)) != 0)
        return HOOK_CONTINUE;
    auto* link = mods::arg<const daAlink_c*>(args, 0);
    if (link == nullptr) {
        return HOOK_CONTINUE;
    }

    *static_cast<BOOL*>(retval) =
        !s_inputGate.blocked() &&
        (s_fixedMidnaTrig || midna_action_triggered() || consume_touch_midna_trigger());
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_item_action_trigger(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    if (link == nullptr || !link->checkBoomerangReadyAnime()) {
        return HOOK_CONTINUE;
    }

    // Dusklight maps the controller's right trigger to logical GameCube R.
    // Keep it distinct from GameCube Z (the right-shoulder third item) so ZR
    // can target the boomerang and continue to drive Dusklight's R+X/R+Y
    // Sun's Song and Quick Transform combinations.
    *static_cast<BOOL*>(retval) =
        controller_compatibility() == ControllerCompatibility::FixedTphd ?
            s_fixedZrTrig : mDoCPd_c::getTrigR(PAD_1);
    return HOOK_SKIP_ORIGINAL;
}

MinimapReturnState s_minimapReturnState;
void hide_minimap_on_combined_close() { s_minimapReturnState.choose(false); }
dMw_c* s_minimapReturnWindow = nullptr;
dMeterMap_c* s_minimapReturnMeter = nullptr;

void preserve_map_minimap_preference(dMw_c* window) {
    auto* meter = dMeter2Info_getMeterMapClass();
    const bool active = feature_enabled(Feature::DpadShortcuts) && window != nullptr &&
        ((window->mMenuProc >= dMw_c::FMAP_OPEN && window->mMenuProc <= dMw_c::FMAP_CLOSE) ||
         (window->mMenuProc >= dMw_c::DMAP_OPEN && window->mMenuProc <= dMw_c::DMAP_CLOSE));
    // Do not carry a snapshot across a reset, warp/scene change, or new meter.
    if (!active || meter == nullptr || window != s_minimapReturnWindow ||
        meter != s_minimapReturnMeter) {
        s_minimapReturnState.reset();
        s_minimapReturnWindow = nullptr;
        s_minimapReturnMeter = nullptr;
    }
    if (!active || meter == nullptr) return;

    const bool opening = window->mMenuProc == dMw_c::FMAP_OPEN ||
        window->mMenuProc == dMw_c::DMAP_OPEN;
    // Include Midna's warp map (3), but leave scripted reveals unchanged.
    // Restore both the old meter and preference before the scene transition:
    // native meter deletion saves it and destination creation reads it.
    if (!s_minimapReturnState.active() && opening &&
        map_preserves_minimap_preference(dMeter2Info_getMapStatus())) {
        s_minimapReturnState.begin(dComIfGp_checkMapShow());
        s_minimapReturnWindow = window;
        s_minimapReturnMeter = meter;
    }
    const bool closing = window->mMenuProc == dMw_c::FMAP_CLOSE ||
        window->mMenuProc == dMw_c::DMAP_CLOSE;
    if (const auto restore = s_minimapReturnState.close(closing,
            dMeterMap_c::isEnableDispMapAndMapDispSizeTypeNo())) {
        // Native close decides the sound/slide direction, but must not choose
        // a new minimap preference. Restore before the next HUD update/draw.
        if (restore->visible) meter->setDispPosInsideFlg_SE_On();
        else meter->setDispPosOutsideFlg_SE_On();
        dMeter2Info_setMapStatus(restore->visible ? 1 : 0);
        // A stage without a minimap must not erase a saved "shown" preference.
        if (restore->preference) dComIfGp_mapShow();
        else dComIfGp_mapHide();
    }
}

HookAction before_menu_window_execute(ModContext*, void* args, void*, void*) {
    s_menuWindowSuppressedHeld = 0;
    s_menuWindowSuppressedTrig = 0;
    s_menuWindowRestoreMask = 0;
    if (s_dualScreenHost.owns_item_slots()) {
        if (s_dualScreenHost.active() &&
            menu_shortcuts_active(dMeter2Info_getWindowStatus(), s_inputGate.blocked())) {
            auto& pad = mDoCPd_c::getCpadInfo(PAD_1);
            s_menuWindowRestoreMask = PAD_BUTTON_DOWN | PAD_BUTTON_START;
            s_menuWindowSuppressedHeld = pad.mButtonFlags;
            s_menuWindowSuppressedTrig = pad.mPressedButtonFlags;
            // Down joins Start as Collection; Items stays on the companion.
            pad.mButtonFlags = menu_shortcut_buttons(pad.mButtonFlags,
                PAD_BUTTON_DOWN, PAD_BUTTON_DOWN, PAD_BUTTON_START, 0, true, true);
            pad.mPressedButtonFlags = menu_shortcut_buttons(pad.mPressedButtonFlags,
                PAD_BUTTON_DOWN, PAD_BUTTON_DOWN, PAD_BUTTON_START, 0, true, true);
        }
        return HOOK_CONTINUE;
    }

    s_dmapInputScope = nullptr;
    s_dmapBackTriggered = false;
    auto* window = mods::arg<dMw_c*>(args, 0);
    preserve_map_minimap_preference(window);
    s_fmapInputScope = nullptr;
    s_fmapBackTriggered = false;
    if (!feature_enabled(Feature::DpadShortcuts)) return HOOK_CONTINUE;
    if (window != nullptr && window->mpMenuFmap != nullptr &&
        window->mMenuProc >= dMw_c::FMAP_OPEN && window->mMenuProc <= dMw_c::FMAP_CLOSE) {
        auto& pad = mDoCPd_c::getCpadInfo(PAD_1);
        s_fmapInputScope = window->mpMenuFmap;
        s_fmapBackTriggered = dungeon_map_back_requested(window->mMenuProc == dMw_c::FMAP_MOVE,
            s_inputGate.blocked(), !fmap_accepts_back(window->mpMenuFmap),
            pad.mPressedButtonFlags, PAD_BUTTON_UP);
        const u32 directions = PAD_BUTTON_UP | PAD_BUTTON_DOWN |
            PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT;
        s_menuWindowRestoreMask = field_map_suppressed_directions(
            window->mpMenuFmap->mProcess == dMenu_Fmap_c::PROC_PORTAL_WARP_SELECT,
            directions);
        s_menuWindowSuppressedHeld = pad.mButtonFlags;
        s_menuWindowSuppressedTrig = pad.mPressedButtonFlags;
        pad.mButtonFlags = dungeon_map_navigation_buttons(pad.mButtonFlags, s_menuWindowRestoreMask);
        pad.mPressedButtonFlags = dungeon_map_navigation_buttons(pad.mPressedButtonFlags, s_menuWindowRestoreMask);
        return HOOK_CONTINUE;
    }
    if (window != nullptr && window->mpMenuDmap != nullptr &&
        window->mMenuProc >= dMw_c::DMAP_OPEN && window->mMenuProc <= dMw_c::DMAP_CLOSE) {
        auto& pad = mDoCPd_c::getCpadInfo(PAD_1);
        s_dmapInputScope = window->mpMenuDmap;
        s_dmapBackTriggered = dungeon_map_back_requested(window->mMenuProc == dMw_c::DMAP_MOVE,
            s_inputGate.blocked(), window->mpMenuDmap->isKeyCheck(),
            pad.mPressedButtonFlags, PAD_BUTTON_UP);
        s_menuWindowRestoreMask = PAD_BUTTON_UP | PAD_BUTTON_DOWN | PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT;
        s_menuWindowSuppressedHeld = pad.mButtonFlags;
        s_menuWindowSuppressedTrig = pad.mPressedButtonFlags;
        // Strip before STControl samples its D-pad fallback. Analogue stick,
        // A/B and every other menu retain native handling. Left/Right must not
        // activate the legacy dungeon-map close shortcuts either.
        pad.mButtonFlags = dungeon_map_navigation_buttons(pad.mButtonFlags, s_menuWindowRestoreMask);
        pad.mPressedButtonFlags = dungeon_map_navigation_buttons(pad.mPressedButtonFlags, s_menuWindowRestoreMask);
        return HOOK_CONTINUE;
    }

    // Swap only menu-opening shortcuts. Inside Collection, Save, Items and
    // other overlays, D-Pad directions must remain navigation controls.
    if (!menu_shortcuts_active(dMeter2Info_getWindowStatus(), s_inputGate.blocked())) {
        return HOOK_CONTINUE;
    }

    interface_of_controller_pad& pad = mDoCPd_c::getCpadInfo(PAD_1);
    u32 suppressMask = 0;
    if (use_tphd_midna_binding()) {
        // Fixed mode and an unassigned Follow-mode Call Midna action both use
        // the TPHD default: physical L. An explicit Dusklight action below is
        // the only thing that replaces this default.
        suppressMask = game_button_mask_for_native(kSdlLeftShoulderButton);
    } else if (use_mod_item_slot() && midna_action_triggered()) {
        // Follow mode leaves the controller profile untouched. When its Call
        // Midna action fires, suppress the normal game button fed by that same
        // physical control only while the item-menu dispatcher processes it.
        suppressMask = midna_game_button_mask();
    }

    const u32 dpadMenuMask = controller_compatibility() == ControllerCompatibility::FixedTphd ?
        PAD_BUTTON_DOWN : game_button_for_dpad_direction(follow_dpad_layout().collection);
    s_menuWindowRestoreMask = suppressMask | dpadMenuMask | PAD_BUTTON_DOWN | PAD_BUTTON_START;
    s_menuWindowSuppressedHeld = pad.mButtonFlags;
    s_menuWindowSuppressedTrig = pad.mPressedButtonFlags;
    const bool swappedMenus = swap_menu_buttons();
    pad.mButtonFlags = menu_shortcut_buttons(pad.mButtonFlags, dpadMenuMask,
        PAD_BUTTON_DOWN, PAD_BUTTON_START, suppressMask, swappedMenus,
        s_touchInput.collections_held());
    pad.mPressedButtonFlags = menu_shortcut_buttons(pad.mPressedButtonFlags, dpadMenuMask,
        PAD_BUTTON_DOWN, PAD_BUTTON_START, suppressMask, swappedMenus,
        s_touchInput.collections_triggered());
    return HOOK_CONTINUE;
}

void after_menu_window_execute(ModContext*, void* args, void*, void*) {
    if (!s_dualScreenHost.owns_item_slots())
        preserve_map_minimap_preference(mods::arg<dMw_c*>(args, 0));
    s_fmapInputScope = nullptr;
    s_fmapBackTriggered = false;
    s_dmapInputScope = nullptr;
    s_dmapBackTriggered = false;
    interface_of_controller_pad& pad = mDoCPd_c::getCpadInfo(PAD_1);
    pad.mButtonFlags = restore_menu_shortcut_buttons(pad.mButtonFlags,
        s_menuWindowSuppressedHeld, s_menuWindowRestoreMask);
    pad.mPressedButtonFlags = restore_menu_shortcut_buttons(pad.mPressedButtonFlags,
        s_menuWindowSuppressedTrig, s_menuWindowRestoreMask);
    s_menuWindowSuppressedHeld = 0;
    s_menuWindowSuppressedTrig = 0;
    s_menuWindowRestoreMask = 0;
}

HookAction before_check_item_button_change(ModContext*, void* args, void*, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    if (link == nullptr) {
        return HOOK_CONTINUE;
    }

    if (link->mProcID != daAlink_c::PROC_CANOE_PADDLE_PUT &&
        link->mEquipItem != dItemNo_NONE_e &&
        !link->checkEquipAnime())
    {
        for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
            const u8 next = (i + 1) % kExtendedSelectItemCount;
            if (link->mEquipItem == resolved_select_item(i) &&
                (link->mEquipItem != resolved_select_item(next) || link->mSelectItemId != next))
            {
                link->mSelectItemId = i;
            }
        }
    }
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_check_item_change_from_button(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    if (link == nullptr) {
        return HOOK_CONTINUE;
    }

    BOOL result = FALSE;
    if (link->checkModeFlg(4) &&
        !link->checkEquipAnime() &&
        !link->checkBoomerangThrowAnime() &&
        !link->checkCopyRodThrowAnime() &&
        !link->checkKandelaarSwingAnime())
    {
        if (
#if PLATFORM_GCN
            dComIfGs_getSelectEquipSword() != dItemNo_NONE_e &&
#endif
            !link->checkNotBattleStage() &&
            !link->checkCanoeRide() &&
            (!link->checkModeFlg(0x40000) || link->checkEquipHeavyBoots()) &&
            link->mEquipItem != 0x103 &&
            link->swordTrigger())
        {
            if (!link->checkEndResetFlg1(daPy_py_c::ERFLG1_SWORD_TRIGGER_NON)) {
                link->swordEquip(TRUE);
            }
        } else if (link->checkCanoeRide() &&
                   !link->checkStageName("F_SP103") &&
                   !link->checkCanoeSlider() &&
                   !link->checkFisingRodLure() &&
                   link->swordTrigger())
        {
            link->itemEquip(0x105);
        } else {
            for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
                const int procType = link->checkNewItemChange(i);
                if (procType != 0 && link->itemTriggerCheck(1 << i)) {
                    if (i == kZItemSlot &&
                        link->checkGroupItem(dItemNo_HVY_BOOTS_e, resolved_select_item(i)))
                    {
                        if (z_heavy_boots_input_locked(link)) {
                            continue;
                        }
                        lock_z_heavy_boots_input(link, link->checkEquipHeavyBoots());
                    }
                    result = link->changeItemTriggerKeepProc(i, procType);
                    *static_cast<BOOL*>(retval) = result;
                    return HOOK_SKIP_ORIGINAL;
                }
            }

            if (link->doTrigger() && dComIfGp_getDoStatus() == BUTTON_STATUS_PUT_AWAY) {
                if (link->mEquipItem != dItemNo_KANTERA_e && link->checkNoResetFlg2(daPy_py_c::FLG2_UNK_1)) {
                    link->offKandelaarModel();
                } else if (link->mSwordFlourishTimer != 0 && link->mEquipItem == 0x103 &&
                           !link->checkWoodSwordEquip() && !link->checkModeFlg(0x402))
                {
                    result = link->procSwordUnequipSpInit();
                } else {
                    link->allUnequip(TRUE);
                }
            } else if (link->mEquipItem == dItemNo_NONE_e &&
                       link->mThrowBoomerangAcKeep.getActor() == nullptr &&
                       !link->checkCanoeRide() &&
                       link->checkNoUpperAnime() &&
                       link->checkNoResetFlg2(daPy_py_c::FLG2_UNK_1))
            {
                for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
                    if (resolved_select_item(i) == dItemNo_KANTERA_e) {
                        link->mSelectItemId = i;
                    }
                }
                link->itemEquip(dItemNo_KANTERA_e);
                link->onNoResetFlg1(daPy_py_c::FLG1_UNK_40);
            } else if (link->mEquipItem != 0x103 &&
                       link->mEquipItem != dItemNo_NONE_e &&
                       link->mEquipItem != 0x10B &&
                       link->mEquipItem != 0x102 &&
                       (!link->checkCanoeRide() || !link->checkFisingRodLure()))
            {
                if (!link->checkEventRun() ||
                    std::strcmp(dComIfGp_getEventManager().getRunEventName(), "ANGER") != 0)
                {
                    if (std::strcmp(dComIfGp_getEventManager().getRunEventName(), "ANGER2") != 0 &&
                        find_select_button(link, link->mEquipItem) == kSelectItemNotFound)
                    {
                        link->allUnequip(TRUE);
                    }
                }
            }
        }
    }

    *static_cast<BOOL*>(retval) = result;
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_check_set_item_trigger(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    const int itemNo = mods::arg<int>(args, 1);
    if (link == nullptr) {
        return HOOK_CONTINUE;
    }

    for (u8 i = 0; i < kExtendedSelectItemCount; ++i) {
        if (!link->checkGroupItem(itemNo, resolved_select_item(i)) || !link->itemTriggerCheck(1 << i)) {
            continue;
        }

        if (itemNo == dItemNo_HVY_BOOTS_e) {
            if (i == kZItemSlot) {
                if (link->checkEquipHeavyBoots()) {
                    if (!z_heavy_boots_input_locked(link) &&
                        link->checkNewItemChange(i) == kItemProcBootsEquip)
                    {
                        lock_z_heavy_boots_input(link, true);
                        link->changeItemTriggerKeepProc(i, kItemProcBootsEquip);
                    }
                    *static_cast<int*>(retval) = 0;
                    return HOOK_SKIP_ORIGINAL;
                }
                if (z_heavy_boots_input_locked(link)) {
                    *static_cast<int*>(retval) = 0;
                    return HOOK_SKIP_ORIGINAL;
                }
                lock_z_heavy_boots_input(link, link->checkEquipHeavyBoots());
            }
        } else {
            link->mSelectItemId = i;
        }

        *static_cast<int*>(retval) = 1;
        return HOOK_SKIP_ORIGINAL;
    }

    *static_cast<int*>(retval) = 0;
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_check_item_set_button(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    const int itemNo = mods::arg<int>(args, 1);
    if (s_baitLookupScope && link != nullptr && itemNo == 0x108 &&
        find_select_button(link, itemNo) == kZItemSlot) {
        *static_cast<int*>(retval) = kBaitRodAlias;
        return HOOK_SKIP_ORIGINAL;
    }
    if (link == nullptr || !item_needs_z_valid_button(itemNo)) {
        return HOOK_CONTINUE;
    }

    if (!link->checkGroupItem(itemNo, resolved_select_item(kZItemSlot))) {
        return HOOK_CONTINUE;
    }

    *static_cast<int*>(retval) = SELECT_ITEM_X;
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_set_heavy_boots(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    const int enable = mods::arg<int>(args, 1);
    if (link == nullptr || !link->checkEquipHeavyBoots() ||
        link->checkNotHeavyBootsStage() || !z_heavy_boots_selected(link))
    {
        return HOOK_CONTINUE;
    }

    if (enable != 0 && s_zHeavyBootsGuardLink == link && s_zHeavyBootsManualToggleOff) {
        clear_z_heavy_boots_input_lock();
        return HOOK_CONTINUE;
    }

    if (enable != 0 && z_heavy_boots_input_locked(link)) {
        *static_cast<int*>(retval) = 0;
        return HOOK_SKIP_ORIGINAL;
    }

    if (enable == 0 && z_heavy_boots_forced_off_context(link)) {
        clear_z_heavy_boots_input_lock();
        return HOOK_CONTINUE;
    }

    *static_cast<int*>(retval) = 0;
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_bait_lookup(ModContext*, void*, void*, void*) {
    s_baitLookupScope = true;
    return HOOK_CONTINUE;
}

void after_bait_lookup(ModContext*, void*, void*, void*) {
    s_baitLookupScope = false;
}

HookAction before_fishing_food_init(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    if (link == nullptr || find_select_button(link, 0x108) != kZItemSlot)
        return HOOK_CONTINUE;
    // Follow native initialization with the real rod index, never the
    // virtual eligibility alias. The bait index stays in mProcVar3.
    if (!dComIfGp_event_compulsory(link, nullptr, 0xFFFF)) {
        *static_cast<int*>(retval) = 0;
        return HOOK_SKIP_ORIGINAL;
    }
    link->mDemo.setSpecialDemoType();
    link->commonProcInit(daAlink_c::PROC_FISHING_FOOD);
    link->setSingleAnime(daAlink_c::ANM_BOTTLE_OPEN, 1.0f, 0.0f, 21, 3.0f);
    link->mProcVar3.field_0x300e = link->mSelectItemId;
    if (link->checkFishingRodItem(link->mEquipItem)) {
        link->mProcVar4.field_0x3010 = 0;
        link->mSelectItemId = kZItemSlot;
    } else {
        link->mProcVar4.field_0x3010 = 1;
        link->keepItemData();
        link->deleteEquipItem(FALSE, FALSE);
        link->mSelectItemId = kZItemSlot;
        link->mEquipItem = resolved_select_item(kZItemSlot);
        link->setItemActor();
    }
    link->mNormalSpeed = 0.0f;
    link->current.angle.y = link->shape_angle.y;
    link->mProcVar2.field_0x300c = 0;
    *static_cast<int*>(retval) = 1;
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_order_talk(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    if (link == nullptr || link->checkWolf() || link->notTalk() ||
        !link->itemTriggerCheck(1 << kZItemSlot) ||
        link->itemTriggerCheck((1 << SELECT_ITEM_X) | (1 << SELECT_ITEM_Y)) ||
        link->talkTrigger() || !link->checkTradeItem(resolved_select_item(kZItemSlot)) ||
        !link->checkRequestTalkActor(link->mAttList2, link->field_0x27f8))
        return HOOK_CONTINUE;
    auto* events = dComIfGp_getEvent();
    const int orderIndex = events->mNum;
    if (orderIndex < 0 || orderIndex >= 8 ||
        !fopAcM_orderTalkItemBtnEvent(dEvt_type_SHOWITEM_X_e, link, link->field_0x27f8, 0, 0))
        return HOOK_CONTINUE;
    s_thirdSlotTalk = {&events->mOrder[orderIndex], link, link->field_0x27f8,
        resolved_select_item(kZItemSlot)};
    *static_cast<int*>(retval) = 1;
    return HOOK_SKIP_ORIGINAL;
}

HookAction before_talk_item_check(ModContext*, void* args, void* retval, void*) {
    auto* events = mods::arg<dEvt_control_c*>(args, 0);
    auto* order = mods::arg<dEvt_order_c*>(args, 1);
    if (events == nullptr || order == nullptr || s_thirdSlotTalk.player == nullptr ||
        order != s_thirdSlotTalk.order || order->mEventType != dEvt_type_SHOWITEM_X_e ||
        order->mpRequestActor != s_thirdSlotTalk.player ||
        order->mpTargetActor != s_thirdSlotTalk.target) return HOOK_CONTINUE;

    // Use the captured R item while preserving native NPC event checks.
    const u8 item = s_thirdSlotTalk.item;
    s_thirdSlotTalk = {};
    events->mTalkXyType = 1;
    int result = 0;
    if (item != dItemNo_NONE_e && order->mpTargetActor != nullptr &&
        order->mpTargetActor->eventInfo.chkCondition(dEvtCnd_CANTALKITEM_e) &&
        events->commonCheck(order, dEvtCnd_CANTALK_e, dEvtCmd_INTALK_e)) {
        events->mMode = dEvt_mode_TALK_e;
        events->mPreItemNo = item;
        auto& manager = dComIfGp_getEventManager();
        events->mEventId = manager.getEventIdx("DEFAULT_TALK_XY", 0xFF, -1);
        manager.order(events->mEventId);
        result = 1;
    }
    *static_cast<int*>(retval) = result;
    return HOOK_SKIP_ORIGINAL;
}

void after_talk_queue_entry(ModContext*, void*, void*, void*) {
    // The native queue is drained even when a higher-priority event wins.
    // Never let a discarded Z presentation affect a later X interaction.
    s_thirdSlotTalk = {};
}

void after_player_execute(ModContext*, void* args, void*, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    if (link == nullptr || link->checkWolf()) {
        s_zHudItemUsable = false;
        return;
    }

    tick_z_heavy_boots_guard(link);
    sync_play_select_item(kZItemSlot);
    const u8 itemNo = resolved_select_item(kZItemSlot);
    s_zHudItemUsable = third_slot_native_usable(link, itemNo);
}

template <class Hook>
ModResult add_pre_hook(const char* name, HookPreFn callback, ModError* error) {
    const ModResult result = mods::hook::add_pre<Hook>(svc_hook, callback);
    if (result == MOD_OK) {
        return MOD_OK;
    }

    char message[192];
    std::snprintf(message, sizeof(message),
        "failed to install Twilight HD hook: %s (error %d)",
        name, static_cast<int>(result));
    return mods::set_error(error, result, message);
}

template <class Hook>
ModResult add_post_hook(const char* name, HookPostFn callback, ModError* error) {
    const ModResult result = mods::hook::add_post<Hook>(svc_hook, callback);
    if (result == MOD_OK) {
        return MOD_OK;
    }

    char message[192];
    std::snprintf(message, sizeof(message),
        "failed to install Twilight HD hook: %s (error %d)",
        name, static_cast<int>(result));
    return mods::set_error(error, result, message);
}

void free_resource(ResourceBuffer& resource) {
    if (resource.data != nullptr) {
        svc_resource->free(mod_ctx, &resource);
        resource = RESOURCE_BUFFER_INIT;
    }
}

bool load_picture(const char* path, const char* errorMessage,
    ResourceBuffer& resource, J2DPicture*& picture) {
    if (picture != nullptr) {
        return true;
    }

    free_resource(resource);
    if (svc_resource->load(mod_ctx, path, &resource) != MOD_OK ||
        resource.data == nullptr || resource.size < sizeof(ResTIMG))
    {
        free_resource(resource);
        svc_log->warn(mod_ctx, errorMessage);
        return false;
    }

    picture = JKR_NEW J2DPicture(static_cast<const ResTIMG*>(resource.data));
    if (picture == nullptr) {
        free_resource(resource);
        svc_log->warn(mod_ctx, errorMessage);
        return false;
    }
    return true;
}

void free_picture(ResourceBuffer& resource, J2DPicture*& picture) {
    JKR_DELETE(picture);
    picture = nullptr;
    free_resource(resource);
}

}  // namespace

bool dual_screen_available() {
    return resolve_host_symbol("dusk::dualscreen::hudOnCompanion") != nullptr &&
        resolve_host_symbol("dusk::companion::slotHoldBits") != nullptr;
}


void initialize_wolf_action_icons() {
    load_picture("hud/wolf_actions/sense.bti", "Unable to load the Sense HUD icon",
        s_senseIconResource, s_senseIconPicture);
    load_picture("hud/wolf_actions/dig-left.bti", "Unable to load the Dig HUD icon",
        s_digIconResource, s_digIconPicture);
    load_picture("hud/wolf_actions/attack.bti", "Unable to load the Attack HUD icon",
        s_attackIconResource, s_attackIconPicture);
    load_picture("hud/playstation-dpad-grey.bti", "Unable to load the grey PlayStation D-pad",
        s_playStationDpadResources[0], s_playStationDpadPictures[0]);
    load_picture("hud/playstation-dpad-black.bti", "Unable to load the black PlayStation D-pad",
        s_playStationDpadResources[1], s_playStationDpadPictures[1]);
    load_picture("hud/tphd-map-icon.bti", "Unable to load the TPHD map HUD icon",
        s_tphdMapIconResource, s_tphdMapIconPicture);
}

void initialize_face_button_textures() {
    if (dual_screen_compatibility_enabled() && dual_screen_available() &&
        svc_resource->load(mod_ctx, "hud/companion-wolf.bti", &s_companionWolfPortraitResource) != MOD_OK)
        svc_log->warn(mod_ctx, "Unable to load the companion wolf portrait");
    for (std::size_t style = 0; style < 2; ++style) {
        for (std::size_t index = 0; index < 4; ++index) {
            if (svc_resource->load(mod_ctx, kXboxShoulderPaths[style][index],
                    &s_xboxShoulderButtonResources[style][index]) != MOD_OK) {
                svc_log->warn(mod_ctx, "Unable to load an Xbox shoulder-button texture");
            }
        }
    }
    if (svc_resource->load(mod_ctx, "hud/face-button-a.bti", &s_faceButtonAResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the smooth A button texture");
    }
    if (svc_resource->load(mod_ctx, "hud/face-button-b.bti", &s_faceButtonBResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the smooth B button texture");
    }
    constexpr const char* blackProPaths[] = {
        "hud/face-button-a-black-pro.bti",
        "hud/face-button-b-black-pro.bti",
        "hud/face-button-x-black-pro.bti",
        "hud/face-button-y-black-pro.bti",
    };
    for (std::size_t index = 0; index < std::size(blackProPaths); ++index) {
        if (svc_resource->load(mod_ctx, blackProPaths[index],
                &s_blackProFaceButtonResources[index]) != MOD_OK) {
            svc_log->warn(mod_ctx, "Unable to load a Black Pro button texture");
        }
    }
    constexpr const char* playStationFacePaths[3][4] = {
        {
            "hud/face-button-ps-circle.bti",
            "hud/face-button-ps-cross.bti",
            "hud/face-button-ps-triangle.bti",
            "hud/face-button-ps-square.bti",
        },
        {
            "hud/face-button-ps-circle-black-pro.bti",
            "hud/face-button-ps-cross-black-pro.bti",
            "hud/face-button-ps-triangle-black-pro.bti",
            "hud/face-button-ps-square-black-pro.bti",
        },
        {
            "hud/face-button-ps-circle-colors.bti",
            "hud/face-button-ps-cross-colors.bti",
            "hud/face-button-ps-triangle-colors.bti",
            "hud/face-button-ps-square-colors.bti",
        },
    };
    for (std::size_t style = 0; style < 3; ++style) {
        for (std::size_t index = 0; index < 4; ++index) {
            if (svc_resource->load(mod_ctx, playStationFacePaths[style][index],
                    &s_playStationFaceButtonResources[style][index]) != MOD_OK) {
                svc_log->warn(mod_ctx, "Unable to load a PlayStation face-button texture");
            }
        }
    }
    constexpr const char* playStationShoulderPaths[2][3] = {
        {
            "hud/shoulder-button-ps-l2.bti",
            "hud/shoulder-button-ps-r1.bti",
            "hud/shoulder-button-ps-r2.bti",
        },
        {
            "hud/shoulder-button-ps-l2-black-pro.bti",
            "hud/shoulder-button-ps-r1-black-pro.bti",
            "hud/shoulder-button-ps-r2-black-pro.bti",
        },
    };
    for (std::size_t style = 0; style < 2; ++style) {
        for (std::size_t index = 0; index < 3; ++index) {
            if (svc_resource->load(mod_ctx, playStationShoulderPaths[style][index],
                    &s_playStationShoulderButtonResources[style][index]) != MOD_OK) {
                svc_log->warn(mod_ctx, "Unable to load a PlayStation shoulder-button texture");
            }
        }
    }
    constexpr const char* playStationL1Paths[2] = {
        "hud/shoulder-button-ps-l1.bti",
        "hud/shoulder-button-ps-l1-black-pro.bti",
    };
    for (std::size_t style = 0; style < 2; ++style) {
        if (svc_resource->load(mod_ctx, playStationL1Paths[style],
                &s_playStationL1ButtonResources[style]) != MOD_OK) {
            svc_log->warn(mod_ctx, "Unable to load a PlayStation L1 button texture");
        }
    }
    if (svc_resource->load(mod_ctx, "hud/face-button-blank-black-pro.bti",
            &s_blackProBlankFaceButtonResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the blank Black Pro button texture");
    }
    if (svc_resource->load(mod_ctx, "hud/face-button-blank-silver.bti",
            &s_silverBlankFaceButtonResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the blank Silver button texture");
    }
    constexpr const char* companionSymbols[2][4] = {
        {"circle", "cross", "triangle", "square"},
        {"circle-colors", "cross-colors", "triangle-colors", "square-colors"},
    };
    for (int style = 0; style < 2; ++style) {
        for (int symbol = 0; symbol < 4; ++symbol) {
            char path[80];
            std::snprintf(path, sizeof(path), "hud/companion-symbol-%s.bti", companionSymbols[style][symbol]);
            svc_resource->load(mod_ctx, path, &s_companionSymbolResources[style][symbol]);
        }
    }
    constexpr const char* blankShoulderPaths[] = {
        "hud/shoulder-button-blank-silver.bti",
        "hud/shoulder-button-blank-black-pro.bti",
        "hud/shoulder-button-blank-transparent.bti",
        "hud/shoulder-button-blank-rounded-silver.bti",
        "hud/shoulder-button-blank-rounded-black-pro.bti",
    };
    for (int style = 0; style < 5; ++style) {
        if (svc_resource->load(mod_ctx, blankShoulderPaths[style],
                &s_blankShoulderResources[style]) != MOD_OK)
            svc_log->warn(mod_ctx, "Unable to load blank shoulder artwork");
    }
    if (svc_resource->load(mod_ctx, "hud/shoulder-button-r-black-pro.bti",
            &s_blackProShoulderButtonResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Black Pro R button texture");
    }
    if (svc_resource->load(mod_ctx, "hud/shoulder-button-l.bti",
            &s_lShoulderButtonResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the L button texture");
    }
    if (svc_resource->load(mod_ctx, "hud/shoulder-button-l-black-pro.bti",
            &s_blackProLShoulderButtonResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Black Pro L button texture");
    }
    if (svc_resource->load(mod_ctx, "hud/shoulder-button-zl.bti",
            &s_zlShoulderButtonResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the ZL button texture");
    }
    if (svc_resource->load(mod_ctx, "hud/shoulder-button-zl-black-pro.bti",
            &s_blackProZlShoulderButtonResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Black Pro ZL button texture");
    }
    if (svc_resource->load(mod_ctx, "hud/shoulder-button-zr.bti",
            &s_zrShoulderButtonResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the ZR button texture");
    }
    if (svc_resource->load(mod_ctx, "hud/shoulder-button-zr-black-pro.bti",
            &s_blackProZrShoulderButtonResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Black Pro ZR button texture");
    }
    if (svc_resource->load(mod_ctx, "menu/collection-background.bti",
            &s_collectBackgroundResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Collection menu background");
    }
    if (svc_resource->load(mod_ctx, "menu/collection-parchment.bti",
            &s_collectParchmentResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Collection parchment texture");
    }
    if (svc_resource->load(mod_ctx, "menu/collection-banner.bti",
            &s_collectBannerResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Collection banner texture");
    }
    if (svc_resource->load(mod_ctx, "menu/collection-equipment-frame.bti",
            &s_collectEquipmentFrameResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Collection equipment frame");
    }
    if (svc_resource->load(mod_ctx, "menu/dungeon-map-frame.bti",
            &s_dmapFrameResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the dungeon map frame; retaining native art");
    }
    if (svc_resource->load(mod_ctx, "menu/overworld-map-frame.bti",
            &s_fmapFrameResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the overworld map frame; retaining native art");
    }
    if (svc_resource->load(mod_ctx, "menu/overworld-banner-pattern.bti",
            &s_fmapBannerPatternResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the overworld banner pattern");
    }
    if (svc_resource->load(mod_ctx, "menu/overworld-portal.bti",
            &s_fmapPortalResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the overworld portal; retaining native art");
    }
    if (svc_resource->load(mod_ctx, "menu/dungeon-map-back-dpad.bti",
            &s_dmapBackDpadResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the dungeon map D-pad back icon");
    }
    if (svc_resource->load(mod_ctx, "menu/item-bank-cell.bti",
            &s_itemBankCellResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Items bank cell backing");
    }
    if (svc_resource->load(mod_ctx, "menu/item-bank-circle.bti", &s_itemBankCircleResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Items bank circular frame");
    }
    if (svc_resource->load(mod_ctx, "menu/item-bank-shadow.bti", &s_itemBankShadowResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Items bank frame shadow");
    }
    if (svc_resource->load(mod_ctx, "menu/menu-button-frame.bti",
            &s_collectMenuButtonResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Collection menu button frame");
    }
    if (svc_resource->load(mod_ctx, "menu/fish-journal-seam.bti",
            &s_fishJournalSeamResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Fish Journal book seam");
    }
    if (svc_resource->load(mod_ctx, "menu/fish-journal-selection.bti",
            &s_fishJournalSelectionResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Fish Journal selection corners");
    }
    if (svc_resource->load(mod_ctx, "menu/fish-journal-divider.bti",
            &s_fishJournalDividerResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Fish Journal divider");
    }
    if (svc_resource->load(mod_ctx, "menu/fish-journal-record-value.bti",
            &s_fishJournalRecordValueResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Fish Journal record backing");
    }
    if (svc_resource->load(mod_ctx, "menu/fish-journal-rule.bti",
            &s_fishJournalRuleResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Fish Journal screen rules");
    }
    for (std::size_t index = 0; index < 6; ++index) {
        char path[96];
        std::snprintf(path, sizeof(path), "menu/fish/%s.bti", kFishArtworkNames[index]);
        if (svc_resource->load(mod_ctx, path, &s_fishArtworkResources[index]) != MOD_OK)
            svc_log->warn(mod_ctx, "HD fish artwork unavailable; using native texture");
    }
    if (svc_resource->load(mod_ctx, "menu/letters-corner.bti",
            &s_lettersCornerResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Letters parchment ornaments");
    }
    if (svc_resource->load(mod_ctx, "menu/letters-scroll-arrow.bti",
            &s_lettersScrollArrowResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Letters scrollbar arrows");
    }
    for (std::size_t index = 0; index < std::size(kLettersScrollStatePaths); ++index) {
        if (svc_resource->load(mod_ctx, kLettersScrollStatePaths[index],
                &s_lettersScrollStateResources[index]) != MOD_OK) {
            svc_log->warn(mod_ctx, "Unable to load a Letters scrollbar state");
        }
    }
    if (svc_resource->load(mod_ctx, "menu/golden-bug-male.bti",
            &s_goldenBugMaleResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Golden Bugs male symbol");
    }
    if (svc_resource->load(mod_ctx, "menu/golden-bug-female.bti",
            &s_goldenBugFemaleResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Golden Bugs female symbol");
    }
    if (svc_resource->load(mod_ctx, "menu/golden-bug-connector.bti",
            &s_goldenBugConnectorResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Golden Bugs pair connector");
    }
    for (std::size_t index = 0; index < std::size(kHiddenSkillPanelPaths); ++index) {
        if (svc_resource->load(mod_ctx, kHiddenSkillPanelPaths[index],
                &s_hiddenSkillPanelResources[index]) != MOD_OK) {
            svc_log->warn(mod_ctx, "Unable to load a Hidden Skills demonstration panel");
        }
    }
    if (svc_resource->load(mod_ctx, "menu/file-select-background.bti",
            &s_fileSelectBackgroundResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the File Selection background");
    }
    if (svc_resource->load(mod_ctx, "menu/file-select-row.bti",
            &s_fileSelectRowResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the File Selection row panel");
    }
    if (svc_resource->load(mod_ctx, "menu/file-select-row-selected.bti",
            &s_fileSelectSelectedRowResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the selected File Selection row panel");
    }
    if (svc_resource->load(mod_ctx, "menu/midna-choice-row.bti",
            &s_midnaChoiceRowResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the Midna choice row panel");
    }
    if (svc_resource->load(mod_ctx, "menu/midna-choice-row-selected.bti",
            &s_midnaChoiceSelectedRowResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the selected Midna choice row panel");
    }
    if (svc_resource->load(mod_ctx, "menu/file-select-row-shadow.bti",
            &s_fileSelectRowShadowResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the File Selection row shadow");
    }
    if (svc_resource->load(mod_ctx, "menu/file-select-row-clear.bti",
            &s_fileSelectClearRowResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the clear File Selection row panel");
    }
    if (svc_resource->load(mod_ctx, "menu/file-select-title-rules.bti",
            &s_fileSelectTitleRulesResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the File Selection title rules");
    }
    if (svc_resource->load(mod_ctx, "menu/file-select-prompt-flourish.bti",
            &s_fileSelectPromptFlourishResource) != MOD_OK) {
        svc_log->warn(mod_ctx, "Unable to load the File Selection prompt flourish");
    }
    constexpr const char* numberPaths[] = {
        "menu/file-select-number-1.bti",
        "menu/file-select-number-2.bti",
        "menu/file-select-number-3.bti",
    };
    for (std::size_t index = 0; index < 3; ++index) {
        if (svc_resource->load(mod_ctx, numberPaths[index],
                &s_fileSelectNumberResources[index]) != MOD_OK) {
            svc_log->warn(mod_ctx, "Unable to load a File Selection numeral");
        }
    }
}

void shutdown_face_button_textures() {
    for (auto& styleResources : s_xboxShoulderButtonResources) {
        for (ResourceBuffer& resource : styleResources) {
            free_resource(resource);
        }
    }
    free_resource(s_faceButtonAResource);
    free_resource(s_faceButtonBResource);
    for (ResourceBuffer& resource : s_blackProFaceButtonResources) {
        free_resource(resource);
    }
    for (auto& styleResources : s_playStationFaceButtonResources) {
        for (ResourceBuffer& resource : styleResources) {
            free_resource(resource);
        }
    }
    for (auto& styleResources : s_playStationShoulderButtonResources) {
        for (ResourceBuffer& resource : styleResources) {
            free_resource(resource);
        }
    }
    for (ResourceBuffer& resource : s_playStationL1ButtonResources) {
        free_resource(resource);
    }
    free_resource(s_blackProBlankFaceButtonResource);
    free_resource(s_silverBlankFaceButtonResource);
    for (auto& resource : s_blankShoulderResources) free_resource(resource);
    free_resource(s_blackProShoulderButtonResource);
    free_resource(s_lShoulderButtonResource);
    free_resource(s_blackProLShoulderButtonResource);
    free_resource(s_zlShoulderButtonResource);
    free_resource(s_blackProZlShoulderButtonResource);
    free_resource(s_zrShoulderButtonResource);
    free_resource(s_blackProZrShoulderButtonResource);
    free_resource(s_collectBackgroundResource);
    free_resource(s_collectParchmentResource);
    free_resource(s_collectBannerResource);
    free_resource(s_collectEquipmentFrameResource);
    free_resource(s_dmapFrameResource);
    free_resource(s_fmapFrameResource);
    free_resource(s_fmapBannerPatternResource);
    free_resource(s_fmapPortalResource);
    free_resource(s_dmapBackDpadResource);
    free_resource(s_itemBankCellResource);
    free_resource(s_itemBankCircleResource);
    free_resource(s_itemBankShadowResource);
    free_resource(s_collectMenuButtonResource);
    free_resource(s_fishJournalSeamResource);
    free_resource(s_fishJournalSelectionResource);
    free_resource(s_fishJournalDividerResource);
    free_resource(s_fishJournalRecordValueResource);
    free_resource(s_fishJournalRuleResource);
    for (auto& resource : s_fishArtworkResources) free_resource(resource);
    free_resource(s_lettersCornerResource);
    free_resource(s_lettersScrollArrowResource);
    for (ResourceBuffer& resource : s_lettersScrollStateResources) {
        free_resource(resource);
    }
    free_resource(s_goldenBugMaleResource);
    free_resource(s_goldenBugFemaleResource);
    free_resource(s_goldenBugConnectorResource);
    for (ResourceBuffer& resource : s_hiddenSkillPanelResources) {
        free_resource(resource);
    }
    free_resource(s_fileSelectBackgroundResource);
    free_resource(s_fileSelectRowResource);
    free_resource(s_fileSelectSelectedRowResource);
    free_resource(s_midnaChoiceRowResource);
    free_resource(s_midnaChoiceSelectedRowResource);
    free_resource(s_fileSelectRowShadowResource);
    free_resource(s_fileSelectClearRowResource);
    free_resource(s_fileSelectTitleRulesResource);
    free_resource(s_fileSelectPromptFlourishResource);
    for (ResourceBuffer& resource : s_fileSelectNumberResources) {
        free_resource(resource);
    }
}

void shutdown_item_slot_resources() {
    restore_dual_screen_top_pose();
    s_companionItemUsable = nullptr;
    s_companionItemInfoDepth = 0;
    if (s_companionSymbol != nullptr) {
        JKR_DELETE(s_companionSymbol);
        s_companionSymbol = nullptr;
    }
    for (auto& style : s_companionSymbolResources)
        for (auto& resource : style) free_resource(resource);
    JKR_DELETE(s_companionBackdrop);
    s_companionBackdrop = nullptr;
    for (auto*& picture : s_companionShoulders) {
        JKR_DELETE(picture);
        picture = nullptr;
    }
    for (auto*& picture : s_companionFaceBackings) {
        JKR_DELETE(picture);
        picture = nullptr;
    }
    s_companionWolfBlend = nullptr;
    s_companionTransformDepth = 0;
    free_resource(s_companionWolfPortraitResource);
    s_companionMeasureText = nullptr;
    s_dualScreenHost = {};
    after_companion_prompt(nullptr, nullptr, nullptr, nullptr);

    s_baitLookupScope = false;
    s_thirdSlotTalk = {};
    destroy_item_bank();
    s_activeItemExplanation = nullptr;
    s_itemHelpText.clear();
    s_itemGetHelpText.clear();
    s_itemGetIconPositions = {};
    s_itemGetIconPositionCount = 0;
    s_itemHelpFitOwner = nullptr;
    s_itemHelpDrawText = nullptr;
    s_itemHelpFitScale = 1.0f;
    s_gaugeDraw = {};
    s_inputGate = {};
    s_minimapReturnState.reset();
    s_minimapReturnWindow = nullptr;
    s_minimapReturnMeter = nullptr;
    destroy_ring_z_prompt(s_ringZPrompt.ring);
    s_pendingAssign = {};
    s_activeFileSelect = nullptr;
    s_activeSaveMenu = nullptr;
    s_activeCollectMenu = nullptr;
    s_collectionScreen = {};
    s_collectionModelScope = nullptr;
    s_collectTitleFrame = nullptr;
    s_collectSaveFrame = nullptr;
    s_collectOptionsFrame = nullptr;
    s_collectTopRule = nullptr;
    s_collectBottomRule = nullptr;
    s_collectTopRuleInner = nullptr;
    s_collectBottomRuleInner = nullptr;
    s_collectTitleLabel = nullptr;
    s_descenderCorrectionDrawDepth = 0;
    s_fileSelectYesNoLayoutReady = false;
    s_fileSelectStylePending = false;
    s_fixedMidnaHeld = false;
    s_fixedMidnaTrig = false;
    s_fixedOpenMapTrig = false;
    s_fixedToggleMinimapTrig = false;
    s_combinedMapMinimapTrig = false;
    s_rightShoulderHeld = false;
    s_rightShoulderTrig = false;
    s_touchInput.clear();
    s_mapTouchPortals.clear();
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
    if (s_mapTouchLOverrideActive && TouchSetControlOverrideHook::g_orig != nullptr) {
        TouchSetControlOverrideHook::g_orig(dusk::ui::Control::L, s_hostTouchLOverride);
    }
    s_mapTouchLOverrideActive = false;
    s_hostTouchLOverride = dusk::ui::ControlOverride::Default;
#endif
    s_touchMidnaTrig = false;
    s_touchControlsActiveFrames = 0;
    s_touchHudMeter = nullptr;
    s_touchControlsWereActive = false;
    s_fixedZlHeld = false;
    s_fixedZlTrig = false;
    s_fixedZrHeld = false;
    s_fixedZrTrig = false;
    s_menuWindowSuppressedHeld = 0;
    s_menuWindowSuppressedTrig = 0;
    s_menuWindowRestoreMask = 0;
    s_getActionBindTrig = nullptr;
    s_dmapInputScope = nullptr;
    s_dmapBackTriggered = false;
    s_fmapInputScope = nullptr;
    s_fmapBackTriggered = false;
    s_fmapCloseInjected = false;
    s_fmapCloseOriginalTrig = 0;
    s_getActionBindButton = nullptr;
    if (s_setVirtualActionBind != nullptr) {
        s_setVirtualActionBind(DusklightActionBind::OpenMapScreen, PAD_1,
            false, false);
        s_setVirtualActionBind(DusklightActionBind::ToggleMinimap, PAD_1,
            false, false);
    }
    s_setVirtualActionBind = nullptr;
    s_getSdlGamepadAxis = nullptr;
    s_getSdlGamepadButton = nullptr;
    s_menuPointerBeginContext = nullptr;
    s_menuPointerState = nullptr;
    s_menuPointerSetHoverTarget = nullptr;
    s_menuPointerConsumeClick = nullptr;
    clear_z_heavy_boots_input_lock();
}

void shutdown_wolf_action_icons() {
    free_picture(s_senseIconResource, s_senseIconPicture);
    free_picture(s_digIconResource, s_digIconPicture);
    free_picture(s_attackIconResource, s_attackIconPicture);
    free_picture(s_tphdMapIconResource, s_tphdMapIconPicture);
    for (int style = 0; style < 2; ++style)
        free_picture(s_playStationDpadResources[style], s_playStationDpadPictures[style]);
}

ModResult install_item_slot_hooks(ModError* error) {
    resolve_dual_screen_host();
    resolve_action_binding_functions();
    resolve_fish_journal_pointer_functions();
    if (s_dualScreenHost.owns_item_slots()) {
        const auto install = [&](auto hook, HookPreFn callback) {
            using Hook = decltype(hook);
            if (Hook::resolved_target() == nullptr ||
                mods::hook::add_pre<Hook>(svc_hook, callback) != MOD_OK)
                svc_log->warn(mod_ctx, "Companion HUD hook unavailable");
        };
        install(CompanionItemInfoHook{}, before_companion_item_info);
        mods::hook::add_post<CompanionItemInfoHook>(svc_hook, after_companion_item_info);
        if (CompanionTransformHook::resolved_target() != nullptr &&
            CompanionTransformFaceHook::resolved_target() != nullptr) {
            install(CompanionTransformHook{}, before_companion_transform);
            mods::hook::add_post<CompanionTransformHook>(svc_hook, after_companion_transform);
            install(CompanionTransformFaceHook{}, before_companion_transform_face);
        }
        if (CompanionItemTextHook::resolved_target() != nullptr)
            mods::hook::add_post<CompanionItemTextHook>(svc_hook, after_companion_item_text);
        install(CompanionFaceLabelsHook{}, before_companion_face_labels);
        mods::hook::add_post<CompanionFaceLabelsHook>(svc_hook, after_companion_prompt);
        install(CompanionEquipHintHook{}, before_companion_equip_hint);
        install(CompanionBackdropHook{}, before_companion_backdrop);
        install(CompanionCircleHook{}, before_companion_circle);
        install(CompanionSlotsHook{}, before_companion_slots);
        install(CompanionMidnaHook{}, before_companion_midna);
        install(CompanionPlateHook{}, before_companion_plate);
        mods::hook::add_post<CompanionSlotsHook>(svc_hook, after_companion_prompt);
        mods::hook::add_post<CompanionMidnaHook>(svc_hook, after_companion_prompt);
        install(CompanionCompositeHook{}, before_companion_composite);
        install(CompanionItemHoldHook{}, before_companion_item_hold);
        install(MidnaTalkTriggerHook{}, before_companion_midna_trigger);
    }

#define ADD_PRE(type, callback, name) \
    if (const ModResult result = add_pre_hook<type>(name, callback, error); result != MOD_OK) { \
        return result; \
    }
#define ADD_POST(type, callback, name) \
    if (const ModResult result = add_post_hook<type>(name, callback, error); result != MOD_OK) { \
        return result; \
    }

    if (use_mod_item_slot()) {
        ADD_PRE(GetSelectItemHook, before_get_select_item, "get selected item");
        ADD_POST(SetSelectItemHook, after_set_select_item, "set selected item");
        ADD_PRE(SetSelectItemIndexHook, before_set_select_item_index, "preserve third slot during wolf events");
    }
    ADD_POST(PadReadHook, after_pad_read, "controller read");
#if !defined(_WIN32)
    // Windows' runtime detour backend cannot patch these small host input
    // helpers reliably. They only observe touch-overlay shortcuts, so omitting
    // them on Windows preserves the complete desktop HUD instead of making
    // optional touch adaptation a fatal mod-load dependency.
    ADD_PRE(PadSetVirtualStatusHook, before_pad_set_virtual_status,
        "touch virtual input source");
    ADD_PRE(PadClearVirtualStatusHook, before_pad_clear_virtual_status,
        "touch virtual input clear");
#endif
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
    ADD_PRE(TouchSetControlOverrideHook, before_touch_set_control_override,
        "map touch L override requests");
    ADD_PRE(TouchSyncVisualStateHook, before_touch_sync_visual_state,
        "map touch L visibility");
#endif
#if defined(__APPLE__) && TARGET_OS_IPHONE
    void* touchTargetAddress = nullptr;
    HookSymbolFlags touchTargetFlags = {};
    const ModResult touchTargetResult = svc_hook->resolve(mod_ctx,
        "dusk::ui::get_equip_target", &touchTargetAddress, &touchTargetFlags);
    s_getTouchEquipTarget = touchTargetResult == MOD_OK ?
        reinterpret_cast<GetTouchEquipTargetFn>(touchTargetAddress) : nullptr;
    if (s_getTouchEquipTarget == nullptr) {
        svc_log->warn(mod_ctx, "Touch HUD target query unavailable; preserving controller HUD");
    }
#else
    // This host-side helper is optional on older Dusklight builds. Failure to
    // resolve it must never abort registration of the mod's game hooks.
    if (TouchZIconSourceHook::resolved_target() != nullptr) {
        if (mods::hook::add_pre<TouchZIconSourceHook>(svc_hook,
                before_touch_z_icon_source) != MOD_OK)
        {
            svc_log->warn(mod_ctx,
                "Unable to observe the touch Z icon; touch HUD adaptation may be unavailable");
        }
    } else {
        svc_log->warn(mod_ctx,
            "Dusklight touch-icon observation unavailable; touch HUD adaptation may be unavailable");
    }
#endif
    if (use_mod_item_slot()) {
        ADD_PRE(ItemActionTriggerHook, before_item_action_trigger,
            "boomerang ZR multi-target input");
        ADD_POST(SetStickDataHook, after_set_stick_data, "scoped third-item input");
    }
    ADD_POST(RingCreateHook, after_ring_create, "item ring create");
    ADD_PRE(RingMoveHook, before_item_bank_move, "item bank positions");
    ADD_POST(RingRotateHook, after_item_bank_rotate, "item bank fixed positions");
    ADD_PRE(RingStickHook, before_item_bank_stick, "item bank navigation");
    ADD_POST(RingWaitInitHook, after_item_bank_wait_init, "item bank repeat timing");
    ADD_PRE(RingMoveEndHook, before_item_bank_move_end, "item bank close controls");
    ADD_PRE(MenuRingDeleteHook, before_menu_ring_delete, "item ring prompt cleanup");
    ADD_PRE(RingDrawHook, before_ring_draw, "item ring direct-select prompt");
    ADD_POST(RingDrawHook, after_ring_draw, "item ring draw");
    ADD_PRE(ItemExplainDrawHook, before_item_explain_draw,
        "item description button styling");
    ADD_POST(ItemExplainDrawHook, after_item_explain_draw, "item description scope cleanup");
    if (use_mod_item_slot()) {
        ADD_POST(ItemHelpMessageHook, after_item_help_message, "three-button item instructions");
    }
    if (feature_enabled(Feature::CollectionScreen)) {
        ADD_POST(ItemHelpMessageHook, after_collection_wallet_message, "live wallet capacity description");
    }
    if (use_mod_item_slot()) {
        ADD_POST(ItemGetMessageIndexHook, after_item_get_message_index,
            "three-button soup item-get instructions");
        ADD_POST(ItemGetMessageIndexDemoHook, after_item_get_message_index_demo,
            "three-button demo soup item-get instructions");
        ADD_PRE(MeterButtonExecuteHook, before_meter_button_execute,
            "disable legacy item-ring Z overlay");
    }
    ADD_POST(MeterButtonExecuteHook, after_meter_button_execute,
        "collapse legacy item-ring Z overlay");
    ADD_POST(MeterButtonCreateHook, after_context_button_create, "context button texture lifetime");
    ADD_PRE(MeterButtonDeleteHook, before_context_button_delete, "context button texture cleanup");
    ADD_PRE(MeterButtonDrawHook, before_meter_button_draw,
        "hide legacy item-ring Z overlay");
    ADD_POST(MeterButtonDrawHook, after_meter_button_draw, "restore native action text size");
    ADD_PRE(MeterDrawHook, before_meter_draw, "HUD draw (before)");
    ADD_PRE(HorseSpurDrawHook, before_horse_spur_draw, "Epona spur button prompt");
    ADD_PRE(ScreenDrawHook, before_meter_screen_draw,
        "HUD layout after native presentation");
    ADD_POST(MeterDrawHook, after_meter_draw, "HUD draw (after)");
    ADD_POST(MeterDrawKanteraMeterHook, after_meter_draw_kantera_meter,
        "TPHD lantern meter layout");
    if (feature_enabled(Feature::DpadShortcuts)) {
        ADD_PRE(MeterDrawButtonCrossHook, before_meter_draw_button_cross,
            "stationary D-pad anchor with minimap visible");
        ADD_POST(MeterDrawButtonCrossHook, after_meter_draw_button_cross,
            "persistent TPHD D-pad scale after viewport refresh");
    }
    if (use_mod_item_slot()) {
        ADD_PRE(MeterDrawButtonZHook, before_meter_draw_button_z,
            "disable item-ring Z action label");
        ADD_POST(MeterDrawButtonZHook, after_meter_draw_button_z,
            "replace item-ring Z prompt with R");
    }
    if (feature_enabled(Feature::DpadShortcuts)) {
        ADD_POST(MeterMoveButtonCrossHook, after_meter_move_button_cross, "D-pad update");
    }
    ADD_PRE(MeterGaugeScreenHook, before_meter_gauge_screen, "oil and oxygen meter setup");
    ADD_PRE(ScreenDrawHook, before_gauge_screen_draw, "top-center oil and oxygen meters");
    ADD_PRE(ScreenDrawHook, before_item_explain_screen_draw,
        "TPHD item description presentation");
    ADD_PRE(ScreenDrawHook, before_golden_bugs_screen_draw,
        "Golden Bugs native description suppression");
    ADD_POST(MeterGaugeScreenHook, after_meter_gauge_screen, "oil and oxygen meter restore");
    ADD_PRE(MessageObjectDrawHook, before_message_object_draw,
        "item-get text and inline button metrics");
    ADD_PRE(MessageScreenDrawHook, +[](ModContext* ctx, void* args, void* result, void* data) {
        if (dynamic_cast<dMsgScrnItem_c*>(mods::arg<dMsgScrnBase_c*>(args, 0)) != nullptr)
            return HOOK_CONTINUE;
        return before_message_screen_draw(ctx, args, result, data);
    }, "Howl button prompt");
    ADD_POST(MessageScreenDrawHook, +[](ModContext* ctx, void* args, void* result, void* data) {
        if (dynamic_cast<dMsgScrnItem_c*>(mods::arg<dMsgScrnBase_c*>(args, 0)) == nullptr)
            after_message_screen_draw(ctx, args, result, data);
    }, "Restore dialogue draw geometry");
    ADD_PRE(ItemMessageDrawHook, before_message_screen_draw, "Item card final draw geometry");
    ADD_POST(ItemMessageDrawHook, after_message_screen_draw, "Restore item card draw geometry");
    if (use_mod_item_slot()) {
        ADD_POST(MeterMidnaAlphaHook, after_meter_midna_alpha, "Midna icon opacity");
    }
    ADD_PRE(MeterMapDrawHook, before_meter_map_draw, "minimap draw (before)");
    ADD_POST(MeterMapDrawHook, after_meter_map_draw, "minimap draw (after)");
    if (feature_enabled(Feature::DpadShortcuts)) {
        ADD_PRE(MeterMapCtrlShowHook, before_meter_map_ctrl_show,
            "fixed TPHD map controls");
    }
    if (feature_enabled(Feature::CollectionScreen)) {
        ADD_POST(CollectCreateHook, after_collect_create, "collection menu buttons");
        ADD_PRE(CollectCursorHook, before_collection_cursor, "collection spatial navigation");
        ADD_PRE(CollectModelMoveHook, before_collection_model_move, "collection model scope");
        ADD_POST(CollectModelMoveHook, after_collection_model_move, "collection model scope cleanup");
        ADD_PRE(CollectLinkPoseHook, before_collection_link_pose, "collection model placement");
        ADD_PRE(CollectProjectionHook, before_collection_projection, "collection full-height viewport");
        ADD_PRE(CollectPositionHook, before_collection_position, "collection projection coordinates");
        ADD_PRE(CollectIconMeasureHook, before_collection_icon_measure, "collection icon measurement");
        ADD_POST(CollectIconMeasureHook, after_collection_icon_measure, "collection icon measurement restore");
        ADD_PRE(CollectIconRenderHook, before_collection_icon_render, "collection inline icon size");
        ADD_POST(CollectIconRenderHook, after_collection_icon_render, "collection inline icon restore");
        ADD_PRE(CollectTextParseHook, before_collection_text_parse, "collection rendered text slots");
        ADD_POST(CollectTextParseHook, after_collection_text_parse, "collection rendered text scope cleanup");
        ADD_PRE(CollectTextEscapeHook, before_collection_text_escape, "collection inline slot start");
        ADD_POST(CollectTextEscapeHook, after_collection_text_escape, "collection inline slot end");
        ADD_PRE(CollectOutFontDrawHook, before_collection_out_font_draw, "collection final inline alignment");
    }
    if (use_mod_item_slot()) {
        ADD_PRE(CollectOutFontDrawHook, before_item_help_out_font_draw, "item help icon spacing");
        ADD_POST(CollectOutFontDrawHook, after_item_help_out_font_draw, "item help icon position restore");
    }
    ADD_POST(LetterCreateHook, after_letter_create, "letter menu buttons");
    ADD_POST(LetterMoveHook, after_letter_move, "persistent HD letter journal");
    ADD_PRE(LetterWaitMoveHook, before_letter_wait_move, "letter journal navigation");
    ADD_PRE(LetterDrawHook, before_letter_draw, "letter menu responsive buttons");
    ADD_POST(FishingCreateHook, after_fishing_create, "fish journal buttons");
    ADD_POST(FishingMoveHook, after_fishing_move, "fish journal selection");
    ADD_PRE(FishingDrawHook, before_fishing_draw, "fish journal responsive buttons");
    ADD_POST(SkillCreateHook, after_skill_create, "hidden skills menu buttons");
    ADD_PRE(SkillWaitMoveHook, before_skill_wait_move,
        "hidden skills single-page input");
    ADD_PRE(SkillMoveHook, before_skill_move, "extended hidden skills input ownership");
    ADD_POST(SkillMoveHook, after_skill_move, "hidden skills HD layout and touch");
    ADD_PRE(SkillDrawHook, before_skill_draw, "hidden skills responsive buttons");
    ADD_POST(InsectCreateHook, after_insect_create, "golden bugs menu buttons");
    ADD_PRE(InsectWaitMoveHook, before_insect_wait_move,
        "golden bugs single-page input");
    ADD_POST(InsectMoveHook, after_insect_move, "golden bugs HD layout and touch");
    ADD_PRE(InsectDrawHook, before_insect_draw, "golden bugs responsive buttons");
    ADD_POST(InsectDrawHook, after_insect_draw, "golden bugs draw state restore");
    if (feature_enabled(Feature::CollectionScreen)) {
        ADD_POST(CollectMoveHook, after_collect_move, "collection menu frame styling");
        ADD_PRE(CollectDrawHook, before_collect_draw, "collection menu HD draw");
        ADD_PRE(CollectDeleteHook, before_collect_delete, "collection menu cleanup");
    }
#if defined(_WIN32)
    if (feature_enabled(Feature::CollectionScreen)) {
        ADD_POST(CollectWideHook, after_collect_wide,
            "collection Windows final title anchor");
    }
#endif
    ADD_POST(SelectCursorUpdateHook, after_select_cursor_update,
        "collection footer cursor final alignment");
    ADD_PRE(SelectCursorDrawHook, before_select_cursor_draw,
        "HD selection cursor final alignment");
    ADD_PRE(ThreeSelectDrawHook, before_three_select_draw,
        "three-choice prompt HD style");
    ADD_PRE(ExplainDrawHook, before_fmap_explain_draw,
        "field-map warp question TPHD scale");
    ADD_POST(ExplainDrawHook, after_fmap_explain_draw,
        "restore field-map warp question geometry");
    ADD_PRE(FmapMoveHook, before_fmap_move, "field map portals L button mapping");
    ADD_POST(FmapMoveHook, after_fmap_move, "restore field map portal input");
    if (feature_enabled(Feature::DpadShortcuts)) {
        ADD_PRE(FmapNextStatusHook, before_fmap_next_status, "overworld D-pad Up back");
        ADD_POST(FmapNextStatusHook, after_fmap_next_status, "restore overworld close input");
    }
    ADD_PRE(FmapTopDrawHook, before_fmap_top_draw, "overworld Poe draw scope");
    ADD_POST(FmapBackDrawHook, after_fmap_back_draw, "field map border foreground");
    ADD_PRE(FmapRegionDrawHook, before_fmap_region_draw, "fit field map presentation");
    ADD_POST(FmapScissorHook, after_fmap_scissor, "fit field map clipping");
    ADD_PRE(FmapPaletteHook, before_fmap_palette, "overworld terrain colors");
    ADD_POST(FmapTopDrawHook, after_fmap_top_draw, "restore overworld Poe draw scope");
    ADD_PRE(FmapDrawHook, before_fmap_draw,
        "field map HD background, title, and prompts");
    ADD_PRE(DmapDrawHook, before_dmap_draw,
        "dungeon map HD background, title, and prompts");
    if (feature_enabled(Feature::DpadShortcuts)) {
        ADD_PRE(DmapNextStatusHook, before_dmap_next_status, "dungeon map D-pad Up back");
    }
    ADD_PRE(DmapBgDrawHook, before_dmap_bg_draw,
        "dungeon map draw scope");
    ADD_POST(DmapWideHook, after_dmap_wide, "dungeon map narrow-window attachments");
    ADD_POST(DmapBgDrawHook, after_dmap_bg_draw,
        "dungeon map draw scope end");
    ADD_PRE(DmapPoeIconDrawHook, before_dmap_poe_icon_draw,
        "dungeon map native Poe icon placement");
    ADD_POST(DmapPoeIconDrawHook, after_fmap_picture, "restore field map picture styling");
    ADD_PRE(DmapPoeTextDrawHook, before_dmap_poe_text_draw,
        "dungeon map native Poe text placement");
    ADD_POST(OptionCreateHook, after_option_create, "options menu HD style");
    ADD_POST(BrightCheckScreenSetHook, after_brightness_check_screen_set,
        "brightness check HD style");
    ADD_PRE(OptionMoveHook, before_option_move, "options display button mapping");
    ADD_PRE(OptionVibrationMoveHook, before_option_vibration_move, "options sound row navigation");
    ADD_PRE(ScreenDrawHook, before_option_screen_draw, "options final presentation layout");
    ADD_PRE(OptionDrawHook, before_option_draw, "options menu HD draw");
    ADD_POST(OptionDrawHook, after_option_draw, "options descender scope");
    ADD_PRE(BrightCheckDrawHook, before_brightness_check_draw,
        "brightness check descender scope");
    ADD_POST(BrightCheckDrawHook, after_brightness_check_draw,
        "brightness check descender cleanup");
    ADD_PRE(ResFontDrawCharHook, before_res_font_draw_char,
        "menu font descender correction");
    ADD_PRE(OptionDrawArrowsHook, before_option_draw_arrows,
        "options menu selection arrows");
    ADD_POST(FileSelectCreateHook, after_file_select_create, "file selection HD state");
    ADD_POST(FileSelectDrawHook, after_file_select_draw, "file selection HD text");
    ADD_PRE(FileSelectMainDrawHook, before_file_select_main_draw,
        "file selection descender scope");
    ADD_POST(FileSelectMainDrawHook, after_file_select_main_draw,
        "file selection descender cleanup");
    ADD_PRE(FileSelectActionDrawHook, before_file_select_action_draw,
        "file selection action panels final visibility");
    ADD_POST(SaveMenuScreenSetHook, after_save_menu_screen_set, "save menu HD style");
    ADD_PRE(SaveMenuDeleteHook, before_save_menu_delete, "save menu cleanup");
    ADD_PRE(SaveMenuDrawHook, before_save_menu_draw, "save menu HD draw");
    ADD_POST(SaveMenuWideHook, after_save_menu_wide, "save menu HD wide layout");
    ADD_PRE(SaveDlstDrawHook, before_save_dlst_draw, "save menu HD final draw");
    ADD_PRE(MenuWindowExecuteHook, before_menu_window_execute, "Collection and Items shortcuts");
    ADD_POST(MenuWindowExecuteHook, after_menu_window_execute, "Menu shortcut input restore");
    if (use_mod_item_slot()) {
        ADD_PRE(RingSetActiveCursorHook, before_ring_set_active_cursor, "item ring cursor (before)");
        ADD_POST(RingSetActiveCursorHook, after_ring_set_active_cursor, "item ring cursor (after)");
        ADD_POST(RingSetMixMessageHook, after_ring_set_mix_message,
                 "item ring combo prompt");
        ADD_PRE(RingIsMixItemOnHook, before_ring_is_mix_item_on, "item combination enable");
        ADD_PRE(RingIsMixItemOffHook, before_ring_is_mix_item_off, "item combination disable");
        ADD_PRE(MidnaTalkTriggerHook, before_midna_talk_trigger, "Midna input");
        ADD_PRE(CheckItemButtonChangeHook, before_check_item_button_change, "item button change");
        ADD_PRE(CheckItemChangeFromButtonHook, before_check_item_change_from_button,
            "item change from button");
        ADD_PRE(CheckSetItemTriggerHook, before_check_set_item_trigger, "item trigger");
        ADD_PRE(CheckItemSetButtonHook, before_check_item_set_button, "item button lookup");
        ADD_PRE(CheckNewItemChangeHook, before_bait_lookup, "third-slot rod eligibility");
        ADD_POST(CheckNewItemChangeHook, after_bait_lookup, "restore rod lookup scope");
        ADD_PRE(FishingFoodInitHook, before_fishing_food_init, "third-slot bait initialization");
        ADD_PRE(OrderTalkHook, before_order_talk, "third-slot item presentation");
        ADD_PRE(TalkItemCheckHook, before_talk_item_check, "third-slot talk item read");
        ADD_POST(TalkQueueEntryHook, after_talk_queue_entry, "clear third-slot presentation request");
        ADD_PRE(SetHeavyBootsHook, before_set_heavy_boots, "heavy boots toggle");
        ADD_POST(PlayerExecuteHook, after_player_execute, "player update");
    }

#undef ADD_PRE
#undef ADD_POST
    return MOD_OK;
}

}  // namespace twilight_hd_hud
