/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * Settings, tab PS5: the picture first, then pages for the buttons, the account and
 * the network, the losses, and what is on trial. The engine keeps the values
 * (ps5_get, ps5_set); this file says what they are for.
 */
#include "ps5_ui.h"
#include "guilib.h"
#include "ime.h"
#include "say.h"
#include "shell.h"
#include "sound.h"
#include "../i18n.h"

#include <psp2/ctrl.h>
#include <psp2/net/netctl.h>

#include <stdio.h>
#include <string.h>

/* ---------------- the rows ---------------- */

typedef enum { PAGE_TAB, PAGE_BUTTONS, PAGE_KEYS, PAGE_NETWORK, PAGE_LOSSES, PAGE_TESTS, PAGE_COUNT } page_kind;
typedef enum { ROW_SWITCH, ROW_LIST, ROW_OPEN, ROW_KEY, ROW_DO, ROW_SAY } row_kind;

/* What ROW_DO and ROW_SAY are about. */
enum { DO_ACCOUNT, DO_READ_ID, DO_TYPE_ID, DO_LOGS, DO_USUAL, SAY_WIFI, SAY_ADDRESS };

typedef struct {
  page_kind page;
  row_kind kind;
  int what;                    /* ps5_setting, page_kind, ps5_key, or one of the above */
  const char *label;
  const char *about;
} row;

static const row k_rows[] = {
  {PAGE_TAB, ROW_LIST, PS5_SET_PROFILE, N_("Profile"),
   N_("One choice for the five rows below. Change one of them, and the profile becomes yours.")},
  {PAGE_TAB, ROW_LIST, PS5_SET_QUALITY, N_("Resolution"),
   N_("The size of the picture asked of the console. 540p is the Vita's own screen, and the quickest to repair after a loss. It changes at the next game.")},
  {PAGE_TAB, ROW_LIST, PS5_SET_FPS, N_("Pictures a second"),
   N_("Fewer pictures ask less of the Wi-Fi, but the movement is less smooth. It changes at the next game.")},
  {PAGE_TAB, ROW_LIST, PS5_SET_BITRATE, N_("Bitrate at home"),
   N_("How much the console sends on your network. More is sharper, if the Wi-Fi can follow. It changes at the next game.")},
  {PAGE_TAB, ROW_LIST, PS5_SET_BITRATE_AWAY, N_("Bitrate away"),
   N_("Through the Internet. If the picture often freezes far from home, choose one step lower.")},
  {PAGE_TAB, ROW_LIST, PS5_SET_DISPLAY, N_("Display"),
   N_("How the pictures reach the screen. Also in the menu of the game, where it applies at once.")},
  {PAGE_TAB, ROW_SWITCH, PS5_SET_FILL_SCREEN, N_("Fill the screen"),
   N_("Stretches the picture to the edges of the screen.")},
  {PAGE_TAB, ROW_SWITCH, PS5_SET_AT_LAUNCH, N_("Connect at launch"),
   N_("VitaStream goes straight to the last PS5 you played on. Any button before that stays in the menus.")},
  {PAGE_TAB, ROW_SWITCH, PS5_SET_REMINDER, N_("Menu reminder"),
   N_("Shows how to open the menu of the game (L + R + Start) when a game starts.")},
  {PAGE_TAB, ROW_OPEN, PAGE_BUTTONS, N_("Buttons and microphone"), N_("What the Vita sends to the console: its buttons, its touch surfaces, its microphone.")},
  {PAGE_TAB, ROW_OPEN, PAGE_NETWORK, N_("Account and network"), N_("Your PlayStation account, the way to the console from afar, the search on your network.")},
  {PAGE_TAB, ROW_OPEN, PAGE_LOSSES, N_("When the Wi-Fi fails"), N_("What happens to the picture and to its bitrate when packets are lost.")},
  {PAGE_TAB, ROW_SWITCH, PS5_SET_LOG, N_("Log of the games"),
   N_("Writes what happens in each game on the memory card, to find out why something went wrong. Always on again at the next start of a test version.")},
  {PAGE_TAB, ROW_DO, DO_LOGS, N_("Logs on a phone"), N_("A code to scan with a phone on the same Wi-Fi: its browser lists the logs, one touch saves one.")},
  {PAGE_TAB, ROW_OPEN, PAGE_TESTS, N_("Test options"), N_("What is measured before it becomes the rule, or not. Change one at a time.")},

  {PAGE_BUTTONS, ROW_LIST, PS5_SET_LAYOUT, N_("Layout"), N_("Three layouts of your own; this is the one the game uses.")},
  {PAGE_BUTTONS, ROW_OPEN, PAGE_KEYS, N_("Buttons of this layout"), N_("What each button of the Vita and each part of its touch surfaces sends to the console.")},
  {PAGE_BUTTONS, ROW_SWITCH, PS5_SET_MIC, N_("Microphone"), N_("Sends the microphone of the Vita to the console. From the next game.")},
  {PAGE_BUTTONS, ROW_SWITCH, PS5_SET_MIC_BUTTON, N_("Microphone button"),
   N_("A small button at the bottom of the game turns the microphone off and on. Without it, a small icon at the top does.")},
  {PAGE_BUTTONS, ROW_SWITCH, PS5_SET_STEADY_MOTION, N_("Steady motion sensors"),
   N_("Ignores the smallest movements of the Vita. From the next game.")},

  {PAGE_KEYS, ROW_KEY, PS5_KEY_L, "L", N_("The shoulder button on the left.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_R, "R", N_("The shoulder button on the right.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_SELECT_START, "Select + Start", N_("Both together. Alone, Select is Create and Start is Options.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_LEFT_SQUARE, N_("Left + square"), N_("Both together.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_RIGHT_CIRCLE, N_("Right + circle"), N_("Both together.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_REAR_TOP_LEFT, N_("Rear, top left"), N_("A quarter of the pad at the back of the Vita.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_REAR_TOP_RIGHT, N_("Rear, top right"), N_("A quarter of the pad at the back of the Vita.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_REAR_BOTTOM_LEFT, N_("Rear, bottom left"), N_("A quarter of the pad at the back of the Vita.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_REAR_BOTTOM_RIGHT, N_("Rear, bottom right"), N_("A quarter of the pad at the back of the Vita.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_FRONT_TOP_LEFT, N_("Screen, top left"), N_("A corner of the screen. A part without a button is the touch pad of the console.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_FRONT_TOP_RIGHT, N_("Screen, top right"), N_("A corner of the screen. A part without a button is the touch pad of the console.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_FRONT_BOTTOM_LEFT, N_("Screen, bottom left"), N_("A corner of the screen. A part without a button is the touch pad of the console.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_FRONT_BOTTOM_RIGHT, N_("Screen, bottom right"), N_("A corner of the screen. A part without a button is the touch pad of the console.")},
  {PAGE_KEYS, ROW_KEY, PS5_KEY_FRONT_MIDDLE, N_("Screen, middle"), N_("The middle of the screen, from top to bottom.")},

  {PAGE_NETWORK, ROW_DO, DO_ACCOUNT, N_("PlayStation account"),
   N_("To play away from home. You sign in once, on your phone: your password never goes through the Vita.")},
  {PAGE_NETWORK, ROW_SWITCH, PS5_SET_INTERNET, N_("Play over the Internet"),
   N_("Reaches your PS5 through PlayStation when it is not on this network.")},
  {PAGE_NETWORK, ROW_SWITCH, PS5_SET_FIND, N_("Look for the consoles"),
   N_("Finds those of your network by itself. Off, a console is added by its address.")},
  {PAGE_NETWORK, ROW_LIST, PS5_SET_ACCOUNT_SOURCE, N_("Account number"),
   N_("Pairing needs it. The one of the Vita suits, unless your PS5 uses another account.")},
  {PAGE_NETWORK, ROW_DO, DO_TYPE_ID, N_("Type the number"),
   N_("12 signs that end with =, or a number of 19 figures. It is used at once.")},
  {PAGE_NETWORK, ROW_DO, DO_READ_ID, N_("Read it again"), N_("From the PlayStation account signed in on this Vita.")},
  {PAGE_NETWORK, ROW_SAY, SAY_WIFI, "Wi-Fi", N_("The signal the Vita receives. Under 50 %, the picture freezes more: come closer to the box.")},
  {PAGE_NETWORK, ROW_SAY, SAY_ADDRESS, N_("This Vita"), N_("Its address on the network.")},

  {PAGE_LOSSES, ROW_SWITCH, PS5_SET_MOTION_DURING_LOSS, N_("Go on after a loss"),
   N_("The picture keeps moving while packets are lost, damaged for a moment, instead of a stop.")},
  {PAGE_LOSSES, ROW_LIST, PS5_SET_LOSS_REPORTS, N_("Loss reports"),
   N_("What the PS5 is told of the lost packets. It lowers its bitrate at each report, and raises it slowly.")},
  {PAGE_LOSSES, ROW_SWITCH, PS5_SET_RELAUNCH, N_("Automatic relaunch"),
   N_("Reconnects when the PS5 has kept a low bitrate for a minute although the Wi-Fi is fine. Every 5 minutes at most.")},
  {PAGE_LOSSES, ROW_LIST, PS5_SET_RELAUNCH_PCT, N_("Relaunch under"),
   N_("The share of the bitrate at the start under which it reconnects.")},

  {PAGE_TESTS, ROW_LIST, PS5_SET_AUTO_TEST, N_("Automatic test"),
   N_("Tries one option while you play: 10 minutes without it, 10 with, 10 without. The menus then show what changed and ask which to keep.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_LATE_WAIT, N_("Wait for late packets"),
   N_("When a picture misses pieces, waits up to 16 ms for them. Fewer damaged pictures; the others do not wait.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_LATE_DRAW, N_("Late drawing"),
   N_("In Smooth, draws each picture just before the screen needs it: about 15 ms less. Needs the two-step decoder.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_SKIP_REPEATS, N_("Skip repeated pictures"),
   N_("In Smooth, a game at 30 pictures a second sends each one twice: shows it once. Less delay in those games, less even movement.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_DECODER_CATCHUP, N_("Decoder catch-up"),
   N_("When the decoder stays one picture behind after a burst, skips one to catch up: about 8 ms less.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_PLAIN_PICTURE, N_("Unsmoothed picture"),
   N_("The edges of the menus need a smoothing that the game does not. The same picture, for half the work.")},
  {PAGE_TESTS, ROW_LIST, PS5_SET_DRAW_MARGIN, N_("Drawing margin"),
   N_("The time Late drawing keeps to draw a picture. With 5 ms, turn on Unsmoothed picture.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_FAST_DISPLAY, N_("Faster display"),
   N_("Takes each picture as soon as the decoder has it, and sends the buttons as soon as they are read: 1 or 2 ms less.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_LIGHT_RECEIVE, N_("Light reception"),
   N_("The same work on each packet for far less of the processor. For the high bitrates. From the next game.")},
  {PAGE_TESTS, ROW_LIST, PS5_SET_SPEED, N_("Speed"),
   N_("Processor and graphics chip during the game. Lower is cooler and lasts longer. From the next game.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_DAMAGE_REPORTS, N_("Repeat damage reports"),
   N_("With Go on after a loss, tells the PS5 again after half a second that the picture is still damaged.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_FAST_CONNECT, N_("Faster connection"),
   N_("Starts as soon as the PS5 accepts: about 2 s less at home, half the time through PlayStation.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_RESEND_INPUTS, N_("Send the buttons again"),
   N_("Each press and release is sent four more times, numbered: a lost one no longer leaves a button held.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_CONSOLE_KEYBOARD, N_("Keyboard for the PS5"),
   N_("When the PS5 waits for a text, opens the keyboard of the Vita. From the next game.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_LONG_QUEUE, N_("Long queue"),
   N_("Up to one second of pictures may wait for the decoder after a freeze of the Wi-Fi. On by default.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_SPACED_CALLS, N_("Spaced decoder calls"),
   N_("Feeds the decoder 10 ms apart at least, unless three pictures wait. Off by default.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_TWO_STEP, N_("Two-step decoder"),
   N_("Takes each picture out as soon as it is ready. On by default; open VitaStream again after turning it off.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_HEARTBEAT, N_("Answer the heartbeats"),
   N_("At once, so that the PS5 measures the real delay of the network. On by default.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_SMOOTH_CATCHUP, N_("Smooth catch-up"),
   N_("In Smooth, drops the oldest picture when two have waited for a third of a second. On by default.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_FASTER_INPUT, N_("Faster buttons"),
   N_("Buttons and sticks are sent 4 ms apart at least, instead of 8. On by default.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_CLAMP_RESTART, N_("Lower bitrate after a loss"),
   N_("When the game starts again after a loss, with a lower bitrate at first. On by default.")},
  {PAGE_TESTS, ROW_SWITCH, PS5_SET_FRAME_RECORDS, N_("Log of every picture"),
   N_("One line for each in the log of the session. On by default; off measures what it costs.")},
  {PAGE_TESTS, ROW_DO, DO_USUAL, N_("Back to the usual values"), N_("All the options of this page, at once.")},
};
#define ROW_COUNT ((int)(sizeof(k_rows) / sizeof(k_rows[0])))

const char *ps5_setting_name(ps5_setting s) {
  for (int i = 0; i < ROW_COUNT; i++)
    if ((k_rows[i].kind == ROW_SWITCH || k_rows[i].kind == ROW_LIST) && k_rows[i].what == (int)s)
      return tr(k_rows[i].label);
  return "";
}

static const char *page_name(page_kind page) {
  switch (page) {
    case PAGE_BUTTONS: return tr("Buttons and microphone");
    case PAGE_KEYS: {
      static char title[96];
      snprintf(title, sizeof(title), tr("Layout %d"), ps5_get(PS5_SET_LAYOUT) + 1);
      return title;
    }
    case PAGE_NETWORK: return tr("Account and network");
    case PAGE_LOSSES: return tr("When the Wi-Fi fails");
    case PAGE_TESTS: return tr("Test options");
    default: return tr("Settings");
  }
}

/* The page this one was opened from. */
static page_kind page_before(page_kind page) {
  return page == PAGE_KEYS ? PAGE_BUTTONS : PAGE_TAB;
}

/* ---------------- the values ---------------- */

#define VALUES_MAX 12
typedef struct {
  int count;
  kit_choice choice[VALUES_MAX];
  char text[VALUES_MAX][64];
} values;

static void add(values *v, const char *label, const char *desc, bool recommended) {
  if (v->count < VALUES_MAX)
    v->choice[v->count++] = (kit_choice){label, desc, recommended};
}

static void add_rate(values *v, int kbps, const char *desc) {
  char *text = v->text[v->count < VALUES_MAX ? v->count : VALUES_MAX - 1];
  say_bitrate(kbps, text, sizeof(v->text[0]));
  add(v, text, desc, false);
}

/* The values of a choice, in the engine's order. */
static void values_of(ps5_setting s, values *v) {
  memset(v, 0, sizeof(*v));
  switch (s) {
    case PS5_SET_PROFILE:
      add(v, tr("Smooth"), tr("8 Mbps, every picture in its turn"), true);
      add(v, tr("Lowest latency"), tr("6 Mbps, the newest picture at once"), false);
      add(v, tr("Weak Wi-Fi"), tr("3.5 Mbps, fewer freezes"), false);
      add(v, tr("Yours"), tr("The rows below, as you set them"), false);
      break;
    case PS5_SET_QUALITY:
      add(v, "360p", tr("The least for the Wi-Fi"), false);
      add(v, "540p", tr("The Vita's own: the sharpest"), true);
      add(v, "720p", tr("Reduced by the Vita, slower"), false);
      add(v, "1080p", tr("30 pictures a second only"), false);
      break;
    case PS5_SET_FPS:
      add(v, "30", tr("Half the pictures"), false);
      add(v, "60", tr("As the console draws them"), true);
      break;
    case PS5_SET_BITRATE:
      for (int i = 0; i < ps5_values(s); i++)
        add_rate(v, ps5_bitrate_kbps(i), i == 0 ? tr("For a weak or busy Wi-Fi") : ps5_bitrate_kbps(i) >= 15000 ? tr("To try, beside the box") : NULL);
      break;
    case PS5_SET_BITRATE_AWAY: {
      char rate[32];
      say_bitrate(ps5_bitrate_auto_kbps(), rate, sizeof(rate));
      snprintf(v->text[0], sizeof(v->text[0]), tr("Automatic \xC2\xB7 %s"), rate);
      add(v, v->text[0], tr("Three quarters of the one at home"), true);
      for (int i = 1; i < ps5_values(s); i++)
        add_rate(v, ps5_bitrate_kbps(i - 1), NULL);
      break;
    }
    case PS5_SET_DISPLAY:
      add(v, tr("As VitaRPS5"), tr("The way of the original app"), false);
      add(v, tr("Smooth"), tr("Every picture, one at each refresh"), true);
      add(v, tr("Lowest latency"), tr("The newest picture at once"), false);
      break;
    case PS5_SET_LAYOUT:
      for (int i = 0; i < ps5_values(s); i++) {
        snprintf(v->text[i], sizeof(v->text[0]), tr("Layout %d"), i + 1);
        add(v, v->text[i], NULL, false);
      }
      break;
    case PS5_SET_ACCOUNT_SOURCE:
      add(v, tr("The Vita's"), ps5_account_vita_known() ? tr("Known") : tr("No account signed in on this Vita"), true);
      add(v, tr("Typed"), ps5_account_typed()[0] ? ps5_account_typed() : tr("None yet"), false);
      break;
    case PS5_SET_LOSS_REPORTS:
      add(v, tr("All"), tr("Every lost packet"), false);
      add(v, tr("Sustained"), tr("Only when 10 s lose over 5 %"), false);
      add(v, tr("None"), tr("Never: to measure only"), false);
      break;
    case PS5_SET_RELAUNCH_PCT:
      add(v, "50 %", NULL, false);
      add(v, "60 %", NULL, false);
      add(v, "70 %", NULL, false);
      break;
    case PS5_SET_AUTO_TEST:
      add(v, tr("None"), NULL, false);
      for (int i = 1; i < ps5_values(s); i++)
        add(v, ps5_setting_name(ps5_test_option(i)), NULL, false);
      break;
    case PS5_SET_DRAW_MARGIN:
      add(v, "7 ms", tr("As until now"), false);
      add(v, "5 ms", tr("Fresher, less time to draw"), false);
      break;
    case PS5_SET_SPEED:
      add(v, "444 / 222 MHz", tr("As until now"), true);
      add(v, "444 / 111 MHz", tr("Cooler, a brighter screen"), false);
      add(v, "333 / 111 MHz", tr("The Vita's own, the longest battery"), false);
      break;
    default: break;
  }
}

static const char *out_name(int out) {
  static const char *const k_names[PS5_OUTS] = {
    [PS5_OUT_NOTHING] = N_("Nothing"), [PS5_OUT_OPTIONS] = "Options", [PS5_OUT_SHARE] = "Create",
    [PS5_OUT_TOUCHPAD] = N_("Touch pad"), [PS5_OUT_L1] = "L1", [PS5_OUT_L2] = "L2", [PS5_OUT_L3] = "L3",
    [PS5_OUT_R1] = "R1", [PS5_OUT_R2] = "R2", [PS5_OUT_R3] = "R3", [PS5_OUT_PS] = N_("PS button")};
  return out < 0 || out >= PS5_OUTS ? tr("Several") : tr(k_names[out]);
}

/* What the network of the Vita says, read once a second. */
static void say_network(int what, char *out, size_t n) {
  SceNetCtlInfo info;
  if (what == SAY_ADDRESS) {
    bool up = sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_IP_ADDRESS, &info) >= 0 && info.ip_address[0];
    snprintf(out, n, "%s", up ? info.ip_address : tr("Not connected"));
  } else if (sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_RSSI_PERCENTAGE, &info) >= 0) {
    snprintf(out, n, "%d %%", (int)info.rssi_percentage);
  } else {
    snprintf(out, n, "%s", tr("Not known"));
  }
}

static const char *psn_word(void) {
  switch (ps5_psn_state()) {
    case PS5_PSN_IN: return tr("Signed in");
    case PS5_PSN_OUT: return tr("Not signed in");
    default: return tr("Checking...");
  }
}

static void value_text(const row *r, char *out, size_t n) {
  out[0] = 0;
  switch (r->kind) {
    case ROW_LIST: {
      static values v;   /* the menus' thread only */
      values_of((ps5_setting)r->what, &v);
      int now = ps5_get((ps5_setting)r->what);
      if (now >= 0 && now < v.count)
        snprintf(out, n, "%s", v.choice[now].label);
      break;
    }
    case ROW_KEY: snprintf(out, n, "%s", out_name(ps5_layout_get((ps5_key)r->what))); break;
    case ROW_SAY: say_network(r->what, out, n); break;
    case ROW_DO:
      if (r->what == DO_ACCOUNT)
        snprintf(out, n, "%s", psn_word());
      else if (r->what == DO_READ_ID)
        snprintf(out, n, "%s", ps5_account_vita_known() ? tr("Known") : tr("None"));
      break;
    case ROW_OPEN:
      if (r->what == PAGE_TESTS && ps5_tests_changed())
        snprintf(out, n, tr("%d changed"), ps5_tests_changed());
      break;
    default: break;
  }
}

/* Why a row cannot be changed now, NULL when it can. */
static const char *blocked(const row *r) {
  if (r->kind != ROW_SWITCH && r->kind != ROW_LIST)
    return NULL;
  switch (r->what) {
    case PS5_SET_FPS: return ps5_fps_locked() ? tr("30 only in 1080p: choose another resolution first.") : NULL;
    case PS5_SET_MIC_BUTTON: return ps5_get(PS5_SET_MIC) ? NULL : tr("Turn the microphone on first.");
    case PS5_SET_RELAUNCH_PCT: return ps5_get(PS5_SET_RELAUNCH) ? NULL : tr("Turn Automatic relaunch on first.");
    case PS5_SET_DRAW_MARGIN: return ps5_get(PS5_SET_LATE_DRAW) ? NULL : tr("Turn Late drawing on first.");
    case PS5_SET_DAMAGE_REPORTS: return ps5_get(PS5_SET_MOTION_DURING_LOSS) ? NULL : tr("Only with Go on after a loss.");
    default: return NULL;
  }
}

/* ---------------- the page shown ---------------- */

static page_kind page = PAGE_TAB;
static int page_at[PAGE_COUNT];
static int shown[ROW_COUNT];
static kit_list list = {.row_h = K_ROW_H, .step = K_ROW_STEP, .x = K_X, .y = K_TOP, .w = K_LIST_W, .h = K_CARD_H};

static void open_page(page_kind which) {
  page_at[page] = list.at;
  page = which;
  list.count = 0;
  for (int i = 0; i < ROW_COUNT; i++)
    if (k_rows[i].page == which)
      shown[list.count++] = i;
  list.at = page_at[which];
  list.placed = false;
}

void ps5_settings_enter(void) {
  open_page(page);
}

bool ps5_settings_in_page(void) {
  return page != PAGE_TAB;
}

static const row *selected(void) {
  return &k_rows[shown[list.at]];
}

static void draw_card(void) {
  const row *r = selected();
  const float x = K_CARD_X + 20, w = K_CARD_W - 40;
  char value[80];
  const char *desc = NULL;
  bool recommended = false;
  kit_panel(K_CARD_X, K_TOP, K_CARD_W, K_CARD_H, 14);
  theme_text_fit(x, K_TOP + 38, TH_TEXT, TS_LEAD, tr(r->label), (int)w);
  value_text(r, value, sizeof(value));
  if (r->kind == ROW_SWITCH) {
    snprintf(value, sizeof(value), "%s", ps5_get((ps5_setting)r->what) ? tr("On") : tr("Off"));
  } else if (r->kind == ROW_LIST) {
    static values v;
    values_of((ps5_setting)r->what, &v);
    int now = ps5_get((ps5_setting)r->what);
    if (now >= 0 && now < v.count) {
      desc = v.choice[now].desc;
      recommended = v.choice[now].recommended;
    }
  }
  float y = K_TOP + 44;
  if (value[0]) {
    y = K_TOP + 70;
    char cut[80];
    theme_ellipsize(TS_BODY, value, (int)w, cut, sizeof(cut));
    theme_text(x, y, TH_ACCENT, TS_BODY, cut);
    int value_w = theme_text_width(TS_BODY, cut), tag_w = theme_text_width(TS_SMALL, tr("Recommended")) + 18;
    if (recommended && value_w + 12 + tag_w <= w)
      kit_tag(x + value_w + 12, y - 6, tr("Recommended"), TH_OK);
    if (desc)
      y = kit_text(x, y + 30, TS_HINT, TH_TEXT2, desc, (int)w, 2, 23) - 23;
  }
  theme_rect(x, y + 20, w, 1, KC_LINE);
  y = kit_text(x, y + 50, TS_HINT, TH_TEXT2, tr(r->about), (int)w, 8, 23);
  const char *why = blocked(r);
  if (why)
    kit_text(x, y + 10, TS_HINT, TH_WARN, why, (int)w, 3, 23);
}

void ps5_settings_draw(bool on) {
  if (page != PAGE_TAB)
    kit_title(page_name(page));
  kit_list_begin(&list);
  for (int i = 0; i < list.count; i++) {
    if (!kit_list_seen(&list, i))
      continue;
    const row *r = &k_rows[shown[i]];
    char value[80];
    kit_row_look look = {.label = tr(r->label), .on = on && i == list.at, .disabled = blocked(r) != NULL};
    if (r->kind == ROW_SWITCH) {
      look.toggle = 1 + ps5_get((ps5_setting)r->what);
    } else {
      value_text(r, value, sizeof(value));
      look.value = value[0] ? value : NULL;
      look.chevron = r->kind != ROW_SAY && r->what != DO_USUAL;
    }
    kit_row(i, list.x, kit_list_y(&list, i), list.w, list.row_h, &look);
  }
  kit_list_end(&list);
  draw_card();
}

/* ---------------- what the user does ---------------- */

static void pick_key(const row *r) {
  kit_choice choices[PS5_OUTS];
  for (int i = 0; i < PS5_OUTS; i++)
    choices[i] = (kit_choice){out_name(i), NULL, false};
  int chosen = kit_pick(tr(r->label), page_name(PAGE_KEYS), choices, PS5_OUTS, ps5_layout_get((ps5_key)r->what));
  if (chosen >= 0)
    ps5_layout_set((ps5_key)r->what, (ps5_out)chosen);
}

static void type_id(void) {
  char typed[256] = "";
  if (ime_dialog_string(typed, tr("Number of your PlayStation account"), ps5_account_typed()) != 0 || !typed[0])
    return;
  switch (ps5_account_type(typed)) {
    case PS5_ID_OK: kit_toast("%s", tr("This number is used from now on")); break;
    case PS5_ID_ZERO: kit_error(tr("This number cannot be used"), "%s", tr("It is all zeros.")); break;
    default:
      kit_error(tr("This number cannot be used"), "%s", tr("It has 12 signs and ends with =, or it is a number of 19 figures."));
      break;
  }
}

static void run(const row *r) {
  switch (r->what) {
    case DO_ACCOUNT: ps5_show(NULL); break;   /* its row, in PS5 */
    case DO_TYPE_ID: type_id(); break;
    case DO_READ_ID:
      if (ps5_account_read())
        kit_toast("%s", tr("Read"));
      else
        kit_error(tr("No PlayStation account on this Vita"), "%s", tr("Sign in to it in the settings of the Vita, or type its number."));
      break;
    case DO_LOGS: report_ps5_logs(); break;
    case DO_USUAL:
      ps5_tests_usual();
      kit_toast("%s", tr("Back to the usual values"));
      break;
    default: break;
  }
}

static void choose(void) {
  const row *r = selected();
  if (blocked(r)) {
    kit_toast("%s", blocked(r));
    return;
  }
  switch (r->kind) {
    case ROW_SWITCH: ps5_set((ps5_setting)r->what, !ps5_get((ps5_setting)r->what)); break;
    case ROW_LIST: {
      static values v;
      values_of((ps5_setting)r->what, &v);
      int now = ps5_get((ps5_setting)r->what);
      int chosen = kit_pick(tr(r->label), r->what == PS5_SET_DISPLAY ? tr("Applies at once, even during a game") : NULL, v.choice,
                            v.count, now);
      if (chosen >= 0 && chosen != now)
        ps5_set((ps5_setting)r->what, chosen);
      break;
    }
    case ROW_OPEN: open_page((page_kind)r->what); break;
    case ROW_KEY: pick_key(r); break;
    case ROW_DO: run(r); break;
    default: break;
  }
}

bool ps5_settings_act(const kit_input *in, bool first) {
  kit_list_move(&list, in->pressed);
  if (shell_touch(in, first, list.count, &list.at) || kit_confirm(in))
    choose();
  if (!kit_cancel(in) && !(in->pressed & SCE_CTRL_LEFT))
    return false;
  if (page == PAGE_TAB)
    return true;
  ui_sound(SOUND_BACK);
  open_page(page_before(page));
  return false;
}

int ps5_settings_hints(theme_hint_item *out) {
  int n = 0;
  const row *r = selected();
  if (r->kind != ROW_SAY)
    out[n++] = (theme_hint_item){theme_confirm_glyph(), r->kind == ROW_SWITCH ? tr("Change") : r->kind == ROW_OPEN ? tr("Open") : tr("Choose")};
  if (page == PAGE_TAB)
    out[n++] = (theme_hint_item){GLYPH_LR, tr("Tab")};
  out[n++] = (theme_hint_item){theme_cancel_glyph(), page == PAGE_TAB ? tr("Menu") : tr("Back")};
  return n;
}

#ifdef UI_PREVIEW
/* The preview shows every row's card, then its values, to find the texts that do not fit. */
void preview_inject(unsigned buttons);

static void preview_look(void) {
  for (int i = 0; i < 2; i++) {
    kit_begin();
    ps5_settings_draw(true);
    kit_end();
  }
}

void ps5_settings_preview_walk(void) {
  for (int p = 0; p < PAGE_COUNT; p++) {
    open_page((page_kind)p);
    for (int r = 0; r < list.count; r++) {
      list.at = r;
      preview_look();
      const row *here = selected();
      if (here->kind == ROW_SWITCH) {
        ps5_set((ps5_setting)here->what, !ps5_get((ps5_setting)here->what));
        preview_look();
        ps5_set((ps5_setting)here->what, !ps5_get((ps5_setting)here->what));
      } else if (here->kind == ROW_LIST || here->kind == ROW_KEY) {
        for (int i = 0; i < 14; i++)
          preview_inject(SCE_CTRL_DOWN);
        preview_inject(SCE_CTRL_CIRCLE);
        choose();
        /* what was not read by a list is read here */
        for (int i = 0; i < 40; i++) {
          kit_input in;
          kit_begin();
          kit_end();
          kit_read(&in);
        }
      }
    }
  }
}
#endif
