// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
/*
 * The PS5 engine's turn, its consoles, their pairing and the way to a game, for the
 * app (api/ps5_engine.h). It is VitaPlay's main loop (vita/src/ui.c), its connection
 * screen (ui_screens.c) and its pairing (ui_pin.c, ui_pair_ip.c) without their
 * drawing: what they waited for, retried and gave up is the same, at the same times.
 */
#include "ps5_bridge.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <chiaki/base64.h>
#include <chiaki/session.h>
#include <psp2/ctrl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/rng.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/registrymgr.h>
#include <psp2/sysmodule.h>
#include <openssl/rand.h>

#include "config_writer.h"
#include "console_book.h"
#include "discovery.h"
#include "discovery_probe.h"
#include "display_mode.h"
#include "host.h"
#include "host_constants.h"
#include "host_feedback.h"
#include "host_input.h"
#include "host_metrics.h"
#include "host_quit.h"
#include "host_recovery.h"
#include "host_registration.h"
#include "host_route.h"
#include "mic.h"
#include "psn_account_id.h"
#include "psn_background_refresh.h"
#include "session_history.h"
#include "stream_keyboard.h"
#include "stream_marker.h"
#include "ui/ui_connect_failure.h"
#include "ui/ui_console_cards.h"
#include "ui/ui_internal.h"
#include "ui/ui_keyboard.h"
#include "ui/ui_mic.h"
#include "ui/ui_state.h"
#include "util.h"
#include "video.h"
#include "vita2d_smoothing.h"
#include "vita_clocks.h"

_Static_assert((int)PS5_ROUTE_HOME == (int)HOST_ROUTE_LOCAL && (int)PS5_ROUTE_DIRECT == (int)HOST_ROUTE_DIRECT &&
                   (int)PS5_ROUTE_PSN == (int)HOST_ROUTE_PSN && (int)PS5_ROUTES == (int)HOST_ROUTE_COUNT,
               "ps5_route is HostRoute");
_Static_assert((int)PS5_TRY_PS5_ONLY == (int)ROUTE_PS5_ONLY && (int)PS5_TRY_ASLEEP == (int)ROUTE_ASLEEP &&
                   (int)PS5_TRY_PSN_NOT_LISTED == (int)ROUTE_PSN_NOT_LISTED,
               "ps5_try is RouteOutcome");
_Static_assert(PS5_NAME_LEN == VITA_HOST_DISPLAY_NAME_LEN, "the names are as long as the engine's");

ps5_shared bridge_shared;

static bool s_started = false;
static bool s_resting = false;
static ps5_import s_import = PS5_IMPORT_NONE;
static uint64_t s_startup_unix = 0;
static uint64_t s_search_since_us = 0;

/* ============================================================================
 * The wait for the screen's refresh (VitaPlay's ui.c)
 * ============================================================================ */

/* Mirrors vita2d's vblank wait, which vita2d cannot report. Written by the menus' thread
 * only; read by it and by the swap probe. vita2d starts with the wait on. */
static volatile bool s_vblank_wait_on = true;

void ui_set_vblank_wait(bool wait) {
  s_vblank_wait_on = wait;
  vita2d_set_vblank_wait(wait);
}

bool ui_vblank_wait_is_on(void) {
  return s_vblank_wait_on;
}

/* ============================================================================
 * The account's number, read from the Vita (issue #270)
 * ============================================================================ */

static PsnRegistryRead s_psn_registry_read = PSN_REGISTRY_READ_OK;

PsnRegistryRead ui_psn_registry_read(void) {
  return s_psn_registry_read;
}

/* A malloc'd string the caller frees, or NULL: the read failed or no PSN account is signed in on
 * this Vita; both are logged. The stored number is never touched here. */
static char *read_psn_id_from_registry(void) {
  uint8_t id[PSN_ACCOUNT_ID_BYTES];
  memset(id, 0, sizeof(id));
  const int ret = sceRegMgrGetKeyBin(PSN_ACCOUNT_ID_REGISTRY_PATH, PSN_ACCOUNT_ID_REGISTRY_KEY, id, sizeof(id));
  if (ret < 0) {
    LOGE("Failed to read PSN account_id from registry: 0x%08X", ret);
    s_psn_registry_read = PSN_REGISTRY_READ_UNREADABLE;
    return NULL;
  }
  if (!psn_account_id_is_valid(id, sizeof(id))) {
    LOGW("PSN account_id in registry is empty: this Vita is not signed in to PSN");
    s_psn_registry_read = PSN_REGISTRY_READ_NOT_SIGNED_IN;
    return NULL;
  }
  const int len = get_base64_size(sizeof(id));
  char *b64 = malloc((size_t)len + 1);
  if (!b64) {
    LOGE("Failed to allocate memory for PSN account ID");
    s_psn_registry_read = PSN_REGISTRY_READ_UNREADABLE;
    return NULL;
  }
  b64[len] = '\0';
  chiaki_base64_encode(id, sizeof(id), b64, len);
  s_psn_registry_read = PSN_REGISTRY_READ_OK;
  return b64;
}

static void replace_stored_psn_id(char *b64) {
  free(context.config.psn_account_id);
  context.config.psn_account_id = b64;
}

/* A valid number of the registry wins and is saved when it differs; otherwise the stored one is
 * kept. The typed one and the player's choice are not touched. */
static void load_psn_id_at_launch(void) {
  char *registry = read_psn_id_from_registry();
  switch (psn_account_id_startup_choice(registry, context.config.psn_account_id)) {
    case PSN_ACCOUNT_ID_USE_REGISTRY_NEW:
      replace_stored_psn_id(registry);
      config_serialize_async(&context.config);
      LOGD("PSN account ID: from registry (config updated), ending ...%s",
           psn_account_id_fingerprint(context.config.psn_account_id));
      return;
    case PSN_ACCOUNT_ID_USE_REGISTRY_SAME:
      LOGD("PSN account ID: from registry (matches config), ending ...%s", psn_account_id_fingerprint(registry));
      break;
    case PSN_ACCOUNT_ID_USE_STORED:
      LOGD("PSN account ID: from stored config (registry has none), ending ...%s",
           psn_account_id_fingerprint(context.config.psn_account_id));
      break;
    default:
      LOGW("PSN account ID: none - Vita not signed in to PSN and no valid ID in config; pairing will be blocked");
      break;
  }
  free(registry);
}

bool ui_reload_psn_account_id(void) {
  char *registry = read_psn_id_from_registry();
  if (!registry)
    return false;
  replace_stored_psn_id(registry);
  LOGD("Reloaded PSN account ID, ending ...%s", psn_account_id_fingerprint(context.config.psn_account_id));
  return true;
}

/* ============================================================================
 * Start and rest
 * ============================================================================ */

static void start_search(void) {
  if (!context.config.auto_discovery || context.discovery_enabled)
    return;
  const ChiakiErrorCode err = start_discovery(NULL, NULL);
  if (err != CHIAKI_ERR_SUCCESS)
    LOGE("Failed to start discovery: %d (%s)", err, chiaki_error_string(err));
  else
    s_search_since_us = sceKernelGetProcessTimeWide();
}

/* The sessions VitaPlay kept, with its settings: read only, and only on that first start. */
static void copy_sessions(void) {
  SceIoStat st;
  if (sceIoGetstat(VITAPLAY_SESSIONS_FILE, &st) >= 0)
    return;
  FILE *in = fopen(PS5_IMPORT_VITAPLAY_SESSIONS, "rb");
  if (!in)
    return;
  FILE *out = fopen(VITAPLAY_SESSIONS_FILE, "wb");
  char part[1024];
  size_t n, total = 0;
  while (out && total < 256 * 1024 && (n = fread(part, 1, sizeof(part), in)) > 0) {
    if (fwrite(part, 1, n, out) != n)
      break;
    total += n;
  }
  fclose(in);
  if (out)
    fclose(out);
  LOGD("IMPORT/SESSIONS bytes=%u", (unsigned)total);
}

bool ps5_start(void) {
  if (s_started)
    return true;
  uint8_t seed[0x40];
  sceKernelGetRandomNumber(seed, sizeof(seed));
  RAND_seed(seed, sizeof(seed));
  /* The app has loaded it for its own decoder; a second load only counts. */
  sceSysmoduleLoadModule(SCE_SYSMODULE_AVCDEC);

  sceIoMkdir(VITAPLAY_DATA_DIR, 0777);
  sceIoMkdir(VITAPLAY_LOG_DIR, 0777);
  stream_marker_read();
  const bool ok = vita_chiaki_init_context();
  if (!ok)
    return false;
  if (config_legacy_import_result(NULL) == LEGACY_IMPORT_DONE) {
    s_import = strcmp(config_legacy_import_source(), PS5_IMPORT_VITAPLAY_CFG) == 0 ? PS5_IMPORT_VITAPLAY
                                                                                  : PS5_IMPORT_VITARPS5;
    if (s_import == PS5_IMPORT_VITAPLAY)
      copy_sessions();
  }
  /* The app starts vita2d with 4x MSAA (gui/guilib.c). */
  context.ui_msaa = true;
  ui_state_init();
  ui_connect_failure_init();
  ui_cards_init();
  load_psn_id_at_launch();
  start_search();
  const time_t now = time(NULL);
  if (now != (time_t)-1) {
    s_startup_unix = (uint64_t)now;
    psn_background_refresh_begin(PSN_REFRESH_STARTUP, NULL);
  }
  ui_cards_update_cache(true);
  s_started = true;
  return true;
}

ps5_import ps5_imported(void) {
  return s_import;
}

#define REST_WAIT_US (3 * 1000 * 1000ULL)

void ps5_rest(void) {
  if (!s_started || s_resting)
    return;
  s_resting = true;
  /* A game that has just ended is let go first: only this thread does it, and it will not come
   * back here before the end of the PC's game. */
  const uint64_t give_up = sceKernelGetProcessTimeWide() + REST_WAIT_US;
  while (context.stream.session_finalize_pending && sceKernelGetProcessTimeWide() < give_up) {
    host_finalize_deferred_session();
    if (context.stream.session_finalize_pending)
      sceKernelDelayThread(10 * 1000);
  }
  if (context.discovery_enabled)
    stop_discovery();
}

void ps5_wake(void) {
  if (!s_started || !s_resting)
    return;
  s_resting = false;
  start_search();
}

void ps5_stop(void) {
  if (!s_started)
    return;
  if (context.config_persist_pending) {
    config_serialize_async(&context.config);
    context.config_persist_pending = false;
  }
  config_writer_flush();
  stream_marker_clear();
  vita_log_module_shutdown();
}

void ps5_share(const ps5_shared *s) {
  bridge_shared = *s;
  if (!s_started)
    return;
  VitaChiakiConfig *c = &context.config;
  const bool same = c->circle_btn_confirm == s->circle_confirms && c->show_network_indicator == s->alerts &&
                    vita_stats_view(c) == s->stats;
  if (same)
    return;
  c->circle_btn_confirm = s->circle_confirms;
  c->show_network_indicator = s->alerts;
  vita_stats_view_set(c, s->stats);
  config_serialize_async(c);
}

int ps5_stats_now(void) {
  return vita_stats_view(&context.config);
}

/* ============================================================================
 * The consoles
 * ============================================================================ */

static const uint8_t NO_MAC[PS5_MAC_LEN] = {0};

VitaChiakiHost *bridge_host(const uint8_t mac[PS5_MAC_LEN]) {
  for (int i = 0; i < ui_cards_get_count(); i++) {
    const ConsoleCardInfo *card = ui_cards_get_card(i);
    if (card->host && memcmp(card->host->server_mac, mac, PS5_MAC_LEN) == 0)
      return card->host;
  }
  return NULL;
}

static int seconds_until(uint64_t at_us) {
  const uint64_t now = sceKernelGetProcessTimeWide();
  return at_us > now ? (int)((at_us - now + 999999ULL) / 1000000ULL) : 0;
}

/* The search has had the time to find what is there (a console answers within a second; the
 * packets go out again every few). */
#define SEARCH_SETTLED_US (3500 * 1000ULL)

static bool search_settled(void) {
  return !context.discovery_enabled || sceKernelGetProcessTimeWide() - s_search_since_us >= SEARCH_SETTLED_US;
}

static void describe(const ConsoleCardInfo *card, ps5_console *out) {
  memset(out, 0, sizeof(*out));
  const VitaChiakiHost *host = card->host;
  memcpy(out->mac, host->server_mac, PS5_MAC_LEN);
  snprintf(out->name, sizeof(out->name), "%s", card->name);
  out->ps5 = chiaki_target_is_ps5(host->target);
  out->here = !card->is_away;
  out->saved = card->is_saved;
  if (out->here || out->saved)
    snprintf(out->address, sizeof(out->address), "%.63s", host->hostname);
  const ConsoleNote *note = console_book_get(&context.config.console_book, host->server_mac);
  if (note && note->address[0]) {
    snprintf(out->internet, sizeof(out->internet), "%s", note->address);
    out->internet_kind = note->address_typed ? PS5_ADDRESS_TYPED : PS5_ADDRESS_LEARNT;
  }
  if (context.active_host == host && context.stream.rp_in_use_retry_pending) {
    out->state = PS5_RETRYING;
    out->wait_s = seconds_until(context.stream.rp_in_use_retry_at_us);
  } else if (context.active_host == host && takion_cooldown_gate_active()) {
    out->state = PS5_CLOSING;
    out->wait_s = seconds_until(context.stream.next_stream_allowed_us);
  } else if (out->here) {
    out->state = card->state == CONSOLE_CARD_STATE_STANDBY ? PS5_REST_MODE : PS5_READY;
  } else if (ui_cards_reachable_away(card)) {
    out->state = search_settled() ? PS5_AWAY : PS5_LOOKING;
  } else {
    out->state = search_settled() ? PS5_NOT_HERE : PS5_LOOKING;
  }
}

/* The list is read by each frame that shows it, while VitaPlay rebuilt it every ten seconds or
 * when a console came or went: twice a second is enough for its states to follow the console's. */
#define CARDS_EVERY_US (500 * 1000ULL)

int ps5_consoles(ps5_console *out, int max) {
  static uint64_t read_us = 0;
  if (!s_started)
    return 0;
  const uint64_t now = sceKernelGetProcessTimeWide();
  const bool due = read_us == 0 || now - read_us >= CARDS_EVERY_US;
  if (due)
    read_us = now;
  ui_cards_update_cache(due);
  int n = 0;
  for (int i = 0; i < ui_cards_get_count() && n < max; i++) {
    const ConsoleCardInfo *card = ui_cards_get_card(i);
    if (card && card->host)
      describe(card, &out[n++]);
  }
  return n;
}

int ps5_last_console(void) {
  const int count = ui_cards_get_count();
  int n = 0, found = -1;
  for (int i = 0; i < count; i++) {
    const ConsoleCardInfo *card = ui_cards_get_card(i);
    if (!card || !card->host)
      continue;
    if (memcmp(card->host->server_mac, context.config.last_console_mac, PS5_MAC_LEN) == 0)
      found = n;
    n++;
  }
  if (found < 0 && n == 1 && memcmp(context.config.last_console_mac, NO_MAC, PS5_MAC_LEN) == 0)
    found = 0;
  return found;
}

static void console_changed(void) {
  config_serialize_async(&context.config);
  ui_cards_update_cache(true);
}

bool ps5_rename(const uint8_t mac[PS5_MAC_LEN], const char *name) {
  char cut[CONSOLE_NAME_LEN];
  snprintf(cut, sizeof(cut), "%s", name);
  /* never half a letter */
  size_t len = strlen(cut);
  while (len > 0 && strlen(name) > len && ((unsigned char)name[len] & 0xC0) == 0x80)
    len--;
  cut[len] = '\0';
  if (!console_book_set_name(&context.config.console_book, mac, cut))
    return false;
  console_changed();
  return true;
}

bool ps5_set_internet(const uint8_t mac[PS5_MAC_LEN], const char *address) {
  while (*address == ' ')
    address++;
  char text[CONSOLE_ADDRESS_LEN];
  if (strlen(address) >= sizeof(text))
    return false;
  snprintf(text, sizeof(text), "%s", address);
  for (size_t len = strlen(text); len > 0 && text[len - 1] == ' '; len--)
    text[len - 1] = '\0';
  if (text[0] && !console_book_address_ok(text))
    return false;
  console_book_set_address(&context.config.console_book, mac, text, true);
  console_changed();
  return true;
}

bool ps5_forget(const uint8_t mac[PS5_MAC_LEN]) {
  const VitaChiakiHost *host = bridge_host(mac);
  if (!host || !host_remove_console(host))
    return false;
  ui_cards_update_cache(true);
  return true;
}

/* ============================================================================
 * Pairing
 * ============================================================================ */

static VitaChiakiHost *s_pairing = NULL; /* the console the code is for */
static VitaChiakiHost *s_probed = NULL;  /* the same, when the probe made it: ours to free */
static uint8_t s_paired_mac[PS5_MAC_LEN];
static bool s_paired = false;

static bool unpaired_and_seen(const VitaChiakiHost *host) {
  return host && (host->type & DISCOVERED) && host->discovery_state && !(host->type & REGISTERED);
}

static void describe_found(const VitaChiakiHost *host, ps5_found *out) {
  memset(out, 0, sizeof(*out));
  snprintf(out->name, sizeof(out->name), "%s", host->display_name[0] ? host->display_name : host->hostname);
  snprintf(out->address, sizeof(out->address), "%.63s", host->hostname);
  out->ps5 = chiaki_target_is_ps5(host->target);
  out->on = host->discovery_state_snapshot != CHIAKI_DISCOVERY_HOST_STATE_STANDBY;
}

int ps5_find(ps5_found *out, int max) {
  int count = 0;
  for (int i = 0; s_started && i < MAX_CONTEXT_HOSTS && count < max; i++) {
    const VitaChiakiHost *host = context.hosts[i];
    if (!unpaired_and_seen(host))
      continue;
    ps5_found one;
    describe_found(host, &one);
    int j = count++;
    while (j > 0 && ui_console_discovered_order_before(one.name, one.address, out[j - 1].name, out[j - 1].address)) {
      out[j] = out[j - 1];
      j--;
    }
    out[j] = one;
  }
  return count;
}

bool ps5_finding(void) {
  return context.discovery_enabled;
}

static void drop_probed(void) {
  if (s_probed) {
    discovery_probe_free_host(s_probed);
    s_probed = NULL;
  }
}

ps5_probe ps5_probe_start(const char *address) {
  drop_probed();
  return discovery_probe_start(address) ? PS5_PROBE_LOOKING : PS5_PROBE_BAD;
}

ps5_probe ps5_probe_poll(ps5_found *out) {
  if (s_probed) {
    describe_found(s_probed, out);
    return PS5_PROBE_FOUND;
  }
  switch (discovery_probe_poll()) {
    case DISCOVERY_PROBE_SEARCHING:
      return PS5_PROBE_LOOKING;
    case DISCOVERY_PROBE_FOUND:
      s_probed = discovery_probe_take_host();
      if (!s_probed)
        return PS5_PROBE_NOTHING;
      describe_found(s_probed, out);
      return PS5_PROBE_FOUND;
    default:
      discovery_probe_cancel();
      return PS5_PROBE_NOTHING;
  }
}

void ps5_probe_stop(void) {
  discovery_probe_cancel();
  drop_probed();
}

static bool choose(VitaChiakiHost *host) {
  s_pairing = host;
  s_paired = false;
  if (host)
    context.active_host = host;
  return host != NULL;
}

bool ps5_pair_found(const char *address) {
  for (int i = 0; i < MAX_CONTEXT_HOSTS; i++)
    if (unpaired_and_seen(context.hosts[i]) && strcmp(context.hosts[i]->hostname, address) == 0)
      return choose(context.hosts[i]);
  return choose(NULL);
}

bool ps5_pair_probed(void) {
  return choose(s_probed);
}

bool ps5_pair_again(const uint8_t mac[PS5_MAC_LEN]) {
  return choose(bridge_host(mac));
}

static ps5_pair pair_result(HostRegistrationResult result) {
  bool complete = true;
  switch (result) {
    case HOST_REGISTRATION_PAIRED:
      memcpy(s_paired_mac, s_pairing->server_mac, PS5_MAC_LEN);
      s_paired = true;
      if (s_probed) {
        discovery_probe_save_manual_host(s_probed, &complete);
        s_probed = NULL; /* the table of the paired consoles has it now */
      } else {
        discovery_probe_sync_credentials(s_pairing, &complete);
      }
      ui_cards_update_cache(true);
      return complete ? PS5_PAIR_DONE : PS5_PAIR_DONE_NOT_SAVED;
    case HOST_REGISTRATION_UNREACHABLE:
      return PS5_PAIR_UNREACHABLE;
    case HOST_REGISTRATION_TIMEOUT:
      return PS5_PAIR_TIMEOUT;
    case HOST_REGISTRATION_CANCELLED:
      return PS5_PAIR_CANCELLED;
    case HOST_REGISTRATION_NO_ACCOUNT_ID:
      return PS5_PAIR_NO_ACCOUNT;
    default:
      return PS5_PAIR_REFUSED;
  }
}

ps5_pair ps5_pair_start(uint32_t code) {
  if (!s_pairing)
    return PS5_PAIR_UNREACHABLE;
  HostRegistrationResult result;
  host_registration_take_result(&result, NULL, NULL, 0); /* one left by an attempt given up */
  context.active_host = s_pairing;
  if (host_register(s_pairing, (int)code) == 0)
    return PS5_PAIR_RUNNING;
  if (!host_registration_take_result(&result, NULL, NULL, 0))
    result = HOST_REGISTRATION_FAILED;
  return pair_result(result);
}

ps5_pair ps5_pair_poll(void) {
  HostRegistrationResult result;
  host_registration_poll();
  if (!host_registration_take_result(&result, NULL, NULL, 0))
    return host_registration_in_progress() ? PS5_PAIR_RUNNING : PS5_PAIR_REFUSED;
  return pair_result(result);
}

void ps5_pair_cancel(void) {
  host_registration_cancel();
}

int ps5_pair_which(void) {
  if (!s_paired)
    return -1;
  int n = 0;
  for (int i = 0; i < ui_cards_get_count(); i++) {
    const ConsoleCardInfo *card = ui_cards_get_card(i);
    if (!card || !card->host)
      continue;
    if (memcmp(card->host->server_mac, s_paired_mac, PS5_MAC_LEN) == 0)
      return n;
    n++;
  }
  return -1;
}

void ps5_pair_end(void) {
  drop_probed();
  s_pairing = NULL;
}

/* ============================================================================
 * To a game (ui_screens.c)
 * ============================================================================ */

/* The wake-up signal is sent again while a console in rest mode does not come up, and the wait
 * ends: a signal can be lost, and a console can be unplugged. */
#define WAKE_AGAIN_US (8 * 1000 * 1000ULL)
#define WAKE_GIVE_UP_US (75 * 1000 * 1000ULL)
#define WAKE_ERROR_HINT_US (7 * 1000 * 1000ULL)
static const char WAKE_FAILED[] = "Wake signal failed. Check pairing and network.";
static uint64_t s_wake_start_us = 0;
static uint64_t s_wake_sent_us = 0;

static bool s_had_game = false; /* since ps5_connect(): a picture was shown */
static ps5_end s_last_end = PS5_END_PLAYER;
static bool s_cancelled = false;

static bool wake_up(VitaChiakiHost *host, const char *reason, bool again) {
  LOGD("Wake request (%s)", reason);
  if (host_wakeup(host) == 0)
    return true;
  LOGE("Wake request failed (%s)", reason);
  if (!again)
    host_set_hint(host, WAKE_FAILED, true, WAKE_ERROR_HINT_US);
  return false;
}

ps5_go ps5_connect(const uint8_t mac[PS5_MAC_LEN], ps5_route route) {
  VitaChiakiHost *host = bridge_host(mac);
  if (!host || !(host->type & REGISTERED))
    return PS5_GO_FAILED;
  UiConnectFailure old;
  ui_connect_failure_take(&old); /* of a try long gone */
  if (ui_state_connection_thread_active() || context.stream.session_finalize_pending || context.stream.session_init)
    return PS5_GO_CLOSING;
  context.active_host = host;
  if (takion_cooldown_gate_active())
    return PS5_GO_CLOSING;
  /* A press of the player's cancels a retry that waits, and earns a new one. */
  context.stream.rp_in_use_retry_pending = false;
  context.stream.rp_in_use_retry_used = false;
  context.stream.route_retry_pending = false;
  context.stream.pending_start_cause = HOST_START_CONNECT;
  context.stream.disconnect_reason[0] = '\0';
  context.stream.disconnect_banner_until_us = 0;
  s_had_game = false;
  s_cancelled = false;
  s_last_end = PS5_END_PLAYER;

  const HostRoute first = host_route_prepare(host, (HostRoute)route);
  if (first == HOST_ROUTE_AUTO) {
    host_route_post_failure(host);
    return PS5_GO_FAILED;
  }
  vita_clocks_apply(context.config.speed);
  ui_set_vblank_wait(true); /* as the menus left it; the PC's engine changes it without telling this one */
  const bool at_rest = (host->type & DISCOVERED) && host->discovery_state &&
                       host->discovery_state_snapshot == CHIAKI_DISCOVERY_HOST_STATE_STANDBY;
  if (at_rest && first == HOST_ROUTE_LOCAL) {
    ui_connection_begin(UI_CONNECTION_STAGE_WAKING, first);
    s_wake_start_us = s_wake_sent_us = sceKernelGetProcessTimeWide();
    if (wake_up(host, "cross-standby", false))
      return PS5_GO;
    ui_connection_cancel();
    return PS5_GO_FAILED;
  }
  ui_connection_begin(first == HOST_ROUTE_DIRECT ? UI_CONNECTION_STAGE_LOOKING : UI_CONNECTION_STAGE_CONNECTING,
                      first);
  if (!start_connection_thread(host)) {
    ui_connection_cancel();
    return PS5_GO_CLOSING;
  }
  ui_state_set_waking_wait_for_stream_us(sceKernelGetProcessTimeWide());
  return PS5_GO;
}

void ps5_cancel(void) {
  LOGD("Connection cancelled by user");
  s_cancelled = true;
  context.stream.rp_in_use_retry_pending = false;
  context.stream.route_retry_pending = false;
  const bool reconnecting = context.stream.reconnect_overlay_active || context.stream.recovery_active;
  host_cancel_stream_request();
  if (reconnecting)
    host_recovery_abort("the player gave up");
  ui_connection_cancel();
}

/* A console that wakes up: the connection starts as soon as it answers. */
static void wake_tick(void) {
  VitaChiakiHost *host = context.active_host;
  if (ui_connection_stage() != UI_CONNECTION_STAGE_WAKING || !host || ui_state_connection_thread_active())
    return;
  const bool ready = (host->type & REGISTERED) && !(host->discovery_state && host->discovery_state_snapshot ==
                                                                                 CHIAKI_DISCOVERY_HOST_STATE_STANDBY);
  if (ready && !context.stream.session_init) {
    if (takion_cooldown_gate_active())
      return;
    LOGD("Console awake, preparing stream startup");
    ui_connection_set_stage(UI_CONNECTION_STAGE_CONNECTING);
    if (!start_connection_thread(host)) {
      ui_connection_cancel();
      return;
    }
    ui_state_set_waking_wait_for_stream_us(sceKernelGetProcessTimeWide());
    return;
  }
  if (s_wake_start_us == 0)
    return;
  const uint64_t now = sceKernelGetProcessTimeWide();
  if (now - s_wake_start_us >= WAKE_GIVE_UP_US) {
    LOGD("The console did not wake up; giving up");
    s_wake_start_us = 0;
    host_route_note(HOST_ROUTE_LOCAL, ROUTE_ASLEEP);
    host_route_post_failure(host);
    ui_connection_cancel();
  } else if (now - s_wake_sent_us >= WAKE_AGAIN_US) {
    s_wake_sent_us = now;
    wake_up(host, "still-standby", true);
  }
}

/* What the threads of a session prepared and only this thread may do: VitaPlay's draw_ui(),
 * before its drawing. */
static void retries(void) {
  if (context.stream.session_finalize_pending)
    host_finalize_deferred_session();

  const uint64_t now = sceKernelGetProcessTimeWide();
  /* The console was still busy with the last session: one more try, by itself. */
  if (context.stream.rp_in_use_retry_pending && now >= context.stream.rp_in_use_retry_at_us &&
      context.active_host && !context.stream.session_init && !ui_state_connection_thread_active()) {
    context.stream.rp_in_use_retry_pending = false;
    context.stream.rp_in_use_retry_used = true;
    host_route_repeat(context.stream.rp_in_use_retry_route);
    ui_connection_begin(UI_CONNECTION_STAGE_CONNECTING, context.stream.rp_in_use_retry_route);
    if (!start_connection_thread(context.active_host))
      ui_connection_cancel();
  }
  /* A session ended before its first picture and the plan has another route (host_quit.c). */
  if (context.stream.route_retry_pending && !context.stream.session_finalize_pending &&
      !context.stream.session_init && !ui_state_connection_thread_active() &&
      now >= context.stream.route_retry_at_us) {
    context.stream.route_retry_pending = false;
    if (!context.active_host || !start_connection_thread(context.active_host))
      ui_connection_cancel();
  }
  if (!context.stream.is_streaming && !context.stream.session_init && !context.stream.session_finalize_pending &&
      !ui_state_connection_thread_active())
    stream_marker_clear();
  host_route_ui_tick();
  bridge_passcode_tick();
  ui_keyboard_tick();
}

/* The connection after a loss (GH #272): never before the old session is joined and gone. */
static void recovery(void) {
  if (!context.stream.recovery_active || !context.stream.loss_retry_pending ||
      context.stream.session_finalize_pending || context.stream.session_init ||
      ui_state_connection_thread_active() || sceKernelGetProcessTimeWide() < context.stream.loss_retry_ready_us)
    return;
  context.stream.loss_retry_pending = false;
  if (!context.active_host) {
    host_recovery_abort("no active host for fallback connect");
    return;
  }
  host_route_repeat(context.stream.last_route);
  LOGD("Restarting stream after transport/packet-loss fallback attempt %u/%u at %u kbps",
       context.stream.loss_retry_attempts, LOSS_RETRY_MAX_ATTEMPTS, context.stream.recovery_bitrate_kbps);
  if (!start_connection_thread(context.active_host))
    host_recovery_abort("could not start connection thread for fallback connect");
}

/* Out of a game: what was learnt is saved, and the sign-in is kept alive once a minute. */
static void upkeep(void) {
  if (context.config_persist_pending) {
    config_serialize_async(&context.config);
    context.config_persist_pending = false;
  }
  psn_background_refresh_poll();
  static uint64_t last_check = 0;
  const time_t t = time(NULL);
  if (t == (time_t)-1)
    return;
  if (last_check == 0)
    last_check = s_startup_unix;
  if ((uint64_t)t - last_check >= 60) {
    last_check = (uint64_t)t;
    psn_background_refresh_begin(PSN_REFRESH_IDLE, NULL);
  }
}

static void note_end(void) {
  const char *reason = context.stream.disconnect_reason;
  if (!s_had_game || s_cancelled || !context.stream.disconnect_banner_until_us || !reason[0])
    s_last_end = PS5_END_PLAYER;
  else if (strstr(reason, "sleep mode"))
    s_last_end = PS5_END_SLEEP;
  else if (strcmp(reason, "Console disconnected") == 0)
    s_last_end = PS5_END_CONSOLE;
  else
    s_last_end = PS5_END_LOST;
}

ps5_end ps5_last_end(void) {
  return s_last_end;
}

ps5_phase ps5_tick(void) {
  static bool was_streaming = false;
  static ps5_phase last = PS5_IDLE;
  if (!s_started)
    return PS5_IDLE;
  retries();
  if (context.stream.is_streaming) {
    was_streaming = true;
    s_had_game = true;
    stream_keyboard_tick();
  } else if (was_streaming) {
    was_streaming = false;
    stream_keyboard_stop();
  }
  recovery();

  ps5_phase phase;
  if (context.stream.is_streaming) {
    phase = PS5_PLAYING;
  } else {
    upkeep();
    /* The menus' own frames: the wait for the refresh and the smoothing of edges, which the
     * game's picture may have turned off. */
    if (!ui_vblank_wait_is_on())
      ui_set_vblank_wait(true);
    vita2d_set_smoothing(1);
    if (context.stream.reconnect_overlay_active) {
      phase = PS5_RECONNECTING;
    } else {
      if (ui_connection_overlay_active())
        wake_tick();
      phase = ui_connection_overlay_active() || context.stream.rp_in_use_retry_pending ? PS5_CONNECTING : PS5_IDLE;
    }
  }
  if (phase == PS5_IDLE && last != PS5_IDLE)
    note_end();
  last = phase;
  return phase;
}

void ps5_picture(void) {
  /* The game's picture is the only thing shown without the wait for the refresh, but for Smooth,
   * which shows one picture per refresh and is paced by it. "As VitaRPS5" keeps the waiting read
   * of the buttons that paced VitaRPS5's loop. */
  const bool smooth = context.config.display_mode == VITA_DISPLAY_MODE_SMOOTH;
  if (context.config.display_mode == VITA_DISPLAY_MODE_CURRENT) {
    SceCtrlData ctrl;
    sceCtrlReadBufferPositive(0, &ctrl, 1);
  }
  if (ui_vblank_wait_is_on() != smooth)
    ui_set_vblank_wait(smooth);
  if (smooth && context.config.smooth_late_draw && vita_video_late_draw_possible())
    vita_video_late_draw_pass();
  else if (!vita_video_render_latest_frame())
    sceKernelDelayThread(1000);
  host_metrics_update_latency();
  vitamic_ui_tick();
  ui_mic_tick();
}

/* ============================================================================
 * What the screens of a connection say
 * ============================================================================ */

void ps5_progress_now(ps5_progress *out) {
  memset(out, 0, sizeof(*out));
  static const struct {
    ps5_step step;
    int stage;
  } STAGES[] = {
      [UI_CONNECTION_STAGE_NONE] = {PS5_STEP_FIND, 0},
      [UI_CONNECTION_STAGE_LOOKING] = {PS5_STEP_FIND, 1},
      [UI_CONNECTION_STAGE_WAKING] = {PS5_STEP_WAKE, 1},
      [UI_CONNECTION_STAGE_PSN_AUTH] = {PS5_STEP_FIND, 1},
      [UI_CONNECTION_STAGE_PSN_FETCH_DEVICES] = {PS5_STEP_FIND, 2},
      [UI_CONNECTION_STAGE_PSN_CREATE_SESSION] = {PS5_STEP_LINK, 3},
      [UI_CONNECTION_STAGE_CONNECTING] = {PS5_STEP_LINK, 4},
      [UI_CONNECTION_STAGE_PSN_PUNCH_CTRL] = {PS5_STEP_LINK, 5},
      [UI_CONNECTION_STAGE_PSN_PUNCH_DATA] = {PS5_STEP_LINK, 6},
      [UI_CONNECTION_STAGE_STARTING_STREAM] = {PS5_STEP_PICTURE, 7},
  };
  const unsigned stage = (unsigned)ui_connection_stage();
  out->stages = 8;
  if (stage < sizeof(STAGES) / sizeof(STAGES[0])) {
    out->step = STAGES[stage].step;
    out->stage = STAGES[stage].stage;
  }
  out->route = (ps5_route)ui_connection_get_route();
  if (context.stream.rp_in_use_retry_pending)
    out->wait_s = seconds_until(context.stream.rp_in_use_retry_at_us);
  else if (ui_connection_overlay_active() && !ui_state_connection_thread_active() && takion_cooldown_gate_active())
    out->wait_s = seconds_until(context.stream.next_stream_allowed_us);
}

void ps5_reconnecting(int *attempt, int *of, int *seconds) {
  *attempt = (int)context.stream.loss_retry_attempts;
  *of = LOSS_RETRY_MAX_ATTEMPTS;
  const uint64_t since = context.stream.reconnect_overlay_start_us;
  *seconds = since ? (int)((sceKernelGetProcessTimeWide() - since) / 1000000ULL) : 0;
}

bool ps5_take_failure(ps5_failure *out) {
  UiConnectFailure f;
  memset(out, 0, sizeof(*out));
  if (!ui_connect_failure_take(&f))
    return false;
  snprintf(out->name, sizeof(out->name), "%s", f.name);
  out->ps5 = f.ps5;
  if (context.active_host) {
    memcpy(out->mac, context.active_host->server_mac, PS5_MAC_LEN);
    out->ps5 = chiaki_target_is_ps5(context.active_host->target);
  }
  if (f.has_report) {
    out->why = PS5_WHY_ROUTES;
    for (int i = 0; i < PS5_ROUTES; i++)
      out->tries[i] = (ps5_try)f.report.outcome[i];
    return true;
  }
  static const struct {
    const char *text;
    ps5_why why;
  } KNOWN[] = {
      {"Remote Play already active", PS5_WHY_BUSY},
      {"Remote Play crashed", PS5_WHY_CRASHED},
      {"Could not reconnect", PS5_WHY_NOT_BACK},
      {"Wake signal failed", PS5_WHY_WAKE},
  };
  out->why = PS5_WHY_OTHER;
  for (size_t i = 0; i < sizeof(KNOWN) / sizeof(KNOWN[0]); i++)
    if (strstr(f.reason, KNOWN[i].text))
      out->why = KNOWN[i].why;
  snprintf(out->detail, sizeof(out->detail), "%s", f.reason);
  return true;
}

/* ============================================================================
 * The passcode of the PS5's profile (ui_passcode.c)
 * ============================================================================ */

static uint8_t s_code[4];
static bool s_code_known = false;
static ps5_code s_code_asked = PS5_CODE_NO;

static void send_code(void) {
  context.stream.passcode_wanted = false;
  const ChiakiErrorCode err = chiaki_session_set_login_pin(&context.stream.session, s_code, sizeof(s_code));
  LOGD("PASSCODE/SENT result=%d", (int)err);
  s_code_asked = PS5_CODE_NO;
}

void bridge_passcode_tick(void) {
  if (!context.stream.passcode_wanted) {
    s_code_asked = PS5_CODE_NO;
    return;
  }
  if (s_code_asked != PS5_CODE_NO)
    return;
  if (context.stream.passcode_wrong)
    ps5_passcode_forget();
  if (s_code_known) {
    LOGD("PASSCODE/ASKED answered from this game's");
    send_code();
    return;
  }
  LOGD("PASSCODE/ASKED again=%d", context.stream.passcode_wrong);
  s_code_asked = context.stream.passcode_wrong ? PS5_CODE_WRONG : PS5_CODE_WANTED;
}

ps5_code ps5_passcode_wanted(void) {
  return s_code_asked;
}

void ps5_passcode_send(const char digits[4]) {
  memcpy(s_code, digits, sizeof(s_code));
  s_code_known = true;
  if (context.stream.passcode_wanted)
    send_code();
}

void ps5_passcode_forget(void) {
  memset(s_code, 0, sizeof(s_code));
  s_code_known = false;
}

/* ============================================================================
 * Sessions
 * ============================================================================ */

int ps5_sessions(ps5_session *out, int max) {
  SessionRecord *all = malloc(sizeof(SessionRecord) * (size_t)max);
  if (!all)
    return 0;
  const int count = session_history_load(VITAPLAY_SESSIONS_FILE, all, max);
  for (int i = 0; i < count; i++) {
    const SessionRecord *r = &all[i];
    out[i] = (ps5_session){.date = r->date, .hhmm = r->hhmm, .minutes = r->minutes, .delay_ms = r->delay_ms,
                           .shown_x10 = r->shown_x10, .freezes = r->freezes, .height = r->height, .fps = r->fps,
                           .round_trip_ms = r->rtt_ms, .start_kbps = r->start_kbps, .end_kbps = r->end_kbps,
                           .cause = r->cause, .internet = r->internet != 0};
    snprintf(out[i].console, sizeof(out[i].console), "%s", r->console);
  }
  free(all);
  return count;
}

uint32_t ps5_sessions_version(void) {
  return session_history_changes();
}
