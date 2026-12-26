/**
 * @file auto_test_run.h
 * @brief Runs the automatic test of an option (auto_test.h) on the stream. UI thread only.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "auto_test.h"

/** auto_test_run_second() - Once a second of stream: starts the test chosen in Test options, turns
 * the option on and off at its time, and stops it if the player changes the option himself. */
void auto_test_run_second(uint32_t delay_ms, uint32_t shown, uint32_t target, uint32_t freezes);

/* The test that runs: which option, whether it is on in this part, and what is left. */
bool auto_test_run_now(int *option, bool *on, int *minutes_left);

/* It ended a few seconds ago: the game says so. */
bool auto_test_run_just_ended(void);

/** auto_test_run_take_result() - On Home, once the game is over: ends the test, puts the option
 * back as it was and gives what was measured. False when there is nothing to say. */
bool auto_test_run_take_result(int *option, AutoTestResult *result);
