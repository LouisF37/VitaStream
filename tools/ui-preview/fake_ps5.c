/*
 * UI preview: the PS5's engine, imitated. PREVIEW_PS5=<n> consoles are paired (none
 * otherwise): one ready, one away, a PS4 that is not there. Its games are not played:
 * ps5_connect() says why it cannot (PREVIEW_PS5_WHY), what goes over a game is asked
 * for by the scenarios (preview_ps5 below).
 */
#include "preview.h"
#include "fake_ps5.h"

#include "quick_menu.h"   /* the engine's: the places of the menu */

#include <psp2/kernel/processmgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

preview_ps5_t preview_ps5 = {.psn = PS5_PSN_IN, .alert = PS5_ALERT_NONE};
static int value[PS5_SET_COUNT];
static ps5_out layouts[3][PS5_KEYS];
static ps5_shared shared;
static void (*overlay)(void);

static int count(void) {
  const char *n = getenv("PREVIEW_PS5");
  return n ? atoi(n) : 0;
}

bool ps5_start(void) { return true; }
ps5_import ps5_imported(void) { return getenv("PREVIEW_IMPORTED") ? PS5_IMPORT_VITAPLAY : PS5_IMPORT_NONE; }
bool preview_ps5_resting = false;
void ps5_rest(void) { preview_ps5_resting = true; }
void ps5_wake(void) {
  if (preview_stream_open())
    preview_record("unexpected: the PS5's engine wakes during a stream");
  preview_ps5_resting = false;
}
void ps5_stop(void) {}
void ps5_share(const ps5_shared *s) { shared = *s; }
int ps5_stats_now(void) { return shared.stats; }
void ps5_set_overlay(void (*draw)(void)) { overlay = draw; }
void ps5_set_text(ps5_text which, const char *text) {}
void preview_ps5_over_game(void) { if (overlay) overlay(); }

static const ps5_console k_consoles[3] = {
  {.mac = {2, 0, 0, 0, 0, 1}, .name = "PS5 du salon", .address = "192.168.1.40", .internet = "203.0.113.7",
   .internet_kind = PS5_ADDRESS_LEARNT, .state = PS5_READY, .ps5 = true, .here = true},
  {.mac = {2, 0, 0, 0, 0, 2}, .name = "PS5-Bureau", .internet = "203.0.113.9", .internet_kind = PS5_ADDRESS_TYPED,
   .state = PS5_AWAY, .ps5 = true},
  {.mac = {2, 0, 0, 0, 0, 3}, .name = "PS4 de la maison de campagne", .state = PS5_NOT_HERE},
};

int ps5_consoles(ps5_console *out, int max) {
  int n = count() < max ? count() : max;
  for (int i = 0; i < n && i < 3; i++) {
    out[i] = k_consoles[i];
    if (i == 0 && getenv("PREVIEW_PS5_STATE"))
      out[i].state = (ps5_state)atoi(getenv("PREVIEW_PS5_STATE")), out[i].wait_s = 9;
  }
  return n < 3 ? n : 3;
}
int ps5_last_console(void) { return count() ? 0 : -1; }
bool ps5_rename(const uint8_t mac[PS5_MAC_LEN], const char *name) { return true; }
bool ps5_set_internet(const uint8_t mac[PS5_MAC_LEN], const char *address) { return true; }
bool ps5_forget(const uint8_t mac[PS5_MAC_LEN]) { return true; }

static const ps5_found k_found[2] = {{"PS5-417", "192.168.1.40", true, true}, {"PS4-022", "192.168.1.44", false, false}};
int ps5_find(ps5_found *out, int max) {
  int n = getenv("PREVIEW_FIND_NONE") ? 0 : 2;
  for (int i = 0; i < n && i < max; i++) out[i] = k_found[i];
  return n;
}
bool ps5_finding(void) { return value[PS5_SET_FIND]; }
ps5_probe ps5_probe_start(const char *address) { return PS5_PROBE_LOOKING; }
ps5_probe ps5_probe_poll(ps5_found *out) { *out = k_found[0]; return PS5_PROBE_FOUND; }
void ps5_probe_stop(void) {}
bool ps5_pair_found(const char *address) { return true; }
bool ps5_pair_probed(void) { return true; }
bool ps5_pair_again(const uint8_t mac[PS5_MAC_LEN]) { return true; }
ps5_pair ps5_pair_start(uint32_t code) { return PS5_PAIR_RUNNING; }
ps5_pair ps5_pair_poll(void) { return preview_ps5.pair; }
void ps5_pair_cancel(void) {}
int ps5_pair_which(void) { return count() ? 0 : -1; }
void ps5_pair_end(void) {}

ps5_go ps5_connect(const uint8_t mac[PS5_MAC_LEN], ps5_route route) {
  if (preview_stream_open() || preview_ps5_resting)
    preview_record("unexpected: both engines at once");
  preview_record("ps5 connect %d way %d", mac[5], (int)route);
  return PS5_GO_FAILED;
}
void ps5_cancel(void) {}
ps5_phase ps5_tick(void) { return PS5_IDLE; }
void ps5_picture(void) {}
void ps5_progress_now(ps5_progress *out) { *out = preview_ps5.progress; }
void ps5_reconnecting(int *attempt, int *of, int *seconds) { *attempt = 3; *of = 8; *seconds = 14; }
bool ps5_take_failure(ps5_failure *out) {
  if (!preview_ps5.fails)
    return false;
  preview_ps5.fails = false;
  *out = preview_ps5.failure;
  return true;
}
ps5_end ps5_last_end(void) { return preview_ps5.end; }
ps5_code ps5_passcode_wanted(void) { return PS5_CODE_NO; }
void ps5_passcode_send(const char digits[4]) {}
void ps5_passcode_forget(void) {}

bool ps5_menu_now(ps5_menu *out) { *out = preview_ps5.menu; return out->open; }
bool ps5_menu_place(int item, int page, int *x, int *y, int *w, int *h) {
  if (qm_page_of(item) != page)
    return false;
  qm_item_rect(item, x, y, w, h);
  return true;
}
void ps5_figures_now(ps5_figures *out) { *out = preview_ps5.figures; }
ps5_alert ps5_alert_now(int *left_ms) { *left_ms = 3000; return preview_ps5.alert; }
void ps5_mic_now(ps5_mic_look *out) { *out = preview_ps5.mic; }
void ps5_measure_now(ps5_measure *out) { *out = preview_ps5.measure; }
void ps5_auto_test_now(ps5_auto_test *out) { *out = preview_ps5.test; }
bool ps5_take_test_result(ps5_test_result *out) {
  if (!preview_ps5.has_result)
    return false;
  preview_ps5.has_result = false;
  *out = preview_ps5.result;
  return true;
}
void ps5_test_keep(int option, bool on) {}
int ps5_stopped_with_tests(void) { return getenv("PREVIEW_PS5_STOPPED") ? 2 : 0; }
void ps5_tests_usual(void) {}
int ps5_tests_changed(void) { return 2; }

/* As the engine's own values are when it starts. */
__attribute__((constructor)) static void usual_values(void) {
  static const ps5_setting on[] = {PS5_SET_REMINDER, PS5_SET_MIC_BUTTON, PS5_SET_INTERNET, PS5_SET_FIND, PS5_SET_MOTION_DURING_LOSS,
    PS5_SET_RELAUNCH, PS5_SET_LOG, PS5_SET_LONG_QUEUE, PS5_SET_TWO_STEP, PS5_SET_HEARTBEAT, PS5_SET_SMOOTH_CATCHUP,
    PS5_SET_FASTER_INPUT, PS5_SET_CLAMP_RESTART, PS5_SET_FRAME_RECORDS, PS5_SET_LATE_DRAW, PS5_SET_MIC};
  for (int i = 0; i < (int)(sizeof(on) / sizeof(on[0])); i++)
    value[on[i]] = 1;
  value[PS5_SET_QUALITY] = 1;
  value[PS5_SET_FPS] = 1;
  value[PS5_SET_BITRATE] = 5;
  value[PS5_SET_DISPLAY] = 1;
  value[PS5_SET_LOSS_REPORTS] = 1;
  for (int l = 0; l < 3; l++) {
    static const ps5_out usual[PS5_KEYS] = {PS5_OUT_L1, PS5_OUT_R1, PS5_OUT_TOUCHPAD, PS5_OUT_NOTHING, PS5_OUT_NOTHING, PS5_OUT_L2,
      PS5_OUT_R2, PS5_OUT_L3, PS5_OUT_R3, PS5_OUT_NOTHING, PS5_OUT_NOTHING, PS5_OUT_NOTHING, PS5_OUT_PS, PS5_OUT_MIXED};
    memcpy(layouts[l], usual, sizeof(usual));
  }
}
int ps5_get(ps5_setting s) { return value[s]; }
void ps5_set(ps5_setting s, int v) { value[s] = v; }
static const int k_steps[] = {1500, 2500, 3500, 4500, 6000, 8000, 10000, 15000, 20000};
#define STEPS ((int)(sizeof(k_steps) / sizeof(k_steps[0])))
static const ps5_setting k_tests[] = {PS5_SET_LATE_WAIT, PS5_SET_LATE_DRAW, PS5_SET_SKIP_REPEATS, PS5_SET_FAST_DISPLAY};
int ps5_values(ps5_setting s) {
  switch (s) {
    case PS5_SET_PROFILE: case PS5_SET_QUALITY: return 4;
    case PS5_SET_BITRATE: return STEPS;
    case PS5_SET_BITRATE_AWAY: return STEPS + 1;
    case PS5_SET_DISPLAY: case PS5_SET_LAYOUT: case PS5_SET_LOSS_REPORTS: case PS5_SET_RELAUNCH_PCT: case PS5_SET_SPEED: return 3;
    case PS5_SET_AUTO_TEST: return 5;
    default: return 2;
  }
}
bool ps5_fps_locked(void) { return value[PS5_SET_QUALITY] == 3; }
int ps5_bitrate_steps(void) { return STEPS; }
int ps5_bitrate_kbps(int step) { return k_steps[step < 0 || step >= STEPS ? 0 : step]; }
int ps5_bitrate_auto_kbps(void) { return k_steps[value[PS5_SET_BITRATE]] * 3 / 4; }
ps5_setting ps5_test_option(int option) { return k_tests[option < 1 || option > 4 ? 0 : option - 1]; }
int ps5_layout_get(ps5_key key) { return layouts[value[PS5_SET_LAYOUT]][key]; }
void ps5_layout_set(ps5_key key, ps5_out out) { layouts[value[PS5_SET_LAYOUT]][key] = out; }

ps5_psn ps5_psn_state(void) { return preview_ps5.psn; }
bool ps5_psn_sign_in(void) { preview_ps5.psn = PS5_PSN_SIGNING; return true; }
const char *ps5_psn_link(void) {
  return "https://example.com/authorize?service_entity=urn:service-entity:psn&response_type=code&client_id=00000000-0000-0000-0000-"
         "000000000000&redirect_uri=https://remoteplay.example.com/remoteplay/redirect&scope=psn:clientapp&request_locale=en_US";
}
bool ps5_psn_answer(const char *text) { return false; }
ps5_psn_result ps5_psn_poll(void) { return PS5_PSN_WAIT; }
void ps5_psn_give_up(void) { preview_ps5.psn = PS5_PSN_OUT; }
void ps5_psn_sign_out(void) { preview_ps5.psn = PS5_PSN_OUT; }
bool ps5_psn_refresh(void) { return true; }
bool ps5_account_known(void) { return !getenv("PREVIEW_NO_ACCOUNT"); }
bool ps5_account_vita_known(void) { return ps5_account_known(); }
bool ps5_account_read(void) { return ps5_account_known(); }
const char *ps5_account_typed(void) { return ""; }
ps5_id_check ps5_account_type(const char *text) { return PS5_ID_BAD; }

int ps5_sessions(ps5_session *out, int max) {
  static const ps5_session k[] = {
    {20261115, 2050, 41, 27, 598, 2, 540, 60, 6, 8000, 7900, 0, false, "PS5 du salon"},
    {20261114, 2345, 58, 29, 587, 17, 540, 60, 41, 6000, 2300, 0, true, "PS5 du salon"},
    {20261112, 2220, 63, 31, 562, 64, 540, 60, 8, 8000, 2100, 1, false, "PS5 du salon"},
    {20261109, 1830, 12, 26, 300, 0, 720, 60, 5, 0, 0, 0, false, "PS5-Bureau"},
  };
  if (!count())
    return 0;
  int n = (int)(sizeof(k) / sizeof(k[0]));
  n = n < max ? n : max;
  memcpy(out, k, sizeof(k[0]) * n);
  return n;
}
uint32_t ps5_sessions_version(void) { return 1; }

ps5_logs_state ps5_logs_open(void) { return PS5_LOGS_OPEN; }
void ps5_logs_close(void) {}
const char *ps5_logs_url(void) { return "http://192.168.1.50:8080/k7f3qx"; }
int ps5_logs_sent(void) { return 0; }

void vitapower_lend_clocks(void) {}
void vitapower_take_back_clocks(void) {}
void vita_motion_resume(void) {}
