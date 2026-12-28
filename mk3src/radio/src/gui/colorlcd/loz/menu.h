// SPDX-License-Identifier: GPL-2.0-or-later
// Decorative layer for EdgeTX's SetupTextButton. The button still owns all
// actions, focus, editing state and visibility. No routing by translated text.
#pragma once
#include "edgetx.h"
#include "loz.h"
#include <cstring>
namespace loz {
namespace menu {
constexpr lv_img_dsc_t makeMark(const uint8_t (&pixels)[24 * 24])
{
  lv_img_dsc_t image{};
  image.header.cf = LV_IMG_CF_ALPHA_8BIT;
  image.header.w = image.header.h = 24;
  image.data_size = sizeof(pixels);
  image.data = pixels;
  return image;
}
#include "menu_icons.inc"

static const lv_img_dsc_t* icon(const char* title)
{
  if (!strcmp(title, STR_SOUND_LABEL)) return &mark_speaker;
  if (!strcmp(title, STR_VARIO)) return &mark_activity;
  if (!strcmp(title, STR_HAPTIC_LABEL)) return &mark_vibrate;
  if (!strcmp(title, STR_ALARMS_LABEL)) return &mark_alert;
  if (!strcmp(title, STR_BACKLIGHT_LABEL)) return &mark_sun;
  if (!strcmp(title, STR_GPS)) return &mark_gps;
  if (!strcmp(title, STR_ENABLED_FEATURES)) return &mark_grid;
  if (!strcmp(title, STR_MAIN_MENU_MANAGE_MODELS)) return &mark_quad;
  if (!strcmp(title, STR_INTERNALRF)) return &mark_signal;
  if (!strcmp(title, STR_EXTERNALRF)) return &mark_chip;
  if (!strcmp(title, STR_TRAINER) || !strcmp(title, STR_STICKS)) return &mark_radio;
  if (!strcmp(title, STR_TIMER_1) || !strcmp(title, STR_TIMER_2) ||
      !strcmp(title, STR_TIMER_3)) return &mark_clock;
  if (!strcmp(title, STR_PREFLIGHT)) return &mark_alert;
  if (!strcmp(title, STR_TRIMS) || !strcmp(title, STR_POTS)) return &mark_tune;
  if (!strcmp(title, STR_THROTTLE_LABEL)) return &mark_gauge;
  if (!strcmp(title, STR_SWITCHES)) return &mark_switches;
  if (!strcmp(title, STR_MENUCALIBRATION)) return &mark_calib;
  if (!strcmp(title, STR_ANALOGS_BTN)) return &mark_chart;
  if (!strcmp(title, STR_KEYS_BTN)) return &mark_layers;
#if defined(USBJ_EX)
  if (!strcmp(title, STR_USBJOYSTICK_LABEL)) return &mark_link;
#endif
#if defined(FUNCTION_SWITCHES)
  if (!strcmp(title, STR_FUNCTION_SWITCHES)) return &mark_switches;
#endif
  return &mark_tools;
}

static void decoration(lv_obj_t* o)
{
  lv_obj_remove_style_all(o);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
}

static bool tile(lv_obj_t* button, lv_obj_t* label, const char* title, int w, int h)
{
  // Keep wrapping and the original centre alignment in narrow translations.
  if (!title || h < 40 || w < 164) return false;
  const int edge = h >= 60 ? 14 : 8;
  const int size = h >= 60 ? 40 : 30;
  const int left = edge + size + (h >= 60 ? 12 : 8);
  const int textWidth = getTextWidth(title);
  if (textWidth > w-left-10) return false;
  const auto pic = icon(title);
  lv_obj_set_style_pad_all(button, 0, 0);
  lv_obj_set_style_radius(button, h>=60 ? 15 : 11, 0);
  lv_obj_set_style_border_width(button, 1, 0);
  lv_obj_set_style_border_width(button, 2, LV_STATE_FOCUS_KEY);
  lv_obj_align(label, LV_ALIGN_LEFT_MID, left, 0);
  auto chip = lv_obj_create(button);
  decoration(chip);
  lv_obj_set_size(chip, size, size);
  lv_obj_align(chip, LV_ALIGN_LEFT_MID, edge, 0);
  lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(chip, 11, 0);
  lv_obj_set_style_bg_color(chip, lv_color_hex(loz::shade()), 0);
  auto glyph = lv_img_create(chip);
  decoration(glyph);
  lv_img_set_src(glyph, pic);
  lv_obj_set_style_img_recolor(glyph, lv_color_hex(loz::accent()), 0);
  lv_obj_set_style_img_recolor_opa(glyph, LV_OPA_COVER, 0);
  lv_obj_center(glyph);
  if (textWidth < w-left-38) {
    auto chevron = lv_line_create(button);
    decoration(chevron);
    static const lv_point_t points[] = {{1,1},{7,7},{1,13}};
    lv_line_set_points(chevron, points, 3);
    lv_obj_set_style_line_color(chevron, lv_color_hex(0x92a0b4), 0);
    lv_obj_set_style_line_width(chevron, 2, 0);
    lv_obj_set_style_line_rounded(chevron, true, 0);
    lv_obj_align(chevron, LV_ALIGN_RIGHT_MID, -edge-2, 0);
  }
  return true;
}
}  // namespace menu
}  // namespace loz
