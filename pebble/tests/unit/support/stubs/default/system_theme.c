/* SPDX-FileCopyrightText: 2024 Google LLC */
/* SPDX-License-Identifier: Apache-2.0 */

#include <stdlib.h>

#include <pbl/kernel/compiler.h>

#include <pebble/applib/graphics/graphics.h>
#include <pebble/process_management/pebble_process_md.h>
#include <pebble/shell/system_theme.h>

const char *PBL_WEAK system_theme_get_font_key(TextStyleFont font) {
  return nullptr;
}

const char *PBL_WEAK system_theme_get_font_key_for_size(PreferredContentSize size,
                                                        TextStyleFont font) {
  return nullptr;
}

GFont PBL_WEAK system_theme_get_font(TextStyleFont font) {
  return nullptr;
}

GFont PBL_WEAK system_theme_get_font_for_size(PreferredContentSize size, TextStyleFont font) {
  return nullptr;
}

GFont PBL_WEAK system_theme_get_font_for_default_size(TextStyleFont font) {
  return nullptr;
}

GColor PBL_WEAK system_theme_get_bg_color(void) {
  return GColorWhite;
}

GColor PBL_WEAK system_theme_get_fg_color(void) {
  return GColorBlack;
}

bool PBL_WEAK system_theme_is_system_ui(void) {
  return true;
}

bool PBL_WEAK system_theme_is_dark_mode(void) {
  return false;
}

GColor PBL_WEAK system_theme_get_highlight_color(void) {
  return PBL_IF_COLOR_ELSE(GColorVividCerulean, GColorBlack);
}

PreferredContentSize PBL_WEAK system_theme_get_default_content_size_for_runtime_platform(void) {
  return PreferredContentSizeDefault;
}

PreferredContentSize PBL_WEAK
system_theme_convert_host_content_size_to_runtime_platform(PreferredContentSize size) {
  return size;
}

void PBL_WEAK system_theme_request_dark_mode_check(void) {
}

PBL_WEAK struct pbl_wire_channel dark_mode_chan;
