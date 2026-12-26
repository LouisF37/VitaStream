/*
 * This file is part of VitaStream.
 * SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
 *
 * The two backgrounds of VitaPlay, beside VitaMoon's skies: Light, a thread of light
 * on near-black, and the waves of VitaRPS5 (by its author). Each comes in five
 * colours. They are drawn from vertices computed 30 times a second, without a picture.
 */
#pragma once

#include "theme.h"

#include <stdbool.h>

enum { WAVES_LIGHT, WAVES_VITARPS5 };
/* The colours, in the order of the setting. */
enum { WAVES_OCEAN, WAVES_EMBER, WAVES_ORCHID, WAVES_MOSS, WAVES_GRAPHITE, WAVES_COLORS };

/* English name of a colour, to translate with tr(). */
const char *waves_color_name(int color);
/* What the menus take from it. */
void waves_palette(int color, theme_palette *out);
/* Over the whole screen, in an open frame; moving: false holds it still. */
void waves_draw(int scene, int color, bool moving);
