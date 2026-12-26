/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * Adding a console: found on the network or by its address, then paired with the
 * code of eight digits that it shows.
 */
#include "ps5_ui.h"
#include "guilib.h"
#include "ime.h"
#include "moon.h"
#include "preview_hooks.h"
#include "shell.h"
#include "sound.h"
#include "../i18n.h"
#include "../log.h"

#include <psp2/kernel/processmgr.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STEP_FIND, STEP_PAIR };

static void draw_steps(int step) {
  const char *const names[2] = {tr("Find"), tr("Pair")};
  float x = K_X;
  for (int i = 0; i < 2; i++) {
    theme_circle(x + 13, 79, 13, i < step ? theme_alpha(TH_OK, 46) : i == step ? TH_ACCENT : RGBA8(255, 255, 255, 26));
    if (i < step) {
      kit_icon(ICON_CHECK, x + 13, 79, ICON_SMALL, TH_OK);
    } else {
      theme_text_center(x + 13, 84, i == step ? TH_INK : TH_TEXT3, TS_SMALL, i ? "2" : "1");
    }
    theme_text(x + 36, 85, i <= step ? TH_TEXT : TH_TEXT3, TS_HINT, names[i]);
    x += 36 + theme_text_width(TS_HINT, names[i]) + 12;
    if (i == 0)
      theme_rect(x, 79, 40, 1, RGBA8(255, 255, 255, 50));
    x += 52;
  }
}

/* The moon goes from new to full and back while something is waited for. */
static int waiting_moon(void) {
  int phases = 2 * (MOON_PHASES - 1);
  int moon = (int)(sceKernelGetProcessTimeWide() / 280000 % phases);
  return moon > MOON_PHASES - 1 ? phases - moon : moon;
}

static void draw_page(int step, int moon, const char *title, const char *text) {
  theme_topbar(NULL);
  draw_steps(step);
  guilib_draw_moon(moon, 60, 150, 1.0f, 1.0f);
  theme_text_fit(K_X, 146, TH_TEXT, TS_TITLE, title, K_W);
  kit_text(K_X, 176, TS_HINT, TH_TEXT2, text, K_W, 2, 22);
}

/* ---------------- 1. find ---------------- */

#define FOUND_MAX 8
static ps5_found found[FOUND_MAX];
static int found_count = 0;
static kit_list found_list = {.row_h = K_ROW_H, .step = K_ROW_STEP, .x = K_X, .y = 220, .w = 520, .h = 4 * K_ROW_STEP - 8};

static void draw_find(bool on) {
  bool looking = ps5_finding();
  draw_page(STEP_FIND, looking ? waiting_moon() : 2, tr("Find your PS5"),
            looking ? tr("It must be on, or in rest mode, on the same network as the Vita.")
                    : tr("The search is off (Settings, PS5): type the address of the console."));
  kit_list_begin(&found_list);
  for (int i = 0; i < found_list.count; i++) {
    if (!kit_list_seen(&found_list, i))
      continue;
    kit_row_look look = {.on = on && i == found_list.at};
    char value[80];
    if (i < found_count) {
      look.label = found[i].name;
      look.icon = ICON_CONSOLE;
      snprintf(value, sizeof(value), "%s \xC2\xB7 %.40s", found[i].ps5 ? "PS5" : "PS4", found[i].address);
      look.value = value;
    } else {
      look.label = tr("Type its address");
      look.chevron = true;
    }
    kit_row(i, found_list.x, kit_list_y(&found_list, i), found_list.w, found_list.row_h, &look);
  }
  kit_list_end(&found_list);
  if (looking && found_count == 0)
    kit_text(K_X, 316, TS_SMALL, TH_TEXT3, tr("Nothing yet. A console that is paired already is not shown again here."), 520, 2, 20);
  const theme_hint_item hints[] = {{theme_confirm_glyph(), tr("Choose")}, {theme_cancel_glyph(), tr("Cancel")}};
  kit_hints(hints, 2, K_X);
}

static void draw_find_under(void) {
  draw_find(false);
}

/* One console at an address typed: true when it answered. */
static bool find_at_address(ps5_found *out) {
  char typed[256] = "", title[300];
  for (;;) {
    if (ime_dialog_string(typed, tr("Address of the console (for example 192.168.1.20)"), typed) != 0 || !typed[0])
      return false;
    ps5_probe answer = ps5_probe_start(typed);
    SceUInt64 last = 0;
    while (answer == PS5_PROBE_LOOKING) {
      SceUInt64 now = sceKernelGetProcessTimeWide();
      if (now - last > 40000) {
        last = now;
        kit_busy(tr("Asking the console..."));
      }
      ps5_tick();
      answer = ps5_probe_poll(out);
    }
    if (answer == PS5_PROBE_FOUND)
      return true;
    if (answer == PS5_PROBE_BAD)
      snprintf(title, sizeof(title), "%s", tr("This is not an address"));
    else
      snprintf(title, sizeof(title), tr("Nothing answered at %.60s"), typed);
    const char *const buttons[] = {tr("Close"), tr("Type it again")};
    if (kit_message(MSG_WARNING, title,
                    answer == PS5_PROBE_BAD ? tr("Type four numbers separated by dots, for example 192.168.1.20.")
                                            : tr("Check the address, and that the console is on, on the same network."),
                    buttons, 2, 1) != 1)
      return false;
  }
}

/* The console to pair: chosen for the engine, and described. False: given up. */
static bool find(ps5_found *out) {
  kit_set_page(draw_find_under);
  found_list.at = 0;
  found_list.placed = false;
  for (;;) {
    ps5_tick();
    found_count = ps5_find(found, FOUND_MAX);
    found_list.count = found_count + 1;
    if (found_list.at >= found_list.count)
      found_list.at = found_list.count - 1;
    kit_begin();
    draw_find(true);
    kit_end();
    kit_input in;
    kit_read(&in);
    kit_list_move(&found_list, in.pressed);
    if (shell_touch(&in, false, found_list.count, &found_list.at) || kit_confirm(&in)) {
      if (found_list.at < found_count) {
        *out = found[found_list.at];
        if (ps5_pair_found(out->address))
          return true;
        kit_toast("%s", tr("It has gone: look again"));
      } else if (find_at_address(out) && ps5_pair_probed()) {
        return true;
      }
      gui_touch_reset();
    }
    if (kit_cancel(&in))
      return false;
  }
}

/* ---------------- 2. pair ---------------- */

static ps5_found chosen;
static bool pairing = false;

static void draw_pair(void) {
  char title[160];
  snprintf(title, sizeof(title), pairing ? tr("Pairing with %s...") : tr("Pair with %s"), chosen.name);
  draw_page(STEP_PAIR, pairing ? waiting_moon() : 5, title,
            pairing ? tr("The console is checking the code.") : tr("On the console, open the page that shows the code of eight digits:"));
  if (!pairing) {
    const char *const path = chosen.ps5 ? tr("Settings, System, Remote Play, Link Device")
                                        : tr("Settings, Remote Play Connection Settings, Add Device");
    kit_panel(K_X, 222, 560, 66, 12);
    kit_icon(ICON_CONSOLE, K_X + 30, 255, ICON_SIZE, TH_ACCENT);
    const bool one_line = theme_text_width(TS_HINT, path) <= 484;
    kit_text(K_X + 58, one_line ? 261 : 250, TS_HINT, TH_TEXT, path, 484, 2, 22);
    kit_text(K_X, 322, TS_SMALL, TH_TEXT3,
             tr("Remote Play must be on in the same page, and the console signed in with your account."), 560, 2, 20);
    kit_button(0, K_X, 366, 42, NULL, tr("Type the code"), true, true);
  }
  const theme_hint_item hints[] = {{theme_confirm_glyph(), tr("Type the code")}, {theme_cancel_glyph(), tr("Cancel")}};
  if (pairing)
    kit_hints(&hints[1], 1, K_X);
  else
    kit_hints(hints, 2, K_X);
}

/* The digits of a text; -1 when there are not eight of them. */
static int code_of(const char *text) {
  int code = 0, digits = 0;
  for (; *text; text++) {
    if (*text < '0' || *text > '9')
      continue;
    code = code * 10 + *text - '0';
    if (++digits > 8)
      return -1;
  }
  return digits == 8 ? code : -1;
}

static ps5_pair run_pairing(uint32_t code) {
  pairing = true;
  ps5_pair state = ps5_pair_start(code);
  while (state == PS5_PAIR_RUNNING) {
    ps5_tick();
    kit_begin();
    draw_pair();
    kit_end();
    kit_input in;
    kit_read(&in);
    if (kit_cancel(&in))
      ps5_pair_cancel();
    state = ps5_pair_poll();
  }
  pairing = false;
  return state;
}

/* Why it did not work; true: once more. */
static bool say_why(ps5_pair state) {
  char title[160];
  const char *text;
  switch (state) {
    case PS5_PAIR_TIMEOUT:
      snprintf(title, sizeof(title), tr("%s did not answer in time"), chosen.name);
      text = tr("Open its page Link Device again, then type the new code.");
      break;
    case PS5_PAIR_UNREACHABLE:
      snprintf(title, sizeof(title), tr("%s cannot be reached"), chosen.name);
      text = tr("Check that it is on, on the same network as the Vita.");
      break;
    case PS5_PAIR_NO_ACCOUNT:
      snprintf(title, sizeof(title), "%s", tr("Your PlayStation account is not known"));
      text = tr("The console wants to know who pairs. Sign in to PlayStation in the settings of the Vita, with the account of the console, or type its number in Settings, PS5, Account and network.");
      break;
    default:
      snprintf(title, sizeof(title), tr("%s refused the code"), chosen.name);
      text = tr("The code changes each time its page opens, and the account must be the one used on the console.");
      break;
  }
  const char *const buttons[] = {tr("Close"), tr("Type the code again")};
  return kit_message(MSG_WARNING, title, text, buttons, 2, 1) == 1;
}

static bool pair(void) {
  kit_set_page(draw_pair);
  pairing = false;
  gui_touch_reset();
  if (!ps5_account_known())
    ps5_account_read();   /* signed in since the app started? */
  for (;;) {
    ps5_tick();
    kit_begin();
    draw_pair();
    kit_end();
    kit_input in;
    kit_read(&in);
    if (kit_cancel(&in))
      return false;
    if (!kit_confirm(&in) && in.tap != 0)
      continue;
    char typed[256] = "";
    if (ime_dialog_number(typed, tr("Code shown by the console (8 digits)"), "") != 0 || !typed[0])
      continue;
    int code = code_of(typed);
    if (code < 0) {
      kit_toast("%s", tr("The code has eight digits"));
      continue;
    }
    ps5_pair state = run_pairing((uint32_t)code);
    LOGI("ps5", "pairing: %d", (int)state);
    if (state == PS5_PAIR_DONE)
      return true;
    if (state == PS5_PAIR_DONE_NOT_SAVED) {
      kit_error(tr("Paired, but not all of it was saved"), "%s",
                tr("If the console does not appear, or does not connect, pair it again."));
      return true;
    }
    if (state != PS5_PAIR_CANCELLED && !say_why(state))
      return false;
    gui_touch_reset();
  }
}

bool ps5_add(const ps5_console *again) {
  kit_page_draw before = kit_page();
  PREVIEW_SCREEN("ps5_add");
  gui_touch_reset();
  bool done = false;
  if (again) {
    memset(&chosen, 0, sizeof(chosen));
    snprintf(chosen.name, sizeof(chosen.name), "%s", again->name);
    chosen.ps5 = again->ps5;
    done = ps5_pair_again(again->mac) && pair();
  } else {
    /* O in the second step goes back to the first */
    while (!done && find(&chosen))
      done = pair();
  }
  ps5_probe_stop();
  ps5_pair_end();
  kit_set_page(before);
  gui_touch_reset();
  if (done) {
    ui_sound(SOUND_OPEN);
    char title[160];
    snprintf(title, sizeof(title), tr("%s is paired"), chosen.name);
    const char *const buttons[] = {tr("Later"), tr("Play now")};
    int which = ps5_pair_which();
    ps5_console all[PS5_MAX];
    int count = ps5_consoles(all, PS5_MAX);
    if (kit_message(MSG_INFO, title, tr("You will find it in PS5 and on the page of the games."), buttons, 2, 1) == 1 &&
        which >= 0 && which < count)
      ps5_play(all[which].mac, PS5_ROUTE_AUTO);
  }
  return done;
}
