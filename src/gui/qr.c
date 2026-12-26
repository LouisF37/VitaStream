/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * See qr.h.
 */
#include "qr.h"
#include "theme.h"

#include "qrcodegen.h"

#include <stdint.h>

#define QR_VERSION 25   /* 117 squares a side, 997 characters: the page of a sign-in takes about 400 */

static uint8_t code[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_VERSION)];
static bool have_code = false;

bool qr_set(const char *text) {
  static uint8_t work[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_VERSION)];
  have_code = text[0] && qrcodegen_encodeText(text, work, code, qrcodegen_Ecc_LOW, 1, QR_VERSION, qrcodegen_Mask_AUTO, true);
  return have_code;
}

void qr_draw(float x, float y, int box) {
  theme_rounded_rect(x, y, box, box, 14, RGBA8(255, 255, 255, 255));
  if (!have_code)
    return;
  int size = qrcodegen_getSize(code), dot = box / (size + 6);   /* whole pixels, three squares of margin at least */
  if (dot < 1)
    dot = 1;
  float left = x + (box - size * dot) / 2, top = y + (box - size * dot) / 2;
  for (int row = 0; row < size; row++) {
    for (int col = 0; col < size; col++) {
      int run = 0;
      while (col + run < size && qrcodegen_getModule(code, col + run, row))
        run++;
      if (run)
        theme_rect(left + col * dot, top + row * dot, run * dot, dot, RGBA8(12, 12, 14, 255));
      col += run;
    }
  }
}
