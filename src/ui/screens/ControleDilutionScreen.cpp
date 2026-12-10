#include "Screens.h"
#include "NavShell.h"
#include "MasterLink.h"
#include "RelayAliasConfig.h"
#include "ReservoirConfig.h"
#include "SlaveInventory.h"
#include "AppStrings.h"
#include "theme/AppTheme.h"
#include "theme/UiKit.h"
#include "BoardPins.h"

#include <cstdio>
#include <cstring>

namespace {

lv_obj_t *hubHost_ = nullptr;
lv_obj_t *armHost_ = nullptr;
lv_obj_t *armOnRow_ = nullptr;
lv_obj_t *armOffRow_ = nullptr;
lv_obj_t *sideHost_ = nullptr;
lv_obj_t *sideTitle_ = nullptr;
lv_obj_t *primaryBtn_ = nullptr;
lv_obj_t *primaryLbl_ = nullptr;
lv_obj_t *extraBtn_[3] = {};
lv_obj_t *extraLbl_[3] = {};
lv_obj_t *plusBtn_ = nullptr;
lv_obj_t *pickHost_ = nullptr;
lv_obj_t *autoRow_ = nullptr;
lv_obj_t *drainRow_ = nullptr;
lv_obj_t *fillRow_ = nullptr;
lv_obj_t *optRows_[9] = {};
lv_obj_t *saveBtn_ = nullptr;
bool pickingDrain_ = false;
bool picking_ = false;
bool arming_ = false;
bool inside_ = false;
bool sideDrain_ = true;
int draftRelay_ = -1;
/** 0 dreno, 1 llenado, 2 extra dreno, 3 extra llenado. */
int pickKind_ = 0;
int pickIndex_ = 0;

void copyMac(char *dst, const char *src) {
    if (!dst) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    strncpy(dst, src, 17);
    dst[17] = '\0';
}

void inventoryMac(char *dst) {
    dst[0] = '\0';
    const size_t ix = SlaveInventory::firstEspNowIndex();
    if (ix == SIZE_MAX) {
        return;
    }
    const SlaveInventory::Target *t = SlaveInventory::at(ix);
    if (!t || !t->mac[0]) {
        return;
    }
    RelayAliasConfig::migratePlaceholderTo(t->mac);
    copyMac(dst, t->mac);
}

void currentMac(char *dst) {
    copyMac(dst, ReservoirConfig::dilutionDrainMac());
    if (!dst[0]) {
        copyMac(dst, ReservoirConfig::dilutionFillMac());
    }
    if (!dst[0]) {
        inventoryMac(dst);
    }
    if (!dst[0] && MasterLink::relayCatalogCount() > 0) {
        copyMac(dst, MasterLink::relayCatalogMac(0));
    }
}

const char *atlasRelayName(const char *mac, uint8_t relay) {
    const char *web = MasterLink::relayDisplayName(mac, relay);
    if (web && web[0]) {
        return web;
    }
    char inv[18];
    inventoryMac(inv);
    if (inv[0] && (!mac || strcmp(mac, inv) != 0)) {
        web = MasterLink::relayDisplayName(inv, relay);
        if (web && web[0]) {
            return web;
        }
    }
    const char *alias = RelayAliasConfig::getName(mac, relay);
    if (alias && alias[0]) {
        return alias;
    }
    if (inv[0]) {
        alias = RelayAliasConfig::getName(inv, relay);
        if (alias && alias[0]) {
            return alias;
        }
    }
    alias = RelayAliasConfig::getName(RelayAliasConfig::kPlaceholderMac, relay);
    if (alias && alias[0]) {
        return alias;
    }
    return "";
}

void relayHint(char *buf, size_t n, const char *mac, int relay) {
    if (relay < 0 || relay > 7) {
        snprintf(buf, n, "%s", Strings::tr(Msg::DilutionNone));
        return;
    }
    const char *name = atlasRelayName(mac, static_cast<uint8_t>(relay));
    if (name && name[0]) {
        snprintf(buf, n, "%s", name);
        return;
    }
    snprintf(buf, n, "R%d", relay + 1);
}

void paintHint(lv_obj_t *row, const char *text) {
    if (!row) {
        return;
    }
    lv_obj_t *hint = lv_obj_get_child(row, 1);
    if (hint) {
        lv_label_set_text(hint, text ? text : "");
    }
}

void push(bool on, const char *mac, int drainR, int fillR) {
    ReservoirConfig::setDilution(on, mac, drainR, mac, fillR);
}

void copyExtras(int drain[3], int fill[3]) {
    for (int i = 0; i < 3; ++i) {
        drain[i] = ReservoirConfig::dilutionDrainExtra(i);
        fill[i] = ReservoirConfig::dilutionFillExtra(i);
    }
}

void compactExtras(int *slot) {
    int packed[3] = {-1, -1, -1};
    int n = 0;
    for (int i = 0; i < 3; ++i) {
        if (slot[i] >= 0 && slot[i] <= 7 && n < 3) {
            packed[n++] = slot[i];
        }
    }
    for (int i = 0; i < 3; ++i) {
        slot[i] = packed[i];
    }
}

bool relayTaken(int relay) {
    if (relay < 0 || relay > 7) {
        return false;
    }
    if (pickKind_ != 0 && relay == ReservoirConfig::dilutionDrainRelay()) {
        return true;
    }
    if (pickKind_ != 1 && relay == ReservoirConfig::dilutionFillRelay()) {
        return true;
    }
    for (int i = 0; i < 3; ++i) {
        if (!(pickKind_ == 2 && pickIndex_ == i) && relay == ReservoirConfig::dilutionDrainExtra(i)) {
            return true;
        }
        if (!(pickKind_ == 3 && pickIndex_ == i) && relay == ReservoirConfig::dilutionFillExtra(i)) {
            return true;
        }
    }
    return false;
}

void stylePickRows() {
    for (int i = 0; i < 9; ++i) {
        if (!optRows_[i]) {
            continue;
        }
        const int relay = i - 1;
        const bool busy = relay >= 0 && relayTaken(relay);
        UiKit::applySelectionStyle(optRows_[i], draftRelay_ == relay, busy);
    }
}

void paintArm() {
    const bool on = ReservoirConfig::dilutionAuto();
    if (armOnRow_) {
        UiKit::applySelectionStyle(armOnRow_, on, false);
    }
    if (armOffRow_) {
        UiKit::applySelectionStyle(armOffRow_, !on, false);
    }
}

void showHub() {
    picking_ = false;
    arming_ = false;
    inside_ = false;
    if (hubHost_) {
        lv_obj_clear_flag(hubHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (armHost_) {
        lv_obj_add_flag(armHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (sideHost_) {
        lv_obj_add_flag(sideHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (pickHost_) {
        lv_obj_add_flag(pickHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (saveBtn_) {
        lv_obj_add_flag(saveBtn_, LV_OBJ_FLAG_HIDDEN);
    }
}

void showArm() {
    picking_ = false;
    arming_ = true;
    if (hubHost_) {
        lv_obj_add_flag(hubHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (sideHost_) {
        lv_obj_add_flag(sideHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (pickHost_) {
        lv_obj_add_flag(pickHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (saveBtn_) {
        lv_obj_add_flag(saveBtn_, LV_OBJ_FLAG_HIDDEN);
    }
    if (armHost_) {
        lv_obj_clear_flag(armHost_, LV_OBJ_FLAG_HIDDEN);
    }
    paintArm();
}

void showSide(bool drain) {
    picking_ = false;
    arming_ = false;
    inside_ = true;
    sideDrain_ = drain;
    pickingDrain_ = drain;
    if (hubHost_) {
        lv_obj_add_flag(hubHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (armHost_) {
        lv_obj_add_flag(armHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (pickHost_) {
        lv_obj_add_flag(pickHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (saveBtn_) {
        lv_obj_add_flag(saveBtn_, LV_OBJ_FLAG_HIDDEN);
    }
    if (sideHost_) {
        lv_obj_clear_flag(sideHost_, LV_OBJ_FLAG_HIDDEN);
    }
}

void showPick(bool drain) {
    picking_ = true;
    arming_ = false;
    pickingDrain_ = drain;
    pickKind_ = drain ? 0 : 1;
    pickIndex_ = 0;
    draftRelay_ = drain ? ReservoirConfig::dilutionDrainRelay()
                        : ReservoirConfig::dilutionFillRelay();
    if (draftRelay_ < -1 || draftRelay_ > 7) {
        draftRelay_ = -1;
    }
    if (hubHost_) {
        lv_obj_add_flag(hubHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (armHost_) {
        lv_obj_add_flag(armHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (sideHost_) {
        lv_obj_add_flag(sideHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (pickHost_) {
        lv_obj_clear_flag(pickHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (saveBtn_) {
        lv_obj_clear_flag(saveBtn_, LV_OBJ_FLAG_HIDDEN);
    }
    sideDrain_ = drain;
    stylePickRows();
}

void onBack(lv_event_t *) {
    if (picking_) {
        showSide(sideDrain_);
        Screens::refreshControleDilution(nullptr);
        return;
    }
    if (arming_ || inside_) {
        showHub();
        Screens::refreshControleDilution(nullptr);
        return;
    }
    NavShell::back();
}

void onAuto(lv_event_t *) { showArm(); }

void onArm(lv_event_t *e) {
    const bool on = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)) != 0;
    char mac[18];
    currentMac(mac);
    push(on, mac, ReservoirConfig::dilutionDrainRelay(), ReservoirConfig::dilutionFillRelay());
    showHub();
    Screens::refreshControleDilution(nullptr);
}

void onDrain(lv_event_t *) {
    showSide(true);
    Screens::refreshControleDilution(nullptr);
}

void onFill(lv_event_t *) {
    showSide(false);
    Screens::refreshControleDilution(nullptr);
}

void onPrimary(lv_event_t *) { showPick(sideDrain_); }

void showPickMate(bool drain, int index) {
    picking_ = true;
    arming_ = false;
    pickingDrain_ = drain;
    pickKind_ = drain ? 2 : 3;
    pickIndex_ = index;
    draftRelay_ = drain ? ReservoirConfig::dilutionDrainExtra(index)
                        : ReservoirConfig::dilutionFillExtra(index);
    if (draftRelay_ < -1 || draftRelay_ > 7) {
        draftRelay_ = -1;
    }
    if (hubHost_) {
        lv_obj_add_flag(hubHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (armHost_) {
        lv_obj_add_flag(armHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (sideHost_) {
        lv_obj_add_flag(sideHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (pickHost_) {
        lv_obj_clear_flag(pickHost_, LV_OBJ_FLAG_HIDDEN);
    }
    if (saveBtn_) {
        lv_obj_clear_flag(saveBtn_, LV_OBJ_FLAG_HIDDEN);
    }
    sideDrain_ = drain;
    stylePickRows();
}

void onPlus(lv_event_t *) {
    const int primary = sideDrain_ ? ReservoirConfig::dilutionDrainRelay()
                                   : ReservoirConfig::dilutionFillRelay();
    if (primary < 0) {
        showPick(sideDrain_);
        return;
    }
    const int n = ReservoirConfig::dilutionExtraCount(sideDrain_);
    if (n >= 3) {
        return;
    }
    showPickMate(sideDrain_, n);
}

void onMate(lv_event_t *e) {
    const int index = static_cast<int>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    if (index < 0 || index > 2) {
        return;
    }
    showPickMate(sideDrain_, index);
}

void onPick(lv_event_t *e) {
    const int relay =
        static_cast<int>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e))) - 1;
    if (relay >= 0 && relayTaken(relay)) {
        return;
    }
    draftRelay_ = relay;
    stylePickRows();
}

void onSave(lv_event_t *) {
    if (draftRelay_ >= 0 && relayTaken(draftRelay_)) {
        return;
    }
    char mac[18];
    currentMac(mac);
    int drainX[3];
    int fillX[3];
    copyExtras(drainX, fillX);
    int drainR = ReservoirConfig::dilutionDrainRelay();
    int fillR = ReservoirConfig::dilutionFillRelay();
    if (pickKind_ == 0) {
        drainR = draftRelay_;
        if (drainR < 0) {
            for (int i = 0; i < 3; ++i) {
                drainX[i] = -1;
            }
        }
    } else if (pickKind_ == 1) {
        fillR = draftRelay_;
        if (fillR < 0) {
            for (int i = 0; i < 3; ++i) {
                fillX[i] = -1;
            }
        }
    } else if (pickKind_ == 2 || pickKind_ == 3) {
        int *slot = pickKind_ == 2 ? drainX : fillX;
        if (pickIndex_ >= 0 && pickIndex_ < 3) {
            slot[pickIndex_] = draftRelay_;
        }
        compactExtras(slot);
    }
    ReservoirConfig::setDilutionExtras(drainX, fillX);
    push(ReservoirConfig::dilutionAuto(), mac, drainR, fillR);
    showSide(sideDrain_);
    Screens::refreshControleDilution(nullptr);
}

}  // namespace

lv_obj_t *Screens::createControleDilution(lv_obj_t *parent) {
    picking_ = false;
    lv_obj_t *root = lv_obj_create(parent);
    UiKit::styleScreen(root);
    UiKit::styleHeader(root, Strings::tr(Msg::DilutionTitle), onBack);

    const lv_coord_t top = AppTheme::MENU_LIST_TOP;
    const lv_coord_t bottomReserve = AppTheme::BTN_PRIMARY_H + 24;

    hubHost_ = lv_obj_create(root);
    lv_obj_remove_style_all(hubHost_);
    lv_obj_set_size(hubHost_, LCD_H_RES, LCD_V_RES - top);
    lv_obj_align(hubHost_, LV_ALIGN_TOP_LEFT, 0, top);
    lv_obj_set_style_bg_opa(hubHost_, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(hubHost_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(hubHost_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(hubHost_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_bottom(hubHost_, 12, 0);

    autoRow_ = UiKit::makeHubMenuRow(hubHost_, Strings::tr(Msg::DilutionAuto), "", onAuto, nullptr);
    lv_obj_set_pos(autoRow_, 12, 0);
    drainRow_ = UiKit::makeHubMenuRow(hubHost_, Strings::tr(Msg::DilutionDrain), "", onDrain, nullptr);
    lv_obj_set_pos(drainRow_, 12, AppTheme::HUB_ROW_H + 4);
    fillRow_ = UiKit::makeHubMenuRow(hubHost_, Strings::tr(Msg::DilutionFill), "", onFill, nullptr);
    lv_obj_set_pos(fillRow_, 12, (AppTheme::HUB_ROW_H + 4) * 2);

    sideHost_ = lv_obj_create(root);
    lv_obj_remove_style_all(sideHost_);
    lv_obj_set_size(sideHost_, LCD_H_RES, LCD_V_RES - top);
    lv_obj_align(sideHost_, LV_ALIGN_TOP_LEFT, 0, top);
    lv_obj_set_style_bg_opa(sideHost_, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(sideHost_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(sideHost_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(sideHost_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_bottom(sideHost_, 12, 0);
    lv_obj_add_flag(sideHost_, LV_OBJ_FLAG_HIDDEN);

    sideTitle_ = lv_label_create(sideHost_);
    lv_obj_set_style_text_font(sideTitle_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(sideTitle_, AppTheme::text(), 0);
    lv_label_set_text(sideTitle_, "");
    lv_obj_set_pos(sideTitle_, 12, 0);

    primaryBtn_ = UiKit::makeMenuRow(sideHost_, " ", onPrimary, nullptr);
    primaryLbl_ = lv_obj_get_child(primaryBtn_, 0);
    for (int i = 0; i < 3; ++i) {
        extraBtn_[i] = UiKit::makeMenuRow(sideHost_, " ", onMate,
                                          reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
        extraLbl_[i] = lv_obj_get_child(extraBtn_[i], 0);
    }
    plusBtn_ = UiKit::makeMenuRow(sideHost_, "+", onPlus, nullptr);
    if (lv_obj_t *plusLbl = lv_obj_get_child(plusBtn_, 0)) {
        lv_obj_set_style_text_font(plusLbl, &lv_font_montserrat_36, 0);
    }

    armHost_ = lv_obj_create(root);
    lv_obj_remove_style_all(armHost_);
    lv_obj_set_size(armHost_, LCD_H_RES, LCD_V_RES - top);
    lv_obj_align(armHost_, LV_ALIGN_TOP_LEFT, 0, top);
    lv_obj_set_style_bg_opa(armHost_, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(armHost_, LV_OBJ_FLAG_HIDDEN);
    armOnRow_ = UiKit::makeMenuRow(armHost_, Strings::tr(Msg::DilutionArmOn), onArm,
                                  reinterpret_cast<void *>(static_cast<uintptr_t>(1)));
    lv_obj_set_pos(armOnRow_, 12, 0);
    armOffRow_ = UiKit::makeMenuRow(armHost_, Strings::tr(Msg::DilutionArmOff), onArm,
                                   reinterpret_cast<void *>(static_cast<uintptr_t>(0)));
    lv_obj_set_pos(armOffRow_, 12, AppTheme::MENU_ROW_H + 4);

    pickHost_ = lv_obj_create(root);
    lv_obj_remove_style_all(pickHost_);
    lv_obj_set_size(pickHost_, LCD_H_RES, LCD_V_RES - top - bottomReserve);
    lv_obj_align(pickHost_, LV_ALIGN_TOP_LEFT, 0, top);
    lv_obj_set_style_bg_opa(pickHost_, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(pickHost_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(pickHost_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(pickHost_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_bottom(pickHost_, 8, 0);
    lv_obj_add_flag(pickHost_, LV_OBJ_FLAG_HIDDEN);

    lv_coord_t y = 0;
    const lv_coord_t step = AppTheme::MENU_ROW_H + 4;
    char mac[18];
    char lab[40];
    currentMac(mac);
    optRows_[0] = UiKit::makeMenuRow(pickHost_, Strings::tr(Msg::DilutionNone), onPick,
                                    reinterpret_cast<void *>(static_cast<uintptr_t>(0)));
    lv_obj_set_pos(optRows_[0], 12, y);
    y += step;
    for (uint8_t r = 0; r < 8; ++r) {
        relayHint(lab, sizeof(lab), mac, r);
        optRows_[r + 1] =
            UiKit::makeMenuRow(pickHost_, lab, onPick,
                               reinterpret_cast<void *>(static_cast<uintptr_t>(r + 1)));
        lv_obj_set_pos(optRows_[r + 1], 12, y);
        y += step;
    }

    saveBtn_ = UiKit::makePrimaryButton(root, Strings::tr(Msg::NutSave), onSave);
    lv_obj_align(saveBtn_, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_add_flag(saveBtn_, LV_OBJ_FLAG_HIDDEN);

    refreshControleDilution(root);
    return root;
}

void Screens::refreshControleDilution(lv_obj_t *root) {
    (void)root;
    char mac[18];
    char hint[40];
    currentMac(mac);
    const bool on = ReservoirConfig::dilutionAuto();
    paintHint(autoRow_, on ? Strings::tr(Msg::DilutionOn) : Strings::tr(Msg::DilutionOff));
    if (autoRow_) {
        UiKit::applySelectionStyle(autoRow_, on, false);
    }
    relayHint(hint, sizeof(hint), mac, ReservoirConfig::dilutionDrainRelay());
    paintHint(drainRow_, hint);
    relayHint(hint, sizeof(hint), mac, ReservoirConfig::dilutionFillRelay());
    paintHint(fillRow_, hint);
    if (sideTitle_) {
        lv_label_set_text(sideTitle_, sideDrain_ ? Strings::tr(Msg::DilutionDrain)
                                                 : Strings::tr(Msg::DilutionFill));
    }
    const int primary = sideDrain_ ? ReservoirConfig::dilutionDrainRelay()
                                   : ReservoirConfig::dilutionFillRelay();
    const int extraN = ReservoirConfig::dilutionExtraCount(sideDrain_);
    const lv_coord_t step = AppTheme::MENU_ROW_H + 4;
    lv_coord_t y = 28;
    if (primaryBtn_) {
        relayHint(hint, sizeof(hint), mac, primary);
        if (primaryLbl_) {
            lv_label_set_text(primaryLbl_, hint);
        }
        lv_obj_set_pos(primaryBtn_, 12, y);
        lv_obj_clear_flag(primaryBtn_, LV_OBJ_FLAG_HIDDEN);
        y += step;
    }
    for (int i = 0; i < 3; ++i) {
        if (!extraBtn_[i]) {
            continue;
        }
        if (i < extraN) {
            const int relay = sideDrain_ ? ReservoirConfig::dilutionDrainExtra(i)
                                         : ReservoirConfig::dilutionFillExtra(i);
            relayHint(hint, sizeof(hint), mac, relay);
            if (extraLbl_[i]) {
                lv_label_set_text(extraLbl_[i], hint);
            }
            lv_obj_set_pos(extraBtn_[i], 12, y);
            lv_obj_clear_flag(extraBtn_[i], LV_OBJ_FLAG_HIDDEN);
            y += step;
        } else {
            lv_obj_add_flag(extraBtn_[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (plusBtn_) {
        if (extraN < 3) {
            lv_obj_set_pos(plusBtn_, 12, y);
            lv_obj_clear_flag(plusBtn_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(plusBtn_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    paintArm();
    for (uint8_t r = 0; r < 8; ++r) {
        if (!optRows_[r + 1]) {
            continue;
        }
        relayHint(hint, sizeof(hint), mac, r);
        lv_obj_t *title = lv_obj_get_child(optRows_[r + 1], 0);
        if (title) {
            lv_label_set_text(title, hint);
        }
    }
    if (picking_) {
        stylePickRows();
    }
}
