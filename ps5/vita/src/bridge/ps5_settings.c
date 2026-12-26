// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
/*
 * The PS5 engine's settings as plain numbers, its layouts, and the PlayStation account
 * (api/ps5_engine.h). What a change also does is what VitaPlay's Settings did
 * (ui_settings.c, ui_profile_account.c, ui_profile_login.c).
 */
#include "ps5_bridge.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "config.h"
#include "host_input.h"
#include "latency_policy.h"
#include "log_server.h"
#include "psn_account_id.h"
#include "psn_auth.h"
#include "psn_background_refresh.h"
#include "psn_remote.h"
#include "stream_profile.h"
#include "test_options.h"
#include "ui/ui_console_cards.h"
#include "ui/ui_controller_model.h"
#include "ui/ui_controller_rules.h"
#include "vita_clocks.h"

static void save(void) {
  config_serialize_async(&context.config);
}

/* ============================================================================
 * Switches: a bool of the config, and whether a running game must be told
 * ============================================================================ */

typedef struct {
  bool *value;
  bool live; /* host_apply_live_tests() */
} Switch;

static Switch switch_of(ps5_setting s) {
  VitaChiakiConfig *c = &context.config;
  switch (s) {
    case PS5_SET_FILL_SCREEN: return (Switch){&c->stretch_video, false};
    case PS5_SET_AT_LAUNCH: return (Switch){&c->connect_at_launch, false};
    case PS5_SET_REMINDER: return (Switch){&c->show_stream_exit_hint, false};
    case PS5_SET_MIC: return (Switch){&c->microphone, false};
    case PS5_SET_MIC_BUTTON: return (Switch){&c->show_mic_button, false};
    case PS5_SET_STEADY_MOTION: return (Switch){&c->motion_deadband, false};
    case PS5_SET_INTERNET: return (Switch){&c->psn_remoteplay_enabled, false};
    case PS5_SET_FIND: return (Switch){&c->auto_discovery, false};
    case PS5_SET_MOTION_DURING_LOSS: return (Switch){&c->submit_on_missing_ref, false};
    case PS5_SET_RELAUNCH: return (Switch){&c->auto_relaunch, false};
    case PS5_SET_LOG: return (Switch){&c->logging.enabled, false};
    case PS5_SET_LATE_WAIT: return (Switch){&c->late_packet_wait, true};
    case PS5_SET_LATE_DRAW: return (Switch){&c->smooth_late_draw, false};
    case PS5_SET_SKIP_REPEATS: return (Switch){&c->skip_repeats, false};
    case PS5_SET_DECODER_CATCHUP: return (Switch){&c->decoder_catchup, false};
    case PS5_SET_PLAIN_PICTURE: return (Switch){&c->plain_picture, false};
    case PS5_SET_DRAW_MARGIN: return (Switch){&c->short_draw_margin, false};
    case PS5_SET_FAST_DISPLAY: return (Switch){&c->fast_display, true};
    case PS5_SET_LIGHT_RECEIVE: return (Switch){&c->light_receive, false};
    case PS5_SET_DAMAGE_REPORTS: return (Switch){&c->extend_damage_reports, true};
    case PS5_SET_FAST_CONNECT: return (Switch){&c->fast_connect, true};
    case PS5_SET_RESEND_INPUTS: return (Switch){&c->resend_inputs, true};
    case PS5_SET_CONSOLE_KEYBOARD: return (Switch){&c->console_keyboard, false};
    case PS5_SET_LONG_QUEUE: return (Switch){&c->long_decode_queue, false};
    case PS5_SET_SPACED_CALLS: return (Switch){&c->spaced_decoder_calls, false};
    case PS5_SET_TWO_STEP: return (Switch){&c->two_step_decoder, false};
    case PS5_SET_HEARTBEAT: return (Switch){&c->heartbeat_reply, true};
    case PS5_SET_SMOOTH_CATCHUP: return (Switch){&c->smooth_catchup, false};
    case PS5_SET_FASTER_INPUT: return (Switch){&c->faster_input, true};
    case PS5_SET_CLAMP_RESTART: return (Switch){&c->clamp_soft_restart_bitrate, false};
    case PS5_SET_FRAME_RECORDS: return (Switch){&c->frame_records, false};
    default: return (Switch){NULL, false};
  }
}

/* ============================================================================
 * Choices
 * ============================================================================ */

static const ChiakiVideoResolutionPreset QUALITIES[] = {
    CHIAKI_VIDEO_RESOLUTION_PRESET_360p, CHIAKI_VIDEO_RESOLUTION_PRESET_540p, CHIAKI_VIDEO_RESOLUTION_PRESET_720p,
    CHIAKI_VIDEO_RESOLUTION_PRESET_1080p};
static const int RELAUNCH_PCTS[] = {50, 60, 70};
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static int quality_now(void) {
  for (int i = 0; i < COUNT(QUALITIES); i++)
    if (QUALITIES[i] == context.config.resolution)
      return i;
  return 1; /* an unknown one is streamed at 540p */
}

static int relaunch_now(void) {
  for (int i = 0; i < COUNT(RELAUNCH_PCTS); i++)
    if (RELAUNCH_PCTS[i] == context.config.auto_relaunch_pct)
      return i;
  return 0;
}

int ps5_values(ps5_setting s) {
  switch (s) {
    case PS5_SET_PROFILE: return STREAM_PROFILE_COUNT;
    case PS5_SET_QUALITY: return COUNT(QUALITIES);
    case PS5_SET_BITRATE: return VITA_LATENCY_MODE_COUNT;
    case PS5_SET_BITRATE_AWAY: return VITA_AWAY_BITRATE_COUNT + 1;
    case PS5_SET_DISPLAY: return VITA_DISPLAY_MODE_COUNT;
    case PS5_SET_LAYOUT: return CTRL_PRESET_COUNT;
    case PS5_SET_LOSS_REPORTS: return 3;
    case PS5_SET_RELAUNCH_PCT: return COUNT(RELAUNCH_PCTS);
    case PS5_SET_AUTO_TEST: return AUTO_TEST_OPTION_COUNT;
    case PS5_SET_SPEED: return VITA_SPEED_COUNT;
    default: return 2;
  }
}

int ps5_get(ps5_setting s) {
  const VitaChiakiConfig *c = &context.config;
  const Switch sw = switch_of(s);
  if (sw.value)
    return *sw.value ? 1 : 0;
  switch (s) {
    case PS5_SET_PROFILE: {
      const StreamProfileValues now = config_profile_values(c);
      return (int)stream_profile_of(&now);
    }
    case PS5_SET_QUALITY: return quality_now();
    case PS5_SET_FPS: return ps5_fps_locked() || c->fps == CHIAKI_VIDEO_FPS_PRESET_30 ? 0 : 1;
    case PS5_SET_BITRATE: return (int)c->latency_mode;
    case PS5_SET_BITRATE_AWAY: return c->away_bitrate + 1; /* VITA_AWAY_BITRATE_AUTO is -1 */
    case PS5_SET_DISPLAY: return c->display_mode;
    case PS5_SET_LAYOUT: return ui_controller_model_preset();
    case PS5_SET_ACCOUNT_SOURCE: return c->psn_account_id_source == PSN_ACCOUNT_ID_SOURCE_MANUAL ? 1 : 0;
    case PS5_SET_LOSS_REPORTS: return c->loss_reports;
    case PS5_SET_RELAUNCH_PCT: return relaunch_now();
    case PS5_SET_AUTO_TEST: return c->auto_test;
    case PS5_SET_SPEED: return c->speed;
    default: return 0;
  }
}

/* One of the five settings a profile holds was changed by hand: these values become Custom's. */
static void keep_custom(void) {
  const StreamProfileValues now = config_profile_values(&context.config);
  if (stream_profile_of(&now) == STREAM_PROFILE_CUSTOM) {
    context.config.custom_profile = now;
    context.config.custom_profile_set = true;
  }
}

static void set_profile(StreamProfile profile) {
  if (profile == STREAM_PROFILE_CUSTOM) {
    if (context.config.custom_profile_set)
      config_apply_profile_values(&context.config, &context.config.custom_profile);
    return;
  }
  const StreamProfileValues values = stream_profile_values(profile);
  config_apply_profile_values(&context.config, &values);
}

void ps5_set(ps5_setting s, int value) {
  VitaChiakiConfig *c = &context.config;
  if (value < 0 || value >= ps5_values(s))
    return;
  const Switch sw = switch_of(s);
  if (sw.value) {
    *sw.value = value != 0;
    if (sw.live)
      host_apply_live_tests();
    if (s == PS5_SET_FIND && !value && context.discovery_enabled) {
      ps5_rest();  /* the search stops at once... */
      ps5_wake();  /* ... and does not start again: the setting is off */
    } else if (s == PS5_SET_FIND) {
      ps5_rest();
      ps5_wake();
    } else if (s == PS5_SET_LOG) {
      vita_log_update_enabled(value != 0);
      context.log.level_mask = vita_logging_profile_mask(value ? VITA_LOG_PROFILE_FULL : VITA_LOG_PROFILE_ERRORS);
    }
    save();
    return;
  }
  switch (s) {
    case PS5_SET_PROFILE: set_profile((StreamProfile)value); break;
    case PS5_SET_QUALITY: c->resolution = QUALITIES[value]; keep_custom(); break;
    case PS5_SET_FPS: c->fps = value ? CHIAKI_VIDEO_FPS_PRESET_60 : CHIAKI_VIDEO_FPS_PRESET_30; keep_custom(); break;
    case PS5_SET_BITRATE: c->latency_mode = (VitaChiakiLatencyMode)value; keep_custom(); break;
    case PS5_SET_BITRATE_AWAY: c->away_bitrate = value - 1; keep_custom(); break;
    case PS5_SET_DISPLAY: c->display_mode = value; keep_custom(); break;
    case PS5_SET_LAYOUT: ui_controller_model_select_preset(value); break;
    case PS5_SET_ACCOUNT_SOURCE:
      c->psn_account_id_source = value ? PSN_ACCOUNT_ID_SOURCE_MANUAL : PSN_ACCOUNT_ID_SOURCE_VITA;
      break;
    case PS5_SET_LOSS_REPORTS: c->loss_reports = value; host_apply_live_tests(); break;
    case PS5_SET_RELAUNCH_PCT: c->auto_relaunch_pct = RELAUNCH_PCTS[value]; break;
    case PS5_SET_AUTO_TEST: c->auto_test = value; break;
    /* Applied by the next game (ps5_connect()): the menus keep the app's own speeds. */
    case PS5_SET_SPEED: c->speed = value; break;
    default: return;
  }
  save();
}

bool ps5_fps_locked(void) {
  return host_resolution_forces_30fps(context.config.resolution);
}

int ps5_bitrate_steps(void) {
  return VITA_LATENCY_MODE_COUNT;
}

int ps5_bitrate_kbps(int step) {
  return (int)latency_policy_kbps((VitaChiakiLatencyMode)step);
}

int ps5_bitrate_auto_kbps(void) {
  return (int)latency_policy_away_kbps(context.config.latency_mode, VITA_AWAY_BITRATE_AUTO);
}

/* ============================================================================
 * What is on trial
 * ============================================================================ */

ps5_setting ps5_test_option(int option) {
  switch (option) {
    case AUTO_TEST_LATE_DRAW: return PS5_SET_LATE_DRAW;
    case AUTO_TEST_CATCHUP: return PS5_SET_DECODER_CATCHUP;
    case AUTO_TEST_SKIP_REPEATS: return PS5_SET_SKIP_REPEATS;
    case AUTO_TEST_LATE_WAIT: return PS5_SET_LATE_WAIT;
    case AUTO_TEST_PLAIN_PICTURE: return PS5_SET_PLAIN_PICTURE;
    case AUTO_TEST_DAMAGE_REPORTS: return PS5_SET_DAMAGE_REPORTS;
    case AUTO_TEST_LOSS_REPORTS: return PS5_SET_LOSS_REPORTS;
    case AUTO_TEST_FAST_DISPLAY: return PS5_SET_FAST_DISPLAY;
    case AUTO_TEST_DRAW_MARGIN: return PS5_SET_DRAW_MARGIN;
    default: return PS5_SET_COUNT;
  }
}

int ps5_tests_changed(void) {
  return test_options_changed(NULL, 0);
}

void ps5_tests_usual(void) {
  test_options_reset();
}

void ps5_test_keep(int option, bool on) {
  auto_test_option_set(option, on);
  save();
}

/* ============================================================================
 * The layouts
 * ============================================================================ */

static const VitakiCtrlIn BUTTONS[] = {
    [PS5_KEY_L] = VITAKI_CTRL_IN_L1,
    [PS5_KEY_R] = VITAKI_CTRL_IN_R1,
    [PS5_KEY_SELECT_START] = VITAKI_CTRL_IN_SELECT_START,
    [PS5_KEY_LEFT_SQUARE] = VITAKI_CTRL_IN_LEFT_SQUARE,
    [PS5_KEY_RIGHT_CIRCLE] = VITAKI_CTRL_IN_RIGHT_CIRCLE,
};

static const VitakiCtrlOut OUTS[PS5_OUTS] = {
    [PS5_OUT_NOTHING] = VITAKI_CTRL_OUT_NONE, [PS5_OUT_OPTIONS] = VITAKI_CTRL_OUT_OPTIONS,
    [PS5_OUT_SHARE] = VITAKI_CTRL_OUT_SHARE,  [PS5_OUT_TOUCHPAD] = VITAKI_CTRL_OUT_TOUCHPAD,
    [PS5_OUT_L1] = VITAKI_CTRL_OUT_L1,        [PS5_OUT_L2] = VITAKI_CTRL_OUT_L2,
    [PS5_OUT_L3] = VITAKI_CTRL_OUT_L3,        [PS5_OUT_R1] = VITAKI_CTRL_OUT_R1,
    [PS5_OUT_R2] = VITAKI_CTRL_OUT_R2,        [PS5_OUT_R3] = VITAKI_CTRL_OUT_R3,
    [PS5_OUT_PS] = VITAKI_CTRL_OUT_PS,
};

/* Six squares by three on each surface. The rear is cut in quarters, its middle row shared: the
 * upper quarters have the two upper rows, as a finger rests higher than it thinks. The front keeps
 * its middle (the two middle columns) apart, and its corners take the rest in halves. */
static int zones_of(ps5_key key, UiCtrlSide *side, int out[UI_CTRL_ZONES]) {
  int n = 0;
  const bool rear = key >= PS5_KEY_REAR_TOP_LEFT && key <= PS5_KEY_REAR_BOTTOM_RIGHT;
  *side = rear ? UI_CTRL_SIDE_REAR : UI_CTRL_SIDE_FRONT;
  for (int row = 0; row < 3; row++) {
    for (int col = 0; col < 6; col++) {
      const bool top = row < 2;
      ps5_key at;
      if (rear)
        at = top ? (col < 3 ? PS5_KEY_REAR_TOP_LEFT : PS5_KEY_REAR_TOP_RIGHT)
                 : (col < 3 ? PS5_KEY_REAR_BOTTOM_LEFT : PS5_KEY_REAR_BOTTOM_RIGHT);
      else if (col == 2 || col == 3)
        at = PS5_KEY_FRONT_MIDDLE;
      else
        at = top ? (col < 2 ? PS5_KEY_FRONT_TOP_LEFT : PS5_KEY_FRONT_TOP_RIGHT)
                 : (col < 2 ? PS5_KEY_FRONT_BOTTOM_LEFT : PS5_KEY_FRONT_BOTTOM_RIGHT);
      if (at == key)
        out[n++] = row * 6 + col;
    }
  }
  return n;
}

int ps5_layout_get(ps5_key key) {
  int out;
  if (key <= PS5_KEY_RIGHT_CIRCLE) {
    out = (int)ui_controller_model_output(BUTTONS[key]);
  } else {
    UiCtrlSide side;
    int zones[UI_CTRL_ZONES];
    const int n = zones_of(key, &side, zones);
    out = ui_controller_model_zones_output(side, zones, n);
    if (out == UI_CTRL_MIXED)
      return PS5_OUT_MIXED;
  }
  for (int i = 0; i < PS5_OUTS; i++)
    if ((int)OUTS[i] == out)
      return i;
  return PS5_OUT_MIXED; /* a button of the pad, set by hand in the file */
}

void ps5_layout_set(ps5_key key, ps5_out out) {
  if (out < 0 || out >= PS5_OUTS)
    return;
  if (key <= PS5_KEY_RIGHT_CIRCLE) {
    ui_controller_model_assign(&BUTTONS[key], 1, OUTS[out]);
    return;
  }
  UiCtrlSide side;
  int zones[UI_CTRL_ZONES];
  const int n = zones_of(key, &side, zones);
  ui_controller_model_assign_zones(side, zones, n, OUTS[out]);
}

/* ============================================================================
 * The PlayStation account
 * ============================================================================ */

static ps5_psn_result s_psn_result = PS5_PSN_NOTHING;

ps5_psn ps5_psn_state(void) {
  if (psn_auth_device_login_active())
    return psn_auth_login_exchanging() ? PS5_PSN_CHECKING : PS5_PSN_SIGNING;
  switch (psn_auth_state((uint64_t)time(NULL))) {
    case PSN_AUTH_STATE_TOKEN_VALID:
      return PS5_PSN_IN;
    case PSN_AUTH_STATE_TOKEN_REFRESHING:
      return PS5_PSN_CHECKING;
    default:
      return psn_background_refresh_running() ? PS5_PSN_CHECKING : PS5_PSN_OUT;
  }
}

static void phone_login(void) {
  if (!psn_auth_begin_device_login((uint64_t)time(NULL))) {
    LOGW("PSN login: could not start (%s)", psn_auth_last_error());
    s_psn_result = PS5_PSN_REFUSED;
  }
}

static void saved_login_tried(bool hosts_applied) {
  (void)hosts_applied;
  if (psn_auth_state((uint64_t)time(NULL)) == PSN_AUTH_STATE_TOKEN_VALID)
    s_psn_result = PS5_PSN_ACCEPTED;
  else
    phone_login();
}

bool ps5_psn_sign_in(void) {
  s_psn_result = PS5_PSN_WAIT;
  context.config.psn_remoteplay_enabled = true;
  save();
  if (!psn_background_refresh_begin(PSN_REFRESH_PROFILE, saved_login_tried))
    phone_login();
  return s_psn_result != PS5_PSN_REFUSED;
}

const char *ps5_psn_link(void) {
  const char *url = psn_auth_device_login_active() ? psn_auth_device_verification_url() : NULL;
  return url ? url : "";
}

static void login_done(bool signed_in) {
  if (!signed_in)
    LOGW("PSN login: the address was refused (%s)", psn_auth_last_error());
  s_psn_result = signed_in ? PS5_PSN_ACCEPTED : PS5_PSN_REFUSED;
}

bool ps5_psn_answer(const char *text) {
  if (!text[0] || !psn_auth_device_login_active() || psn_background_refresh_running())
    return false;
  s_psn_result = PS5_PSN_WAIT;
  if (psn_background_login_begin(text, login_done))
    return true;
  s_psn_result = PS5_PSN_NOTHING;
  return false;
}

ps5_psn_result ps5_psn_poll(void) {
  const ps5_psn_result now = s_psn_result;
  if (now != PS5_PSN_WAIT)
    s_psn_result = PS5_PSN_NOTHING;
  return now;
}

void ps5_psn_give_up(void) {
  if (psn_auth_device_login_active())
    psn_auth_cancel_device_login();
  s_psn_result = PS5_PSN_NOTHING;
}

void ps5_psn_sign_out(void) {
  psn_auth_clear_tokens();
  psn_remote_clear_cached_hosts();
  save();
  ui_cards_update_cache(true);
}

bool ps5_psn_refresh(void) {
  return psn_background_refresh_begin(PSN_REFRESH_PROFILE, NULL);
}

bool ps5_account_known(void) {
  return psn_account_id_b64_is_valid(config_psn_account_id_in_use(&context.config, NULL));
}

bool ps5_account_vita_known(void) {
  return psn_account_id_b64_is_valid(context.config.psn_account_id);
}

bool ps5_account_read(void) {
  if (!ui_reload_psn_account_id())
    return false;
  save();
  return true;
}

const char *ps5_account_typed(void) {
  const char *id = context.config.psn_account_id_manual;
  return psn_account_id_b64_is_valid(id) ? id : "";
}

ps5_id_check ps5_account_type(const char *text) {
  char id[PSN_ACCOUNT_ID_B64_BUF_SIZE];
  switch (psn_account_id_parse(text, id, sizeof(id))) {
    case PSN_ACCOUNT_ID_PARSE_OK:
      break;
    case PSN_ACCOUNT_ID_PARSE_ALL_ZERO:
      return PS5_ID_ZERO;
    default:
      return PS5_ID_BAD;
  }
  char *copy = strdup(id);
  if (!copy)
    return PS5_ID_BAD;
  free(context.config.psn_account_id_manual);
  context.config.psn_account_id_manual = copy;
  context.config.psn_account_id_source = PSN_ACCOUNT_ID_SOURCE_MANUAL;
  save();
  return PS5_ID_OK;
}

/* ============================================================================
 * The logs, sent to a phone
 * ============================================================================ */

ps5_logs_state ps5_logs_open(void) {
  switch (log_server_start()) {
    case LOG_SERVER_OPEN: return PS5_LOGS_OPEN;
    case LOG_SERVER_NO_WIFI: return PS5_LOGS_NO_WIFI;
    case LOG_SERVER_FAILED: return PS5_LOGS_FAILED;
    default: return PS5_LOGS_CLOSED;
  }
}

void ps5_logs_close(void) {
  log_server_stop();
}

const char *ps5_logs_url(void) {
  return log_server_url();
}

int ps5_logs_sent(void) {
  return log_server_sent();
}
