/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * What is drawn over the PS5's game, inside its engine's frame: the figures, the
 * alerts, the microphone, the stream menu. The engine says what is true
 * (ps5_engine.h); the look is the one of the PC's games (quickmenu.c, netwarn.c).
 * The texts are written once a second at most, never at each picture.
 */
#include "ps5_ui.h"
#include "guilib.h"
#include "say.h"
#include "../config.h"
#include "../i18n.h"

#include <psp2/kernel/processmgr.h>
#include <psp2/rtc.h>

#include <stdio.h>
#include <string.h>

#define EDGE 16   /* from the sides of the screen */

static ps5_figures figures;
static ps5_menu menu;

/* A pill with a text; `right`: its right edge, else its left one. Returns its width. */
static float pill(float x, bool right, float y, const char *text, unsigned int dot) {
  float w = theme_text_width(TS_SMALL, text) + 28 + (dot ? 18 : 0);
  if (right)
    x -= w;
  theme_rounded_rect(x, y, w, 30, 15, TH_PANEL);
  theme_rounded_outline(x, y, w, 30, 15, RGBA8(255, 255, 255, 34));
  if (dot)
    theme_circle(x + 18, y + 15, 4, dot);
  theme_text(x + 14 + (dot ? 18 : 0), y + 20, TH_TEXT, TS_SMALL, text);
  return w;
}

/* ---------------- the figures ---------------- */

#define FIGURE_LINES 3
static char figure[FIGURE_LINES][96];
static int figure_width = 0;

static void write_figures(void) {
  static SceUInt64 written = 0;
  SceUInt64 now = sceKernelGetProcessTimeWide();
  if (written && now - written < 1000000)
    return;
  written = now;
  ps5_figures_now(&figures);
  char rate[32], target[32], frames[32];
  say_bitrate((int)figures.received_kbps, rate, sizeof(rate));
  snprintf(frames, sizeof(frames), tr("%d fps"), (int)figures.shown_fps);
  /* the same first line as the PC's games: pictures, delay, bitrate */
  snprintf(figure[0], sizeof(figure[0]), "%s  \xC2\xB7  %u ms  \xC2\xB7  %s", frames, (unsigned)figures.delay_ms, rate);
  if (figures.wifi_percent >= 0)
    snprintf(figure[1], sizeof(figure[1]), tr("Network %u ms, Wi-Fi %d %%"), (unsigned)((figures.round_trip_us + 500) / 1000),
             figures.wifi_percent);
  else
    snprintf(figure[1], sizeof(figure[1]), tr("Network %u ms"), (unsigned)((figures.round_trip_us + 500) / 1000));
  say_bitrate((int)figures.target_kbps, target, sizeof(target));
  if (figures.damaged_per_min >= 0)
    snprintf(figure[2], sizeof(figure[2]), tr("The PS5 aims at %s, %d damaged a minute"), target, figures.damaged_per_min);
  else
    snprintf(figure[2], sizeof(figure[2]), tr("The PS5 aims at %s"), target);
  figure_width = 0;
}

/* Where the figures end, for what comes under them. */
static float draw_figures(void) {
  int level = ps5_stats_now();
  if (level == 0)
    return EDGE;
  static int shown_level = 0;
  int lines = level == 1 ? 1 : FIGURE_LINES;
  if (figure_width == 0 || shown_level != level) {
    shown_level = level;
    figure_width = 0;
    for (int i = 0; i < lines; i++) {
      int w = theme_text_width(TS_SMALL, figure[i]);
      if (w > figure_width)
        figure_width = w;
    }
  }
  float w = figure_width + 28, h = 30 + (lines - 1) * 20, x = WIDTH - EDGE - w;
  theme_rounded_rect(x, EDGE, w, h, lines == 1 ? 15 : 12, theme_alpha(TH_PANEL, 205));
  for (int i = 0; i < lines; i++)
    theme_text(x + 14, EDGE + 20 + i * 20, i ? TH_TEXT2 : TH_TEXT, TS_SMALL, figure[i]);
  return EDGE + h + 8;
}

/* ---------------- the first seconds ---------------- */

#define REMINDER_MS 5000
#define FADE_MS     500

static void draw_reminders(float y) {
  if (!figures.playing_ms || figures.playing_ms > REMINDER_MS + FADE_MS)
    return;
  /* the figures are read once a second: the time in between is counted here */
  static SceUInt64 since = 0;
  static uint32_t seen = 0;
  SceUInt64 now = sceKernelGetProcessTimeWide();
  if (figures.playing_ms != seen) {
    seen = figures.playing_ms;
    since = now;
  }
  uint32_t ms = seen + (uint32_t)((now - since) / 1000);
  if (ms > REMINDER_MS + FADE_MS)
    return;
  theme_set_alpha(ms > REMINDER_MS ? 1.0f - (float)(ms - REMINDER_MS) / FADE_MS : 1.0f);
  if (ps5_get(PS5_SET_REMINDER)) {
    pill(WIDTH - EDGE, true, y, tr("Menu: L + R + Start"), 0);
    y += 38;
  }
  if (ps5_get(PS5_SET_MIC))
    pill(WIDTH - EDGE, true, y, tr("Mute the microphone: hold L + R + Select"), 0);
  theme_set_alpha(1.0f);
}

/* ---------------- the alerts ---------------- */

static void draw_alert(void) {
  static ps5_alert written = PS5_ALERT_NONE;
  static char text[160];
  int left = 0;
  ps5_alert now = ps5_alert_now(&left);
  if (now == PS5_ALERT_NONE || menu.open) {
    written = PS5_ALERT_NONE;
    return;
  }
  if (now != written) {
    written = now;
    ps5_figures_now(&figures);
    switch (now) {
      case PS5_ALERT_BATTERY_LOW:
      case PS5_ALERT_BATTERY_EMPTY:
        if (figures.battery_min > 0)
          snprintf(text, sizeof(text), tr("Battery %d %%: about %d min left"), figures.battery, figures.battery_min);
        else
          snprintf(text, sizeof(text), tr("Battery %d %%: plug the Vita in soon"), figures.battery);
        break;
      case PS5_ALERT_WEAK_WIFI:
        snprintf(text, sizeof(text), tr("Weak Wi-Fi (%d %%): come closer to the box"), figures.wifi_percent);
        break;
      case PS5_ALERT_INTERNET:
        snprintf(text, sizeof(text), "%s", tr("The Internet loses packets: lower the bitrate away"));
        break;
      case PS5_ALERT_BUSY_WIFI:
        snprintf(text, sizeof(text), "%s", tr("Busy Wi-Fi: other devices share its channel"));
        break;
      case PS5_ALERT_CONSOLE:
        snprintf(text, sizeof(text), "%s", tr("The console sends too few pictures: nothing to do here"));
        break;
      default:
        snprintf(text, sizeof(text), "%s", tr("The picture is less sharp: menu, Full quality again"));
        break;
    }
  }
  theme_set_alpha(left < FADE_MS ? (float)left / FADE_MS : 1.0f);
  float w = theme_text_width(TS_SMALL, text) + 46;
  pill((WIDTH - w) / 2, false, EDGE, text, now == PS5_ALERT_BATTERY_LOW || now == PS5_ALERT_BATTERY_EMPTY ? TH_ERR : TH_WARN);
  theme_set_alpha(1.0f);
}

/* ---------------- the microphone ---------------- */

static void draw_mic(void) {
  ps5_mic_look mic;
  ps5_mic_now(&mic);
  if (mic.state == PS5_MIC_NONE)
    return;
  if (mic.state == PS5_MIC_FAILED) {
    if (mic.failed_ms < 0 || mic.failed_ms > 4000)
      return;
    const char *text = tr("The microphone did not start");
    pill((WIDTH - theme_text_width(TS_SMALL, text) - 46) / 2.0f, false, PS5_MIC_BUTTON_Y, text, TH_ERR);
    return;
  }
  bool muted = mic.state == PS5_MIC_MUTED;
  const char *icon = muted ? ICON_MIC_OFF : ICON_MIC;
  unsigned int ink = muted ? TH_ERR : TH_TEXT;
  if (!mic.button) {
    const float r = PS5_MIC_CORNER / 2.0f, c = PS5_MIC_CORNER_XY + r;
    theme_circle(c, c, r, theme_alpha(TH_PANEL, 190));
    if (muted)
      theme_ring(c, c, r, 1.5f, TH_ERR);
    kit_icon(icon, c, c, ICON_SMALL, ink);
    return;
  }
  /* wide for a moment after a touch, then small and faint; the place that is touched follows */
  bool wide = mic.label_ms >= 0;
  float w = !wide ? PS5_MIC_BUTTON_W : muted ? PS5_MIC_WIDE_MUTED : PS5_MIC_WIDE_ON;
  float x = (WIDTH - w) / 2, cy = PS5_MIC_BUTTON_Y + PS5_MIC_BUTTON_H / 2.0f;
  theme_set_alpha(wide ? 1.0f : muted ? 0.6f : 0.28f);
  theme_rounded_rect(x, PS5_MIC_BUTTON_Y, w, PS5_MIC_BUTTON_H, PS5_MIC_BUTTON_H / 2.0f, theme_alpha(TH_PANEL, 235));
  if (wide) {
    const char *word = muted ? tr("Muted") : tr("Mic on");
    int word_w = theme_text_width(TS_SMALL, word);
    if (word_w > (int)w - 48)
      word_w = (int)w - 48;
    float left = x + (w - word_w - 24) / 2;
    kit_icon(icon, left + 8, cy, ICON_SMALL, ink);
    theme_text_fit(left + 24, cy + 5, ink, TS_SMALL, word, word_w + 1);
  } else {
    kit_icon(icon, WIDTH / 2.0f, cy, ICON_SMALL, ink);
  }
  theme_set_alpha(1.0f);
}

/* ---------------- the delay test and the automatic test ---------------- */

static void draw_measure(void) {
  static ps5_measure_state written = PS5_MEASURE_NO;
  static unsigned written_n = 0;
  static char lines[3][140];
  ps5_measure m;
  ps5_measure_now(&m);
  if (m.state == PS5_MEASURE_NO || menu.open) {
    written = PS5_MEASURE_NO;
    return;
  }
  if (m.state != written || m.n != written_n) {
    written = m.state;
    written_n = m.n;
    if (m.state == PS5_MEASURE_RUNNING) {
      snprintf(lines[0], sizeof(lines[0]), tr("Delay test: %u of %u"), m.n, m.wanted);
      snprintf(lines[1], sizeof(lines[1]), "%s", tr("In a menu of the PS5, press left or right about once a second."));
      snprintf(lines[2], sizeof(lines[2]), "%s", tr("To stop: menu, Tests, Measure the delay."));
    } else if (m.state == PS5_MEASURE_DONE) {
      snprintf(lines[0], sizeof(lines[0]), tr("From the press to the picture: %u ms"), m.total_ms);
      if (m.network_ms)
        snprintf(lines[1], sizeof(lines[1]), tr("PS5 about %u ms, network about %u ms, Vita %u ms"), m.console_ms, m.network_ms, m.vita_ms);
      else
        snprintf(lines[1], sizeof(lines[1]), tr("PS5 and network %u ms, Vita %u ms"), m.console_ms, m.vita_ms);
      snprintf(lines[2], sizeof(lines[2]), tr("Median of %u presses, from %u to %u ms"), m.n, m.min_ms, m.max_ms);
    } else {
      snprintf(lines[0], sizeof(lines[0]), "%s", tr("The delay test stopped"));
      snprintf(lines[1], sizeof(lines[1]), tr("Only %u clear answers, %u are needed."), m.n, m.wanted);
      snprintf(lines[2], sizeof(lines[2]), "%s", tr("Try again in a menu of the PS5, one press a second."));
    }
  }
  const float w = 500, x = (WIDTH - w) / 2;
  theme_rounded_rect(x, EDGE, w, 84, 14, theme_alpha(TH_PANEL, 235));
  theme_text_fit(x + 18, EDGE + 26, m.state == PS5_MEASURE_FAILED ? TH_WARN : TH_TEXT, TS_HINT, lines[0], (int)w - 36);
  theme_text_fit(x + 18, EDGE + 48, TH_TEXT2, TS_SMALL, lines[1], (int)w - 36);
  theme_text_fit(x + 18, EDGE + 68, TH_TEXT3, TS_SMALL, lines[2], (int)w - 36);
}

static void draw_test_notice(void) {
  ps5_auto_test test;
  ps5_auto_test_now(&test);
  if (!test.just_ended || menu.open)
    return;
  const char *text = tr("Automatic test over: its result waits in the menus");
  pill((WIDTH - theme_text_width(TS_SMALL, text) - 46) / 2.0f, false, 448, text, TH_OK);
}

/* ---------------- the stream menu ---------------- */

static const char *item_label(int item) {
  switch (item) {
    case PS5_MENU_RESUME: return tr("Resume");
    case PS5_MENU_PS: return tr("PS button");
    case PS5_MENU_TOUCHPAD: return tr("Touch pad");
    case PS5_MENU_DISPLAY: return tr("Display");
    case PS5_MENU_STATS: return tr("Statistics");
    case PS5_MENU_RESTORE: return tr("Full quality again");
    case PS5_MENU_TESTS: return tr("Tests");
    case PS5_MENU_QUIT: return menu.quit_asked ? tr("Press again to quit") : tr("Leave the game");
    case PS5_MENU_MEASURE: return tr("Measure the delay");
    case PS5_MENU_LOSS_REPORTS: return ps5_setting_name(PS5_SET_LOSS_REPORTS);
    case PS5_MENU_RELAUNCH: return ps5_setting_name(PS5_SET_RELAUNCH);
    case PS5_MENU_LATE_WAIT: return ps5_setting_name(PS5_SET_LATE_WAIT);
    case PS5_MENU_LATE_DRAW: return ps5_setting_name(PS5_SET_LATE_DRAW);
    case PS5_MENU_SKIP_REPEATS: return ps5_setting_name(PS5_SET_SKIP_REPEATS);
    default: return tr("Back");
  }
}

static const char *on_off(ps5_setting s) {
  return ps5_get(s) ? tr("On") : tr("Off");
}

/* The value on the right, NULL: none. */
static const char *item_value(int item) {
  static const char *const k_displays[] = {"VitaRPS5", N_("Smooth"), N_("Lowest latency")};
  static const char *const k_stats[] = {N_("Off"), N_("Light"), N_("Full")};
  static const char *const k_reports[] = {N_("All"), N_("Sustained"), N_("None")};
  switch (item) {
    case PS5_MENU_DISPLAY: return tr(k_displays[ps5_get(PS5_SET_DISPLAY)]);
    case PS5_MENU_STATS: return tr(k_stats[ps5_stats_now()]);
    case PS5_MENU_LOSS_REPORTS: return tr(k_reports[ps5_get(PS5_SET_LOSS_REPORTS)]);
    case PS5_MENU_RELAUNCH: return on_off(PS5_SET_RELAUNCH);
    case PS5_MENU_LATE_WAIT: return on_off(PS5_SET_LATE_WAIT);
    case PS5_MENU_LATE_DRAW: return on_off(PS5_SET_LATE_DRAW);
    case PS5_MENU_SKIP_REPEATS: return on_off(PS5_SET_SKIP_REPEATS);
    default: return NULL;
  }
}

static void draw_head(void) {
  static SceUInt64 written = 0;
  static char clock[8], info[96];
  SceUInt64 now = sceKernelGetProcessTimeWide();
  if (!written || now - written > 1000000) {
    written = now;
    SceDateTime t;
    if (sceRtcGetCurrentClockLocalTime(&t) >= 0)
      snprintf(clock, sizeof(clock), "%02u:%02u", (unsigned)t.hour % 24, (unsigned)t.minute % 60);
    char played[32];
    say_length(figures.played_min * 60, played, sizeof(played));
    if (figures.battery >= 0)
      snprintf(info, sizeof(info), "%s \xC2\xB7 %d %%", played, figures.battery);
    else
      snprintf(info, sizeof(info), "%s", played);
  }
  const int x = PS5_MENU_X + 20, right = PS5_MENU_X + PS5_MENU_W - 20;
  int clock_w = theme_text_width(TS_HINT, clock);
  theme_text_fit(x, PS5_MENU_Y + 34, TH_TEXT, TS_LEAD, menu.page ? tr("Tests") : figures.console, right - x - clock_w - 12);
  theme_text(right - clock_w, PS5_MENU_Y + 34, TH_TEXT2, TS_HINT, clock);
  ps5_auto_test test;
  ps5_auto_test_now(&test);
  char line[96];
  if (!menu.page)
    snprintf(line, sizeof(line), "%s", info);
  else if (test.running)
    snprintf(line, sizeof(line), tr("Automatic test: %d min left"), test.minutes_left);
  else
    snprintf(line, sizeof(line), "%s", tr("One change at a time"));
  theme_text_fit(x, PS5_MENU_Y + 58, TH_TEXT3, TS_SMALL, line, right - x);
}

static void draw_menu(void) {
  theme_rect(0, 0, WIDTH, HEIGHT, theme_alpha(TH_INK, 90));   /* the game, dimmed a little */
  theme_rounded_rect(PS5_MENU_X, PS5_MENU_Y, PS5_MENU_W, PS5_MENU_H, 16, theme_alpha(th_pal.panel, 243));
  theme_rounded_outline(PS5_MENU_X, PS5_MENU_Y, PS5_MENU_W, PS5_MENU_H, 16, RGBA8(255, 255, 255, 34));
  draw_head();
  for (int item = 0; item < PS5_MENU_COUNT; item++) {
    int x, y, w, h;
    if (!ps5_menu_place(item, menu.page, &x, &y, &w, &h))
      continue;
    float cy = y + h / 2.0f;
    bool here = item == menu.at, half = item == PS5_MENU_PS || item == PS5_MENU_TOUCHPAD;
    if (here || half)
      theme_rounded_rect(x, y, w, h, 10, RGBA8(255, 255, 255, here ? 30 : 14));
    const char *label = item_label(item), *value = item_value(item);
    unsigned int color = item != PS5_MENU_QUIT ? TH_TEXT : menu.quit_asked ? TH_WARN : TH_ERR;
    if (half) {
      theme_text_center(x + w / 2.0f, cy + TS_HINT * 0.36f, color, TS_HINT, label);
    } else {
      int label_max = w - 32;
      if (value) {
        theme_text_right(x + w - 16, cy + TS_HINT * 0.36f, TH_TEXT2, TS_HINT, value);
        label_max -= theme_text_width(TS_HINT, value) + 12;
      } else if (item == PS5_MENU_TESTS) {
        theme_chevron(x + w - 20, cy, 5.0f, 1, TH_TEXT3);
        label_max -= 20;
      }
      theme_text_fit(x + 16, cy + TS_BODY * 0.36f, color, TS_BODY, label, label_max);
    }
    if (here)
      theme_rounded_frame(x - 4, y - 4, w + 8, h + 8, 14, 2.0f, TH_TEXT);
  }
}

/* ---------------- all of it ---------------- */

void ps5_overlay_prepare(void) {
  /* the glyphs of the menus are ready (theme_prewarm_rest); the name of the console may
   * have others */
  ps5_figures_now(&figures);
  theme_prepare_text(TS_LEAD, figures.console);
  menu.open = false;
  figure_width = 0;
  ps5_set_overlay(ps5_overlay_draw);
}

void ps5_overlay_draw(void) {
  theme_set_alpha(1.0f);
  write_figures();
  ps5_menu_now(&menu);
  float y = draw_figures();
  if (menu.open) {
    draw_menu();
    return;
  }
  draw_reminders(y);
  draw_alert();
  draw_measure();
  draw_test_notice();
  draw_mic();
}
