/*
 * This file is part of Moonlight Embedded.
 *
 * Moonlight is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * Sessions: what was played, how good the connection was, where it was cut,
 * and the one thing worth trying when it was not good.
 */
#include "shell.h"
#include "games.h"
#include "guilib.h"
#include "pcs.h"
#include "play.h"
#include "ps5_ui.h"
#include "say.h"
#include "../config.h"
#include "../i18n.h"
#include "../log.h"
#include "../sessions.h"

#include <psp2/ctrl.h>

#include <stdio.h>
#include <string.h>

/* The games of the PS5 are kept by its own engine: they are read into the same shape
 * as the PC's (id 0), so that one list, one rating and one total serve both. */
#define PS5_KEPT 60
static ps5_session console_said[PS5_KEPT];
static session_entry console_entry[PS5_KEPT];
static int console_count = 0;

/* The latest first: a place in sessions_list(), or -1 - a place in console_said. */
static short shown[SESSIONS_KEPT + PS5_KEPT];
static char only_console[PS5_NAME_LEN];   /* the sessions of one console, "": all of them */
static int only_game = 0;            /* the sessions of one game, 0: all of them */
static char only_name[96];
static char pill[160];
static kit_list list = {.row_h = 60, .step = 68, .x = K_X, .y = K_TOP, .w = K_LIST_W, .h = K_CARD_H};

static void read_console(void) {
  static bool read = false;
  static uint32_t version;
  if (read && version == ps5_sessions_version())
    return;
  read = true;
  version = ps5_sessions_version();
  console_count = ps5_sessions(console_said, PS5_KEPT);
  for (int i = 0; i < console_count; i++) {
    const ps5_session *from = &console_said[i];
    session_entry *to = &console_entry[i];
    memset(to, 0, sizeof(*to));
    ps5_moment(from, to->when);
    snprintf(to->name, sizeof(to->name), "%s", from->console);
    to->seconds = (unsigned)(from->minutes > 0 ? from->minutes : 1) * 60;
    /* rated on its freezes alone: a game at 30 pictures a second is not a bad connection */
    to->fps_x10 = 600;
    to->asked_fps = 60;
    to->cuts = from->freezes;
    to->signal = -1;
    to->away = from->internet;
  }
}

static void enter(void) {
  int count;
  const session_entry *all = sessions_list(&count);
  read_console();
  list.count = 0;
  /* both are in order: the later of the two each time. Their moments never cross,
   * since one game runs at a time. */
  for (int pc = count - 1, ps5 = 0; pc >= 0 || ps5 < console_count;) {
    if (ps5 >= console_count || (pc >= 0 && strcmp(all[pc].when, console_entry[ps5].when) >= 0)) {
      if (!only_console[0] && (!only_game || all[pc].id == only_game))
        shown[list.count++] = (short)pc;
      pc--;
    } else {
      if (!only_game && (!only_console[0] || strcmp(only_console, console_entry[ps5].name) == 0))
        shown[list.count++] = (short)(-1 - ps5);
      ps5++;
    }
  }
  char now[20], length[32];
  unsigned played = 0;
  if (say_now(now)) {
    if (!only_console[0])
      played = sessions_played(all, count, now, 30, only_game);
    if (!only_game)
      for (int i = 0; i < console_count; i++)
        if (!only_console[0] || strcmp(only_console, console_entry[i].name) == 0)
          played += sessions_played(&console_entry[i], 1, now, 30, 0);
  }
  say_length(played, length, sizeof(length));
  pill[0] = 0;
  if (only_console[0])
    snprintf(pill, sizeof(pill), "%s \xC2\xB7 %s", only_console, played ? length : tr("not lately"));
  else if (only_game)
    snprintf(pill, sizeof(pill), "%s \xC2\xB7 %s", only_name, played ? length : tr("not lately"));
  else if (played)
    snprintf(pill, sizeof(pill), tr("Last 30 days \xC2\xB7 %s"), length);
}

void sessions_show_game(int id) {
  const game_entry *g = games_find(id);
  only_game = id;
  snprintf(only_name, sizeof(only_name), "%s", g ? g->name : "");
  only_console[0] = 0;
  list.at = 0;
  list.placed = false;
  shell_go(SECTION_SESSIONS);
  shell_stale();
}

/* The session of a row, NULL when it is gone since. */
static const session_entry *session_at(int row) {
  int count;
  const session_entry *all = sessions_list(&count);
  if (row >= list.count)
    return NULL;
  int place = shown[row];
  if (place < 0)
    return -1 - place < console_count ? &console_entry[-1 - place] : NULL;
  return place < count ? &all[place] : NULL;
}

static const session_entry *selected(void) {
  return session_at(list.at);
}

/* What the PS5's engine said of it; NULL for a game of the PC. */
static const ps5_session *console_side(const session_entry *s) {
  return s >= console_entry && s < console_entry + PS5_KEPT ? &console_said[s - console_entry] : NULL;
}

/* The bitrate this session suggests for its game: only from its last one, and
 * not when the game already has it or less. *has: it does. */
static int bitrate_to_try(const session_entry *s, bool *has) {
  *has = false;
  if (console_side(s) || sessions_last_of(s->id) != s || !games_find(s->id))
    return 0;
  int own = games_options(s->id).kbps;
  int to = session_bitrate_to_try(s, own ? own : config_stream_bitrate(&config));
  *has = to && own && own <= to;
  return *has ? 0 : to;
}

static void lower_bitrate(const session_entry *s, int kbps) {
  char rate[32];
  game_options o = games_options(s->id);
  o.kbps = kbps;
  games_set_options(&o);
  say_bitrate(kbps, rate, sizeof(rate));
  LOGI("sessions", "app %d: %d kbps from now on, on the advice of its last session", s->id, kbps);
  kit_toast(tr("%s: %s from the next time on"), s->name, rate);
}

static const char *advice(const session_entry *s, char *buf, size_t n) {
  bool lowered;
  bitrate_to_try(s, &lowered);
  if (lowered) {
    char rate[32];
    say_bitrate(games_options(s->id).kbps, rate, sizeof(rate));
    snprintf(buf, n, tr("This game now asks for %s: play it again to compare."), rate);
    return buf;
  }
  switch (session_advice(s)) {
    case SESSION_SAY_FINE: return tr("Nothing to report: the picture never stopped.");
    case SESSION_SAY_FINE_CUTS: return tr("Nothing to worry about: only short cuts.");
    case SESSION_SAY_FAR:
      snprintf(buf, n, tr("The Wi-Fi signal was weak (%d %%). Play closer to the box."), s->signal);
      return buf;
    case SESSION_SAY_AWAY: return tr("The way to the PC was irregular. A lower bitrate often helps when away.");
    case SESSION_SAY_WIFI: return tr("The Wi-Fi dropped although its signal was good. Try another channel on the box, in 2.4 GHz.");
    case SESSION_SAY_PC: return tr("The connection held, but the PC sent few pictures. Close what else runs on it, or lower the game's settings.");
    default: return tr("Played before version 2.0, which did not keep the detail of the cuts.");
  }
}

static void draw_timeline(const session_entry *s, float x, float y, float w) {
  theme_rounded_rect(x, y, w, 26, 6, theme_alpha(s->marks[0] ? TH_OK : TH_TEXT3, 56));
  for (int i = 0; s->marks[i]; i++) {
    if (s->marks[i] == '.')
      continue;
    bool long_one = s->marks[i] == 'C';
    float cw = w / SESSION_MARKS;
    theme_rect(x + i * cw, y, long_one ? cw + 1 : cw * 0.6f, 26, long_one ? TH_ERR : TH_WARN);
  }
}

/* The PS5 lowers its bitrate by itself: what it started with and what it ended with
 * say more than an average. */
static const char *console_advice(const session_entry *s, const ps5_session *p) {
  if (session_rate(s) == SESSION_GOOD)
    return s->cuts ? tr("Nothing to worry about: only short cuts.") : tr("Nothing to report: the picture never stopped.");
  if (p->internet)
    return tr("The way to the PS5 was irregular. Try a lower bitrate in Settings, PS5, Bitrate away.");
  if (p->start_kbps && p->end_kbps && p->end_kbps * 10 < p->start_kbps * 6)
    return tr("The PS5 lost confidence in the Wi-Fi and lowered its bitrate. Play closer to the box, or start lower.");
  return tr("The picture stopped often. Play closer to the box, or choose the profile Weak Wi-Fi.");
}

static void draw_console_card(const session_entry *s, const ps5_session *p) {
  const float x = K_CARD_X + 20, w = K_CARD_W - 40;
  char text[200], length[32], value[80];
  kit_panel(K_CARD_X, K_TOP, K_CARD_W, K_CARD_H, 14);
  theme_text_fit(x, K_TOP + 38, TH_TEXT, TS_LEAD, say_connection(session_rate(s)), (int)w);
  say_length(s->seconds, length, sizeof(length));
  snprintf(text, sizeof(text), "%s \xC2\xB7 %s%s%s", s->name, length, s->away ? " \xC2\xB7 " : "", s->away ? tr("away") : "");
  theme_text_fit(x, K_TOP + 62, TH_TEXT3, TS_SMALL, text, (int)w);
  snprintf(value, sizeof(value), "%d", s->cuts);
  kit_pair(x, K_TOP + 76, w, tr("Freezes"), value);
  snprintf(value, sizeof(value), "%d ms", p->delay_ms);
  kit_pair(x, K_TOP + 114, w, tr("Delay on the Vita"), value);
  snprintf(value, sizeof(value), "%d", (p->shown_x10 + 5) / 10);
  kit_pair(x, K_TOP + 152, w, tr("Pictures a second"), value);
  snprintf(value, sizeof(value), "%dp", p->height);
  kit_pair(x, K_TOP + 190, w, tr("Resolution"), value);
  if (p->start_kbps && p->end_kbps) {
    char from[32], to[32];
    say_bitrate(p->start_kbps, from, sizeof(from));
    say_bitrate(p->end_kbps, to, sizeof(to));
    snprintf(value, sizeof(value), "%s / %s", from, to);
    kit_pair(x, K_TOP + 228, w, tr("Bitrate, start / end"), value);
  } else {
    kit_pair(x, K_TOP + 228, w, tr("Bitrate, start / end"), "-");
  }
  snprintf(value, sizeof(value), "%d ms", p->round_trip_ms);
  kit_pair(x, K_TOP + 266, w, tr("Round trip"), value);
  kit_text(x, K_TOP + 326, TS_SMALL, TH_TEXT2, console_advice(s, p), (int)w, 3, 21);
}

static void draw_card(const session_entry *s) {
  if (console_side(s)) {
    draw_console_card(s, console_side(s));
    return;
  }
  const float x = K_CARD_X + 20, w = K_CARD_W - 40;
  char text[200], length[32], value[48];
  kit_panel(K_CARD_X, K_TOP, K_CARD_W, K_CARD_H, 14);
  session_rating r = session_rate(s);
  theme_text_fit(x, K_TOP + 38, TH_TEXT, TS_LEAD, say_connection(r), (int)w);
  say_length(s->seconds, length, sizeof(length));
  snprintf(text, sizeof(text), "%s \xC2\xB7 %s%s%s", s->name, length, s->away ? " \xC2\xB7 " : "", s->away ? tr("away") : "");
  theme_text_fit(x, K_TOP + 62, TH_TEXT3, TS_SMALL, text, (int)w);
  draw_timeline(s, x, K_TOP + 80, w);
  theme_text(x, K_TOP + 126, TH_TEXT3, TS_SMALL, tr("Start"));
  if (s->cuts >= 0) {
    snprintf(text, sizeof(text), s->cuts == 0 ? tr("no cut") : i18n_plural((unsigned)s->cuts) ? tr("%d cuts") : tr("%d cut"),
             s->cuts);
    theme_text_right(x + w, K_TOP + 126, TH_TEXT3, TS_SMALL, text);
  }
  snprintf(value, sizeof(value), "%d ms", (s->delay_x10 + 5) / 10);
  kit_pair(x, K_TOP + 138, w, tr("Delay on the Vita"), value);
  snprintf(value, sizeof(value), "%d", (s->fps_x10 + 5) / 10);
  kit_pair(x, K_TOP + 176, w, tr("Pictures a second"), value);
  if (s->kbps) {
    say_bitrate((int)s->kbps, value, sizeof(value));
    kit_pair(x, K_TOP + 214, w, tr("Average bitrate"), value);
  } else {
    kit_pair(x, K_TOP + 214, w, tr("Average bitrate"), "-");
  }
  snprintf(value, sizeof(value), "%u", s->lost);
  kit_pair(x, K_TOP + 252, w, tr("Pictures lost"), value);
  char buf[200];
  kit_text(x, K_TOP + 316, TS_SMALL, TH_TEXT2, advice(s, buf, sizeof(buf)), (int)w, 3, 21);
}

static void draw(bool on) {
  kit_title(tr("Sessions"));
  if (pill[0])
    kit_pill(pill, 0);
  if (list.count == 0) {
    theme_text(K_X, 148, TH_TEXT, TS_LEAD, tr("Nothing played yet"));
    kit_text(K_X, 180, TS_BODY, TH_TEXT2,
             tr("After each game you will see here how good the connection was, and what to try when it was not."), 620, 3, 28);
    return;
  }
  kit_list_begin(&list);
  for (int i = 0; i < list.count; i++) {
    const session_entry *s = kit_list_seen(&list, i) ? session_at(i) : NULL;
    if (!s)
      continue;
    char when[64];
    say_when(s->when, when, sizeof(when));
    session_rating r = session_rate(s);
    kit_row_look look = {.label = s->name, .sub = when, .dot = say_rating_color(r), .value = say_rating(r),
                         .value_color = say_rating_color(r), .on = on && i == list.at};
    kit_row(i, list.x, kit_list_y(&list, i), list.w, list.row_h, &look);
  }
  kit_list_end(&list);
  if (selected())
    draw_card(selected());
}

enum { OPT_AGAIN = 1, OPT_BITRATE, OPT_REPORT, OPT_ONLY, OPT_ALL, OPT_REMOVE };

static void console_again(const session_entry *s) {
  const ps5_console *all;
  int count = ps5_list(&all);
  for (int i = 0; i < count; i++)
    if (strcmp(all[i].name, s->name) == 0) {
      uint8_t mac[PS5_MAC_LEN];
      memcpy(mac, all[i].mac, sizeof(mac));
      ps5_play(mac, PS5_ROUTE_AUTO);
      return;
    }
  kit_error(tr("This console is not paired any more"), "%s", tr("Add it again in the PS5 section."));
}

static void console_options(const session_entry *s) {
  char when[64];
  say_when(s->when, when, sizeof(when));
  const sheet_row rows[] = {
    {.id = OPT_AGAIN, .label = tr("Connect")},
    only_console[0] ? (sheet_row){.id = OPT_ALL, .label = tr("See all the sessions")}
                    : (sheet_row){.id = OPT_ONLY, .label = tr("Only this console")},
    {.id = OPT_REPORT, .label = tr("Logs on a phone")},
  };
  switch (kit_sheet(s->name, when, rows, 3, 0, false)) {
    case OPT_AGAIN: console_again(s); break;
    case OPT_REPORT: report_ps5_logs(); break;
    case OPT_ONLY:
      snprintf(only_console, sizeof(only_console), "%.*s", (int)sizeof(only_console) - 1, s->name);
      list.at = 0;
      enter();
      break;
    case OPT_ALL:
      only_console[0] = 0;
      list.at = 0;
      enter();
      break;
    default: break;
  }
}

static void play_again(const session_entry *s) {
  if (console_side(s)) {
    console_again(s);
    return;
  }
  const game_entry *g = games_find(s->id);
  if (!g) {
    kit_error(tr("This game is not on the PC in use"), "%s",
              tr("Choose its PC in the PC section, or add the game in Sunshine."));
    return;
  }
  char name[96];
  int id = g->id;
  snprintf(name, sizeof(name), "%s", g->name);
  if (play_paused() || pcs_ready(games_pc_index()))
    play_game(id, name);
  pcs_look_again();
}

static void options(const session_entry *s) {
  if (console_side(s)) {
    console_options(s);
    return;
  }
  char when[64];
  say_when(s->when, when, sizeof(when));
  sheet_row rows[6];
  bool lowered;
  int to = bitrate_to_try(s, &lowered);
  int n = 0;
  memset(rows, 0, sizeof(rows));
  rows[n++] = (sheet_row){.id = OPT_AGAIN, .label = tr("Play again")};
  if (to) {
    rows[n] = (sheet_row){.id = OPT_BITRATE, .label = tr("Lower the bitrate")};
    say_bitrate(to, rows[n++].value, sizeof(rows[0].value));
  }
  if (only_game)
    rows[n++] = (sheet_row){.id = OPT_ALL, .label = tr("See all the sessions")};
  else
    rows[n++] = (sheet_row){.id = OPT_ONLY, .label = tr("Only this game")};
  rows[n++] = (sheet_row){.id = OPT_REPORT, .label = tr("Report on a phone")};
  rows[n++] = (sheet_row){.kind = SHEET_GAP};
  rows[n++] = (sheet_row){.id = OPT_REMOVE, .kind = SHEET_DANGER, .label = tr("Remove from the list")};
  switch (kit_sheet(s->name, when, rows, n, 0, false)) {
    case OPT_AGAIN: play_again(s); break;
    case OPT_BITRATE: lower_bitrate(s, to); break;
    case OPT_REPORT: {
      int count, place = shown[list.at];
      const session_entry *all = sessions_list(&count);
      report_screen(s, place + 1 < count ? all[place + 1].when : "");
      break;
    }
    case OPT_ONLY:
      snprintf(only_name, sizeof(only_name), "%s", s->name);
      only_game = s->id;
      list.at = 0;
      enter();
      break;
    case OPT_ALL:
      only_game = 0;
      list.at = 0;
      enter();
      break;
    case OPT_REMOVE:
      sessions_remove(shown[list.at]);
      enter();
      break;
    default: break;
  }
}

static bool act(const kit_input *in, bool first) {
  kit_list_move(&list, in->pressed);
  const session_entry *s = selected();
  if (shell_touch(in, first, list.count, &list.at) || kit_confirm(in)) {
    if (s)
      play_again(s);
  } else if ((in->pressed & SCE_CTRL_SQUARE) && s) {
    bool lowered;
    int to = bitrate_to_try(s, &lowered);
    if (to)
      lower_bitrate(s, to);
  } else if ((in->pressed & SCE_CTRL_TRIANGLE) && s) {
    options(s);
  } else if (kit_cancel(in) && (only_game || only_console[0])) {   /* back to all of them first */
    only_game = 0;
    only_console[0] = 0;
    list.at = 0;
    enter();
    return false;
  }
  return kit_cancel(in) || (in->pressed & SCE_CTRL_LEFT);
}

static int hints(theme_hint_item *out) {
  int n = 0;
  if (list.count) {
    static char to_try[64];
    bool lowered;
    int to = selected() ? bitrate_to_try(selected(), &lowered) : 0;
    out[n++] = (theme_hint_item){theme_confirm_glyph(), selected() && console_side(selected()) ? tr("Connect") : tr("Play again")};
    if (to) {
      char rate[32];
      say_bitrate(to, rate, sizeof(rate));
      snprintf(to_try, sizeof(to_try), tr("Lower to %s"), rate);
      out[n++] = (theme_hint_item){GLYPH_SQUARE, to_try};
    }
    out[n++] = (theme_hint_item){GLYPH_TRIANGLE, tr("Options")};
  }
  out[n++] = (theme_hint_item){theme_cancel_glyph(), only_game || only_console[0] ? tr("All the sessions") : tr("Menu")};
  return n;
}

const section section_sessions = {"sessions", enter, NULL, draw, act, hints};
