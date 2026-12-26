/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * From a console to its picture: the way to it, shown step by step and cancelled
 * with O, the game itself, the reconnection after a loss, then how it ended.
 */
#include "ps5_ui.h"
#include "games.h"
#include "guilib.h"
#include "ime.h"
#include "moon.h"
#include "pcs.h"
#include "play.h"
#include "preview_hooks.h"
#include "say.h"
#include "settings.h"
#include "shell.h"
#include "sound.h"
#include "../check_host.h"
#include "../config.h"
#include "../i18n.h"
#include "../input/motion.h"
#include "../log.h"
#include "../power/vita.h"

#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/touch.h>

#include <stdio.h>
#include <string.h>

#define START_X 372

static struct {
  char name[PS5_NAME_LEN];
  uint8_t mac[PS5_MAC_LEN];
  bool ps5;
  float shown;            /* the bar, where it is */
  SceUInt64 since;
  bool cancelled;
} start;

/* ---------------- the screens ---------------- */

/* The tip of the wait: another one each time. */
static const char *tip(void) {
  static const char *const k_tips[] = {
    N_("L + R + Start opens the menu during the game: statistics, display, PS button."),
    N_("Three fingers on the screen open the menu of the game too."),
    N_("The four quarters of the rear pad are free: Settings, PS5, Buttons."),
    N_("In rest mode, the PS5 wakes up by itself when you connect."),
  };
  return tr(k_tips[(start.since / 1000000) % (sizeof(k_tips) / sizeof(k_tips[0]))]);
}

static void draw_start(void) {
  ps5_progress now;
  ps5_progress_now(&now);
  int seconds = (int)((sceKernelGetProcessTimeWide() - start.since) / 1000000);
  float part = now.stages ? 0.06f + 0.94f * now.stage / now.stages : 0.06f;
  if (now.step == PS5_STEP_WAKE)
    part += 0.10f * (seconds > 40 ? 40 : seconds) / 40.0f;
  if (part > start.shown)
    start.shown += (part - start.shown) * 0.12f;

  theme_topbar(NULL);
  guilib_draw_moon(moon_phase((unsigned)(start.shown * 1000), 1000), 188, 198, 1.0f, 1.0f);
  theme_text_fit(START_X, 176, TH_TEXT, TS_TITLE, start.name, K_RIGHT - START_X);
  char line[160];
  snprintf(line, sizeof(line), "%s \xC2\xB7 %s", start.ps5 ? "PS5" : "PS4", ps5_route_text(now.route));
  theme_text_fit(START_X, 204, TH_TEXT3, TS_HINT, line, K_RIGHT - START_X);

  const char *const labels[3] = {tr("Console found"), tr("Link open"), tr("First picture")};
  int step = now.step == PS5_STEP_PICTURE ? 2 : now.step == PS5_STEP_LINK ? 1 : 0;
  for (int i = 0; i < 3; i++) {
    float cy = 252 + i * 40;
    if (i < step)
      kit_icon(ICON_CHECK, START_X + 10, cy, ICON_SMALL, TH_OK);
    else if (i == step)
      theme_circle(START_X + 10, cy, 4.5f, TH_ACCENT);
    else
      theme_ring(START_X + 10, cy, 4.5f, 1.5f, TH_TEXT3);
    theme_text_fit(START_X + 34, cy + 6, i <= step ? TH_TEXT : TH_TEXT3, TS_BODY, labels[i], K_RIGHT - START_X - 34);
  }
  kit_bar(START_X, 386, 400, 4, start.shown);

  bool note = true;
  if (now.wait_s > 0)
    snprintf(line, sizeof(line), tr("The console is still busy: another try in %d s"), now.wait_s);
  else if (now.step == PS5_STEP_WAKE)
    snprintf(line, sizeof(line), tr("It was in rest mode: waking it up (%d s)"), seconds);
  else if (now.route == PS5_ROUTE_PSN && now.step != PS5_STEP_PICTURE)
    snprintf(line, sizeof(line), "%s", tr("Through PlayStation: it can take up to a minute"));
  else
    note = false;
  kit_text(START_X, 418, TS_SMALL, note ? TH_ACCENT : TH_TEXT3, note ? line : tip(), K_RIGHT - START_X, 2, 20);
  const theme_hint_item hint = {theme_cancel_glyph(), tr("Cancel")};
  kit_hints(&hint, 1, START_X);
}

static void draw_lost(void) {
  int attempt, of, seconds;
  char text[200];
  ps5_reconnecting(&attempt, &of, &seconds);
  theme_topbar(NULL);
  guilib_draw_moon(moon_phase((unsigned)(attempt < 1 ? 0 : attempt), (unsigned)(of + 1)), 188, 198, 1.0f, 1.0f);
  theme_text_fit(START_X, 236, TH_TEXT, TS_TITLE, tr("Connection lost"), K_RIGHT - START_X);
  snprintf(text, sizeof(text), tr("Reconnecting to %s. The game is still open."), start.name);
  kit_text(START_X, 268, TS_HINT, TH_TEXT2, text, K_RIGHT - START_X, 3, 22);
  kit_bar(START_X, 330, 400, 4, of ? (float)attempt / of : 0);
  snprintf(text, sizeof(text), tr("Try %d of %d \xC2\xB7 %d s"), attempt < 1 ? 1 : attempt, of, seconds);
  theme_text_fit(START_X, 360, TH_TEXT3, TS_SMALL, text, K_RIGHT - START_X);
  const theme_hint_item hint = {theme_cancel_glyph(), tr("Cancel")};
  kit_hints(&hint, 1, START_X);
}

/* The passcode of the PS5's profile, asked on the number pad; false: given up. */
static bool ask_passcode(ps5_code asked) {
  if (asked == PS5_CODE_WRONG)
    kit_toast("%s", tr("The PS5 did not accept this passcode"));
  for (;;) {
    char typed[256] = "", digits[4];
    if (ime_dialog_number(typed, tr("Passcode of your PS5 profile (4 digits)"), "") != 0)
      return false;
    int n = 0;
    for (const char *p = typed; *p; p++) {
      if (*p >= '0' && *p <= '9') {
        if (n < 4)
          digits[n] = *p;
        n++;
      }
    }
    memset(typed, 0, sizeof(typed));
    if (n == 4) {
      ps5_passcode_send(digits);
      memset(digits, 0, sizeof(digits));
      gui_touch_reset();
      return true;
    }
  }
}

/* ---------------- the game ---------------- */

/* The menus give way: what they hold in memory and the threads that use the Wi-Fi. */
static void leave_menus(void) {
  games_update_stop();
  stop_host_scan_thread();
  settings_probe_wait();   /* it uses the decoder too */
  games_covers_free();
  ui_sound_stop();
  gui_perf_page(NULL);
  theme_prewarm_rest((SceUInt64)-1);
  ps5_overlay_prepare();
}

static void back_to_menus(void) {
  vita_motion_resume();
  sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
  sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
  ps5_passcode_forget();
  guilib_free_moon();
  /* the statistics may have been changed over the game */
  if (config.stats_level != ps5_stats_now()) {
    config.stats_level = ps5_stats_now();
    config_save(config_path, &config);
  }
  pcs_look_again();
  gui_touch_reset();
  shell_stale();
}

/* Turns the engine until the player is back; true when a picture was shown. */
static bool run(void) {
  bool played = false, menus = true;
  for (;;) {
    ps5_phase phase = ps5_tick();
    if (phase == PS5_IDLE)
      return played;
    if (phase == PS5_PLAYING) {
      if (menus) {
        menus = false;
        played = true;
        guilib_free_moon();   /* now, not during the game */
        LOGI("ps5", "first picture after %u ms", (unsigned)((sceKernelGetProcessTimeWide() - start.since) / 1000));
      }
      ps5_picture();
      continue;
    }
    if (!menus) {
      menus = true;
      gui_touch_reset();
      read_buttons();
    }
    if (ps5_passcode_wanted() != PS5_CODE_NO && !start.cancelled && !ask_passcode(ps5_passcode_wanted())) {
      start.cancelled = true;
      ps5_cancel();
      continue;
    }
    kit_input in;
    kit_read(&in);
    if (kit_cancel(&in) && !start.cancelled) {
      start.cancelled = true;
      LOGI("ps5", "%s cancelled", phase == PS5_RECONNECTING ? "reconnection" : "connection");
      ps5_cancel();
    }
    kit_begin();
    if (phase == PS5_RECONNECTING)
      draw_lost();
    else
      draw_start();
    kit_end();
  }
}

/* ---------------- how it went ---------------- */

static const char *try_text(ps5_try t) {
  switch (t) {
    case PS5_TRY_NOT_HERE: return tr("not on this network");
    case PS5_TRY_NO_ADDRESS: return tr("no address yet");
    case PS5_TRY_NO_ANSWER: return tr("no answer");
    case PS5_TRY_ASLEEP: return tr("in rest mode, it did not wake up");
    case PS5_TRY_REFUSED: return tr("refused by the console");
    case PS5_TRY_BLOCKED: return tr("blocked by this Wi-Fi");
    case PS5_TRY_NOT_SIGNED_IN: return tr("not signed in");
    case PS5_TRY_PSN_WAIT: return tr("PlayStation asks to wait");
    case PS5_TRY_PSN_FAILED: return tr("PlayStation did not answer");
    case PS5_TRY_PSN_NOT_LISTED: return tr("not on this account");
    case PS5_TRY_PS5_ONLY: return tr("for a PS5 only");
    default: return tr("not tried");
  }
}

typedef struct {
  char title[160];
  const char *text;
  bool sign_in;
} advice;

/* The one thing that is worth saying, from how each way went. */
static advice explain(const ps5_failure *f) {
  const ps5_try direct = f->tries[PS5_ROUTE_DIRECT], psn = f->tries[PS5_ROUTE_PSN], home = f->tries[PS5_ROUTE_HOME];
  advice a = {.sign_in = false};
  if (direct == PS5_TRY_REFUSED || psn == PS5_TRY_REFUSED || home == PS5_TRY_REFUSED) {
    snprintf(a.title, sizeof(a.title), tr("%s refused the connection"), f->name);
    a.text = tr("Check that Remote Play is on in its settings. If it goes on, pair it again in its options.");
  } else if (psn == PS5_TRY_BLOCKED) {
    snprintf(a.title, sizeof(a.title), "%s", tr("This Wi-Fi blocks the way to your PS5"));
    a.text = tr("Try the hotspot of your phone. For good: open the ports of the PS5 on your box at home (Help, PS5 away from home).");
  } else if (psn == PS5_TRY_PSN_WAIT) {
    snprintf(a.title, sizeof(a.title), "%s", tr("PlayStation asks to wait"));
    a.text = tr("Too many tries in a short time. Try again a little later.");
  } else if (psn == PS5_TRY_NOT_SIGNED_IN) {
    snprintf(a.title, sizeof(a.title), tr("%s is not on this network"), f->name);
    a.text = tr("At home, check that it is on or in rest mode. To play away from home, sign in to PlayStation once.");
    a.sign_in = true;
  } else if (psn == PS5_TRY_NO_ANSWER || direct == PS5_TRY_ASLEEP || home == PS5_TRY_ASLEEP) {
    snprintf(a.title, sizeof(a.title), tr("%s did not answer"), f->name);
    a.text = tr("It must be on, or in rest mode with \"Stay connected to the Internet\". Someone at home can turn it on.");
  } else if (psn == PS5_TRY_PSN_FAILED) {
    snprintf(a.title, sizeof(a.title), "%s", tr("PlayStation did not answer"));
    a.text = tr("Check that this Wi-Fi reaches the Internet, then try again.");
  } else if (psn == PS5_TRY_PSN_NOT_LISTED && f->ps5) {
    snprintf(a.title, sizeof(a.title), tr("PlayStation does not list %s"), f->name);
    a.text = tr("Sign in with the account used on the console, and turn Remote Play on in its settings.");
  } else {
    snprintf(a.title, sizeof(a.title), tr("%s is not on this network"), f->name);
    a.text = f->ps5 ? tr("Check that it is on, or in rest mode, on the same network as the Vita.")
                    : tr("Away from home, a PS4 needs its ports open on the box, and its address in its options.");
  }
  return a;
}

typedef enum { ENOUGH, AGAIN } then;

static then say_failure(const ps5_failure *f) {
  char title[160], text[700];
  const char *buttons[3];
  int n = 0, sign_in = -1;
  buttons[n++] = tr("Close");
  title[0] = 0;
  switch (f->why) {
    case PS5_WHY_ROUTES: {
      advice a = explain(f);
      snprintf(title, sizeof(title), "%s", a.title);
      snprintf(text, sizeof(text), "%s\n%s \xC2\xB7 %s\n%s \xC2\xB7 %s\n%s \xC2\xB7 %s", a.text, ps5_route_text(PS5_ROUTE_HOME),
               try_text(f->tries[PS5_ROUTE_HOME]), ps5_route_text(PS5_ROUTE_DIRECT), try_text(f->tries[PS5_ROUTE_DIRECT]),
               ps5_route_text(PS5_ROUTE_PSN), try_text(f->tries[PS5_ROUTE_PSN]));
      if (a.sign_in) {
        sign_in = n;
        buttons[n++] = tr("Sign in");
      }
      break;
    }
    case PS5_WHY_BUSY:
      snprintf(title, sizeof(title), tr("%s is already used from afar"), f->name);
      snprintf(text, sizeof(text), "%s", tr("Another device plays on it, or it has not let the last session go: wait a minute, then try again."));
      break;
    case PS5_WHY_CRASHED:
      snprintf(title, sizeof(title), tr("Remote Play stopped on %s"), f->name);
      snprintf(text, sizeof(text), "%s", tr("It starts again by itself: wait a moment, then try again."));
      break;
    case PS5_WHY_NOT_BACK:
      snprintf(title, sizeof(title), "%s", tr("The connection did not come back"));
      snprintf(text, sizeof(text), tr("The game is still open on %s."), f->name);
      break;
    case PS5_WHY_WAKE:
      snprintf(title, sizeof(title), tr("%s could not be woken up"), f->name);
      snprintf(text, sizeof(text), "%s", tr("The signal could not be sent. Check the Wi-Fi of the Vita; if it goes on, pair the console again."));
      break;
    default:
      snprintf(title, sizeof(title), tr("%s could not be reached"), f->name);
      snprintf(text, sizeof(text), "%s", f->detail);
      break;
  }
  buttons[n++] = tr("Try again");
  LOGI("ps5", "could not connect: why %d, home %d, direct %d, PlayStation %d %s", (int)f->why, (int)f->tries[PS5_ROUTE_HOME],
       (int)f->tries[PS5_ROUTE_DIRECT], (int)f->tries[PS5_ROUTE_PSN], f->detail);
  int chosen = kit_message(MSG_WARNING, title, text, buttons, n, n - 1);
  if (chosen == n - 1)
    return AGAIN;
  if (chosen == sign_in && sign_in > 0)
    return ps5_sign_in() ? AGAIN : ENOUGH;
  return ENOUGH;
}

static void say_end(void) {
  ps5_session s;
  char length[32];
  if (ps5_sessions(&s, 1) != 1 || strcmp(s.console, start.name) != 0) {
    length[0] = 0;
  } else {
    say_length((unsigned)s.minutes * 60, length, sizeof(length));
  }
  switch (ps5_last_end()) {
    case PS5_END_SLEEP: kit_toast(tr("%s went to rest mode"), start.name); break;
    case PS5_END_CONSOLE: kit_toast(tr("%s ended the session"), start.name); break;
    case PS5_END_LOST: kit_toast(tr("The connection with %s was lost"), start.name); break;
    default:
      if (length[0] && s.delay_ms > 0)
        kit_toast("%s \xC2\xB7 %s \xC2\xB7 %d ms", start.name, length, s.delay_ms);
      break;
  }
}

static void tenths(int off, int on, char *out, size_t n) {
  char a[16], b[16];
  say_tenths(off, a, sizeof(a));
  say_tenths(on, b, sizeof(b));
  snprintf(out, n, "%s / %s", a, b);
}

/* The result of an automatic test (Settings, PS5, Test options). */
static void say_test(void) {
  ps5_test_result r;
  if (!ps5_take_test_result(&r))
    return;
  if (r.verdict == PS5_TEST_TOO_SHORT) {
    kit_toast("%s", tr("Automatic test: too short. Play 16 minutes at least."));
    return;
  }
  char text[600], shown[40], uneven[40], freezes[40];
  tenths(r.off.shown_x10, r.on.shown_x10, shown, sizeof(shown));
  tenths(r.off.uneven_x10, r.on.uneven_x10, uneven, sizeof(uneven));
  tenths(r.off.freezes_x10, r.on.freezes_x10, freezes, sizeof(freezes));
  const char *verdict = r.verdict == PS5_TEST_BETTER ? tr("Better with it: keep it.")
                        : r.verdict == PS5_TEST_WORSE ? tr("Better without it.")
                        : r.verdict == PS5_TEST_MIXED ? tr("With it, one thing gets better and another worse: your choice.")
                                                      : tr("No real difference in this game.");
  snprintf(text, sizeof(text), tr("Without it (%d min) / with it (%d min):\nDelay on the Vita: %d / %d ms\nPictures a second: %s\nUneven seconds in 10 min: %s\nFreezes in 10 min: %s\n%s"),
           r.off.minutes, r.on.minutes, r.off.delay_ms, r.on.delay_ms, shown, uneven, freezes, verdict);
  const char *const buttons[] = {tr("Off"), tr("On")};
  int chosen = kit_message(MSG_QUESTION, ps5_setting_name(ps5_test_option(r.option)), text, buttons, 2,
                           r.verdict == PS5_TEST_WORSE ? 0 : 1);
  if (chosen >= 0)
    ps5_test_keep(r.option, chosen == 1);
}

/* ---------------- all of it ---------------- */

/* The last session, or a try given up, still closes: a few seconds, and the connection
 * starts by itself. Any other answer ends the wait; so does the player. */
#define CLOSING_US       (25 * 1000000ULL)
#define CLOSING_AGAIN_US (300 * 1000ULL)

static ps5_go connect_once_closed(const uint8_t mac[PS5_MAC_LEN], ps5_route route) {
  const SceUInt64 since = sceKernelGetProcessTimeWide();
  SceUInt64 asked = since;
  ps5_go go = ps5_connect(mac, route);
  while (go == PS5_GO_CLOSING) {
    kit_input in;
    kit_read(&in);
    if (kit_cancel(&in))
      break;
    ps5_tick();   /* it is what closes it */
    SceUInt64 now = sceKernelGetProcessTimeWide();
    if (now - since > CLOSING_US) {
      kit_toast("%s", tr("The last session does not close: try again in a moment"));
      break;
    }
    if (now - asked > CLOSING_AGAIN_US) {
      asked = now;
      go = ps5_connect(mac, route);
    }
    kit_busy(tr("One moment: the last session is still closing"));
  }
  return go;
}

void ps5_play(const uint8_t mac[PS5_MAC_LEN], ps5_route route) {
  ps5_console all[PS5_MAX];
  int count = ps5_consoles(all, PS5_MAX), which = -1;
  for (int i = 0; i < count; i++)
    if (!memcmp(all[i].mac, mac, PS5_MAC_LEN))
      which = i;
  if (which < 0)
    return;
  /* one engine at a time: the paused stream of the PC ends, its game stays open */
  if (play_paused()) {
    if (!kit_ask(tr("A game of the PC is paused"), tr("Its stream ends, and it stays open on the PC: you will find it where you left it."),
                 tr("Go on"), false))
      return;
    play_leave();
  }
  memset(&start, 0, sizeof(start));
  snprintf(start.name, sizeof(start.name), "%s", all[which].name);
  memcpy(start.mac, mac, PS5_MAC_LEN);
  start.ps5 = all[which].ps5;
  settings_share_ps5();
  ps5_wake();
  PREVIEW_SCREEN("ps5_start");
  bool gone = false, played = false;
  vitapower_lend_clocks();   /* the engine sets its own as soon as it starts */
  for (;;) {
    ps5_go go = connect_once_closed(mac, route);
    if (go == PS5_GO_CLOSING)
      break;
    if (go == PS5_GO) {
      if (!gone) {
        gone = true;
        leave_menus();
      }
      start.since = sceKernelGetProcessTimeWide();
      start.shown = 0;
      start.cancelled = false;
      gui_touch_reset();
      LOGI("ps5", "connecting to a %s, way %d", start.ps5 ? "PS5" : "PS4", (int)route);
      played = run();
    }
    ps5_failure why;
    if (start.cancelled || !ps5_take_failure(&why) || say_failure(&why) == ENOUGH)
      break;
    route = PS5_ROUTE_AUTO;
  }
  vitapower_take_back_clocks();
  if (gone)
    back_to_menus();
  if (played) {
    LOGI("ps5", "back from the game, end %d", (int)ps5_last_end());
    say_end();
    say_test();
  }
}

#ifdef UI_PREVIEW
void ps5_preview_start(const char *name) {
  memset(&start, 0, sizeof(start));
  snprintf(start.name, sizeof(start.name), "%s", name);
  start.ps5 = true;
  start.shown = 0.55f;
  start.since = sceKernelGetProcessTimeWide() - 12 * 1000000ULL;
  kit_begin();
  draw_start();
  kit_end();
}

void ps5_preview_lost(const char *name) {
  snprintf(start.name, sizeof(start.name), "%s", name);
  kit_begin();
  draw_lost();
  kit_end();
}

void ps5_preview_failure(const ps5_failure *f) {
  say_failure(f);
}

void ps5_preview_result(void) {
  say_test();
}
#endif
