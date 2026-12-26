/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * PS5: the paired consoles on the left, the selected one on the right, then the
 * way to add one and the PlayStation account.
 */
#include "ps5_ui.h"
#include "guilib.h"
#include "ime.h"
#include "play.h"
#include "say.h"
#include "shell.h"
#include "sound.h"
#include "../i18n.h"
#include "../log.h"

#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>

#include <stdio.h>
#include <string.h>

/* ---------------- the consoles ---------------- */

static ps5_console consoles[PS5_MAX];
static int console_count = 0;
#define READ_EVERY_US (250 * 1000ULL)

int ps5_list(const ps5_console **out) {
  static SceUInt64 read_us = 0;
  SceUInt64 now = sceKernelGetProcessTimeWide();
  if (read_us == 0 || now - read_us >= READ_EVERY_US) {
    read_us = now;
    console_count = ps5_consoles(consoles, PS5_MAX);
  }
  *out = consoles;
  return console_count;
}

static const ps5_session *last_session(const char *console);

/* The last one played since the app opened, else according to the sessions, else the first. */
const ps5_console *ps5_favourite(void) {
  const ps5_console *all;
  int count = ps5_list(&all), last = ps5_last_console();
  if (last >= 0 && last < count)
    return &all[last];
  const ps5_console *best = NULL;
  const ps5_session *latest = NULL;
  for (int i = 0; i < count; i++) {
    const ps5_session *s = last_session(all[i].name);
    if (!best || (s && (!latest || s->date > latest->date || (s->date == latest->date && s->hhmm > latest->hhmm)))) {
      best = &all[i];
      latest = s;
    }
  }
  return best;
}

const char *ps5_state_text(const ps5_console *c) {
  static char closing[48];
  switch (c->state) {
    case PS5_LOOKING: return tr("Looking...");
    case PS5_READY: return tr("Powered on");
    case PS5_REST_MODE: return tr("Rest mode");
    case PS5_AWAY: return tr("Away");
    case PS5_NOT_HERE: return tr("Not here");
    default:
      snprintf(closing, sizeof(closing), tr("Ready in %d s"), c->wait_s);
      return closing;
  }
}

unsigned int ps5_state_color(ps5_state state) {
  switch (state) {
    case PS5_READY: return TH_OK;
    case PS5_LOOKING: return TH_TEXT3;
    case PS5_NOT_HERE: return TH_ERR;
    default: return TH_WARN;
  }
}

const char *ps5_route_text(ps5_route route) {
  switch (route) {
    case PS5_ROUTE_HOME: return tr("Home network");
    case PS5_ROUTE_DIRECT: return tr("Direct link");
    case PS5_ROUTE_PSN: return tr("Through PlayStation");
    default: return tr("Automatic");
  }
}

void ps5_moment(const ps5_session *s, char out[20]) {
  unsigned date = (unsigned)s->date, time = (unsigned)s->hhmm;
  snprintf(out, 20, "%04u-%02u-%02u %02u:%02u", date / 10000 % 10000, date / 100 % 100, date % 100, time / 100 % 100, time % 100);
}

/* The last session on a console, NULL when there is none. */
static const ps5_session *last_session(const char *console) {
  static ps5_session sessions[40];
  static int count = -1;
  static uint32_t version = 0;
  if (count < 0 || version != ps5_sessions_version()) {
    version = ps5_sessions_version();
    count = ps5_sessions(sessions, 40);
  }
  for (int i = 0; i < count; i++)
    if (strcmp(sessions[i].console, console) == 0)
      return &sessions[i];
  return NULL;
}

static bool last_when(const char *console, char *out, size_t n) {
  const ps5_session *s = last_session(console);
  if (!s)
    return false;
  char ended[20];
  ps5_moment(s, ended);
  say_when(ended, out, n);
  return true;
}

bool ps5_last_played(const char *console, char *out, size_t n) {
  char when[64], length[32];
  if (!last_when(console, when, sizeof(when)))
    return false;
  say_length((unsigned)last_session(console)->minutes * 60, length, sizeof(length));
  snprintf(out, n, "%s \xC2\xB7 %s", when, length);
  return true;
}

/* ---------------- the section ---------------- */

static kit_list list = {.row_h = K_ROW_H, .step = K_ROW_STEP, .x = K_X, .y = K_TOP, .w = K_LIST_W, .h = K_CARD_H};
/* After the consoles. */
enum { ROW_ADD, ROW_ACCOUNT, ROWS_AFTER };

static int count_now(void) {
  const ps5_console *all;
  int count = ps5_list(&all);
  list.count = count + ROWS_AFTER;
  if (list.at >= list.count)
    list.at = list.count - 1;
  return count;
}

static const ps5_console *selected(void) {
  const ps5_console *all;
  int count = ps5_list(&all);
  return list.at < count ? &all[list.at] : NULL;
}

static bool entered = false;

/* The first time, on the console played last. */
static void enter(void) {
  count_now();
  if (entered)
    return;
  entered = true;
  const ps5_console *all;
  int count = ps5_list(&all);
  const ps5_console *best = ps5_favourite();
  for (int i = 0; i < count; i++)
    if (best && !memcmp(all[i].mac, best->mac, PS5_MAC_LEN))
      list.at = i;
}

/* The console selected, kept when another comes before it in the list. */
static uint8_t kept[PS5_MAC_LEN];
static bool keep = false;

static void keep_selected(void) {
  const ps5_console *c = selected();
  keep = c != NULL;
  if (c)
    memcpy(kept, c->mac, sizeof(kept));
}

static void tick(void) {
  const ps5_console *all;
  int count = count_now();
  ps5_list(&all);
  for (int i = 0; keep && i < count; i++)
    if (!memcmp(all[i].mac, kept, PS5_MAC_LEN))
      list.at = i;
}

void ps5_show(const uint8_t *mac) {
  const ps5_console *all;
  int count = count_now();
  ps5_list(&all);
  list.at = count + ROW_ACCOUNT;
  for (int i = 0; mac && i < count; i++)
    if (!memcmp(all[i].mac, mac, PS5_MAC_LEN))
      list.at = i;
  list.placed = false;
  keep_selected();
  shell_go(SECTION_PS5);
}

/* ---------------- drawing ---------------- */

static const char *psn_text(void) {
  switch (ps5_psn_state()) {
    case PS5_PSN_IN: return tr("Signed in");
    case PS5_PSN_SIGNING:
    case PS5_PSN_CHECKING: return tr("Checking...");
    default: return tr("Not signed in");
  }
}

/* What stands between the player and the game, NULL: nothing. */
static const char *advice(const ps5_console *c) {
  switch (c->state) {
    case PS5_REST_MODE: return tr("Connecting wakes it up: about 20 seconds more.");
    case PS5_AWAY: return tr("It is not on this network. VitaStream goes through the Internet, the direct link first.");
    case PS5_NOT_HERE:
      return ps5_psn_state() == PS5_PSN_IN
        ? tr("At home, check that it is on or in rest mode. Away, connecting goes through PlayStation.")
        : tr("At home, check that it is on or in rest mode. Away, sign in to PlayStation once, below.");
    case PS5_CLOSING: return tr("The console is letting the last session go.");
    default: return NULL;
  }
}

/* "540p · 60 fps · 8 Mbps", as the next game asks for it. */
static void picture_text(const ps5_console *c, char *out, size_t n) {
  static const char *const k_heights[] = {"360p", "540p", "720p", "1080p"};
  char fps[24], rate[32];
  int kbps = ps5_bitrate_kbps(ps5_get(PS5_SET_BITRATE));
  if (!c->here && !c->saved) {
    int away = ps5_get(PS5_SET_BITRATE_AWAY);
    kbps = away == 0 ? ps5_bitrate_auto_kbps() : ps5_bitrate_kbps(away - 1);
  }
  snprintf(fps, sizeof(fps), tr("%d fps"), ps5_get(PS5_SET_FPS) ? 60 : 30);
  say_bitrate(kbps, rate, sizeof(rate));
  snprintf(out, n, "%s \xC2\xB7 %s \xC2\xB7 %s", k_heights[ps5_get(PS5_SET_QUALITY)], fps, rate);
}

static void draw_console(const ps5_console *c) {
  const float x = K_CARD_X + 20, w = K_CARD_W - 40;
  char text[160];
  theme_text_fit(x, K_TOP + 38, TH_TEXT, TS_LEAD, c->name, (int)w);
  const char *way = c->here ? tr("Home network") : c->saved ? tr("Typed address") : c->state == PS5_AWAY ? tr("Internet") : NULL;
  if (way && c->state != PS5_LOOKING)
    snprintf(text, sizeof(text), "%s \xC2\xB7 %s", ps5_state_text(c), way);
  else
    snprintf(text, sizeof(text), "%s", ps5_state_text(c));
  theme_circle(x + 4.5f, K_TOP + 59, 4.5f, ps5_state_color(c->state));
  theme_text_fit(x + 18, K_TOP + 64, TH_TEXT2, TS_HINT, text, (int)w - 18);
  kit_pair(x, K_TOP + 84, w, tr("Console"), c->ps5 ? "PS5" : "PS4");
  kit_pair(x, K_TOP + 122, w, tr("Address"), c->address[0] ? c->address : tr("Not known"));
  kit_pair(x, K_TOP + 160, w, tr("From afar"),
           c->internet_kind == PS5_ADDRESS_TYPED ? tr("Typed address") : c->internet_kind == PS5_ADDRESS_LEARNT ? tr("Address learnt")
           : c->ps5 && ps5_psn_state() == PS5_PSN_IN ? "PlayStation" : tr("Not ready yet"));
  picture_text(c, text, sizeof(text));
  kit_pair(x, K_TOP + 198, w, tr("Picture"), text);
  if (!last_when(c->name, text, sizeof(text)))
    snprintf(text, sizeof(text), "%s", tr("Never"));
  kit_pair(x, K_TOP + 236, w, tr("Last session"), text);
  const char *said = advice(c);
  if (said)
    kit_text(x, K_TOP + 306, TS_HINT, c->state == PS5_NOT_HERE || c->state == PS5_AWAY ? TH_TEXT2 : TH_WARN, said, (int)w, 4, 22);
  else
    kit_button(-1, x, K_TOP + 316, 42, ICON_PLAY, tr("Connect"), true, false);
}

static void draw_card(int count) {
  const float x = K_CARD_X + 20, w = K_CARD_W - 40;
  kit_panel(K_CARD_X, K_TOP, K_CARD_W, K_CARD_H, 14);
  const ps5_console *c = selected();
  if (c) {
    draw_console(c);
    return;
  }
  if (list.at == count + ROW_ADD) {
    theme_text_fit(x, K_TOP + 38, TH_TEXT, TS_LEAD, tr("Add a PS5"), (int)w);
    float y = kit_text(x, K_TOP + 72, TS_HINT, TH_TEXT2,
                       tr("VitaStream finds the consoles of your network, then asks for the code of eight digits that yours shows. A PS4 works too."),
                       (int)w, 6, 24);
    if (!ps5_account_known())
      kit_text(x, y + 14, TS_HINT, TH_WARN, tr("Pairing needs your PlayStation account: sign in to it on this Vita, in its settings."), (int)w, 4, 23);
    return;
  }
  theme_text_fit(x, K_TOP + 38, TH_TEXT, TS_LEAD, tr("PlayStation account"), (int)w);
  bool in = ps5_psn_state() == PS5_PSN_IN;
  theme_circle(x + 4.5f, K_TOP + 59, 4.5f, in ? TH_OK : TH_TEXT3);
  theme_text_fit(x + 18, K_TOP + 64, TH_TEXT2, TS_HINT, psn_text(), (int)w - 18);
  kit_text(x, K_TOP + 100, TS_HINT, TH_TEXT2,
           in ? tr("Your PS5 can be reached away from home, without opening anything on your box.")
              : tr("Only to play away from home. You sign in once, on your phone: your password never goes through the Vita."),
           (int)w, 6, 24);
}

static void draw(bool on) {
  int count = count_now();
  const ps5_console *all;
  ps5_list(&all);
  kit_title("PS5");
  if (count == 0)
    kit_pill(ps5_finding() ? tr("Looking on your network") : tr("The search is off"), 0);
  kit_list_begin(&list);
  for (int i = 0; i < list.count; i++) {
    if (!kit_list_seen(&list, i))
      continue;
    kit_row_look look = {.on = on && i == list.at};
    if (i < count) {
      look.label = all[i].name;
      look.dot = ps5_state_color(all[i].state);
      look.value = ps5_state_text(&all[i]);
    } else if (i == count + ROW_ADD) {
      look.label = tr("Add a PS5");
      look.icon = ICON_PLUS;
    } else {
      look.label = tr("PlayStation account");
      look.icon = ICON_USER;
      look.value = ps5_psn_state() == PS5_PSN_IN ? tr("Signed in") : NULL;
    }
    kit_row(i, list.x, kit_list_y(&list, i), list.w, list.row_h, &look);
  }
  kit_list_end(&list);
  draw_card(count);
}

/* ---------------- the options of a console ---------------- */

enum { OPT_CONNECT = 1, OPT_VIA, OPT_ADDRESS, OPT_NAME, OPT_AGAIN, OPT_FORGET };

static void connect_via(const ps5_console *c) {
  static const ps5_route k_routes[] = {PS5_ROUTE_AUTO, PS5_ROUTE_HOME, PS5_ROUTE_DIRECT, PS5_ROUTE_PSN};
  const kit_choice choices[] = {
    {ps5_route_text(PS5_ROUTE_AUTO), tr("The quickest that works"), true},
    {ps5_route_text(PS5_ROUTE_HOME), c->here ? tr("It is found there") : c->saved ? tr("At its typed address") : tr("It is not on this network"), false},
    {ps5_route_text(PS5_ROUTE_DIRECT), c->internet[0] ? tr("Its Internet address is known") : tr("Its Internet address is not known yet"), false},
    {ps5_route_text(PS5_ROUTE_PSN), !c->ps5 ? tr("For a PS5 only") : ps5_psn_state() == PS5_PSN_IN ? tr("Signed in") : tr("Not signed in"), false},
  };
  uint8_t mac[PS5_MAC_LEN];
  memcpy(mac, c->mac, sizeof(mac));
  int chosen = kit_pick(tr("Connect through"), c->name, choices, 4, 0);
  if (chosen >= 0)
    ps5_play(mac, k_routes[chosen]);
}

static void type_address(const ps5_console *c) {
  char typed[256] = "";
  uint8_t mac[PS5_MAC_LEN];
  memcpy(mac, c->mac, sizeof(mac));
  if (ime_dialog_string(typed, tr("Internet address of your box at home"), c->internet) != 0)
    return;
  if (ps5_set_internet(mac, typed))
    kit_toast("%s", typed[0] ? tr("Address changed") : tr("Address forgotten"));
  else
    kit_error(tr("This is not an address"), "%s", tr("Type four numbers separated by dots, or a name with a dot."));
}

static void type_name(const ps5_console *c) {
  char typed[256] = "";
  uint8_t mac[PS5_MAC_LEN];
  memcpy(mac, c->mac, sizeof(mac));
  if (ime_dialog_string(typed, tr("Name of this console (empty: its own)"), c->name) == 0)
    ps5_rename(mac, typed);
}

static void forget(const ps5_console *c) {
  char title[160];
  uint8_t mac[PS5_MAC_LEN];
  memcpy(mac, c->mac, sizeof(mac));
  snprintf(title, sizeof(title), tr("Forget %s?"), c->name);
  if (!kit_ask(title, tr("Its pairing, its name and its address are removed from this Vita. Your sessions stay in the list."),
               tr("Forget"), true))
    return;
  if (ps5_forget(mac))
    kit_toast("%s", tr("Console forgotten"));
  else
    kit_toast("%s", tr("It is in use: try again in a moment"));
}

static void options(const ps5_console *now) {
  ps5_console c = *now;   /* the list may move under the sheet */
  sheet_row rows[8];
  int n = 0;
  memset(rows, 0, sizeof(rows));
  rows[n++] = (sheet_row){.id = OPT_CONNECT, .label = tr("Connect")};
  rows[n++] = (sheet_row){.id = OPT_VIA, .kind = SHEET_VALUE, .label = tr("Connect through")};
  snprintf(rows[n - 1].value, sizeof(rows[0].value), "%s", tr("Automatic"));
  rows[n] = (sheet_row){.id = OPT_ADDRESS, .kind = SHEET_VALUE, .label = tr("Direct link")};
  snprintf(rows[n++].value, sizeof(rows[0].value), "%.40s", c.internet[0] ? c.internet : tr("Not known"));
  rows[n++] = (sheet_row){.id = OPT_NAME, .label = tr("Rename")};
  rows[n++] = (sheet_row){.id = OPT_AGAIN, .label = tr("Pair it again")};
  rows[n++] = (sheet_row){.kind = SHEET_GAP};
  rows[n++] = (sheet_row){.id = OPT_FORGET, .kind = SHEET_DANGER, .label = tr("Forget this console")};
  switch (kit_sheet(c.name, ps5_state_text(&c), rows, n, 0, false)) {
    case OPT_CONNECT: ps5_play(c.mac, PS5_ROUTE_AUTO); break;
    case OPT_VIA: connect_via(&c); break;
    case OPT_ADDRESS: type_address(&c); break;
    case OPT_NAME: type_name(&c); break;
    case OPT_AGAIN: ps5_add(&c); break;
    case OPT_FORGET: forget(&c); break;
    default: break;
  }
}

/* ---------------- what the user does ---------------- */

static void account(void) {
  if (ps5_psn_state() != PS5_PSN_IN) {
    ps5_sign_in();
    return;
  }
  const sheet_row rows[] = {
    {.id = 1, .label = tr("Look for its consoles again")},
    {.kind = SHEET_GAP},
    {.id = 2, .kind = SHEET_DANGER, .label = tr("Sign out")},
  };
  int chosen = kit_sheet(tr("PlayStation account"), tr("Signed in"), rows, 3, 0, false);
  if (chosen == 1) {
    kit_toast("%s", ps5_psn_refresh() ? tr("PlayStation is asked for your consoles") : tr("PlayStation did not answer"));
  } else if (chosen == 2 && kit_ask(tr("Sign out of PlayStation?"), tr("To play away from home through PlayStation, you will have to sign in again."), tr("Sign out"), true)) {
    ps5_psn_sign_out();
    kit_toast("%s", tr("Signed out"));
  }
}

static bool act(const kit_input *in, bool first) {
  const ps5_console *all;
  int count = count_now();
  ps5_list(&all);
  kit_list_move(&list, in->pressed);
  if (shell_touch(in, first, list.count, &list.at) || kit_confirm(in)) {
    if (list.at < count) {
      uint8_t mac[PS5_MAC_LEN];
      memcpy(mac, all[list.at].mac, sizeof(mac));
      ps5_play(mac, PS5_ROUTE_AUTO);
    } else if (list.at == count + ROW_ADD) {
      if (ps5_add(NULL)) {
        int which = ps5_pair_which();
        if (which >= 0)
          list.at = which;
      }
    } else {
      account();
    }
  } else if ((in->pressed & SCE_CTRL_TRIANGLE) && list.at < count) {
    ui_sound(SOUND_OPEN);
    options(&all[list.at]);
  }
  count_now();
  keep_selected();
  return kit_cancel(in) || (in->pressed & SCE_CTRL_LEFT);
}

static int hints(theme_hint_item *out) {
  int n = 0;
  const ps5_console *all;
  int count = ps5_list(&all);
  out[n++] = (theme_hint_item){theme_confirm_glyph(), list.at < count ? tr("Connect") : tr("Open")};
  if (list.at < count)
    out[n++] = (theme_hint_item){GLYPH_TRIANGLE, tr("Options")};
  out[n++] = (theme_hint_item){theme_cancel_glyph(), tr("Menu")};
  return n;
}

const section section_ps5 = {"ps5", enter, tick, draw, act, hints};
