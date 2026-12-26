// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
/*
 * What the files of the bridge share (api/ps5_engine.h is what they give to the app).
 */
#pragma once

#include "context.h"
#include "ps5_engine.h"

/* The paired console with this address, as listed now; NULL when it is gone. */
VitaChiakiHost *bridge_host(const uint8_t mac[PS5_MAC_LEN]);

/* The passcode of the PS5's profile: once a turn. */
void bridge_passcode_tick(void);


/* What the settings the app shares say. */
extern ps5_shared bridge_shared;
