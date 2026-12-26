/*
 * This file is part of Moonlight Embedded.
 *
 * Moonlight is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * The menu and the section beside it; see shell.h.
 */
#include "shell.h"
#include "add_pc.h"
#include "games.h"
#include "guilib.h"
#include "pcs.h"
#include "play.h"
#include "preview_hooks.h"
#include "ps5_ui.h"
#include "settings.h"
#include "splash.h"
#include "../check_dir.h"
#include "../config.h"
#include "../i18n.h"
#include "../log.h"
#include "../update.h"

#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const section *const k_sections[SECTION_COUNT] = {&section_games,    &section_pcs,      &section_ps5,
                                                          &section_sessions, &section_settings, &section_help};
#define MENU_QUIT SECTION_COUNT
static const char *const k_icons[SECTION_COUNT + 1] = {ICON_GAMEPAD, ICON_DESKTOP, ICON_CONSOLE, ICON_HISTORY,
                                                       ICON_COG, ICON_HELP, ICON_POWER};
static const char *const k_names[SECTION_COUNT + 1] = {N_("Games"), N_("PC"), "PS5", N_("Sessions"), N_("Settings"),
                                                       N_("Help"), N_("Quit")};

static int at = SECTION_GAMES;       /* the entry of the menu; the section shown, except on Quit */
static bool inside = true;           /* the selection is in the section */
static bool stale = true;            /* its data must be read again */
static float seen = 1.0f;            /* the section fades in when it changes... */
static int before = -1;              /* ... over this one, which fades away; -1: none */
static float intro = 1.0f;           /* all of it, after the start-up screen */

static float menu_y(int entry) {
  return entry == MENU_QUIT ? K_BOTTOM - K_ROW_H : K_MENU_Y + entry * K_MENU_STEP;
}

static void draw_menu(bool on) {
  for (int i = 0; i <= MENU_QUIT; i++) {
    float y = menu_y(i), cy = y + K_ROW_H / 2.0f;
    bool here = i == at;
    if (here)
      theme_rounded_rect(K_MENU_X, y, K_MENU_W, K_ROW_H, 10, RGBA8(255, 255, 255, 28));
    kit_icon(k_icons[i], K_MENU_X + 28, cy, ICON_SIZE, here ? TH_ACCENT : TH_TEXT3);
    theme_text_fit(K_MENU_X + 54, cy + TS_BODY * 0.36f, here ? TH_TEXT : TH_TEXT2, TS_BODY, tr(k_names[i]), K_MENU_W - 62);
    kit_zone(K_ZONE_MENU + i, K_MENU_X, y, K_MENU_W, K_ROW_H);
    if (here && on)
      kit_select(K_MENU_X, y, K_MENU_W, K_ROW_H, 10);
  }
  theme_rect(K_RULE_X, K_MENU_Y, 1, K_BOTTOM - K_MENU_Y, KC_LINE);
}

static void draw_quit(void) {
  kit_title(tr("Quit"));
  const char *text = play_paused() ? tr("VitaStream closes. The game stays open on the PC: you will find it where you left it.")
                                   : tr("VitaStream closes.");
  kit_text(K_X, 128, TS_BODY, TH_TEXT2, text, 520, 3, 26);
}

static void draw_entry(int entry, bool on) {
  if (entry == MENU_QUIT)
    draw_quit();
  else
    k_sections[entry]->draw(on);
}

/* All of it, the selection shown or not (a sheet or a message is over it). */
static void draw_all(bool on) {
  theme_topbar(NULL);
  theme_set_alpha(intro);
  draw_menu(on && !inside);
  float in = seen;
  if (before >= 0 && seen < 1.0f) {
    /* the one that goes away leaves first: two texts are hardly read over each other */
    if (seen < 0.5f) {
      theme_set_alpha(intro * (1.0f - seen / 0.5f));
      kit_ghost(true);
      draw_entry(before, false);
      kit_ghost(false);
    }
    in = seen < 0.3f ? 0.0f : (seen - 0.3f) / 0.7f;
  }
  theme_set_alpha(intro * in);
  draw_entry(at, on && inside);
  theme_set_alpha(intro);
}

static void draw_under(void) {
  draw_all(false);
  theme_set_alpha(1.0f);
}

static void draw_hints(void) {
  theme_hint_item hints[5];
  int n = 0;
  if (inside && at != MENU_QUIT)
    n = k_sections[at]->hints(hints);
  else
    hints[n++] = (theme_hint_item){theme_confirm_glyph(), at == MENU_QUIT ? tr("Quit") : tr("Open")};
  kit_hints(hints, n, K_X);
  if (!inside)
    theme_text(K_MENU_X, K_HINT_BASE, TH_TEXT3, TS_MICRO, VERSION_TEXT);
}

static void show(int entry) {
  if (entry == at)
    return;
  before = config.transitions ? at : -1;
  at = entry;
  stale = true;
  seen = config.transitions ? 0.0f : 1.0f;
}

void shell_go(int which) {
  show(which);
  inside = true;
}

static void quit(void) {
  LOGI("app", "quit from the menu");
  kit_busy(tr("See you soon"));
  gui_perf_page(NULL);
  games_update_stop();
  play_leave();
  ps5_stop();
  exit(0);
}

static void act_menu(const kit_input *in) {
  int was = at;
  if ((in->pressed & SCE_CTRL_DOWN) && at < MENU_QUIT)
    show(at + 1);
  if ((in->pressed & SCE_CTRL_UP) && at > 0)
    show(at - 1);
  if (at != was)
    ui_sound(SOUND_MOVE);
  if (at == MENU_QUIT) {
    if (kit_confirm(in))
      quit();
  } else if (kit_confirm(in) || (in->pressed & SCE_CTRL_RIGHT)) {
    ui_sound(SOUND_OPEN);
    inside = true;
  }
}

static void act(const kit_input *in) {
  if (in->tap >= K_ZONE_MENU && in->tap <= K_ZONE_MENU + MENU_QUIT) {
    int entry = in->tap - K_ZONE_MENU;
    if (entry == MENU_QUIT && at == MENU_QUIT)
      quit();
    ui_sound(SOUND_OPEN);
    show(entry);
    inside = entry != MENU_QUIT;
    return;
  }
  bool first = false;
  if (!inside) {
    if (in->tap < 0 || at == MENU_QUIT) {
      act_menu(in);
      return;
    }
    inside = first = true;
  }
  if (k_sections[at]->act(in, first)) {
    ui_sound(SOUND_BACK);
    inside = false;
  }
}

/* Where a first start took its settings from; the two apps are left as they were. */
static void say_imported(void) {
  const ps5_import from = ps5_imported();
  if (!check_dir_migrated_from() && from == PS5_IMPORT_NONE)
    return;
  const char *app = from == PS5_IMPORT_VITARPS5 ? "VitaRPS5" : "VitaPlay";
  char text[320];
  if (from == PS5_IMPORT_NONE)
    snprintf(text, sizeof(text), "%s", tr("Your PCs, your games and your settings come from VitaMoon, which stays as it was."));
  else if (!check_dir_migrated_from())
    snprintf(text, sizeof(text), tr("Your consoles and their settings come from %s, which stays as it was."), app);
  else
    snprintf(text, sizeof(text), tr("Your PCs and your games come from VitaMoon, your consoles from %s. Both stay as they were."), app);
  const char *const close[] = {tr("Close")};
  kit_message(MSG_INFO, tr("You will find everything here"), text, close, 1, 0);
}

/* The app closed in the middle of a PS5 game with options on trial: they may be why. */
static void say_stopped(void) {
  if (!ps5_stopped_with_tests())
    return;
  if (kit_ask(tr("The last PS5 game was cut short"),
              tr("VitaStream closed during it, and options on trial were on. Go back to the usual values?"), tr("Usual values"), false))
    ps5_tests_usual();
}

/* Nothing is paired yet: which of the two first? Both can be added later. */
static void first_launch(void) {
  const ps5_console *all;
  if (games_pc() || ps5_list(&all) > 0)
    return;
  const char *const buttons[] = {tr("Later"), tr("A PC"), tr("A PS5")};
  switch (kit_message(MSG_QUESTION, tr("What do you want to play on first?"),
                      tr("VitaStream shows the games of a PC with Sunshine, and those of a PS5 or a PS4. You can add the other one later, in its section."),
                      buttons, 3, 2)) {
    case 1: add_pc(); break;
    case 2: ps5_add(NULL); break;
    default: break;
  }
}

/* "Connect at launch": straight to the last PS5, once it is found; it has a few seconds
 * for that, and any button stays in the menus. */
#define LAUNCH_WAIT_US (4000 * 1000ULL)

static void play_last_ps5(void) {
  if (!ps5_get(PS5_SET_AT_LAUNCH) || !ps5_favourite())
    return;
  const SceUInt64 since = sceKernelGetProcessTimeWide();
  LOGI("app", "connecting to the last PS5 at launch");
  for (;;) {
    ps5_tick();
    const ps5_console *c = ps5_favourite();
    bool late = sceKernelGetProcessTimeWide() - since > LAUNCH_WAIT_US;
    if (!c || (late && (c->state == PS5_NOT_HERE || c->state == PS5_LOOKING)))
      return;
    if (c->here || late) {
      uint8_t mac[PS5_MAC_LEN];
      memcpy(mac, c->mac, sizeof(mac));
      ps5_play(mac, PS5_ROUTE_AUTO);
      return;
    }
    char text[160];
    snprintf(text, sizeof(text), tr("Looking for %s. Any button stays here."), c->name);
    kit_busy(text);
    kit_input in;
    kit_read(&in);
    if (in.pressed || in.tap >= 0)
      return;
  }
}

void shell_run(void) {
  kit_set_page(draw_under);
  say_imported();
  first_launch();
  say_stopped();
  intro = splash_take_intro() && config.transitions ? 0.0f : 1.0f;
  gui_touch_reset();
  update_daily();
  play_last_ps5();
  if (update_just_done())
    kit_toast(tr("VitaStream is now %s"), VERSION_TEXT);
  for (;;) {
    if (at != MENU_QUIT) {
      if (stale) {
        stale = false;
        gui_perf_page(k_sections[at]->key);
        k_sections[at]->enter();
        PREVIEW_SCREEN(k_sections[at]->key);
      }
      if (k_sections[at]->tick)
        k_sections[at]->tick();
    }
    pcs_tick();
    if (!play_paused())
      ps5_tick();   /* between two games: its search, its sign-in, what is left to save */
    seen = seen + 0.12f > 1.0f ? 1.0f : seen + 0.12f;
    intro = intro + 0.08f > 1.0f ? 1.0f : intro + 0.08f;
    kit_begin();
    draw_all(true);
    draw_hints();
    theme_set_alpha(1.0f);
    kit_end();
    kit_input in;
    kit_read(&in);
    act(&in);
  }
}

void shell_stale(void) {
  stale = true;
}
