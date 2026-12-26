/*
 * This file is part of VitaStream.
 * SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
 *
 * The PS5 engine, seen from the app: everything VitaStream's screens may ask of the
 * remote play engine that comes from VitaPlay. The engine draws only the game's
 * picture; what is said over it, and every other screen, is drawn by the app
 * (src/gui/ps5_*.c) from what these calls return, so that both halves of the app
 * look and speak the same.
 *
 * Every call is for the thread of the menus. No text to show comes from here but
 * names and figures: the words, in the three languages, are the app's.
 *
 * ps5/vita/join.cmake reads this file: the functions named ps5_*() here are the only
 * symbols the engine's object gives to the last link.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---------------- start and rest ---------------- */

/* Once, after the network and vita2d are up: reads the settings (copied once from
 * VitaPlay, or VitaRPS5, when this is the first time) and starts to look for
 * consoles. False when the engine cannot be used at all. */
bool ps5_start(void);

typedef enum { PS5_IMPORT_NONE, PS5_IMPORT_VITAPLAY, PS5_IMPORT_VITARPS5 } ps5_import;
/* Where the settings of a first start came from. */
ps5_import ps5_imported(void);

/* Before a stream of the PC, and after it: the search for consoles and the sign-in's
 * upkeep stop, so that only one engine uses the Wi-Fi and the processor. */
void ps5_rest(void);
void ps5_wake(void);

/* Before the app closes: what is left to write is written. */
void ps5_stop(void);

/* ---------------- what the app shares with the engine ---------------- */

/* Settings of the whole app that the engine follows; copied when they change. */
typedef struct {
  bool circle_confirms;
  bool alerts;                 /* "Weak Wi-Fi" and the others over the game */
  int stats;                   /* 0 off, 1 light, 2 full */
} ps5_shared;
void ps5_share(const ps5_shared *s);
/* The stream menu can change the statistics: what they are now. */
int ps5_stats_now(void);

/* Draws what goes over the game (src/gui/ps5_overlay.c), inside the engine's frame. */
void ps5_set_overlay(void (*draw)(void));
/* Text that the engine asks the system's keyboard to show, in the user's language. */
typedef enum { PS5_TEXT_KEYBOARD_GAME, PS5_TEXT_COUNT } ps5_text;
void ps5_set_text(ps5_text which, const char *text);

/* ---------------- the consoles ---------------- */

#define PS5_MAC_LEN  6
#define PS5_NAME_LEN 64
#define PS5_MAX      8

typedef enum {
  PS5_LOOKING,        /* just started: not found yet, too early to say more */
  PS5_READY,          /* on, on this network */
  PS5_REST_MODE,      /* found, in rest mode */
  PS5_AWAY,           /* not on this network, and something can reach it */
  PS5_NOT_HERE,       /* not on this network, and nothing can reach it yet */
  PS5_CLOSING,        /* the last session is being let go: a few seconds */
  PS5_RETRYING,       /* it was busy: the engine tries again by itself */
} ps5_state;

typedef enum { PS5_ADDRESS_NONE, PS5_ADDRESS_LEARNT, PS5_ADDRESS_TYPED } ps5_address_kind;

typedef struct {
  uint8_t mac[PS5_MAC_LEN];     /* tells consoles apart */
  char name[PS5_NAME_LEN];
  char address[64];             /* on this network; "" when it is not known */
  char internet[64];            /* its Internet address, "" */
  ps5_address_kind internet_kind;
  ps5_state state;
  int wait_s;                   /* PS5_CLOSING, PS5_RETRYING: seconds left */
  bool ps5;                     /* false: a PS4 */
  bool here;                    /* it answers on this network */
  bool saved;                   /* paired by its address, which the search does not see */
} ps5_console;

/* The paired ones, by name; at most `max`. */
int ps5_consoles(ps5_console *out, int max);
/* The console of the last game (or the only one), -1: none. */
int ps5_last_console(void);

bool ps5_rename(const uint8_t mac[PS5_MAC_LEN], const char *name);          /* "": its own name again */
bool ps5_set_internet(const uint8_t mac[PS5_MAC_LEN], const char *address); /* "": forgotten; false: not an address */
/* False when it is in use. */
bool ps5_forget(const uint8_t mac[PS5_MAC_LEN]);

/* ---------------- pairing ---------------- */

typedef struct {
  char name[PS5_NAME_LEN];
  char address[64];
  bool ps5;
  bool on;                      /* false: in rest mode */
} ps5_found;

/* The consoles of this network that are not paired yet. */
int ps5_find(ps5_found *out, int max);
/* The search is running (Find consoles on, and the network up). */
bool ps5_finding(void);

typedef enum { PS5_PROBE_LOOKING, PS5_PROBE_FOUND, PS5_PROBE_NOTHING, PS5_PROBE_BAD } ps5_probe;
/* Looks for one console at an address: PS5_PROBE_BAD when it is not one. */
ps5_probe ps5_probe_start(const char *address);
ps5_probe ps5_probe_poll(ps5_found *out);
void ps5_probe_stop(void);

typedef enum {
  PS5_PAIR_RUNNING, PS5_PAIR_DONE, PS5_PAIR_DONE_NOT_SAVED, PS5_PAIR_REFUSED, PS5_PAIR_UNREACHABLE,
  PS5_PAIR_TIMEOUT, PS5_PAIR_CANCELLED, PS5_PAIR_NO_ACCOUNT
} ps5_pair;
/* What to pair with: one of ps5_find() (by its address), what the probe found, or a
 * paired console again. False when it is gone meanwhile. */
bool ps5_pair_found(const char *address);
bool ps5_pair_probed(void);
bool ps5_pair_again(const uint8_t mac[PS5_MAC_LEN]);
/* The code of eight digits shown by the console; then ps5_pair_poll() each frame. */
ps5_pair ps5_pair_start(uint32_t code);
ps5_pair ps5_pair_poll(void);
void ps5_pair_cancel(void);
/* The console just paired (its place in ps5_consoles()), -1. */
int ps5_pair_which(void);
/* Leaves what ps5_pair_found() and the others chose. */
void ps5_pair_end(void);

/* ---------------- playing ---------------- */

typedef enum { PS5_ROUTE_AUTO, PS5_ROUTE_HOME, PS5_ROUTE_DIRECT, PS5_ROUTE_PSN, PS5_ROUTES } ps5_route;

typedef enum {
  PS5_GO,            /* started: call ps5_tick() until PS5_IDLE */
  PS5_GO_CLOSING,    /* the last session or the last try is still closing */
  PS5_GO_FAILED,     /* nothing can be tried: ps5_take_failure() says why */
} ps5_go;
ps5_go ps5_connect(const uint8_t mac[PS5_MAC_LEN], ps5_route route);
void ps5_cancel(void);         /* of a connection or a reconnection */

typedef enum { PS5_IDLE, PS5_CONNECTING, PS5_PLAYING, PS5_RECONNECTING } ps5_phase;
/* One turn of the engine: what the menus' loop calls at each frame, and the loop of a
 * game before each picture. Commits what its threads prepared. */
ps5_phase ps5_tick(void);

/* PS5_PLAYING: one picture on the screen, or nothing new. Paces itself. */
void ps5_picture(void);

typedef enum { PS5_STEP_FIND, PS5_STEP_WAKE, PS5_STEP_LINK, PS5_STEP_PICTURE } ps5_step;
typedef struct {
  ps5_step step;
  ps5_route route;             /* the one being tried */
  int stage, stages;           /* finer than the steps, for the moon */
  int wait_s;                  /* > 0: waits for the console to let the last session go */
} ps5_progress;
void ps5_progress_now(ps5_progress *out);
/* PS5_RECONNECTING: which try this is, of how many. */
void ps5_reconnecting(int *attempt, int *of, int *seconds);

typedef enum {
  PS5_TRY_NOT_TRIED, PS5_TRY_NOT_HERE, PS5_TRY_NO_ADDRESS, PS5_TRY_NO_ANSWER, PS5_TRY_ASLEEP, PS5_TRY_REFUSED,
  PS5_TRY_BLOCKED, PS5_TRY_NOT_SIGNED_IN, PS5_TRY_PSN_WAIT, PS5_TRY_PSN_FAILED, PS5_TRY_PSN_NOT_LISTED,
  PS5_TRY_PS5_ONLY
} ps5_try;
typedef enum {
  PS5_WHY_ROUTES,        /* every way was tried: tries[] says how each went */
  PS5_WHY_BUSY,          /* Remote Play is already in use on the console */
  PS5_WHY_CRASHED,       /* its Remote Play stopped: it needs a moment */
  PS5_WHY_NOT_BACK,      /* the picture was lost and did not come back */
  PS5_WHY_WAKE,          /* the wake-up signal could not be sent */
  PS5_WHY_OTHER          /* detail holds the engine's own words */
} ps5_why;
typedef struct {
  ps5_why why;
  ps5_try tries[PS5_ROUTES];
  char name[PS5_NAME_LEN];
  uint8_t mac[PS5_MAC_LEN];
  bool ps5;
  char detail[96];
} ps5_failure;
/* Why the last connection failed, once. */
bool ps5_take_failure(ps5_failure *out);

typedef enum { PS5_END_PLAYER, PS5_END_SLEEP, PS5_END_CONSOLE, PS5_END_LOST } ps5_end;
/* How the last game ended. */
ps5_end ps5_last_end(void);

/* The PS5's profile asks for its passcode (four digits). */
typedef enum { PS5_CODE_NO, PS5_CODE_WANTED, PS5_CODE_WRONG } ps5_code;
ps5_code ps5_passcode_wanted(void);
void ps5_passcode_send(const char digits[4]);
/* Back in the menus: the passcode of the last game is forgotten. */
void ps5_passcode_forget(void);

/* ---------------- over the game ---------------- */

/* The stream menu: the engine's input thread owns it (which button does what, which
 * place is touched), the app draws it. The places are those of quick_menu.h. */
#define PS5_MENU_X 24
#define PS5_MENU_Y 16
#define PS5_MENU_W 352
#define PS5_MENU_H 512
typedef enum {
  PS5_MENU_RESUME, PS5_MENU_PS, PS5_MENU_TOUCHPAD, PS5_MENU_DISPLAY, PS5_MENU_STATS, PS5_MENU_RESTORE,
  PS5_MENU_TESTS, PS5_MENU_QUIT,
  PS5_MENU_MEASURE, PS5_MENU_LOSS_REPORTS, PS5_MENU_RELAUNCH, PS5_MENU_LATE_WAIT, PS5_MENU_LATE_DRAW,
  PS5_MENU_SKIP_REPEATS, PS5_MENU_BACK, PS5_MENU_COUNT
} ps5_menu_item;
typedef struct {
  bool open, quit_asked;       /* Quit pressed once */
  int at;                      /* ps5_menu_item */
  int page;                    /* 0, or 1: the tests */
} ps5_menu;
bool ps5_menu_now(ps5_menu *out);
/* False when the item is on the other page. */
bool ps5_menu_place(int item, int page, int *x, int *y, int *w, int *h);

typedef struct {
  char console[PS5_NAME_LEN];
  unsigned played_min;
  int battery, battery_min;    /* -1: not known */
  bool charging;
  uint32_t shown_fps, target_fps, delay_ms, round_trip_us, received_kbps, target_kbps;
  int damaged_per_min;         /* -1: less than a minute is known */
  int wifi_percent;            /* -1: not known */
  uint32_t wifi_channel;
  uint32_t playing_ms;         /* since this stream's first picture */
} ps5_figures;
void ps5_figures_now(ps5_figures *out);

typedef enum {
  PS5_ALERT_NONE, PS5_ALERT_BATTERY_LOW, PS5_ALERT_BATTERY_EMPTY, PS5_ALERT_WEAK_WIFI, PS5_ALERT_INTERNET,
  PS5_ALERT_BUSY_WIFI, PS5_ALERT_CONSOLE, PS5_ALERT_QUALITY
} ps5_alert;
/* What is worth saying now; left_ms: how long it still stays. */
ps5_alert ps5_alert_now(int *left_ms);

typedef enum { PS5_MIC_NONE, PS5_MIC_ON, PS5_MIC_MUTED, PS5_MIC_FAILED } ps5_mic;
typedef struct {
  ps5_mic state;
  bool button;                 /* the button at the bottom, else the corner's icon */
  int label_ms;                /* how long since it was touched, -1: a while */
  int failed_ms;               /* how long since it failed */
} ps5_mic_look;
void ps5_mic_now(ps5_mic_look *out);
/* The places the engine's input thread keeps for them. */
#define PS5_MIC_BUTTON_W 64
#define PS5_MIC_BUTTON_H 32
#define PS5_MIC_BUTTON_Y 496
#define PS5_MIC_WIDE_ON  120
#define PS5_MIC_WIDE_MUTED 144
#define PS5_MIC_CORNER   32
#define PS5_MIC_CORNER_XY 32

/* "Measure delay" of the stream menu. */
typedef enum { PS5_MEASURE_NO, PS5_MEASURE_RUNNING, PS5_MEASURE_DONE, PS5_MEASURE_FAILED } ps5_measure_state;
typedef struct {
  ps5_measure_state state;
  unsigned n, wanted;
  unsigned total_ms, console_ms, network_ms, vita_ms, min_ms, max_ms;
} ps5_measure;
void ps5_measure_now(ps5_measure *out);

/* The automatic test of one option (Settings, PS5, Test options). */
typedef struct {
  bool running;
  int option;                  /* of ps5_test_option_name() */
  bool on;                     /* the option is on in this part */
  int minutes_left;
  bool just_ended;             /* say so over the game */
} ps5_auto_test;
void ps5_auto_test_now(ps5_auto_test *out);
typedef enum { PS5_TEST_TOO_SHORT, PS5_TEST_SAME, PS5_TEST_BETTER, PS5_TEST_WORSE, PS5_TEST_MIXED } ps5_verdict;
typedef struct {
  int option;
  ps5_verdict verdict;
  struct { int minutes, delay_ms, shown_x10, uneven_x10, freezes_x10; } off, on;
} ps5_test_result;
bool ps5_take_test_result(ps5_test_result *out);
void ps5_test_keep(int option, bool on);
/* The app closed during the last game while options were on trial: how many. */
int ps5_stopped_with_tests(void);
void ps5_tests_usual(void);
/* How many of the options on trial are not at their usual value. */
int ps5_tests_changed(void);

/* ---------------- settings ---------------- */

/* Each setting is a number: a switch is 0 or 1, a choice its place in the list below. */
typedef enum {
  /* the picture */
  PS5_SET_PROFILE,             /* 0 Smooth, 1 Lowest latency, 2 Weak Wi-Fi, 3 Custom */
  PS5_SET_QUALITY,             /* 360p, 540p, 720p, 1080p */
  PS5_SET_FPS,                 /* 30, 60; fixed at 30 in 1080p */
  PS5_SET_BITRATE,             /* ps5_bitrate_kbps() */
  PS5_SET_BITRATE_AWAY,        /* 0: Auto, then the same steps */
  PS5_SET_DISPLAY,             /* 0 As VitaRPS5, 1 Smooth, 2 Lowest latency */
  PS5_SET_FILL_SCREEN,
  PS5_SET_AT_LAUNCH,           /* goes straight to the last console */
  PS5_SET_REMINDER,            /* how to open the stream menu, at the start of a game */
  /* the controls */
  PS5_SET_LAYOUT,              /* three layouts */
  PS5_SET_MIC,
  PS5_SET_MIC_BUTTON,
  PS5_SET_STEADY_MOTION,
  /* the account and the network */
  PS5_SET_ACCOUNT_SOURCE,      /* 0 the Vita's, 1 typed */
  PS5_SET_INTERNET,            /* Play over the Internet */
  PS5_SET_FIND,                /* looks for the consoles of the network */
  /* when something goes wrong */
  PS5_SET_MOTION_DURING_LOSS,
  PS5_SET_LOSS_REPORTS,        /* All, Sustained only, None */
  PS5_SET_RELAUNCH,
  PS5_SET_RELAUNCH_PCT,        /* 50, 60, 70 % */
  PS5_SET_LOG,                 /* the log of each game, on the memory card */
  /* on trial */
  PS5_SET_AUTO_TEST,           /* 0: none, then the options that can be tried alone */
  PS5_SET_LATE_WAIT,
  PS5_SET_LATE_DRAW,
  PS5_SET_SKIP_REPEATS,
  PS5_SET_DECODER_CATCHUP,
  PS5_SET_PLAIN_PICTURE,
  PS5_SET_DRAW_MARGIN,         /* 7 ms, 5 ms */
  PS5_SET_FAST_DISPLAY,
  PS5_SET_LIGHT_RECEIVE,
  PS5_SET_SPEED,               /* 444/222, 444/111, 333/111 MHz */
  PS5_SET_DAMAGE_REPORTS,
  PS5_SET_FAST_CONNECT,
  PS5_SET_RESEND_INPUTS,
  PS5_SET_CONSOLE_KEYBOARD,
  PS5_SET_LONG_QUEUE,
  PS5_SET_SPACED_CALLS,
  PS5_SET_TWO_STEP,
  PS5_SET_HEARTBEAT,
  PS5_SET_SMOOTH_CATCHUP,
  PS5_SET_FASTER_INPUT,
  PS5_SET_CLAMP_RESTART,
  PS5_SET_FRAME_RECORDS,
  PS5_SET_COUNT
} ps5_setting;
int ps5_get(ps5_setting s);
void ps5_set(ps5_setting s, int value);
int ps5_values(ps5_setting s);  /* how many values it can take */
bool ps5_fps_locked(void);      /* 1080p: 30 pictures a second, whatever was chosen */
int ps5_bitrate_steps(void);
int ps5_bitrate_kbps(int step);
int ps5_bitrate_auto_kbps(void);          /* what Auto gives away from home */
ps5_setting ps5_test_option(int option);  /* the setting an automatic test tries */

/* ---- the layouts: what each button and each part of the touch surfaces sends ---- */

typedef enum {
  PS5_KEY_L, PS5_KEY_R, PS5_KEY_SELECT_START, PS5_KEY_LEFT_SQUARE, PS5_KEY_RIGHT_CIRCLE,
  PS5_KEY_REAR_TOP_LEFT, PS5_KEY_REAR_TOP_RIGHT, PS5_KEY_REAR_BOTTOM_LEFT, PS5_KEY_REAR_BOTTOM_RIGHT,
  PS5_KEY_FRONT_TOP_LEFT, PS5_KEY_FRONT_TOP_RIGHT, PS5_KEY_FRONT_BOTTOM_LEFT, PS5_KEY_FRONT_BOTTOM_RIGHT,
  PS5_KEY_FRONT_MIDDLE,
  PS5_KEYS
} ps5_key;
typedef enum {
  PS5_OUT_NOTHING, PS5_OUT_OPTIONS, PS5_OUT_SHARE, PS5_OUT_TOUCHPAD, PS5_OUT_L1, PS5_OUT_L2, PS5_OUT_L3,
  PS5_OUT_R1, PS5_OUT_R2, PS5_OUT_R3, PS5_OUT_PS, PS5_OUTS,
  PS5_OUT_MIXED = -1           /* the squares of this part do not all send the same thing */
} ps5_out;
int ps5_layout_get(ps5_key key);
void ps5_layout_set(ps5_key key, ps5_out out);

/* ---------------- the PlayStation account ---------------- */

typedef enum { PS5_PSN_OUT, PS5_PSN_SIGNING, PS5_PSN_CHECKING, PS5_PSN_IN } ps5_psn;
ps5_psn ps5_psn_state(void);
/* Signs in: a saved sign-in that still works is enough, else the code to scan is
 * ready when the state is PS5_PSN_SIGNING. False: it could not start. */
bool ps5_psn_sign_in(void);
const char *ps5_psn_link(void);           /* the page to open on a phone */
/* The address of the page the player landed on. False: not usable. */
bool ps5_psn_answer(const char *text);
typedef enum { PS5_PSN_WAIT, PS5_PSN_ACCEPTED, PS5_PSN_REFUSED, PS5_PSN_NOTHING } ps5_psn_result;
ps5_psn_result ps5_psn_poll(void);
void ps5_psn_give_up(void);
void ps5_psn_sign_out(void);
/* Asks PlayStation for the consoles of the account again. */
bool ps5_psn_refresh(void);

/* The account's number, which pairing needs. */
bool ps5_account_known(void);
bool ps5_account_vita_known(void);
bool ps5_account_read(void);              /* again from the Vita */
const char *ps5_account_typed(void);      /* "" */
typedef enum { PS5_ID_OK, PS5_ID_BAD, PS5_ID_ZERO } ps5_id_check;
ps5_id_check ps5_account_type(const char *text);

/* ---------------- sessions and logs ---------------- */

typedef struct {
  int date, hhmm;              /* YYYYMMDD, HHMM: when it ended */
  int minutes, delay_ms, shown_x10, freezes, height, fps, round_trip_ms, start_kbps, end_kbps;
  int cause;                   /* 0 played, 1 and 2 relaunched, 3 came back after a loss */
  bool internet;
  char console[PS5_NAME_LEN];
} ps5_session;
/* The last ones, the newest first; returns how many. */
int ps5_sessions(ps5_session *out, int max);
/* Changes when a session is added. */
uint32_t ps5_sessions_version(void);

/* The logs, sent to a phone: a small page of the Vita, open between these two only. */
typedef enum { PS5_LOGS_CLOSED, PS5_LOGS_NO_WIFI, PS5_LOGS_FAILED, PS5_LOGS_OPEN } ps5_logs_state;
ps5_logs_state ps5_logs_open(void);
void ps5_logs_close(void);
const char *ps5_logs_url(void);           /* "" when it is closed */
int ps5_logs_sent(void);                  /* how many went out since it opened */
