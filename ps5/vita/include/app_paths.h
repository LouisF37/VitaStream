// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
/*
 * Where the PS5 engine keeps its files: a folder of its own inside VitaStream's, so that nothing
 * of VitaPlay's or VitaRPS5's is ever written. On the first launch it only reads their settings
 * file once, to copy it (legacy_import.c): VitaPlay's when there is one, else VitaRPS5's.
 */
#pragma once

/* Must match TITLE_ID in the CMakeLists.txt at the root of the repository. */
#define VITAPLAY_TITLE_ID "VSTRM0001"
#define VITAPLAY_DATA_DIR "ux0:data/vitastream/ps5"
#define VITAPLAY_LOG_DIR "ux0:data/vitastream/ps5/logs"
/* One line per stream, for the Sessions page (session_history.h). */
#define VITAPLAY_SESSIONS_FILE "ux0:data/vitastream/ps5/sessions.txt"
/* There while a game runs (stream_marker.h). */
#define VITAPLAY_STREAM_MARKER "ux0:data/vitastream/ps5/in-game"
/* The settings read once by the first-launch import, the first that exists. */
#define PS5_IMPORT_VITAPLAY_CFG "ux0:data/VitaPlay/chiaki.toml"
#define PS5_IMPORT_VITAPLAY_SESSIONS "ux0:data/VitaPlay/sessions.txt"
#define PS5_IMPORT_VITARPS5_CFG "ux0:data/vita-chiaki/chiaki.toml"
