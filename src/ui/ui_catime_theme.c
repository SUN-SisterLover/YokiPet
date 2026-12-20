#include "ui_catime.h"
#include "ui_backend.h"

#ifdef _WIN32
#include <windows.h>
#endif

static struct nk_color rgb(int value) {
    return nk_rgba((value >> 16) & 255, (value >> 8) & 255, value & 255, 255);
}

#ifdef _WIN32
static bool high_contrast(YokiPetUIPalette *value) {
    HIGHCONTRASTW contrast = {0}; contrast.cbSize = sizeof(contrast);
    if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast),
        &contrast, 0) || !(contrast.dwFlags & HCF_HIGHCONTRASTON)) return false;
    COLORREF window = GetSysColor(COLOR_WINDOW);
    COLORREF text = GetSysColor(COLOR_WINDOWTEXT);
    COLORREF accent = GetSysColor(COLOR_HIGHLIGHT);
    #define NK_SYS(c) nk_rgb(GetRValue(c), GetGValue(c), GetBValue(c))
    value->background = value->surface = value->surface_glass =
        value->field = NK_SYS(window);
    value->border = value->border_subtle = value->text = value->muted =
        NK_SYS(text);
    value->accent = value->accent_hover = value->accent_pressed = NK_SYS(accent);
    value->accent_text = NK_SYS(GetSysColor(COLOR_HIGHLIGHTTEXT));
    value->pink = value->pink_hover = value->lavender = NK_SYS(accent);
    value->violet = NK_SYS(text);
    value->lavender_wash = NK_SYS(window);
    value->shadow = nk_rgba(0,0,0,0);
    value->hover = value->selection = NK_SYS(accent);
    value->hover_pink = NK_SYS(accent);
    value->danger = NK_SYS(GetSysColor(COLOR_HIGHLIGHTTEXT));
    value->danger_background = NK_SYS(accent);
    value->effects = false;
    #undef NK_SYS
    return true;
}
#endif

YokiPetUIPalette yokipet_ui_palette(bool dark) {
    YokiPetUIPalette value;
#ifdef _WIN32
    if (high_contrast(&value)) return value;
#endif
    value.background = rgb(dark ? 0x231F29 : 0xFFF7ED);
    value.surface = rgb(dark ? 0x302B37 : 0xFFFFFF);
    value.surface_glass = value.surface;
    value.field = rgb(dark ? 0x393342 : 0xFFFFFF);
    value.border = rgb(dark ? 0x685268 : 0xFBCFE8);
    value.border_subtle = rgb(dark ? 0x504553 : 0xF1E6E4);
    value.text = rgb(dark ? 0xF8F1F5 : 0x57534E);
    value.muted = rgb(dark ? 0xC5B9C8 : 0x817471);
    /* Darker ink on soft selected surfaces. Solid pink is reserved for indicators. */
    value.accent = rgb(dark ? 0xFFB9DD : 0xAC467D);
    value.accent_hover = rgb(dark ? 0xFFD7ED : 0x973066);
    value.accent_pressed = rgb(dark ? 0xFFE5F4 : 0x782750);
    value.accent_text = rgb(0xFFFFFF);
    value.pink = rgb(dark ? 0xB94F85 : 0xF9A8D4);
    value.pink_hover = rgb(dark ? 0xCD639A : 0xF47ABD);
    value.lavender = rgb(dark ? 0xB79BFF : 0xA78BFA);
    value.violet = rgb(dark ? 0xDAC8FF : 0x7656A6);
    value.lavender_wash = rgb(dark ? 0x473B58 : 0xF3EFFF);
    value.shadow = dark ? nk_rgba(20,10,26,78) : nk_rgba(249,168,212,46);
    value.hover = rgb(dark ? 0x3D3549 : 0xF9F6FF);
    value.hover_pink = rgb(dark ? 0x503448 : 0xFFF3F9);
    value.selection = rgb(dark ? 0x603D52 : 0xFEE5F2);
    value.danger = rgb(dark ? 0xFFAFBC : 0xB4435B);
    value.danger_background = rgb(dark ? 0x55303D : 0xFFECEF);
    value.effects = true;
    return value;
}

bool yokipet_ui_dark(const struct nk_context *context) {
    const YokiPetUIBackend *ui = yokipet_ui_backend_for_context(context);
    return ui ? ui->dark_theme :
        (context && context->style.window.background.r < 128);
}

static void geometry(struct nk_style *style) {
    style->window.padding = nk_vec2(18, 14);
    style->window.group_padding = nk_vec2(18, 12);
    style->window.spacing = nk_vec2(10, 10);
    style->window.scrollbar_size = nk_vec2(9, 9);
    style->window.border = 0;
    style->window.group_border = 0;
    style->window.rounding = 24;
    style->button.border = 0;
    style->button.rounding = 13;
    style->button.padding = nk_vec2(14, 8);
    style->edit.border = 1;
    style->edit.rounding = 12;
    style->edit.padding = nk_vec2(12, 8);
    style->combo.border = 1;
    style->combo.rounding = 12;
    style->combo.content_padding = nk_vec2(12, 8);
    style->combo.button.rounding = 8;
    style->selectable.rounding = 12;
    style->scrollv.border = 0;
    style->scrollv.border_cursor = 0;
    style->scrollv.rounding = 3;
    style->scrollv.rounding_cursor = 2;
    style->scrollv.padding = nk_vec2(2, 2);
    style->scrollh = style->scrollv;
}

void yokipet_ui_apply_theme(struct nk_context *context, bool dark) {
    struct nk_color table[NK_COLOR_COUNT];
    YokiPetUIPalette p = yokipet_ui_palette(dark);
    table[NK_COLOR_TEXT] = p.text;
    table[NK_COLOR_WINDOW] = p.background;
    table[NK_COLOR_HEADER] = p.surface;
    table[NK_COLOR_BORDER] = p.border_subtle;
    table[NK_COLOR_BUTTON] = p.selection;
    table[NK_COLOR_BUTTON_HOVER] = table[NK_COLOR_BUTTON_ACTIVE] = p.effects ? p.border : p.selection;
    table[NK_COLOR_TOGGLE] = p.field;
    table[NK_COLOR_TOGGLE_HOVER] = p.border_subtle;
    table[NK_COLOR_TOGGLE_CURSOR] = p.accent;
    table[NK_COLOR_SELECT] = p.field;
    table[NK_COLOR_SELECT_ACTIVE] = p.selection;
    table[NK_COLOR_SLIDER] = p.field;
    table[NK_COLOR_SLIDER_CURSOR] = p.accent;
    table[NK_COLOR_SLIDER_CURSOR_HOVER] = p.accent_hover;
    table[NK_COLOR_SLIDER_CURSOR_ACTIVE] = p.accent_pressed;
    table[NK_COLOR_PROPERTY] = p.field;
    table[NK_COLOR_EDIT] = p.field;
    table[NK_COLOR_EDIT_CURSOR] = p.text;
    table[NK_COLOR_COMBO] = p.field;
    table[NK_COLOR_CHART] = p.surface;
    table[NK_COLOR_CHART_COLOR] = p.accent;
    table[NK_COLOR_CHART_COLOR_HIGHLIGHT] = p.accent_hover;
    table[NK_COLOR_SCROLLBAR] = nk_rgba(0,0,0,0);
    table[NK_COLOR_SCROLLBAR_CURSOR] = p.border;
    table[NK_COLOR_SCROLLBAR_CURSOR_HOVER] = p.accent;
    table[NK_COLOR_SCROLLBAR_CURSOR_ACTIVE] = p.accent;
    table[NK_COLOR_TAB_HEADER] = p.surface;
    table[NK_COLOR_KNOB] = p.field;
    table[NK_COLOR_KNOB_CURSOR] = p.accent;
    table[NK_COLOR_KNOB_CURSOR_HOVER] = p.accent_hover;
    table[NK_COLOR_KNOB_CURSOR_ACTIVE] = p.accent_pressed;
    nk_style_from_table(context, table);
    geometry(&context->style);
    context->style.button.text_normal = p.effects ? p.accent : p.accent_text;
    context->style.button.text_hover = p.effects ? p.accent_hover : p.accent_text;
    context->style.button.text_active = p.effects ? p.accent_pressed : p.accent_text;
    context->style.window.fixed_background = nk_style_item_color(p.background);
    context->style.window.group_border_color = p.border_subtle;
    context->style.text.color = p.text;
    YokiPetUIBackend *ui = yokipet_ui_backend_for_context(context);
    if (ui) ui->dark_theme = dark;
}
