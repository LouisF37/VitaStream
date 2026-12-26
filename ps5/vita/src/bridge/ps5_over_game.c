// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
/*
 * What is shown over the game, as facts for the app to draw (api/ps5_engine.h): the
 * stream menu, the figures, the alerts, the microphone, the delay test. VitaPlay's
 * video_overlay.c without its drawing.
 */
#include "ps5_bridge.h"

#include <stdio.h>
#include <string.h>

#include <psp2/kernel/processmgr.h>

#include "auto_test_run.h"
#include "host.h"
#include "host_input.h"
#include "mic.h"
#include "mic_touch.h"
#include "press_measure.h"
#include "quick_menu.h"
#include "route_plan.h"
#include "stream_alert.h"
#include "stream_marker.h"
#include "test_options.h"
#include "ui/ui_mic.h"
#include "video.h"
#include "video_overlay.h"
#include "vita_battery.h"

_Static_assert((int)PS5_MENU_COUNT == (int)QM_COUNT && (int)PS5_MENU_QUIT == (int)QM_QUIT &&
                   (int)PS5_MENU_MEASURE == (int)QM_FIRST_TEST && (int)PS5_MENU_STATS == (int)QM_STATS,
               "ps5_menu_item is quick_menu.h's items");
_Static_assert(PS5_MENU_X == QM_X && PS5_MENU_Y == QM_Y && PS5_MENU_W == QM_W && PS5_MENU_H == QM_H,
               "the menu is drawn where it is touched");
_Static_assert(PS5_MIC_BUTTON_W == MIC_BTN_W && PS5_MIC_BUTTON_H == MIC_BTN_H && PS5_MIC_BUTTON_Y == MIC_BTN_Y &&
                   PS5_MIC_WIDE_ON == MIC_BTN_LABEL_ON_W && PS5_MIC_WIDE_MUTED == MIC_BTN_LABEL_MUTED_W &&
                   PS5_MIC_CORNER == MIC_CORNER_SIZE && PS5_MIC_CORNER_XY == MIC_CORNER_X &&
                   PS5_MIC_CORNER_XY == MIC_CORNER_Y,
               "the microphone's button is drawn where it is touched");
_Static_assert((int)PS5_ALERT_QUALITY == (int)STREAM_ALERT_QUALITY &&
                   (int)PS5_ALERT_WEAK_WIFI == (int)STREAM_ALERT_WEAK_WIFI,
               "ps5_alert is StreamAlert");

static void (*s_draw)(void) = NULL;
static StreamAlerts s_alerts;
static uint64_t s_alerts_us = 0;
static uint64_t s_stream_since_us = 0; /* this connection's first picture, 0 before it */
static uint64_t s_played_since_us = 0; /* since the player started: a reconnection goes on */
static bool s_new_stream = false;

void ps5_set_overlay(void (*draw)(void)) {
  s_draw = draw;
}

/* ============================================================================
 * Called by the engine (video.c, host.c)
 * ============================================================================ */

bool vitavideo_overlay_menu_open(void) {
  int selected = 0;
  bool confirm_quit = false;
  return host_input_quick_menu(&selected, &confirm_quit);
}

/* Once a second: what is true now, and the alert it calls for. */
static void alerts_update(uint64_t now_us) {
  if (s_alerts_us != 0 && now_us - s_alerts_us < 1000000ULL)
    return;
  s_alerts_us = now_us;
  const VitaBattery battery = vita_battery_read();
  const StreamAlertFacts facts = {
      .network = context.config.show_network_indicator,
      .losing = now_us < context.stream.loss_alert_until_us,
      .internet = route_is_internet(context.stream.last_route),
      .quality_drop = now_us < context.stream.quality_drop_until_us,
      .wifi_percent = (int)context.stream.wifi_rssi,
      .incoming_fps = (int)context.stream.measured_incoming_fps,
      .target_fps = (int)(context.stream.target_fps ? context.stream.target_fps : context.stream.negotiated_fps),
      .battery_percent = battery.percent,
      .battery_minutes = battery.minutes_left,
      .charging = battery.charging,
  };
  const StreamAlert before = s_alerts.shown;
  const StreamAlert now = stream_alerts_tick(&s_alerts, &facts, now_us / 1000ULL);
  if (now != STREAM_ALERT_NONE && now != before)
    LOGD("ALERT/SHOWN kind=%d wifi=%d fps=%d battery=%d", (int)now, facts.wifi_percent, facts.incoming_fps,
         facts.battery_percent);
}

void vitavideo_overlay_render(void) {
  const uint64_t now = sceKernelGetProcessTimeWide();
  if (s_new_stream) {
    s_new_stream = false;
    s_stream_since_us = now;
    if (s_played_since_us == 0 || context.stream.stream_start_cause == HOST_START_CONNECT) {
      s_played_since_us = now;
      stream_alerts_reset(&s_alerts);
    }
  }
  alerts_update(now);
  /* The delay test advances with the pictures, whether it is drawn or not. */
  vita_video_press_measure_update(now);
  if (s_draw)
    s_draw();
}

void vitavideo_overlay_on_stream_start(void) {
  s_new_stream = true;
  ui_mic_on_stream_start();
}

void vitavideo_overlay_on_stream_stop(void) {
  s_stream_since_us = 0;
  ui_mic_on_stream_stop();
}

/* ============================================================================
 * For the app's drawing
 * ============================================================================ */

bool ps5_menu_now(ps5_menu *out) {
  int selected = 0;
  bool confirm_quit = false;
  out->open = host_input_quick_menu(&selected, &confirm_quit);
  out->at = selected;
  out->quit_asked = confirm_quit;
  out->page = qm_page_of(selected);
  return out->open;
}

bool ps5_menu_place(int item, int page, int *x, int *y, int *w, int *h) {
  if (qm_page_of(item) != page)
    return false;
  qm_item_rect(item, x, y, w, h);
  return true;
}

void ps5_figures_now(ps5_figures *out) {
  memset(out, 0, sizeof(*out));
  const uint64_t now = sceKernelGetProcessTimeWide();
  const VitaChiakiStream *s = &context.stream;
  const VitaBattery battery = vita_battery_read();
  if (context.active_host)
    snprintf(out->console, sizeof(out->console), "%s", host_label(context.active_host));
  out->played_min = s_played_since_us ? (unsigned)((now - s_played_since_us) / 60000000ULL) : 0;
  out->battery = battery.percent;
  out->battery_min = battery.minutes_left;
  out->charging = battery.charging;
  out->shown_fps = s->display_fps;
  out->target_fps = s->target_fps ? s->target_fps : s->negotiated_fps;
  out->delay_ms = s->latency_p50_ms;
  out->round_trip_us = s->net_rtt_us;
  out->received_kbps = s->windowed_bitrate_mbps > 0.0f ? (uint32_t)(s->windowed_bitrate_mbps * 1000.0f) : 0;
  out->target_kbps = s->console_target_kbps;
  out->damaged_per_min = s->damaged_seconds_known >= 60 ? (int)s->damaged_per_min : -1;
  out->wifi_percent = (int)s->wifi_rssi;
  out->wifi_channel = s->wifi_channel;
  out->playing_ms = s_stream_since_us ? (uint32_t)((now - s_stream_since_us) / 1000ULL) : 0;
}

ps5_alert ps5_alert_now(int *left_ms) {
  const uint64_t now_ms = sceKernelGetProcessTimeWide() / 1000ULL;
  if (s_alerts.shown == STREAM_ALERT_NONE || now_ms >= s_alerts.until_ms)
    return PS5_ALERT_NONE;
  *left_ms = (int)(s_alerts.until_ms - now_ms);
  return (ps5_alert)s_alerts.shown;
}

void ps5_mic_now(ps5_mic_look *out) {
  *out = (ps5_mic_look){PS5_MIC_NONE, context.config.show_mic_button, -1, -1};
  if (!context.config.microphone)
    return;
  ui_mic_look(&out->label_ms, &out->failed_ms);
  switch (vitamic_state()) {
    case MIC_STATE_LIVE:
      out->state = PS5_MIC_ON;
      break;
    case MIC_STATE_MUTED:
      out->state = PS5_MIC_MUTED;
      break;
    case MIC_STATE_FAILED:
      out->state = PS5_MIC_FAILED;
      break;
    default:
      break;
  }
}

void ps5_measure_now(ps5_measure *out) {
  memset(out, 0, sizeof(*out));
  const PressMeasure *pm = vita_video_press_measure_update(sceKernelGetProcessTimeWide());
  switch (pm->state) {
    case PRESS_MEASURE_RUNNING:
      out->state = PS5_MEASURE_RUNNING;
      break;
    case PRESS_MEASURE_DONE:
      out->state = PS5_MEASURE_DONE;
      break;
    case PRESS_MEASURE_FAILED:
      out->state = PS5_MEASURE_FAILED;
      break;
    default:
      return;
  }
  const uint32_t rtt_ms = (context.stream.net_rtt_us + 500u) / 1000u;
  out->n = pm->n;
  out->wanted = pm->state == PRESS_MEASURE_FAILED ? PRESS_MEASURE_MIN : PRESS_MEASURE_TARGET;
  out->total_ms = pm->total_ms;
  /* The way over the network is part of what the PS5 seems to take; it is told apart when known. */
  out->network_ms = rtt_ms > 0 && rtt_ms < pm->first_ms ? rtt_ms : 0;
  out->console_ms = pm->first_ms - out->network_ms;
  out->vita_ms = pm->vita_ms;
  out->min_ms = pm->min_ms;
  out->max_ms = pm->max_ms;
}

/* ============================================================================
 * The automatic test
 * ============================================================================ */

void ps5_auto_test_now(ps5_auto_test *out) {
  memset(out, 0, sizeof(*out));
  out->running = auto_test_run_now(&out->option, &out->on, &out->minutes_left);
  out->just_ended = auto_test_run_just_ended();
}

bool ps5_take_test_result(ps5_test_result *out) {
  AutoTestResult r;
  memset(out, 0, sizeof(*out));
  if (!auto_test_run_take_result(&out->option, &r))
    return false;
  static const ps5_verdict VERDICTS[] = {
      [AUTO_TEST_TOO_SHORT] = PS5_TEST_TOO_SHORT, [AUTO_TEST_SAME] = PS5_TEST_SAME,
      [AUTO_TEST_BETTER] = PS5_TEST_BETTER,       [AUTO_TEST_WORSE] = PS5_TEST_WORSE,
      [AUTO_TEST_MIXED] = PS5_TEST_MIXED,
  };
  out->verdict = VERDICTS[r.verdict];
  out->off.minutes = r.off.minutes;
  out->off.delay_ms = r.off.delay_ms;
  out->off.shown_x10 = r.off.shown_x10;
  out->off.uneven_x10 = r.off.uneven_x10;
  out->off.freezes_x10 = r.off.freezes_x10;
  out->on.minutes = r.on.minutes;
  out->on.delay_ms = r.on.delay_ms;
  out->on.shown_x10 = r.on.shown_x10;
  out->on.uneven_x10 = r.on.uneven_x10;
  out->on.freezes_x10 = r.on.freezes_x10;
  return true;
}

int ps5_stopped_with_tests(void) {
  return stream_marker_last_game_stopped() ? test_options_changed(NULL, 0) : 0;
}
