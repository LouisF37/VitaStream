/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * A code for the camera of a phone: the report of a session, the page of a sign-in.
 */
#pragma once

#include <stdbool.h>

/* The text the next qr_draw() shows, kept until another; false when it is too long
 * (about 800 characters). */
bool qr_set(const char *text);
/* In a square of `box` pixels, dark on white whatever the theme: what a camera reads
 * best. */
void qr_draw(float x, float y, int box);
