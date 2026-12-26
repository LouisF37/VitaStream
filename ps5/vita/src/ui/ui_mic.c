/**
 * @file ui_mic.c
 * @brief The on-screen microphone control of the stream overlay (see ui_mic.h). VitaStream: its
 *        rules only; the app draws it (src/gui/ps5_overlay.c) from ui_mic_look().
 */

#include "ui/ui_mic.h"

#include <psp2/kernel/processmgr.h>

#include "context.h"
#include "mic.h"

/* ============================================================================
 * State
 * ============================================================================ */

/** How long the button stays wide after a touch. */
#define LABEL_MS 5000

/** Set by any thread, consumed by ui_mic_tick(): 0 for none, else the MicSource plus 1. */
static volatile int s_toggle_request = 0;
/** The touch area as the input thread should see it; written only by ui_mic_tick(). */
static volatile MicTouchMode s_touch_mode = MIC_TOUCH_MODE_NONE;
static volatile int s_touch_label_w = 0;

/** When the label was last asked for; 0 when it is not showing. */
static uint64_t s_label_start_us = 0;
/** When the mic was first seen failed this stream; 0 while it has not. */
static uint64_t s_failed_since_us = 0;

void ui_mic_on_stream_start(void) {
  s_toggle_request = 0;
  s_touch_mode = MIC_TOUCH_MODE_NONE;
  s_touch_label_w = 0;
  s_label_start_us = 0;
  s_failed_since_us = 0;
}

void ui_mic_on_stream_stop(void) {
  s_toggle_request = 0;
  s_touch_mode = MIC_TOUCH_MODE_NONE;
  s_touch_label_w = 0;
}

void ui_mic_request_toggle(MicSource source) {
  s_toggle_request = (int)source + 1;
}

/** True while the label is still showing at @now_us. */
static bool label_showing(uint64_t now_us) {
  return s_label_start_us != 0 && now_us - s_label_start_us < LABEL_MS * 1000ULL;
}

void ui_mic_tick(void) {
  const uint64_t now_us = sceKernelGetProcessTimeWide();
  const int request = __atomic_exchange_n(&s_toggle_request, 0, __ATOMIC_SEQ_CST);

  if (!context.config.microphone) {
    s_touch_mode = MIC_TOUCH_MODE_NONE;
    s_touch_label_w = 0;
    return;
  }

  MicState state = vitamic_state();
  if (state == MIC_STATE_FAILED && s_failed_since_us == 0)
    s_failed_since_us = now_us;

  if (request && (state == MIC_STATE_LIVE || state == MIC_STATE_MUTED)) {
    vitamic_set_muted(state == MIC_STATE_LIVE, (MicSource)(request - 1));
    state = vitamic_state();
    /* The corner icon has no label; the button shows what the toggle did. */
    if (context.config.show_mic_button)
      s_label_start_us = now_us;
  }

  if (state != MIC_STATE_LIVE && state != MIC_STATE_MUTED) {
    s_touch_mode = MIC_TOUCH_MODE_NONE;
    s_touch_label_w = 0;
    return;
  }
  if (!context.config.show_mic_button) {
    s_touch_mode = MIC_TOUCH_MODE_CORNER;
    s_touch_label_w = 0;
    return;
  }
  s_touch_label_w = !label_showing(now_us)
                        ? 0
                        : (state == MIC_STATE_MUTED ? MIC_BTN_LABEL_MUTED_W : MIC_BTN_LABEL_ON_W);
  s_touch_mode = MIC_TOUCH_MODE_BUTTON;
}

MicTouchMode ui_mic_touch_mode(void) {
  return s_touch_mode;
}

int ui_mic_touch_label_w(void) {
  return s_touch_label_w;
}

void ui_mic_look(int *label_ms, int *failed_ms) {
  const uint64_t now_us = sceKernelGetProcessTimeWide();
  *label_ms = label_showing(now_us) ? (int)((now_us - s_label_start_us) / 1000ULL) : -1;
  *failed_ms = s_failed_since_us ? (int)((now_us - s_failed_since_us) / 1000ULL) : -1;
}
