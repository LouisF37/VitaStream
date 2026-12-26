/* UI preview: what the imitated engine of the PS5 says (fake_ps5.c). */
#pragma once
#include "ps5_engine.h"

typedef struct {
  ps5_psn psn;
  ps5_pair pair;
  ps5_progress progress;
  bool fails;
  ps5_failure failure;
  ps5_end end;
  ps5_menu menu;
  ps5_figures figures;
  ps5_alert alert;
  ps5_mic_look mic;
  ps5_measure measure;
  ps5_auto_test test;
  bool has_result;
  ps5_test_result result;
} preview_ps5_t;
extern preview_ps5_t preview_ps5;

/* What the app draws over the engine's picture. */
void preview_ps5_over_game(void);
/* ps5_rest() was called, and ps5_wake() was not since: one engine at a time. */
extern bool preview_ps5_resting;
