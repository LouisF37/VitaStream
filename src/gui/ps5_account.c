/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * The sign-in to PlayStation: a code to scan, the sign-in on the phone, and the
 * address of the page it ends on, typed or pasted here. The password never goes
 * through the Vita.
 */
#include "ps5_ui.h"
#include "guilib.h"
#include "ime.h"
#include "moon.h"
#include "preview_hooks.h"
#include "qr.h"
#include "../i18n.h"
#include "../log.h"

#include <psp2/kernel/processmgr.h>

#include <stdio.h>
#include <string.h>

#define QR_BOX 300   /* three pixels a square for the page of the sign-in (93 squares) */
#define QR_X   (K_RIGHT - QR_BOX)
#define QR_Y   128

static bool have_code = false;
static bool refused = false;

static void draw_wait(const char *text) {
  int phases = 2 * (MOON_PHASES - 1), moon = (int)(sceKernelGetProcessTimeWide() / 280000 % phases);
  guilib_draw_moon(moon > MOON_PHASES - 1 ? phases - moon : moon, 60, 150, 1.0f, 1.0f);
  kit_text(K_X, 176, TS_BODY, TH_TEXT2, text, 600, 3, 26);
}

static void draw_page(bool on) {
  theme_topbar(NULL);
  theme_text_fit(have_code ? K_MENU_X : K_X, 96, TH_TEXT, TS_TITLE, tr("Sign in to PlayStation"), 600);
  if (!have_code) {
    draw_wait(tr("Asking PlayStation..."));
  } else {
    const char *const steps[4] = {
      tr("Point the camera of your phone at the code, and open the page."),
      tr("Sign in to PlayStation there. Your password stays on the phone."),
      tr("The sign-in ends on a page that says \"redirect\" and nothing else: copy its whole address."),
      tr("Send it to yourself, then type or paste it here."),
    };
    float y = 146;
    for (int i = 0; i < 4; i++) {
      kit_step(K_MENU_X, y - 6, i + 1);
      y = kit_text(K_MENU_X + 40, y, TS_HINT, TH_TEXT, steps[i], QR_X - K_MENU_X - 80, 3, 23) + 16;
    }
    if (refused)
      y = kit_text(K_MENU_X, y + 2, TS_HINT, TH_WARN,
                   tr("PlayStation refused that address. It works once, for a few minutes: sign in again on the phone."),
                   QR_X - K_MENU_X - 40, 3, 22) + 4;
    kit_button(0, K_MENU_X, y > 388 ? y : 388, 42, NULL, tr("Type the address"), true, on);
    qr_draw(QR_X, QR_Y, QR_BOX);
  }
  const theme_hint_item hints[] = {{theme_confirm_glyph(), tr("Type the address")}, {theme_cancel_glyph(), tr("Cancel")}};
  if (have_code)
    kit_hints(hints, 2, K_MENU_X);
  else
    kit_hints(&hints[1], 1, K_X);
}

static void draw_under(void) {
  draw_page(false);
}

bool ps5_sign_in(void) {
  kit_page_draw before = kit_page();
  have_code = refused = false;
  PREVIEW_SCREEN("ps5_sign_in");
  kit_set_page(draw_under);
  gui_touch_reset();
  bool signed_in = false, asked = ps5_psn_sign_in();
  while (asked && !signed_in) {
    ps5_tick();   /* commits what the worker got from PlayStation */
    ps5_psn_result result = ps5_psn_poll();
    if (result == PS5_PSN_ACCEPTED) {
      signed_in = true;
      break;
    }
    if (result == PS5_PSN_REFUSED) {
      if (!have_code) {
        asked = false;
        break;
      }
      refused = true;
    }
    if (!have_code && ps5_psn_state() == PS5_PSN_SIGNING) {
      have_code = qr_set(ps5_psn_link());
      if (!have_code)
        LOGE("ps5", "the page of the sign-in does not fit a code");
    }
    kit_begin();
    draw_page(true);
    kit_end();
    kit_input in;
    kit_read(&in);
    if (kit_cancel(&in))
      break;
    if (have_code && (kit_confirm(&in) || in.tap == 0) && ps5_psn_state() == PS5_PSN_SIGNING) {
      static char typed[1200];
      typed[0] = 0;
      refused = false;
      if (ime_dialog_link(typed, sizeof(typed), tr("Address of the page after the sign-in")) == 0 && typed[0] &&
          !ps5_psn_answer(typed))
        refused = true;
      memset(typed, 0, sizeof(typed));
      gui_touch_reset();
    }
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);   /* awake while the phone is used */
  }
  if (!signed_in)
    ps5_psn_give_up();
  kit_set_page(before);
  gui_touch_reset();
  guilib_free_moon();
  if (!asked)
    kit_error(tr("PlayStation did not answer"), "%s", tr("Check that this Wi-Fi reaches the Internet, then try again."));
  else if (signed_in)
    kit_toast("%s", tr("Signed in to PlayStation"));
  LOGI("ps5", "sign-in: %s", signed_in ? "done" : asked ? "given up" : "could not start");
  return signed_in;
}
