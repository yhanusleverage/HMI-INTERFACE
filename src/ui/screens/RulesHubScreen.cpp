#include "Screens.h"
#include "NavShell.h"
#include "MasterLink.h"
#include "SlaveInventory.h"
#include "theme/AppTheme.h"
#include "theme/UiKit.h"
#include "BoardPins.h"

#include <Arduino.h>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

/**
 * Hub Reglas — lista del Master.
 * El editor es el de la referencia. El nombre del relé sale de Supabase.
 */

namespace {

enum class Mode : uint8_t { List, Explain, Edit, TiparCirc };

constexpr uint8_t kLevelCount = 5;
constexpr size_t kNameLen = 20;

const char *const kUntil[kLevelCount] = {"vazio", "baixo", "medio", "medio_alto", "alto"};
const char *const kLevelBtn[kLevelCount] = {"Vacio", "Bajo", "Medio", "M.alto", "Alto"};
const char *const kLevelWord[kLevelCount] = {"vacio", "bajo", "medio", "medio alto", "alto"};

enum class OpenMenu : uint8_t {
    None = 0,
    Level1,
    Start1,
    End1,
    Level2,
    Start2,
    End2
};

Mode mode_ = Mode::List;
int explainIx_ = -1;
int editIx_ = -1;
bool deleteArmed_ = false;
enum class ConfirmAsk : uint8_t { None, Enable, Disable, Delete };
ConfirmAsk confirmAsk_ = ConfirmAsk::None;
uint32_t seenRule_ = 0;
uint32_t seenName_ = 0;
uint32_t lastRulesPollMs_ = 0;
constexpr uint32_t kRulesPollMs = 2000;

bool draftTwo_ = false;
uint8_t draftLevel_ = 0;
uint8_t draftLevel2_ = 4;
uint8_t draftR1_ = 1;
uint8_t draftR2_ = 2;
constexpr uint8_t kExtraMax = 3;
uint8_t draftExtraN_ = 0;
uint8_t draftExtra_[kExtraMax] = {};
uint8_t draftExtraN2_ = 0;
uint8_t draftExtra2_[kExtraMax] = {};
bool draftWhile_[2] = {true, true};
bool draftArrive_[2] = {false, false};
bool draftMateWhile_[2][kExtraMax] = {{true, true, true}, {true, true, true}};
bool draftMateArrive_[2][kExtraMax] = {};
uint8_t draftPickMate_ = 0xff;
bool draftEndOn_ = false;
bool draftEndOn2_ = false;
char draftMac_[18] = {};

lv_obj_t *root_ = nullptr;
lv_obj_t *titleLbl_ = nullptr;
lv_obj_t *plusBtn_ = nullptr;
lv_obj_t *gearBtn_ = nullptr;
lv_obj_t *listHost_ = nullptr;
lv_obj_t *explainHost_ = nullptr;
lv_obj_t *editHost_ = nullptr;
lv_obj_t *nameTa_ = nullptr;
lv_obj_t *editBar_ = nullptr;
lv_obj_t *editTitle_ = nullptr;
lv_obj_t *editTa_ = nullptr;
lv_obj_t *kb_ = nullptr;
lv_obj_t *errLbl_ = nullptr;
lv_obj_t *saveBtn_ = nullptr;
lv_obj_t *secondBlock_ = nullptr;
lv_obj_t *addSecondBtn_ = nullptr;
lv_obj_t *deleteBtn_ = nullptr;
lv_obj_t *confirmHost_ = nullptr;
lv_obj_t *confirmTitle_ = nullptr;
lv_obj_t *confirmName_ = nullptr;
lv_coord_t ySecond_ = 0;
lv_coord_t secondH_ = 0;
lv_obj_t *menuPanel_ = nullptr;
lv_obj_t *startFieldBtn_[2] = {};
lv_obj_t *endFieldBtn_[2] = {};
lv_obj_t *startFieldLbl_[2] = {};
lv_obj_t *endFieldLbl_[2] = {};
lv_obj_t *levelChip_[2][kLevelCount] = {};
lv_obj_t *matePlusBtn_[2] = {};
lv_obj_t *extraBtn_[2][kExtraMax] = {};
lv_obj_t *extraLbl_[2][kExtraMax] = {};
lv_obj_t *minusBtn_[2][kExtraMax] = {};
constexpr lv_coord_t kPhaseH = 32;
constexpr lv_coord_t kPhaseChip = 52;
lv_obj_t *waitWord_[2] = {};
lv_obj_t *waitOnBtn_[2] = {};
lv_obj_t *waitOffBtn_[2] = {};
lv_obj_t *arriveWord_[2] = {};
lv_obj_t *arriveOnBtn_[2] = {};
lv_obj_t *arriveOffBtn_[2] = {};
lv_obj_t *mateWaitWord_[2][kExtraMax] = {};
lv_obj_t *mateWaitOnBtn_[2][kExtraMax] = {};
lv_obj_t *mateWaitOffBtn_[2][kExtraMax] = {};
lv_obj_t *mateArriveWord_[2][kExtraMax] = {};
lv_obj_t *mateArriveOnBtn_[2][kExtraMax] = {};
lv_obj_t *mateArriveOffBtn_[2][kExtraMax] = {};
lv_obj_t *hastaLbl_[2] = {};
lv_obj_t *luegoLbl_[2] = {};
lv_obj_t *dropSecondBtn_ = nullptr;
lv_coord_t stepY_[2] = {};
OpenMenu openMenu_ = OpenMenu::None;

void showList();
void showExplain(int ix);
void showEdit(int ix);
void showTiparCirc();
void reflowEdit();
void openMenu(OpenMenu kind);
uint8_t waitCmd(const char *action, uint32_t timeoutMs);

bool hasFnCircRule() {
    const int n = MasterLink::ruleViewCount();
    for (int i = 0; i < n; ++i) {
        const MasterLink::RuleView *r = MasterLink::ruleViewAt(static_cast<uint8_t>(i));
        if (!r) {
            continue;
        }
        if (MasterLink::ruleViewIsFn(r) &&
            (strstr(r->id, "recirc") || strstr(r->id, "circulation") ||
             strcmp(r->id, "fn_recirculacao_continua") == 0)) {
            return true;
        }
        if (MasterLink::ruleViewIsFn(r)) {
            return true;
        }
    }
    return false;
}

void copyName(char *dst, size_t n, const char *src) {
    if (!dst || n == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (*src == ' ') {
        ++src;
    }
    strncpy(dst, src, n - 1);
    dst[n - 1] = '\0';
    size_t len = strlen(dst);
    while (len > 0 && dst[len - 1] == ' ') {
        dst[--len] = '\0';
    }
}

void atlasMac(char *dst, size_t n) {
    if (!dst || n == 0) {
        return;
    }
    dst[0] = '\0';
    if (MasterLink::relayCatalogCount() > 0) {
        const char *mac = MasterLink::relayCatalogMac(0);
        if (mac && mac[0]) {
            strncpy(dst, mac, n - 1);
            dst[n - 1] = '\0';
            return;
        }
    }
    const size_t ix = SlaveInventory::firstEspNowIndex();
    if (ix == SIZE_MAX) {
        return;
    }
    const SlaveInventory::Target *t = SlaveInventory::at(ix);
    if (t && t->mac[0]) {
        strncpy(dst, t->mac, n - 1);
        dst[n - 1] = '\0';
    }
}

void valveCaption(uint8_t relay1to8, char *buf, size_t n) {
    if (!buf || n == 0) {
        return;
    }
    buf[0] = '\0';
    if (relay1to8 < 1 || relay1to8 > 8) {
        snprintf(buf, n, "Relé");
        return;
    }
    const uint8_t idx = static_cast<uint8_t>(relay1to8 - 1);
    const char *web = MasterLink::relayDisplayName(draftMac_, idx);
    if (web && web[0]) {
        snprintf(buf, n, "%s", web);
        return;
    }
    snprintf(buf, n, "Relé %u", relay1to8);
}

const char *wordForUntil(const char *token) {
    if (!token || !token[0] || strcmp(token, "-") == 0) {
        return "";
    }
    for (uint8_t i = 0; i < kLevelCount; ++i) {
        if (strcmp(token, kUntil[i]) == 0) {
            return kLevelWord[i];
        }
    }
    return "";
}

int untilIndex(const char *token) {
    if (!token) {
        return 0;
    }
    for (uint8_t i = 0; i < kLevelCount; ++i) {
        if (strcmp(token, kUntil[i]) == 0) {
            return i;
        }
    }
    return 0;
}

void stepBareName(const char *step, char *dst, size_t n) {
    if (!dst || n == 0) {
        return;
    }
    dst[0] = '\0';
    if (!step) {
        return;
    }
    strncpy(dst, step, n - 1);
    dst[n - 1] = '\0';
    if (char *cut = strstr(dst, " ON")) {
        *cut = '\0';
    }
}

void levelTokenAt(const char *level, int ix, char *dst, size_t n) {
    if (!dst || n == 0) {
        return;
    }
    dst[0] = '\0';
    if (!level) {
        return;
    }
    int cur = 0;
    const char *p = level;
    while (*p) {
        const char *plus = strchr(p, '+');
        const size_t len = plus ? static_cast<size_t>(plus - p) : strlen(p);
        if (cur == ix) {
            const size_t copy = len < n - 1 ? len : n - 1;
            memcpy(dst, p, copy);
            dst[copy] = '\0';
            return;
        }
        if (!plus) {
            return;
        }
        p = plus + 1;
        ++cur;
    }
}

int leveledStep(const MasterLink::RuleView *rule, int ordinal) {
    if (!rule) {
        return -1;
    }
    int seen = 0;
    const int n = rule->stepCount < 4 ? rule->stepCount : 4;
    for (int i = 0; i < n; ++i) {
        if (!rule->untils[i][0]) {
            continue;
        }
        if (seen == ordinal) {
            return i;
        }
        ++seen;
    }
    return -1;
}

int relayOf(const MasterLink::RuleView *rule, int step) {
    if (!rule || step < 0 || step >= 4) {
        return 0;
    }
    if (rule->relays[step] >= 0 && rule->relays[step] <= 7) {
        return rule->relays[step];
    }
    char bare[48];
    stepBareName(rule->steps[step], bare, sizeof(bare));
    if (strncmp(bare, "Relé ", 5) == 0) {
        const int n = atoi(bare + 5);
        if (n >= 1 && n <= 8) {
            return n - 1;
        }
    }
    const char *mac = rule->macs[step][0] ? rule->macs[step] : draftMac_;
    for (uint8_t r = 0; r < 8; ++r) {
        const char *web = MasterLink::relayDisplayName(mac, r);
        if (web && web[0] && strcmp(web, bare) == 0) {
            return r;
        }
    }
    return 0;
}

void explainLine(lv_obj_t *parent, const char *text, bool arrow) {
    lv_obj_t *lb = lv_label_create(parent);
    lv_label_set_text(lb, text);
    lv_obj_set_width(lb, LCD_H_RES - 48);
    lv_label_set_long_mode(lb, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(lb, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lb, arrow ? AppTheme::muted() : AppTheme::text(), 0);
    lv_obj_set_style_text_align(lb, arrow ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
}

void paintExplainFn(lv_obj_t *parent, const MasterLink::RuleView *rule) {
    if (!parent || !rule) {
        return;
    }
    explainLine(parent, "Regla tipada fija", false);
    explainLine(parent, "Simple: bomba de recirculacion Atlas.", false);
    if (rule->stepCount > 0 && rule->steps[0][0]) {
        explainLine(parent, rule->steps[0], false);
    }
    if (rule->relays[0] >= 0 && rule->relays[0] <= 7) {
        char line[96];
        const char *mac = rule->macs[0][0] ? rule->macs[0] : nullptr;
        const char *web =
            MasterLink::relayDisplayName(mac, static_cast<uint8_t>(rule->relays[0]));
        if (web && web[0]) {
            snprintf(line, sizeof(line), "Rele: %s (R%d)", web, rule->relays[0] + 1);
        } else {
            snprintf(line, sizeof(line), "Rele Atlas R%d", rule->relays[0] + 1);
        }
        explainLine(parent, line, false);
    }
    explainLine(parent, rule->enabled ? "Estado: activa" : "Estado: parada", false);
    explainLine(parent, "Engranaje: cambiar tipagem.", true);
}

void paintExplainSteps(lv_obj_t *parent, const MasterLink::RuleView *rule) {
    if (!parent) {
        return;
    }
    if (MasterLink::ruleViewIsFn(rule)) {
        paintExplainFn(parent, rule);
        return;
    }
    if (!rule || rule->stepCount == 0) {
        explainLine(parent, "Sin pasos de nivel.", false);
        return;
    }
    bool anyUntil = false;
    for (uint8_t s = 0; s < rule->stepCount && s < 4; ++s) {
        if (rule->untils[s][0]) {
            anyUntil = true;
            break;
        }
    }
    bool any = false;
    for (uint8_t s = 0; s < rule->stepCount && s < 4; ++s) {
        if (anyUntil && !rule->untils[s][0]) {
            continue;
        }
        char bare[48];
        stepBareName(rule->steps[s], bare, sizeof(bare));
        const char *mac = rule->macs[s][0] ? rule->macs[s] : nullptr;
        if (rule->relays[s] >= 0 && rule->relays[s] <= 7) {
            const char *web =
                MasterLink::relayDisplayName(mac, static_cast<uint8_t>(rule->relays[s]));
            if (web && web[0]) {
                strncpy(bare, web, sizeof(bare) - 1);
                bare[sizeof(bare) - 1] = '\0';
            }
        }
        char token[16];
        if (rule->untils[s][0]) {
            strncpy(token, rule->untils[s], sizeof(token) - 1);
            token[sizeof(token) - 1] = '\0';
        } else {
            levelTokenAt(rule->level, rule->stepCount > 1 ? s : 0, token, sizeof(token));
        }
        const char *hasta = wordForUntil(token);
        char joined[140];
        strncpy(joined, bare, sizeof(joined) - 1);
        joined[sizeof(joined) - 1] = '\0';
        const uint8_t mates = rule->mateCount[s] > 3 ? 3 : rule->mateCount[s];
        for (uint8_t m = 0; m < mates; ++m) {
            const int mr = rule->mates[s][m];
            if (mr < 0 || mr > 7) {
                continue;
            }
            char extraName[40];
            const char *web =
                MasterLink::relayDisplayName(mac, static_cast<uint8_t>(mr));
            if (web && web[0]) {
                snprintf(extraName, sizeof(extraName), "%s", web);
            } else {
                snprintf(extraName, sizeof(extraName), "Relé %d", mr + 1);
            }
            const size_t used = strlen(joined);
            if (used + 3 < sizeof(joined)) {
                snprintf(joined + used, sizeof(joined) - used, " + %s", extraName);
            }
        }
        char piece[180];
        if (joined[0] && hasta[0]) {
            snprintf(piece, sizeof(piece), "%s abierto hasta %s", joined, hasta);
        } else if (joined[0]) {
            snprintf(piece, sizeof(piece), "%s encendido", joined);
        } else {
            continue;
        }
        if (any) {
            explainLine(parent, LV_SYMBOL_DOWN, true);
        }
        explainLine(parent, piece, false);
        any = true;
        if (hasta[0]) {
            explainLine(parent, LV_SYMBOL_DOWN, true);
            explainLine(parent, "al llegar cierra", false);
        }
    }
    if (!any) {
        explainLine(parent, "Sin pasos de nivel.", false);
    }
}

void closeMenu() {
    openMenu_ = OpenMenu::None;
    if (menuPanel_) {
        lv_obj_add_flag(menuPanel_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clean(menuPanel_);
    }
}

void hideKb() {
    UiKit::hideKbPreview(editBar_, kb_);
    if (nameTa_) {
        lv_obj_clear_state(nameTa_, LV_STATE_FOCUSED);
    }
}

void clearErr() {
    if (!errLbl_) {
        return;
    }
    lv_label_set_text(errLbl_, "");
    lv_obj_add_flag(errLbl_, LV_OBJ_FLAG_HIDDEN);
}

void showErr(const char *msg) {
    if (!errLbl_) {
        return;
    }
    lv_label_set_text(errLbl_, msg ? msg : "");
    if (msg && msg[0]) {
        lv_obj_clear_flag(errLbl_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(errLbl_, LV_OBJ_FLAG_HIDDEN);
    }
}

void setFieldText(lv_obj_t *lbl, const char *text) {
    if (lbl) {
        lv_label_set_text(lbl, text ? text : "");
    }
}

void paintChoice(lv_obj_t *btn, bool on) {
    if (!btn) {
        return;
    }
    UiKit::applySelectionStyle(btn, on, false);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
}

void refreshFields() {
    char name[40];
    valveCaption(draftR1_ ? draftR1_ : 1, name, sizeof(name));
    setFieldText(startFieldLbl_[0], name);
    setFieldText(endFieldLbl_[0], draftEndOn_ ? "abre" : "cierra");
    valveCaption(draftR2_ ? draftR2_ : 2, name, sizeof(name));
    setFieldText(startFieldLbl_[1], name);
    setFieldText(endFieldLbl_[1], draftEndOn2_ ? "abre" : "cierra");
    for (uint8_t step = 0; step < 2; ++step) {
        paintChoice(waitOnBtn_[step], draftWhile_[step]);
        paintChoice(waitOffBtn_[step], !draftWhile_[step]);
        paintChoice(arriveOnBtn_[step], draftArrive_[step]);
        paintChoice(arriveOffBtn_[step], !draftArrive_[step]);
        for (uint8_t i = 0; i < kExtraMax; ++i) {
            paintChoice(mateWaitOnBtn_[step][i], draftMateWhile_[step][i]);
            paintChoice(mateWaitOffBtn_[step][i], !draftMateWhile_[step][i]);
            paintChoice(mateArriveOnBtn_[step][i], draftMateArrive_[step][i]);
            paintChoice(mateArriveOffBtn_[step][i], !draftMateArrive_[step][i]);
        }
    }
    const uint8_t extraN[2] = {draftExtraN_, draftExtraN2_};
    const uint8_t *extraSrc[2] = {draftExtra_, draftExtra2_};
    for (uint8_t step = 0; step < 2; ++step) {
        for (uint8_t i = 0; i < kExtraMax; ++i) {
            if (i < extraN[step]) {
                valveCaption(extraSrc[step][i] ? extraSrc[step][i] : 1, name, sizeof(name));
                setFieldText(extraLbl_[step][i], name);
            }
        }
    }
    const uint8_t sel[2] = {draftLevel_, draftLevel2_};
    for (uint8_t step = 0; step < 2; ++step) {
        for (uint8_t i = 0; i < kLevelCount; ++i) {
            paintChoice(levelChip_[step][i], i == sel[step]);
        }
    }
    reflowEdit();
}

void placeSave() {
    const lv_coord_t y = draftTwo_ ? (ySecond_ + secondH_ + 8) : (ySecond_ + 8);
    if (errLbl_) {
        lv_obj_set_pos(errLbl_, 12, y);
    }
    if (saveBtn_) {
        lv_obj_set_pos(saveBtn_, 20, y + 28);
    }
}

void applySecondVisible() {
    if (secondBlock_) {
        if (draftTwo_) {
            lv_obj_clear_flag(secondBlock_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(secondBlock_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (addSecondBtn_) {
        if (draftTwo_) {
            lv_obj_add_flag(addSecondBtn_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_flag(addSecondBtn_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    reflowEdit();
}

void onAddMate(lv_event_t *e) {
    const uint8_t step = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    uint8_t &n = step ? draftExtraN2_ : draftExtraN_;
    uint8_t *arr = step ? draftExtra2_ : draftExtra_;
    if (n >= kExtraMax) {
        return;
    }
    const uint8_t primary = step ? (draftR2_ ? draftR2_ : 2) : (draftR1_ ? draftR1_ : 1);
    uint8_t pick = 1;
    for (uint8_t r = 1; r <= 8; ++r) {
        bool used = r == primary;
        for (uint8_t i = 0; i < n; ++i) {
            if (arr[i] == r) {
                used = true;
                break;
            }
        }
        if (!used) {
            pick = r;
            break;
        }
    }
    draftMateWhile_[step][n] = true;
    draftMateArrive_[step][n] = false;
    arr[n++] = pick;
    closeMenu();
    refreshFields();
}

void onDropMate(lv_event_t *e) {
    const uintptr_t code = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    const uint8_t step = static_cast<uint8_t>(((code >> 4) & 0x0f) - 1);
    const uint8_t ix = static_cast<uint8_t>((code & 0x0f) - 1);
    uint8_t &n = step ? draftExtraN2_ : draftExtraN_;
    uint8_t *arr = step ? draftExtra2_ : draftExtra_;
    if (ix >= n) {
        return;
    }
    for (uint8_t i = ix; i + 1 < n; ++i) {
        arr[i] = arr[i + 1];
        draftMateWhile_[step][i] = draftMateWhile_[step][i + 1];
        draftMateArrive_[step][i] = draftMateArrive_[step][i + 1];
    }
    --n;
    closeMenu();
    refreshFields();
}

void onMateField(lv_event_t *e) {
    const uintptr_t code = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    draftPickMate_ = static_cast<uint8_t>((code & 0x0f) - 1);
    const uint8_t step = static_cast<uint8_t>(((code >> 4) & 0x0f) - 1);
    openMenu(step ? OpenMenu::Start2 : OpenMenu::Start1);
}

void onBack(lv_event_t *) {
    closeMenu();
    hideKb();
    if (mode_ == Mode::Edit || mode_ == Mode::Explain || mode_ == Mode::TiparCirc) {
        showList();
        return;
    }
    NavShell::back();
}

void onRow(lv_event_t *e) {
    if (!lv_event_get_user_data(e)) {
        return;
    }
    const int ix = static_cast<int>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e))) - 1;
    showExplain(ix);
}

void onNew(lv_event_t *) {
    /* Sin tipagem de recirculacion: + abre tipar (como web). Con tipagem: regla motor. */
    if (!hasFnCircRule()) {
        showTiparCirc();
        return;
    }
    showEdit(-1);
}

void onGear(lv_event_t *) {
    if (explainIx_ < 0) {
        return;
    }
    const MasterLink::RuleView *rule =
        MasterLink::ruleViewAt(static_cast<uint8_t>(explainIx_));
    if (MasterLink::ruleViewIsFn(rule)) {
        showTiparCirc();
        return;
    }
    showEdit(explainIx_);
}

void onTiparRelay(lv_event_t *e) {
    const uintptr_t code = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    if (code == 0 || code > 8) {
        return;
    }
    const uint8_t relay = static_cast<uint8_t>(code - 1);
    atlasMac(draftMac_, sizeof(draftMac_));
    if (!draftMac_[0]) {
        return;
    }
    MasterLink::clearLastCmdAck();
    MasterLink::sendCircBind(draftMac_, relay);
    if (waitCmd("circ_bind", 3000) != 1) {
        return;
    }
    MasterLink::requestRules();
    showList();
}

void onToggle(lv_event_t *) {
    const MasterLink::RuleView *rule = MasterLink::ruleViewAt(static_cast<uint8_t>(explainIx_));
    if (!rule || !confirmHost_ || !confirmTitle_ || !confirmName_) {
        return;
    }
    confirmAsk_ = rule->enabled ? ConfirmAsk::Disable : ConfirmAsk::Enable;
    lv_label_set_text(confirmTitle_,
                      rule->enabled ? "Desactivar esta regla?" : "Activar esta regla?");
    lv_label_set_text(confirmName_, rule->name);
    lv_obj_clear_flag(confirmHost_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(confirmHost_);
}

void commitToggle(bool next) {
    const MasterLink::RuleView *rule = MasterLink::ruleViewAt(static_cast<uint8_t>(explainIx_));
    if (!rule) {
        showList();
        return;
    }
    char id[48];
    strncpy(id, rule->id, sizeof(id) - 1);
    id[sizeof(id) - 1] = '\0';
    MasterLink::clearLastCmdAck();
    MasterLink::sendRuleSet(id, next);
    if (waitCmd("rule_set", 2500) != 1) {
        return;
    }
    MasterLink::setRuleViewEnabled(static_cast<uint8_t>(explainIx_), next);
    showExplain(explainIx_);
    MasterLink::requestRules();
}

void onDelete(lv_event_t *) {
    const MasterLink::RuleView *rule = MasterLink::ruleViewAt(static_cast<uint8_t>(explainIx_));
    if (!rule || !confirmHost_ || !confirmTitle_ || !confirmName_) {
        return;
    }
    confirmAsk_ = ConfirmAsk::Delete;
    lv_label_set_text(confirmTitle_,
                      MasterLink::ruleViewIsFn(rule) ? "Quitar tipagem?" : "Eliminar esta regla?");
    lv_label_set_text(confirmName_, rule->name);
    lv_obj_clear_flag(confirmHost_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(confirmHost_);
}

void commitDelete() {
    const MasterLink::RuleView *rule = MasterLink::ruleViewAt(static_cast<uint8_t>(explainIx_));
    if (!rule) {
        showList();
        return;
    }
    MasterLink::sendRuleDelete(rule->id);
    MasterLink::dropRuleView(static_cast<uint8_t>(explainIx_));
    showList();
}

void onConfirmNo(lv_event_t *) {
    confirmAsk_ = ConfirmAsk::None;
    if (confirmHost_) {
        lv_obj_add_flag(confirmHost_, LV_OBJ_FLAG_HIDDEN);
    }
}

void onConfirmYes(lv_event_t *) {
    const ConfirmAsk ask = confirmAsk_;
    onConfirmNo(nullptr);
    if (ask == ConfirmAsk::Delete) {
        commitDelete();
    } else if (ask == ConfirmAsk::Enable || ask == ConfirmAsk::Disable) {
        commitToggle(ask == ConfirmAsk::Enable);
    }
}

void onIgnore(lv_event_t *) {}

void onPhase(lv_event_t *e) {
    const uintptr_t code = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    const uint8_t step = static_cast<uint8_t>(code & 1);
    const bool arrive = ((code >> 1) & 1) != 0;
    const bool on = ((code >> 2) & 1) != 0;
    const uint8_t mate = static_cast<uint8_t>((code >> 4) & 0x0f);
    bool *flag = nullptr;
    if (mate == 0) {
        flag = arrive ? &draftArrive_[step] : &draftWhile_[step];
    } else if (mate <= kExtraMax) {
        flag = arrive ? &draftMateArrive_[step][mate - 1] : &draftMateWhile_[step][mate - 1];
    }
    if (!flag || *flag == on) {
        return;
    }
    *flag = on;
    refreshFields();
}

void onNameFocus(lv_event_t *) {
    closeMenu();
    if (!kb_ || !nameTa_ || !editBar_ || !editTa_) {
        return;
    }
    const char *cur = lv_textarea_get_text(nameTa_);
    UiKit::showKbPreview(editBar_, kb_, editTa_, editTitle_, "Nombre", cur ? cur : "", false,
                         kNameLen - 1, nullptr);
}

void onKbDone(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_READY && editTa_ && nameTa_) {
        lv_textarea_set_text(nameTa_, lv_textarea_get_text(editTa_));
    }
    hideKb();
}

void onPickLevel(lv_event_t *e) {
    const uintptr_t raw = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    if (raw == 0) {
        return;
    }
    const uint8_t level = static_cast<uint8_t>(raw - 1);
    const bool second = openMenu_ == OpenMenu::Level2;
    if (second) {
        draftLevel2_ = level < kLevelCount ? level : 0;
    } else {
        draftLevel_ = level < kLevelCount ? level : 0;
    }
    refreshFields();
    closeMenu();
    clearErr();
}

void onPickState(lv_event_t *e) {
    const uintptr_t code = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    const OpenMenu which = openMenu_;
    if (which == OpenMenu::End1 || which == OpenMenu::End2) {
        const bool on = code == 2;
        if (which == OpenMenu::End2) {
            draftEndOn2_ = on;
        } else {
            draftEndOn_ = on;
        }
    } else {
        const uint8_t relay = static_cast<uint8_t>(code);
        const uint8_t r = relay >= 1 && relay <= 8 ? relay : 1;
        const bool second = which == OpenMenu::Start2;
        uint8_t *mates = second ? draftExtra2_ : draftExtra_;
        const uint8_t mateN = second ? draftExtraN2_ : draftExtraN_;
        if (draftPickMate_ < mateN) {
            mates[draftPickMate_] = r;
        } else if (second) {
            draftR2_ = r;
        } else {
            draftR1_ = r;
        }
        draftPickMate_ = 0xff;
    }
    refreshFields();
    closeMenu();
    clearErr();
}

void onLevelChip(lv_event_t *e) {
    const uintptr_t code = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    if (code == 0) {
        return;
    }
    const uint8_t step = static_cast<uint8_t>(((code >> 4) & 0x0f) - 1);
    const uint8_t level = static_cast<uint8_t>((code & 0x0f) - 1);
    if (step) {
        draftLevel2_ = level < kLevelCount ? level : 0;
    } else {
        draftLevel_ = level < kLevelCount ? level : 0;
    }
    refreshFields();
    closeMenu();
    clearErr();
}

void onAddSecond(lv_event_t *) {
    closeMenu();
    draftTwo_ = true;
    applySecondVisible();
    refreshFields();
    clearErr();
}

void onDropSecond(lv_event_t *) {
    closeMenu();
    draftTwo_ = false;
    applySecondVisible();
    clearErr();
}

uint8_t waitCmd(const char *action, uint32_t timeoutMs) {
    const uint32_t t0 = millis();
    while (static_cast<uint32_t>(millis() - t0) < timeoutMs) {
        MasterLink::loop();
        if (MasterLink::lastCmdAckState() != 0 &&
            strcmp(MasterLink::lastCmdAction(), action) == 0) {
            return MasterLink::lastCmdAckState();
        }
        delay(20);
    }
    return 0;
}

void onSave(lv_event_t *) {
    if (editBar_ && editTa_ && !lv_obj_has_flag(editBar_, LV_OBJ_FLAG_HIDDEN) && nameTa_) {
        lv_textarea_set_text(nameTa_, lv_textarea_get_text(editTa_));
        hideKb();
    }
    char name[kNameLen];
    copyName(name, sizeof(name), nameTa_ ? lv_textarea_get_text(nameTa_) : "");
    if (name[0] == '\0') {
        showErr("Escribe el nombre de la regla.");
        return;
    }
    if (!draftMac_[0]) {
        atlasMac(draftMac_, sizeof(draftMac_));
    }
    if (!draftMac_[0]) {
        showErr("Sin Atlas.");
        return;
    }
    const char *keepId = nullptr;
    if (editIx_ >= 0) {
        const MasterLink::RuleView *rule = MasterLink::ruleViewAt(static_cast<uint8_t>(editIx_));
        if (rule && rule->id[0]) {
            keepId = rule->id;
        }
    }
    const int relay2 = draftTwo_ ? static_cast<int>(draftR2_ - 1) : -1;
    const char *until2 = draftTwo_ ? kUntil[draftLevel2_ < kLevelCount ? draftLevel2_ : 0] : nullptr;
    auto packMates = [](uint8_t primary1, const uint8_t *src, const bool *srcWait, const bool *srcArrive,
                        uint8_t n, uint8_t *dst, uint8_t *dstWait, uint8_t *dstArrive, uint8_t &dn) {
        dn = 0;
        for (uint8_t i = 0; i < n && dn < kExtraMax; ++i) {
            if (src[i] < 1 || src[i] > 8 || src[i] == primary1) {
                continue;
            }
            const uint8_t zero = static_cast<uint8_t>(src[i] - 1);
            bool dup = false;
            for (uint8_t j = 0; j < dn; ++j) {
                if (dst[j] == zero) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                dstWait[dn] = srcWait && srcWait[i] ? 1 : 0;
                dstArrive[dn] = srcArrive && srcArrive[i] ? 1 : 0;
                dst[dn++] = zero;
            }
        }
    };
    uint8_t extra[kExtraMax];
    uint8_t extraWait[kExtraMax];
    uint8_t extraArrive[kExtraMax];
    uint8_t extraN = 0;
    uint8_t extra2[kExtraMax];
    uint8_t extraWait2[kExtraMax];
    uint8_t extraArrive2[kExtraMax];
    uint8_t extra2N = 0;
    packMates(draftR1_, draftExtra_, draftMateWhile_[0], draftMateArrive_[0], draftExtraN_, extra,
              extraWait, extraArrive, extraN);
    if (draftTwo_) {
        packMates(draftR2_, draftExtra2_, draftMateWhile_[1], draftMateArrive_[1], draftExtraN2_, extra2,
                  extraWait2, extraArrive2, extra2N);
    }
    MasterLink::clearLastCmdAck();
    MasterLink::sendRuleCreate(name, draftMac_, static_cast<uint8_t>(draftR1_ - 1),
                               kUntil[draftLevel_ < kLevelCount ? draftLevel_ : 0], relay2, until2, keepId,
                               extra, extraN, extra2, extra2N, draftWhile_[0] ? 1 : 0, draftArrive_[0] ? 1 : 0,
                               extraWait, extraArrive, draftWhile_[1] ? 1 : 0, draftArrive_[1] ? 1 : 0,
                               extraWait2, extraArrive2);
    const uint8_t ack = waitCmd("rule_create", 2500);
    hideKb();
    closeMenu();
    if (ack != 1) {
        showErr(ack == 2 ? "El Master rechazo la regla." : "Sin respuesta del Master.");
        return;
    }
    showList();
    MasterLink::requestRules();
}

void clipBtnLabel(lv_obj_t *btn, lv_coord_t w) {
    if (!btn || lv_obj_get_child_cnt(btn) == 0) {
        return;
    }
    lv_obj_t *lbl = lv_obj_get_child(btn, 0);
    if (!lbl) {
        return;
    }
    lv_obj_set_width(lbl, w > 12 ? w - 12 : w);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 8, 0);
}

void fillMenu(OpenMenu kind, uint8_t selectedRelay, bool selectedOn);
void openMenu(OpenMenu kind);

void onField(lv_event_t *e) {
    draftPickMate_ = 0xff;
    const auto kind = static_cast<OpenMenu>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    openMenu(kind);
}

void fillMenu(OpenMenu kind, uint8_t selectedRelay, bool selectedOn) {
    if (!menuPanel_) {
        return;
    }
    lv_obj_clean(menuPanel_);
    const bool levels = kind == OpenMenu::Level1 || kind == OpenMenu::Level2;
    const bool ending = kind == OpenMenu::End1 || kind == OpenMenu::End2;
    const lv_coord_t rowH = AppTheme::TOUCH_MIN_H;
    const lv_coord_t rowGap = 4;
    const lv_coord_t innerW = lv_obj_get_width(menuPanel_) - 8;
    const uint8_t count = levels ? kLevelCount : (ending ? 2 : 8);
    for (uint8_t i = 0; i < count; ++i) {
        char lab[40];
        uintptr_t code = i + 1;
        bool selected = false;
        if (levels) {
            snprintf(lab, sizeof(lab), "%s", kLevelBtn[i]);
            selected = selectedRelay == i;
            code = i + 1;
        } else if (ending) {
            const bool on = i == 0;
            snprintf(lab, sizeof(lab), "%s", on ? "abre" : "cierra");
            code = on ? 2u : 1u;
            selected = on == selectedOn;
        } else {
            const uint8_t relay = static_cast<uint8_t>(i + 1);
            valveCaption(relay, lab, sizeof(lab));
            code = relay;
            selected = relay == selectedRelay;
        }
        lv_obj_t *btn = UiKit::makeSecondaryButton(menuPanel_, lab, innerW > 40 ? innerW : 40, rowH,
                                                   onIgnore);
        lv_obj_set_pos(btn, 4, 4 + static_cast<lv_coord_t>(i) * (rowH + rowGap));
        lv_obj_add_event_cb(btn, levels ? onPickLevel : onPickState, LV_EVENT_CLICKED,
                            reinterpret_cast<void *>(code));
        clipBtnLabel(btn, innerW > 40 ? innerW : 40);
        paintChoice(btn, selected);
    }
}

void openMenu(OpenMenu kind) {
    if (!menuPanel_ || !root_) {
        return;
    }
    if (openMenu_ == kind) {
        closeMenu();
        return;
    }
    hideKb();
    lv_obj_t *anchor = nullptr;
    bool levels = false;
    uint8_t selectedRelay = 0;
    bool selectedOn = false;
    switch (kind) {
    case OpenMenu::Level1:
        anchor = levelChip_[0][draftLevel_ < kLevelCount ? draftLevel_ : 0];
        levels = true;
        selectedRelay = draftLevel_;
        break;
    case OpenMenu::Start1:
        if (draftPickMate_ < draftExtraN_ && extraBtn_[0][draftPickMate_]) {
            anchor = extraBtn_[0][draftPickMate_];
            selectedRelay = draftExtra_[draftPickMate_];
        } else {
            anchor = startFieldBtn_[0];
            selectedRelay = draftR1_;
        }
        break;
    case OpenMenu::End1:
        anchor = endFieldBtn_[0];
        selectedOn = draftEndOn_;
        break;
    case OpenMenu::Level2:
        anchor = levelChip_[1][draftLevel2_ < kLevelCount ? draftLevel2_ : 0];
        levels = true;
        selectedRelay = draftLevel2_;
        break;
    case OpenMenu::Start2:
        if (draftPickMate_ < draftExtraN2_ && extraBtn_[1][draftPickMate_]) {
            anchor = extraBtn_[1][draftPickMate_];
            selectedRelay = draftExtra2_[draftPickMate_];
        } else {
            anchor = startFieldBtn_[1];
            selectedRelay = draftR2_ ? draftR2_ : 2;
        }
        break;
    case OpenMenu::End2:
        anchor = endFieldBtn_[1];
        selectedOn = draftEndOn2_;
        break;
    case OpenMenu::None:
        closeMenu();
        return;
    }
    if (!anchor) {
        return;
    }
    openMenu_ = kind;
    const bool ending = kind == OpenMenu::End1 || kind == OpenMenu::End2;
    const lv_coord_t menuW = ending ? 160 : (levels ? 180 : 280);
    const lv_coord_t rowH = AppTheme::TOUCH_MIN_H;
    const uint8_t visible = ending ? 2 : 4;
    const lv_coord_t menuH = 8 + visible * (rowH + 4);
    lv_obj_set_size(menuPanel_, menuW, menuH);
    fillMenu(kind, selectedRelay, selectedOn);

    lv_area_t fa;
    lv_area_t ra;
    lv_obj_get_coords(anchor, &fa);
    lv_obj_get_coords(root_, &ra);
    lv_coord_t x = fa.x1 - ra.x1;
    lv_coord_t y = fa.y2 - ra.y1 + 2;
    if (x + menuW > LCD_H_RES - 8) {
        x = LCD_H_RES - 8 - menuW;
    }
    if (x < 8) {
        x = 8;
    }
    if (y + menuH > LCD_V_RES - 8) {
        y = fa.y1 - ra.y1 - menuH - 2;
    }
    if (y < AppTheme::MENU_LIST_TOP) {
        y = AppTheme::MENU_LIST_TOP;
    }
    lv_obj_set_pos(menuPanel_, x, y);
    lv_obj_clear_flag(menuPanel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(menuPanel_);
}

void makePick(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, OpenMenu kind,
              lv_obj_t **btnOut, lv_obj_t **lblOut) {
    lv_obj_t *btn = UiKit::makeSecondaryButton(parent, " ", w, AppTheme::TOUCH_MIN_H, onIgnore);
    lv_obj_set_pos(btn, x, y);
    lv_obj_add_event_cb(btn, onField, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(static_cast<uintptr_t>(kind)));
    lv_obj_t *lbl = lv_obj_get_child(btn, 0);
    if (lbl) {
        lv_obj_set_width(lbl, w > 22 ? w - 22 : w);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 6, 0);
    }
    lv_obj_t *mark = lv_label_create(btn);
    lv_label_set_text(mark, LV_SYMBOL_DOWN);
    lv_obj_set_style_text_color(mark, AppTheme::muted(), 0);
    lv_obj_set_style_text_font(mark, &lv_font_montserrat_14, 0);
    lv_obj_align(mark, LV_ALIGN_RIGHT_MID, -4, 0);
    if (btnOut) {
        *btnOut = btn;
    }
    if (lblOut) {
        *lblOut = lbl;
    }
}

lv_obj_t *placeWord(lv_obj_t *parent, const char *text, lv_coord_t x, lv_coord_t y) {
    lv_obj_t *lab = lv_label_create(parent);
    lv_label_set_text(lab, text);
    lv_obj_set_style_text_color(lab, AppTheme::muted(), 0);
    lv_obj_set_style_text_font(lab, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lab, x, y + 14);
    return lab;
}

void paintStepBadge(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, uint8_t step) {
    const bool first = step == 0;
    lv_obj_t *badge = lv_obj_create(parent);
    lv_obj_remove_style_all(badge);
    lv_obj_set_size(badge, 28, 28);
    lv_obj_set_pos(badge, x, y + 8);
    lv_obj_set_style_radius(badge, 14, 0);
    lv_obj_set_style_bg_color(badge, first ? AppTheme::accent() : AppTheme::surfaceAlt(), 0);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *num = lv_label_create(badge);
    lv_label_set_text(num, first ? "1" : "2");
    lv_obj_set_style_text_color(num, first ? AppTheme::bg() : AppTheme::text(), 0);
    lv_obj_set_style_text_font(num, &lv_font_montserrat_16, 0);
    lv_obj_center(num);
}

void placePhaseRow(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, uintptr_t base, bool hidden,
                   lv_obj_t **waitWord, lv_obj_t **waitOn, lv_obj_t **waitOff, lv_obj_t **arriveWord,
                   lv_obj_t **arriveOn, lv_obj_t **arriveOff) {
    const lv_coord_t gap = 4;
    auto caption = [&](const char *text, lv_coord_t px) {
        lv_obj_t *lab = lv_label_create(parent);
        lv_label_set_text(lab, text);
        lv_obj_set_style_text_color(lab, AppTheme::muted(), 0);
        lv_obj_set_style_text_font(lab, &lv_font_montserrat_14, 0);
        lv_obj_set_pos(lab, px, y + 8);
        if (hidden) {
            lv_obj_add_flag(lab, LV_OBJ_FLAG_HIDDEN);
        }
        return lab;
    };
    auto chip = [&](const char *text, lv_coord_t px, uintptr_t pack) {
        lv_obj_t *btn = UiKit::makeSecondaryButton(parent, text, kPhaseChip, kPhaseH, onIgnore);
        lv_obj_set_pos(btn, px, y);
        lv_obj_remove_event_cb(btn, onIgnore);
        lv_obj_add_event_cb(btn, onPhase, LV_EVENT_CLICKED, reinterpret_cast<void *>(pack));
        if (hidden) {
            lv_obj_add_flag(btn, LV_OBJ_FLAG_HIDDEN);
        }
        return btn;
    };
    lv_coord_t px = x;
    *waitWord = caption("espera", px);
    px += 58;
    *waitOn = chip("ON", px, base | (1u << 2));
    px += kPhaseChip + gap;
    *waitOff = chip("OFF", px, base);
    px += kPhaseChip + 12;
    *arriveWord = caption("llega", px);
    px += 50;
    *arriveOn = chip("ON", px, base | (1u << 1) | (1u << 2));
    px += kPhaseChip + gap;
    *arriveOff = chip("OFF", px, base | (1u << 1));
}

void showPhaseItem(lv_obj_t *obj, lv_coord_t y, bool show) {
    if (!obj) {
        return;
    }
    if (show) {
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_y(obj, y);
    } else {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

lv_coord_t placeStepFields(lv_obj_t *parent, lv_coord_t y, uint8_t step) {
    const bool second = step != 0;
    const lv_coord_t gap = 4;
    const lv_coord_t left = 8;
    const lv_coord_t h = AppTheme::TOUCH_MIN_H;
    const lv_coord_t plusW = 44;
    const OpenMenu valveKind = second ? OpenMenu::Start2 : OpenMenu::Start1;
    stepY_[step] = y;
    paintStepBadge(parent, left, y, step);
    placeWord(parent, "Abrir", left + 28 + gap, y);
    lv_coord_t x = left + 28 + gap + 44 + gap;
    const lv_coord_t valveW = LCD_H_RES - 8 - x - plusW - gap;
    const lv_coord_t usedValve = valveW > 80 ? valveW : 80;
    makePick(parent, x, y, usedValve, valveKind, &startFieldBtn_[step], &startFieldLbl_[step]);
    lv_obj_t *plus = UiKit::makeSecondaryButton(parent, "+", plusW, h, onIgnore);
    lv_obj_set_pos(plus, x + usedValve + gap, y);
    if (lv_obj_t *plusLbl = lv_obj_get_child(plus, 0)) {
        lv_obj_set_style_text_font(plusLbl, &lv_font_montserrat_36, 0);
    }
    lv_obj_remove_event_cb(plus, onIgnore);
    lv_obj_add_event_cb(plus, onAddMate, LV_EVENT_CLICKED,
                        reinterpret_cast<void *>(static_cast<uintptr_t>(step)));
    matePlusBtn_[step] = plus;
    for (uint8_t i = 0; i < kExtraMax; ++i) {
        const uintptr_t pack = (static_cast<uintptr_t>(step + 1) << 4) | (i + 1);
        lv_obj_t *btn = UiKit::makeSecondaryButton(parent, " ", usedValve, h, onIgnore);
        lv_obj_set_pos(btn, x, y);
        lv_obj_add_flag(btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_event_cb(btn, onIgnore);
        lv_obj_add_event_cb(btn, onMateField, LV_EVENT_CLICKED, reinterpret_cast<void *>(pack));
        lv_obj_t *lbl = lv_obj_get_child(btn, 0);
        if (lbl) {
            lv_obj_set_width(lbl, usedValve > 22 ? usedValve - 22 : usedValve);
            lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
            lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_LEFT, 0);
            lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 6, 0);
        }
        extraBtn_[step][i] = btn;
        extraLbl_[step][i] = lbl;
        lv_obj_t *minus = UiKit::makeSecondaryButton(parent, "-", plusW, h, onIgnore);
        lv_obj_set_pos(minus, x + usedValve + gap, y);
        if (lv_obj_t *minusLbl = lv_obj_get_child(minus, 0)) {
            lv_obj_set_style_text_font(minusLbl, &lv_font_montserrat_32, 0);
        }
        lv_obj_add_flag(minus, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_event_cb(minus, onIgnore);
        lv_obj_add_event_cb(minus, onDropMate, LV_EVENT_CLICKED, reinterpret_cast<void *>(pack));
        minusBtn_[step][i] = minus;
        const uintptr_t phasePack = static_cast<uintptr_t>(step) | (static_cast<uintptr_t>(i + 1) << 4);
        placePhaseRow(parent, x, y, phasePack, true, &mateWaitWord_[step][i], &mateWaitOnBtn_[step][i],
                      &mateWaitOffBtn_[step][i], &mateArriveWord_[step][i], &mateArriveOnBtn_[step][i],
                      &mateArriveOffBtn_[step][i]);
    }
    placePhaseRow(parent, x, y + h + 4, step, false, &waitWord_[step], &waitOnBtn_[step],
                  &waitOffBtn_[step], &arriveWord_[step], &arriveOnBtn_[step], &arriveOffBtn_[step]);

    const lv_coord_t y2 = y + h + 6;
    hastaLbl_[step] = placeWord(parent, "hasta", left, y2);
    x = left + 46;
    const lv_coord_t chipsSpan = LCD_H_RES - 8 - x;
    const lv_coord_t chipGaps = static_cast<lv_coord_t>(kLevelCount - 1) * gap;
    const lv_coord_t chipW = (chipsSpan - chipGaps) / kLevelCount;
    const lv_coord_t usedW = chipW > 48 ? chipW : 48;
    for (uint8_t i = 0; i < kLevelCount; ++i) {
        const uintptr_t pack = (static_cast<uintptr_t>(step + 1) << 4) | (i + 1);
        lv_obj_t *chip =
            UiKit::makeSecondaryButton(parent, kLevelBtn[i], usedW, h, onIgnore);
        lv_obj_set_pos(chip, x, y2);
        lv_obj_add_event_cb(chip, onLevelChip, LV_EVENT_CLICKED, reinterpret_cast<void *>(pack));
        levelChip_[step][i] = chip;
        x += usedW + gap;
    }
    luegoLbl_[step] = nullptr;
    endFieldBtn_[step] = nullptr;
    endFieldLbl_[step] = nullptr;
    return h + 6 + h;
}

lv_coord_t layoutStep(uint8_t step) {
    const lv_coord_t h = AppTheme::TOUCH_MIN_H;
    const uint8_t n = step == 0 ? draftExtraN_ : draftExtraN2_;
    lv_coord_t y = stepY_[step] + h + 4;
    showPhaseItem(waitWord_[step], y + 8, true);
    showPhaseItem(waitOnBtn_[step], y, true);
    showPhaseItem(waitOffBtn_[step], y, true);
    showPhaseItem(arriveWord_[step], y + 8, true);
    showPhaseItem(arriveOnBtn_[step], y, true);
    showPhaseItem(arriveOffBtn_[step], y, true);
    y += kPhaseH + 4;
    for (uint8_t i = 0; i < kExtraMax; ++i) {
        const bool show = i < n;
        if (extraBtn_[step][i]) {
            if (show) {
                lv_obj_clear_flag(extraBtn_[step][i], LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_y(extraBtn_[step][i], y);
            } else {
                lv_obj_add_flag(extraBtn_[step][i], LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (minusBtn_[step][i]) {
            if (show) {
                lv_obj_clear_flag(minusBtn_[step][i], LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_y(minusBtn_[step][i], y);
            } else {
                lv_obj_add_flag(minusBtn_[step][i], LV_OBJ_FLAG_HIDDEN);
            }
        }
        const lv_coord_t phaseY = y + h + 4;
        showPhaseItem(mateWaitWord_[step][i], phaseY + 8, show);
        showPhaseItem(mateWaitOnBtn_[step][i], phaseY, show);
        showPhaseItem(mateWaitOffBtn_[step][i], phaseY, show);
        showPhaseItem(mateArriveWord_[step][i], phaseY + 8, show);
        showPhaseItem(mateArriveOnBtn_[step][i], phaseY, show);
        showPhaseItem(mateArriveOffBtn_[step][i], phaseY, show);
        if (show) {
            y += h + 4 + kPhaseH + 4;
        }
    }
    if (matePlusBtn_[step]) {
        if (n >= kExtraMax) {
            lv_obj_add_flag(matePlusBtn_[step], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_flag(matePlusBtn_[step], LV_OBJ_FLAG_HIDDEN);
        }
    }
    const lv_coord_t hastaY = y + 2;
    if (hastaLbl_[step]) {
        lv_obj_set_y(hastaLbl_[step], hastaY + 14);
    }
    for (uint8_t i = 0; i < kLevelCount; ++i) {
        if (levelChip_[step][i]) {
            lv_obj_set_y(levelChip_[step][i], hastaY);
        }
    }
    if (luegoLbl_[step]) {
        lv_obj_set_y(luegoLbl_[step], hastaY + 14);
    }
    if (endFieldBtn_[step]) {
        lv_obj_set_y(endFieldBtn_[step], hastaY);
    }
    return hastaY + h;
}

void reflowEdit() {
    if (!editHost_ || !startFieldBtn_[0]) {
        placeSave();
        return;
    }
    const lv_coord_t bottom = layoutStep(0);
    lv_coord_t y = bottom + 8;
    if (addSecondBtn_) {
        lv_obj_set_y(addSecondBtn_, y);
    }
    y += AppTheme::TOUCH_MIN_H + 8;
    ySecond_ = y;
    if (secondBlock_) {
        lv_obj_set_y(secondBlock_, y);
    }
    const lv_coord_t inner = layoutStep(1);
    if (dropSecondBtn_) {
        lv_obj_set_y(dropSecondBtn_, inner + 8);
    }
    secondH_ = inner + 8 + AppTheme::TOUCH_MIN_H + 4;
    if (secondBlock_) {
        lv_obj_set_height(secondBlock_, secondH_);
    }
    placeSave();
}

void showChrome(bool list, bool explain, bool edit, bool tipar = false) {
    if (plusBtn_) {
        if (list) {
            lv_obj_clear_flag(plusBtn_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(plusBtn_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (gearBtn_) {
        if (explain) {
            lv_obj_clear_flag(gearBtn_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(gearBtn_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (listHost_) {
        if (list) {
            lv_obj_clear_flag(listHost_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(listHost_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (explainHost_) {
        if (explain || tipar) {
            lv_obj_clear_flag(explainHost_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(explainHost_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (editHost_) {
        if (edit) {
            lv_obj_clear_flag(editHost_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(editHost_, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void showList() {
    mode_ = Mode::List;
    explainIx_ = -1;
    editIx_ = -1;
    deleteArmed_ = false;
    confirmAsk_ = ConfirmAsk::None;
    if (confirmHost_) {
        lv_obj_add_flag(confirmHost_, LV_OBJ_FLAG_HIDDEN);
    }
    closeMenu();
    hideKb();
    if (titleLbl_) {
        lv_label_set_text(titleLbl_, "Reglas");
    }
    showChrome(true, false, false);
    if (!listHost_) {
        return;
    }
    lv_obj_clean(listHost_);
    const int n = MasterLink::ruleViewCount();
    if (n <= 0) {
        lv_obj_t *empty = lv_label_create(listHost_);
        lv_label_set_text(empty, "Sin reglas. + tipa recirculacion o crea motor.");
        lv_obj_set_width(empty, LCD_H_RES - 48);
        lv_obj_set_style_text_font(empty, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(empty, AppTheme::muted(), 0);
        lv_obj_set_style_text_align(empty, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(empty, LV_ALIGN_CENTER, 0, 0);
        return;
    }
    for (int i = 0; i < n; ++i) {
        const MasterLink::RuleView *rule = MasterLink::ruleViewAt(static_cast<uint8_t>(i));
        if (!rule) {
            continue;
        }
        char hint[48];
        if (MasterLink::ruleViewIsFn(rule)) {
            snprintf(hint, sizeof(hint), "tipada · %s", rule->enabled ? "activa" : "parada");
        } else {
            snprintf(hint, sizeof(hint), "motor · %s", rule->enabled ? "activa" : "parada");
        }
        lv_obj_t *row =
            UiKit::makeHubMenuRow(listHost_, rule->name, hint, onRow,
                                  reinterpret_cast<void *>(static_cast<uintptr_t>(i + 1)));
        lv_obj_set_width(row, LCD_H_RES - 16);
    }
}

void showTiparCirc() {
    mode_ = Mode::TiparCirc;
    explainIx_ = -1;
    editIx_ = -1;
    deleteArmed_ = false;
    confirmAsk_ = ConfirmAsk::None;
    if (confirmHost_) {
        lv_obj_add_flag(confirmHost_, LV_OBJ_FLAG_HIDDEN);
    }
    closeMenu();
    hideKb();
    if (titleLbl_) {
        lv_label_set_text(titleLbl_, "Tipar recirculacion");
    }
    showChrome(false, false, false, true);
    if (!explainHost_) {
        return;
    }
    lv_obj_clean(explainHost_);
    atlasMac(draftMac_, sizeof(draftMac_));

    lv_obj_t *body = lv_obj_create(explainHost_);
    lv_obj_remove_style_all(body);
    lv_obj_set_width(body, lv_pct(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 6, 0);
    lv_obj_add_flag(body, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(body, LV_DIR_VER);

    explainLine(body, "Elige el rele Atlas de recirculacion continua (como en web).", false);
    if (!draftMac_[0]) {
        explainLine(body, "Sin Atlas en catalogo. Conecta un slave y reintenta.", false);
        return;
    }
    char macLine[40];
    snprintf(macLine, sizeof(macLine), "Atlas %s", draftMac_);
    explainLine(body, macLine, false);

    for (uint8_t r = 0; r < 8; ++r) {
        char label[48];
        const char *web = MasterLink::relayDisplayName(draftMac_, r);
        if (web && web[0]) {
            snprintf(label, sizeof(label), "R%d · %s", r + 1, web);
        } else {
            snprintf(label, sizeof(label), "Rele %d", r + 1);
        }
        lv_obj_t *btn = UiKit::makeSecondaryButton(body, label, LCD_H_RES - 48,
                                                   AppTheme::TOUCH_MIN_H, nullptr);
        lv_obj_add_event_cb(btn, onTiparRelay, LV_EVENT_CLICKED,
                            reinterpret_cast<void *>(static_cast<uintptr_t>(r + 1)));
    }
}

void showExplain(int ix) {
    const MasterLink::RuleView *rule = MasterLink::ruleViewAt(static_cast<uint8_t>(ix));
    if (!rule || !explainHost_) {
        showList();
        return;
    }
    mode_ = Mode::Explain;
    explainIx_ = ix;
    deleteArmed_ = false;
    closeMenu();
    hideKb();
    if (titleLbl_) {
        lv_label_set_text(titleLbl_, rule->name);
    }
    showChrome(false, true, false);
    lv_obj_clean(explainHost_);

    lv_obj_t *body = lv_obj_create(explainHost_);
    lv_obj_remove_style_all(body);
    lv_obj_set_width(body, lv_pct(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 6, 0);
    lv_obj_add_flag(body, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(body, LV_DIR_VER);
    paintExplainSteps(body, rule);

    lv_obj_t *actions = lv_obj_create(explainHost_);
    lv_obj_remove_style_all(actions);
    lv_obj_set_width(actions, lv_pct(100));
    lv_obj_set_height(actions, AppTheme::TOUCH_MIN_H);
    lv_obj_set_style_bg_opa(actions, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(actions, 8, 0);
    lv_obj_clear_flag(actions, LV_OBJ_FLAG_SCROLLABLE);

    deleteBtn_ = UiKit::makeCautionButton(actions, "Eliminar", onDelete);
    lv_obj_set_flex_grow(deleteBtn_, 1);
    lv_obj_set_height(deleteBtn_, AppTheme::TOUCH_MIN_H);
    lv_obj_t *toggle =
        UiKit::makePrimaryButton(actions, rule->enabled ? "Desactivar" : "Activar", onToggle);
    lv_obj_set_flex_grow(toggle, 1);
    lv_obj_set_height(toggle, AppTheme::TOUCH_MIN_H);
}

void showEdit(int ix) {
    mode_ = Mode::Edit;
    editIx_ = ix;
    deleteArmed_ = false;
    clearErr();
    hideKb();
    closeMenu();
    const MasterLink::RuleView *rule =
        ix >= 0 ? MasterLink::ruleViewAt(static_cast<uint8_t>(ix)) : nullptr;
    if (rule) {
        if (rule->macs[0][0]) {
            strncpy(draftMac_, rule->macs[0], sizeof(draftMac_) - 1);
        } else {
            atlasMac(draftMac_, sizeof(draftMac_));
        }
        draftMac_[sizeof(draftMac_) - 1] = '\0';
        const int s0 = leveledStep(rule, 0);
        const int step0 = s0 >= 0 ? s0 : 0;
        const int s1 = leveledStep(rule, 1);
        if (rule->macs[step0][0]) {
            strncpy(draftMac_, rule->macs[step0], sizeof(draftMac_) - 1);
            draftMac_[sizeof(draftMac_) - 1] = '\0';
        }
        const int r1 = relayOf(rule, step0);
        draftR1_ = static_cast<uint8_t>(r1 + 1);
        draftWhile_[0] = step0 >= 0 && step0 < 4 ? rule->whileOn[step0] : true;
        draftArrive_[0] = step0 >= 0 && step0 < 4 ? rule->arriveOn[step0] : false;
        draftExtraN_ = 0;
        if (step0 >= 0 && step0 < 4) {
            uint8_t c = rule->mateCount[step0];
            if (c > kExtraMax) {
                c = kExtraMax;
            }
            for (uint8_t i = 0; i < c; ++i) {
                const int mr = rule->mates[step0][i];
                if (mr >= 0 && mr <= 7) {
                    draftMateWhile_[0][draftExtraN_] = rule->mateWhile[step0][i];
                    draftMateArrive_[0][draftExtraN_] = rule->mateArrive[step0][i];
                    draftExtra_[draftExtraN_++] = static_cast<uint8_t>(mr + 1);
                }
            }
        }
        char token[16];
        if (rule->untils[step0][0]) {
            strncpy(token, rule->untils[step0], sizeof(token) - 1);
            token[sizeof(token) - 1] = '\0';
        } else {
            levelTokenAt(rule->level, 0, token, sizeof(token));
        }
        draftLevel_ = static_cast<uint8_t>(untilIndex(token));
        draftEndOn_ = false;
        draftTwo_ = s1 >= 0;
        draftExtraN2_ = 0;
        if (draftTwo_) {
            const int r2 = relayOf(rule, s1);
            draftR2_ = static_cast<uint8_t>(r2 + 1);
            draftWhile_[1] = s1 >= 0 && s1 < 4 ? rule->whileOn[s1] : true;
            draftArrive_[1] = s1 >= 0 && s1 < 4 ? rule->arriveOn[s1] : false;
            if (s1 >= 0 && s1 < 4) {
                uint8_t c = rule->mateCount[s1];
                if (c > kExtraMax) {
                    c = kExtraMax;
                }
                for (uint8_t i = 0; i < c; ++i) {
                    const int mr = rule->mates[s1][i];
                    if (mr >= 0 && mr <= 7) {
                        draftMateWhile_[1][draftExtraN2_] = rule->mateWhile[s1][i];
                        draftMateArrive_[1][draftExtraN2_] = rule->mateArrive[s1][i];
                        draftExtra2_[draftExtraN2_++] = static_cast<uint8_t>(mr + 1);
                    }
                }
            }
            if (rule->untils[s1][0]) {
                strncpy(token, rule->untils[s1], sizeof(token) - 1);
                token[sizeof(token) - 1] = '\0';
            } else {
                levelTokenAt(rule->level, 1, token, sizeof(token));
            }
            draftLevel2_ = static_cast<uint8_t>(untilIndex(token));
            draftEndOn2_ = false;
        } else {
            draftR2_ = 2;
            draftLevel2_ = 4;
            draftEndOn2_ = false;
        }
        if (nameTa_) {
            lv_textarea_set_text(nameTa_, rule->name);
        }
        if (titleLbl_) {
            lv_label_set_text(titleLbl_, "Editar");
        }
    } else {
        editIx_ = -1;
        atlasMac(draftMac_, sizeof(draftMac_));
        draftTwo_ = false;
        draftLevel_ = 0;
        draftLevel2_ = 4;
        draftR1_ = 1;
        draftR2_ = 2;
        draftExtraN_ = 0;
        draftExtraN2_ = 0;
        draftWhile_[0] = true;
        draftWhile_[1] = true;
        draftArrive_[0] = false;
        draftArrive_[1] = false;
        draftEndOn_ = false;
        draftEndOn2_ = false;
        if (nameTa_) {
            lv_textarea_set_text(nameTa_, "");
        }
        if (titleLbl_) {
            lv_label_set_text(titleLbl_, "Nueva regla");
        }
    }
    refreshFields();
    applySecondVisible();
    showChrome(false, false, true);
    if (editHost_) {
        lv_obj_scroll_to_y(editHost_, 0, LV_ANIM_OFF);
    }
}

void syncRulesHub() {
    const uint32_t rules = MasterLink::ruleViewGeneration();
    const uint32_t names = MasterLink::relayCatalogGeneration();
    if (rules == seenRule_ && names == seenName_) {
        return;
    }
    /* No reconstruir UI con el diálogo abierto; mantener seen stale para redibujar al cerrar. */
    if (confirmAsk_ != ConfirmAsk::None) {
        return;
    }
    seenRule_ = rules;
    seenName_ = names;
    if (mode_ == Mode::Edit) {
        refreshFields();
        return;
    }
    if (mode_ == Mode::TiparCirc) {
        return;
    }
    if (mode_ == Mode::Explain) {
        if (!MasterLink::ruleViewAt(static_cast<uint8_t>(explainIx_))) {
            showList();
        } else {
            showExplain(explainIx_);
        }
        return;
    }
    showList();
}

lv_obj_t *cornerButton(lv_obj_t *parent, const char *text, lv_event_cb_t cb) {
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_remove_style_all(btn);
    lv_obj_set_size(btn, 48, AppTheme::BACK_H);
    lv_obj_align(btn, LV_ALIGN_TOP_RIGHT, -(AppTheme::PAD - 4), AppTheme::PAD - 4);
    lv_obj_set_style_radius(btn, 0, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    UiKit::applyPressStyle(btn, AppTheme::accent(), AppTheme::accentPressed(), AppTheme::accent(),
                           AppTheme::accentPressed());
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_color(lbl, AppTheme::bg(), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_20, 0);
    lv_obj_center(lbl);
    return btn;
}

}  // namespace

lv_obj_t *Screens::createRulesHub(lv_obj_t *parent) {
    mode_ = Mode::List;
    explainIx_ = -1;
    editIx_ = -1;
    editBar_ = editTitle_ = editTa_ = nullptr;
    nameTa_ = nullptr;
    kb_ = nullptr;

    lv_obj_t *root = lv_obj_create(parent);
    root_ = root;
    UiKit::styleScreen(root);
    titleLbl_ = UiKit::styleHeader(root, "Reglas", onBack, 64);

    plusBtn_ = cornerButton(root, "+", onNew);
    if (lv_obj_t *plusLbl = lv_obj_get_child(plusBtn_, 0)) {
        lv_obj_set_style_text_font(plusLbl, &lv_font_montserrat_36, 0);
    }
    gearBtn_ = cornerButton(root, LV_SYMBOL_SETTINGS, onGear);
    lv_obj_add_flag(gearBtn_, LV_OBJ_FLAG_HIDDEN);

    listHost_ = lv_obj_create(root);
    lv_obj_remove_style_all(listHost_);
    lv_obj_set_size(listHost_, LCD_H_RES, LCD_V_RES - AppTheme::MENU_LIST_TOP);
    lv_obj_align(listHost_, LV_ALIGN_TOP_LEFT, 0, AppTheme::MENU_LIST_TOP);
    lv_obj_set_style_bg_opa(listHost_, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(listHost_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(listHost_, LV_DIR_VER);
    lv_obj_set_flex_flow(listHost_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(listHost_, 8, 0);
    lv_obj_set_style_pad_all(listHost_, 8, 0);

    explainHost_ = lv_obj_create(root);
    lv_obj_remove_style_all(explainHost_);
    lv_obj_set_size(explainHost_, LCD_H_RES, LCD_V_RES - AppTheme::MENU_LIST_TOP);
    lv_obj_align(explainHost_, LV_ALIGN_TOP_LEFT, 0, AppTheme::MENU_LIST_TOP);
    UiKit::forceOpaqueBg(explainHost_, AppTheme::bg());
    lv_obj_set_style_pad_all(explainHost_, 16, 0);
    lv_obj_set_flex_flow(explainHost_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(explainHost_, 8, 0);
    lv_obj_clear_flag(explainHost_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(explainHost_, LV_OBJ_FLAG_HIDDEN);

    editHost_ = lv_obj_create(root);
    lv_obj_remove_style_all(editHost_);
    lv_obj_set_size(editHost_, LCD_H_RES, LCD_V_RES - AppTheme::MENU_LIST_TOP);
    lv_obj_align(editHost_, LV_ALIGN_TOP_LEFT, 0, AppTheme::MENU_LIST_TOP);
    lv_obj_set_style_bg_opa(editHost_, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(editHost_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(editHost_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(editHost_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_bottom(editHost_, 12, 0);
    lv_obj_add_flag(editHost_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(editHost_, [](lv_event_t *) { closeMenu(); }, LV_EVENT_SCROLL, nullptr);

    lv_coord_t y = 4;
    lv_obj_t *nameLbl = lv_label_create(editHost_);
    lv_label_set_text(nameLbl, "Nombre");
    lv_obj_set_style_text_color(nameLbl, AppTheme::muted(), 0);
    lv_obj_set_style_text_font(nameLbl, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(nameLbl, 12, y);
    y += 20;

    nameTa_ = lv_textarea_create(editHost_);
    lv_textarea_set_one_line(nameTa_, true);
    lv_textarea_set_max_length(nameTa_, kNameLen - 1);
    lv_textarea_set_placeholder_text(nameTa_, "Dreno");
    lv_obj_set_size(nameTa_, LCD_H_RES - 24, AppTheme::TOUCH_MIN_H + 4);
    lv_obj_set_pos(nameTa_, 12, y);
    lv_obj_set_style_bg_color(nameTa_, AppTheme::surface(), 0);
    lv_obj_set_style_bg_opa(nameTa_, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(nameTa_, AppTheme::text(), 0);
    lv_obj_set_style_text_font(nameTa_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_pad_all(nameTa_, 6, 0);
    lv_obj_set_style_border_color(nameTa_, AppTheme::gridLine(), 0);
    lv_obj_set_style_border_width(nameTa_, 1, 0);
    lv_obj_set_style_radius(nameTa_, 0, 0);
    lv_obj_add_event_cb(nameTa_, onNameFocus, LV_EVENT_FOCUSED, nullptr);
    lv_obj_add_event_cb(nameTa_, onNameFocus, LV_EVENT_CLICKED, nullptr);
    y += AppTheme::TOUCH_MIN_H + 12;

    y += placeStepFields(editHost_, y, 0);
    y += 8;

    addSecondBtn_ = UiKit::makeSecondaryButton(editHost_, "Añadir segundo paso", LCD_H_RES - 24,
                                               AppTheme::TOUCH_MIN_H, onAddSecond);
    lv_obj_set_pos(addSecondBtn_, 12, y);
    y += AppTheme::TOUCH_MIN_H + 8;
    ySecond_ = y;

    secondBlock_ = lv_obj_create(editHost_);
    lv_obj_remove_style_all(secondBlock_);
    lv_obj_set_width(secondBlock_, LCD_H_RES);
    lv_obj_set_pos(secondBlock_, 0, y);
    lv_obj_clear_flag(secondBlock_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(secondBlock_, LV_OBJ_FLAG_HIDDEN);

    lv_coord_t sy = placeStepFields(secondBlock_, 0, 1);
    sy += 8;
    dropSecondBtn_ = UiKit::makeSecondaryButton(secondBlock_, "Quitar segundo paso", LCD_H_RES - 24,
                                                AppTheme::TOUCH_MIN_H, onDropSecond);
    lv_obj_set_pos(dropSecondBtn_, 12, sy);
    sy += AppTheme::TOUCH_MIN_H + 4;
    secondH_ = sy;
    lv_obj_set_height(secondBlock_, secondH_);

    errLbl_ = lv_label_create(editHost_);
    lv_label_set_text(errLbl_, "");
    lv_obj_set_width(errLbl_, LCD_H_RES - 24);
    lv_label_set_long_mode(errLbl_, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(errLbl_, AppTheme::alarm(), 0);
    lv_obj_set_style_text_font(errLbl_, &lv_font_montserrat_14, 0);
    lv_obj_add_flag(errLbl_, LV_OBJ_FLAG_HIDDEN);

    saveBtn_ = UiKit::makePrimaryButton(editHost_, "Guardar", onSave);
    reflowEdit();

    editBar_ = UiKit::makeKbPreviewBar(root, &editTitle_, &editTa_);
    kb_ = lv_keyboard_create(root);
    UiKit::styleDarkKeyboard(kb_);
    lv_obj_add_event_cb(kb_, onKbDone, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(kb_, onKbDone, LV_EVENT_CANCEL, nullptr);
    lv_obj_add_flag(kb_, LV_OBJ_FLAG_HIDDEN);

    menuPanel_ = lv_obj_create(root);
    lv_obj_remove_style_all(menuPanel_);
    lv_obj_set_size(menuPanel_, 220, 180);
    UiKit::forceOpaqueBg(menuPanel_, AppTheme::surface());
    lv_obj_set_style_border_width(menuPanel_, 1, 0);
    lv_obj_set_style_border_color(menuPanel_, AppTheme::gridLine(), 0);
    lv_obj_set_style_radius(menuPanel_, 0, 0);
    lv_obj_add_flag(menuPanel_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(menuPanel_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(menuPanel_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_add_flag(menuPanel_, LV_OBJ_FLAG_HIDDEN);

    confirmHost_ = lv_obj_create(root);
    lv_obj_remove_style_all(confirmHost_);
    lv_obj_set_size(confirmHost_, LCD_H_RES, LCD_V_RES);
    lv_obj_set_pos(confirmHost_, 0, 0);
    lv_obj_set_style_bg_color(confirmHost_, AppTheme::bg(), 0);
    lv_obj_set_style_bg_opa(confirmHost_, LV_OPA_80, 0);
    lv_obj_set_style_border_width(confirmHost_, 0, 0);
    lv_obj_clear_flag(confirmHost_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(confirmHost_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(confirmHost_, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *panel = lv_obj_create(confirmHost_);
    lv_obj_remove_style_all(panel);
    lv_obj_set_size(panel, LCD_H_RES - 28, 168);
    lv_obj_align(panel, LV_ALIGN_CENTER, 0, 0);
    UiKit::forceOpaqueBg(panel, AppTheme::surface());
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_border_color(panel, AppTheme::gridLine(), 0);
    lv_obj_set_style_radius(panel, 0, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    confirmTitle_ = lv_label_create(panel);
    lv_label_set_text(confirmTitle_, "");
    lv_obj_set_style_text_color(confirmTitle_, AppTheme::text(), 0);
    lv_obj_set_style_text_font(confirmTitle_, &lv_font_montserrat_16, 0);
    lv_obj_set_width(confirmTitle_, LCD_H_RES - 56);
    lv_obj_set_style_text_align(confirmTitle_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(confirmTitle_, LV_LABEL_LONG_WRAP);
    lv_obj_align(confirmTitle_, LV_ALIGN_TOP_MID, 0, 16);

    confirmName_ = lv_label_create(panel);
    lv_label_set_text(confirmName_, "");
    lv_obj_set_style_text_color(confirmName_, AppTheme::muted(), 0);
    lv_obj_set_style_text_font(confirmName_, &lv_font_montserrat_14, 0);
    lv_obj_set_width(confirmName_, LCD_H_RES - 56);
    lv_obj_set_style_text_align(confirmName_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(confirmName_, LV_LABEL_LONG_DOT);
    lv_obj_align(confirmName_, LV_ALIGN_TOP_MID, 0, 48);

    const lv_coord_t btnW = (LCD_H_RES - 28 - 36) / 2;
    lv_obj_t *noBtn =
        UiKit::makeSecondaryButton(panel, "No", btnW, AppTheme::BTN_PRIMARY_H, onConfirmNo);
    lv_obj_align(noBtn, LV_ALIGN_BOTTOM_LEFT, 12, -12);
    lv_obj_t *yesBtn = UiKit::makeCautionButton(panel, "Si", onConfirmYes);
    lv_obj_set_size(yesBtn, btnW, AppTheme::BTN_PRIMARY_H);
    lv_obj_align(yesBtn, LV_ALIGN_BOTTOM_RIGHT, -12, -12);

    showList();
    lastRulesPollMs_ = millis();
    MasterLink::requestRules();
    return root;
}

void Screens::refreshRulesHub(lv_obj_t *root) {
    (void)root;
    const uint32_t now = millis();
    if (static_cast<uint32_t>(now - lastRulesPollMs_) >= kRulesPollMs) {
        lastRulesPollMs_ = now;
        /* Tras ejecutar, el Master apaga la regla; re-pedir dump para hint/botón. */
        MasterLink::requestRules();
    }
    syncRulesHub();
}
