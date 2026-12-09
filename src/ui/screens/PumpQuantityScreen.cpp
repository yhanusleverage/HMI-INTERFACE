#include "Screens.h"
#include "NavShell.h"
#include "PumpConfig.h"
#include "AppStrings.h"
#include "theme/AppTheme.h"
#include "theme/UiKit.h"
#include "DoseChannel.h"
#include "BoardPins.h"
#include "ui/fonts/lv_font_montserrat_num_60.h"

#include <cstdio>

/** Quantity: total ml dispensados + reset. Número 60 px + unidad 48 px. */

namespace {

DoseChannel ch_ = DoseChannel::R1;
lv_obj_t *qtyLbl = nullptr;

void refreshQty() {
    if (!qtyLbl) {
        return;
    }
    char buf[24];
    snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(PumpConfig::totalMl(ch_)));
    lv_label_set_text(qtyLbl, buf);
}

void onBack(lv_event_t *) { NavShell::back(); }

void onReset(lv_event_t *) {
    PumpConfig::resetTotal(ch_);
    refreshQty();
}

}  // namespace

lv_obj_t *Screens::createPumpQuantity(lv_obj_t *parent, DoseChannel channel) {
    ch_ = channel;
    qtyLbl = nullptr;

    lv_obj_t *root = lv_obj_create(parent);
    UiKit::styleScreen(root);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);

    UiKit::styleHeader(root, Strings::tr(Msg::PumpActionQuantity), onBack);

    lv_coord_t y = AppTheme::MENU_LIST_TOP + 8;

    lv_obj_t *title = lv_label_create(root);
    lv_label_set_text(title, Strings::tr(Msg::PumpQuantityTitle));
    lv_obj_set_style_text_color(title, AppTheme::muted(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(title, 12, y);
    y += 22;

    lv_obj_t *hint = lv_label_create(root);
    lv_label_set_text(hint, Strings::tr(Msg::PumpQuantityHint));
    UiKit::styleHint(hint);
    lv_obj_set_width(hint, LCD_H_RES - 24);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(hint, 12, y);
    lv_obj_update_layout(hint);
    y += lv_obj_get_height(hint) + 8;

    lv_obj_t *row = lv_obj_create(root);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LCD_H_RES - 8, 78);
    lv_obj_set_pos(row, 4, y);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 12, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    qtyLbl = lv_label_create(row);
    lv_obj_set_style_text_color(qtyLbl, AppTheme::text(), 0);
    lv_obj_set_style_text_font(qtyLbl, &lv_font_montserrat_num_60, 0);
    lv_label_set_long_mode(qtyLbl, LV_LABEL_LONG_CLIP);

    lv_obj_t *unit = lv_label_create(row);
    lv_label_set_text(unit, "ml");
    lv_obj_set_style_text_color(unit, AppTheme::text(), 0);
    lv_obj_set_style_text_font(unit, &lv_font_montserrat_48, 0);

    refreshQty();
    y += 86;

    lv_obj_t *reset = UiKit::makeCautionButton(root, Strings::tr(Msg::PumpQuantityReset), onReset);
    lv_obj_set_size(reset, LCD_H_RES - 16, AppTheme::BTN_PRIMARY_H);
    lv_obj_set_pos(reset, 8, y);

    return root;
}

void Screens::refreshPumpQuantity(lv_obj_t *root) {
    (void)root;
    refreshQty();
}
