/*
 * This file is part of Moonlight Embedded.
 *
 * Moonlight is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * The report of a session on a phone: a QR code that opens a small page of the
 * Vita (../report.h), closed with this screen. The logs of the PS5 go the same way;
 * their page is the engine's.
 */
#include "guilib.h"
#include "preview_hooks.h"
#include "ps5_ui.h"
#include "qr.h"
#include "say.h"
#include "shell.h"
#include "../i18n.h"
#include "../log.h"
#include "../report.h"

#include <psp2/kernel/processmgr.h>
#include <psp2/net/netctl.h>

#include <stdio.h>
#include <string.h>

#define QR_BOX     280
#define QR_X       (K_RIGHT - QR_BOX)
#define QR_Y       136

static bool have_code;
static char title[160], when[128];

/* What both screens draw: three steps on the left, the code on the right. */
static void draw_steps(const char *const steps[3], int done, const char *note, bool sent, const char *address) {
  for (int i = 0; i < 3; i++) {
    float cy = 176 + i * 46;
    if (i < done)
      kit_icon(ICON_CHECK, K_X + 13, cy, ICON_SMALL, TH_OK);
    else
      kit_step(K_X, cy, i + 1);
    theme_text_fit(K_X + 40, cy + 6, TH_TEXT, TS_BODY, steps[i], QR_X - K_X - 64);
  }
  kit_text(K_X, 330, TS_SMALL, sent ? TH_OK : TH_TEXT3, note, QR_X - K_X - 30, 4, 20);
  theme_text_center(QR_X + QR_BOX / 2.0f, QR_Y + QR_BOX + 26, TH_TEXT3, TS_SMALL, address + strlen("http://"));
  qr_draw(QR_X, QR_Y, QR_BOX);
}

static const char *apart_note(void) {
  return tr("Some Wi-Fi, in hotels for example, keep the devices apart. The page then does not open: "
            "connect the Vita to the phone's hotspot.");
}

static void draw_page(report_state state) {
  theme_topbar(NULL);
  theme_text_fit(K_X, 84, TH_TEXT, TS_LEAD, title, K_W);
  theme_text_fit(K_X, 108, TH_TEXT3, TS_HINT, when, K_W);
  if (state == REPORT_PREPARING) {
    theme_text(K_X, 176, TH_TEXT2, TS_BODY, tr("Preparing the report..."));
  } else {
    const char *const steps[3] = {tr("The phone on the same Wi-Fi as the Vita"), tr("Point its camera at the code"),
                                  tr("On the page, Download the report")};
    const bool sent = state == REPORT_SENT;
    draw_steps(steps, sent ? 3 : state == REPORT_OPENED ? 2 : 0,
               sent ? tr("Sent. You can take it again, or close this page.") : apart_note(), sent, report_address());
  }
  const theme_hint_item hint = {theme_cancel_glyph(), tr("Close")};
  kit_hints(&hint, 1, K_X);
}

void report_ps5_logs(void) {
  switch (ps5_logs_open()) {
    case PS5_LOGS_OPEN: break;
    case PS5_LOGS_NO_WIFI:
      kit_error(tr("The Vita is not on a Wi-Fi"), "%s", tr("Connect it, then try again: the phone reads the report over the Wi-Fi."));
      return;
    default:
      kit_error(tr("The report could not be prepared"), "%s", tr("No port is free on the Vita: close VitaStream and open it again."));
      return;
  }
  qr_set(ps5_logs_url());
  PREVIEW_SCREEN("ps5_logs");
  gui_touch_reset();
  for (;;) {
    const int sent = ps5_logs_sent();
    const char *const steps[3] = {tr("The phone on the same Wi-Fi as the Vita"), tr("Point its camera at the code"),
                                  tr("Touch a game: its log is saved")};
    kit_begin();
    theme_topbar(NULL);
    theme_text_fit(K_X, 84, TH_TEXT, TS_LEAD, tr("The logs of the PS5 on your phone"), K_W);
    theme_text_fit(K_X, 108, TH_TEXT3, TS_HINT, tr("They say what happened in each game. No address of yours is in them."), K_W);
    draw_steps(steps, sent ? 3 : 0, sent ? tr("Sent. You can take another one, or close this page.") : apart_note(), sent > 0,
               ps5_logs_url());
    const theme_hint_item hint = {theme_cancel_glyph(), tr("Close")};
    kit_hints(&hint, 1, K_X);
    kit_end();
    kit_input in;
    kit_read(&in);
    if (kit_cancel(&in))
      break;
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
  }
  ps5_logs_close();
  gui_touch_reset();
}

void report_screen(const session_entry *s, const char *next) {
  SceNetCtlInfo own;
  int state = 0;
  if (sceNetCtlInetGetState(&state) < 0 || state != SCE_NETCTL_STATE_CONNECTED ||
      sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_IP_ADDRESS, &own) < 0) {
    kit_error(tr("The Vita is not on a Wi-Fi"), "%s", tr("Connect it, then try again: the phone reads the report over the Wi-Fi."));
    return;
  }
  char day[64];
  say_when(s->when, day, sizeof(day));
  snprintf(title, sizeof(title), "%s", tr("The report on your phone"));
  snprintf(when, sizeof(when), "%.60s \xC2\xB7 %.60s", s->name, day);
  have_code = false;
  if (!report_start(s, next, own.ip_address)) {
    kit_error(tr("The report could not be prepared"), "%s", tr("The Vita is short of memory: close VitaStream and open it again."));
    return;
  }
  PREVIEW_SCREEN("report");
  gui_touch_reset();
  for (;;) {
    report_state now = report_get_state();
    if (now == REPORT_NO_FILES || now == REPORT_NO_NETWORK)
      break;
    if (now != REPORT_PREPARING && !have_code)
      have_code = qr_set(report_address());
    kit_begin();
    draw_page(now);
    kit_end();
    kit_input in;
    kit_read(&in);
    if (kit_cancel(&in))
      break;
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);   /* awake while the phone is being taken out */
  }
  report_state last = report_get_state();
  report_stop();
  if (last == REPORT_NO_FILES)
    kit_error(tr("This session has no files any more"), "%s", tr("The Vita keeps those of the last 100 streams."));
  else if (last == REPORT_NO_NETWORK)
    kit_error(tr("The report could not be prepared"), "%s", tr("No port is free on the Vita: close VitaStream and open it again."));
  gui_touch_reset();
}
