/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * The screens of the PS5: what they share. The engine behind them is ps5/ (its
 * calls: ps5/api/ps5_engine.h); nothing else of the app knows it.
 */
#pragma once

#include "kit.h"

#include "ps5_engine.h"

/* ---- the consoles, for every screen that shows them (sec_ps5.c) ---- */

/* The paired ones, read again a few times a second; PS5_MAX at most. */
int ps5_list(const ps5_console **out);
/* The one the large button of Games is for: the last played, else the first; NULL:
 * none is paired. */
const ps5_console *ps5_favourite(void);
/* "Ready", "Rest mode"... and its colour. */
const char *ps5_state_text(const ps5_console *c);
unsigned int ps5_state_color(ps5_state state);
/* "At home", "Direct link", "PlayStation"; PS5_ROUTE_AUTO: "Automatic". */
const char *ps5_route_text(ps5_route route);
/* When a session ended, as say_when() reads it. */
void ps5_moment(const ps5_session *s, char out[20]);
/* The last session on it, "Today at 19:46 · 42 min"; false when there is none. */
bool ps5_last_played(const char *console, char *out, size_t n);
/* Shows the PS5 section, on this console or on the account's row (NULL). */
void ps5_show(const uint8_t *mac);

/* ---- the full screens ---- */

/* Finds a console and pairs it; again: this one, already paired. True when it was. */
bool ps5_add(const ps5_console *again);
/* Signs in to PlayStation with a phone. True when signed in. */
bool ps5_sign_in(void);
/* The logs of its games, on a phone (report_screen.c). */
void report_ps5_logs(void);
/* From a console to the end of the game, or to why it could not be reached. */
void ps5_play(const uint8_t mac[PS5_MAC_LEN], ps5_route route);

/* ---- over the game (ps5_overlay.c) ---- */

/* Before a game: what the engine's thread will draw is made ready. */
void ps5_overlay_prepare(void);
void ps5_overlay_draw(void);

/* ---- Settings, tab PS5 (ps5_settings.c) ---- */

void ps5_settings_enter(void);
/* One of its pages is open: it has the whole section, tabs included. */
bool ps5_settings_in_page(void);
void ps5_settings_draw(bool on);
/* True: back to the menu. */
bool ps5_settings_act(const kit_input *in, bool first);
int ps5_settings_hints(theme_hint_item *out);
/* The name of a setting on trial. */
const char *ps5_setting_name(ps5_setting s);
