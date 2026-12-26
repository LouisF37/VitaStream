/*
 * This file is part of VitaStream.
 * SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
 *
 * See waves.h. From VitaPlay's ui_background.c, ui_bg_scenes.c and ui_theme.c; the
 * waves are those of VitaRPS5.
 *
 * Every shape is a list or a strip of triangles with a colour at each corner, so a
 * gradient is an interpolation: a soft glow is a band of rows across a curve, each
 * with its opacity, and a thin line a band whose outer rows are transparent. The
 * vertices are computed into static arrays when they are due, then copied into
 * vita2d's pool of the frame. Nothing is allocated.
 */
#include "waves.h"
#include "../graphics.h"
#include "../i18n.h"

#include <psp2/kernel/processmgr.h>

#include <math.h>
#include <stdint.h>
#include <string.h>

#define SCREEN_W 960.0f
#define SCREEN_H 544.0f
#define TWO_PI   6.2831853f
#define DEPTH    0.5f

typedef struct {
  uint8_t r, g, b;
} rgb;

typedef struct {
  const char *name;
  rgb top, middle, bottom;    /* the sky behind the waves */
  rgb ribbon[3];
  rgb horizon, ink, deep, accent, accent_hi;
} waves_color;

static const waves_color k_colors[WAVES_COLORS] = {
  [WAVES_OCEAN] = {N_("Ocean"),
    {6, 32, 74}, {15, 69, 133}, {36, 95, 156},
    {{150, 205, 255}, {100, 180, 240}, {190, 220, 255}},
    {160, 210, 255}, {2, 5, 14}, {6, 12, 28}, {109, 180, 255}, {160, 205, 255}},
  [WAVES_EMBER] = {N_("Ember"),
    {52, 15, 4}, {133, 42, 15}, {158, 64, 36},
    {{255, 173, 148}, {239, 130, 97}, {255, 204, 189}},
    {255, 181, 158}, {16, 5, 2}, {29, 12, 6}, {255, 142, 107}, {255, 181, 158}},
  [WAVES_ORCHID] = {N_("Orchid"),
    {47, 5, 61}, {104, 15, 133}, {127, 36, 158},
    {{228, 148, 255}, {204, 97, 239}, {238, 189, 255}},
    {231, 158, 255}, {12, 2, 16}, {24, 6, 29}, {218, 107, 255}, {231, 158, 255}},
  [WAVES_MOSS] = {N_("Moss"),
    {3, 33, 13}, {10, 92, 37}, {25, 108, 52},
    {{148, 255, 184}, {97, 239, 145}, {189, 255, 211}},
    {158, 255, 190}, {2, 16, 7}, {6, 29, 14}, {107, 255, 156}, {158, 255, 190}},
  [WAVES_GRAPHITE] = {N_("Graphite"),
    {25, 27, 31}, {67, 70, 81}, {90, 93, 104},
    {{195, 198, 208}, {160, 164, 177}, {218, 220, 226}},
    {201, 204, 212}, {8, 9, 10}, {16, 17, 19}, {172, 177, 190}, {201, 204, 212}},
};

static const waves_color *color_of(int color) {
  return &k_colors[color >= 0 && color < WAVES_COLORS ? color : WAVES_OCEAN];
}

const char *waves_color_name(int color) {
  return color_of(color)->name;
}

static unsigned int paint(rgb c, float alpha) {
  int a = (int)(alpha * 255.0f + 0.5f);
  return RGBA8(c.r, c.g, c.b, a < 0 ? 0 : a > 255 ? 255 : a);
}

void waves_palette(int color, theme_palette *out) {
  const waves_color *c = color_of(color);
  *out = (theme_palette){
    .text2 = RGBA8(0xDD, 0xE3, 0xF0, 0xFF), .text3 = RGBA8(0xB3, 0xBD, 0xD2, 0xFF),
    .accent = paint(c->accent, 1), .accent_hi = paint(c->accent_hi, 1),
    .ink = paint(c->ink, 1), .panel = paint(c->deep, 200 / 255.0f),
    .sky_top = paint(c->top, 1), .sky_bottom = paint(c->bottom, 1),
  };
}

/* ---------------- drawing ---------------- */

static void draw_points(SceGxmPrimitiveType mode, const vita2d_color_vertex *from, unsigned int count) {
  size_t bytes = count * sizeof(vita2d_color_vertex);
  vita2d_color_vertex *to = vita2d_pool_memalign(bytes, sizeof(vita2d_color_vertex));
  if (!to)
    return;   /* the frame's memory is full: this shape is left out */
  memcpy(to, from, bytes);
  for (unsigned int i = 0; i < count; i++)
    to[i].color = theme_color(to[i].color);   /* fades with the page */
  vita2d_draw_array(mode, to, count);
}

static vita2d_color_vertex point(float x, float y, unsigned int color) {
  return (vita2d_color_vertex){x, y, DEPTH, color};
}

/* ---------------- the waves of VitaRPS5 ---------------- */

/* The formulas of its author; times are in milliseconds. */
#define RIBBONS       5
#define COLUMNS       69             /* every 15 px, from -30 to 990 */
#define DUST          36
#define FAN           32             /* triangles of the glow at the horizon */
#define SKY_POINTS    (2 * 6 + FAN * 3)

static vita2d_color_vertex sky[SKY_POINTS];
static vita2d_color_vertex ribbon_fill[RIBBONS][COLUMNS * 2], ribbon_line[RIBBONS][COLUMNS * 2];
static vita2d_color_vertex dust[DUST * 6];
static vita2d_color_vertex shade_right[6], shade_left[6], shade_ends[8];

static void sky_band(vita2d_color_vertex *out, float y0, unsigned int c0, float y1, unsigned int c1) {
  out[0] = point(0, y0, c0);
  out[1] = point(SCREEN_W, y0, c0);
  out[2] = point(0, y1, c1);
  out[3] = point(SCREEN_W, y0, c0);
  out[4] = point(SCREEN_W, y1, c1);
  out[5] = point(0, y1, c1);
}

static void build_sky(const waves_color *c) {
  const float middle = SCREEN_H * 0.55f, cx = 560, cy = 520, r = 520;
  sky_band(&sky[0], 0, paint(c->top, 1), middle, paint(c->middle, 1));
  sky_band(&sky[6], middle, paint(c->middle, 1), SCREEN_H, paint(c->bottom, 1));
  for (int i = 0; i < FAN; i++) {
    float a = TWO_PI * i / FAN, b = TWO_PI * (i + 1) / FAN;
    sky[12 + i * 3] = point(cx, cy, paint(c->horizon, 0.28f));
    sky[13 + i * 3] = point(cx + cosf(a) * r, cy + sinf(a) * r, paint(c->horizon, 0));
    sky[14 + i * 3] = point(cx + cosf(b) * r, cy + sinf(b) * r, paint(c->horizon, 0));
  }
}

/* Darker edges, so that the text of the menus reads as well on the brightest colour. */
static void build_shade(const waves_color *c) {
  static const rgb black = {0, 0, 0};
  const struct { float y, a; } ends[4] = {{0, 0.32f}, {SCREEN_H * 0.20f, 0}, {SCREEN_H * 0.82f, 0}, {SCREEN_H, 0.40f}};
  for (int i = 0; i < 4; i++)
    for (int side = 0; side < 2; side++)
      shade_ends[i * 2 + side] = point(side * SCREEN_W, ends[i].y, paint(black, ends[i].a));
  const struct { float x, a; } left[3] = {{0, 0.55f}, {SCREEN_W * 0.50f, 0.38f}, {SCREEN_W * 0.70f, 0}},
                               right[3] = {{SCREEN_W * 0.38f, 0}, {SCREEN_W * 0.62f, 0.34f}, {SCREEN_W, 0.50f}};
  for (int i = 0; i < 3; i++) {
    for (int side = 0; side < 2; side++) {
      shade_left[i * 2 + side] = point(left[i].x, side * SCREEN_H, paint(c->ink, left[i].a));
      shade_right[i * 2 + side] = point(right[i].x, side * SCREEN_H, paint(c->ink, right[i].a));
    }
  }
}

/* A ribbon is clear at both sides of the screen, full between 30 % and 70 % of it. */
static float ribbon_fade(float x) {
  float u = x / SCREEN_W;
  if (u <= 0.0f || u >= 1.0f)
    return 0.0f;
  if (u < 0.3f)
    return u / 0.3f;
  return u < 0.7f ? 1.0f - (u - 0.3f) / 0.4f * 0.1f : 0.9f * (1.0f - u) / 0.3f;
}

static void build_ribbon(int i, float t, const waves_color *c) {
  static const rgb white = {255, 255, 255};
  const float k = (float)i / (RIBBONS - 1), fi = (float)i;
  const float amp = 40.0f + k * 60.0f, speed = 0.00014f + k * 0.00022f, base = 310.0f + fi * 28.0f - k * 20.0f;
  const float alpha = 0.07f + k * 0.15f, line = (1.0f + k) * 0.5f;
  const unsigned int line_color = paint(white, 0.05f + k * 0.16f);
  for (int n = 0; n < COLUMNS; n++) {
    float x = -30.0f + n * 15.0f;
    float y = base + sinf(x * 0.0048f + t * speed * 1.3f + fi * 1.7f) * amp + sinf(x * 0.011f - t * speed + fi) * amp * 0.28f;
    float thick = 34.0f + k * 34.0f + sinf(x * 0.0038f + fi + t * 0.0002f) * (16.0f + k * 20.0f);
    float mid = y + sinf(x * 0.02f + t * 0.0005f + fi) * thick * 0.1f;
    unsigned int fill = paint(c->ribbon[i % 3], alpha * ribbon_fade(x) * 1.4f);
    ribbon_fill[i][n * 2] = point(x, y - thick / 2, fill);
    ribbon_fill[i][n * 2 + 1] = point(x, y + thick / 2, fill);
    ribbon_line[i][n * 2] = point(x, mid - line, line_color);
    ribbon_line[i][n * 2 + 1] = point(x, mid + line, line_color);
  }
}

static void build_dust(float t) {
  static const rgb white = {255, 255, 255};
  for (int i = 0; i < DUST; i++) {
    float r = 0.5f + (float)((i * 37) % 10) / 12.0f, phase = i * 1.3f;
    float x = fmodf((float)((i * 9301 + 49297) % 233280) / 233280.0f * SCREEN_W + t * 0.004f * r, SCREEN_W);
    float y = (float)((i * 7919 + 1013) % 233280) / 233280.0f * SCREEN_H + sinf(t * 0.0004f + phase) * 6.0f;
    unsigned int c = paint(white, (0.3f + 0.3f * sinf(t * 0.0012f + phase)) * 0.5f);
    vita2d_color_vertex *q = &dust[i * 6];
    q[0] = point(x - r, y - r, c);
    q[1] = point(x + r, y - r, c);
    q[2] = point(x - r, y + r, c);
    q[3] = q[1];
    q[4] = point(x + r, y + r, c);
    q[5] = q[2];
  }
}

static void draw_waves(void) {
  draw_points(SCE_GXM_PRIMITIVE_TRIANGLES, sky, SKY_POINTS);
  for (int i = 0; i < RIBBONS; i++) {
    draw_points(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, ribbon_fill[i], COLUMNS * 2);
    draw_points(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, ribbon_line[i], COLUMNS * 2);
  }
  draw_points(SCE_GXM_PRIMITIVE_TRIANGLES, dust, DUST * 6);
  draw_points(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, shade_ends, 8);
  draw_points(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, shade_left, 6);
  draw_points(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, shade_right, 6);
}

/* ---------------- Light ---------------- */

/* The shapes of the scene, one after the other. */
#define MESH_POINTS 1400
#define MESH_DRAWS  8
static vita2d_color_vertex mesh[MESH_POINTS];
static struct {
  SceGxmPrimitiveType mode;
  int first, count;
} mesh_draw[MESH_DRAWS];
static int mesh_points, mesh_draws;

static void put(float x, float y, unsigned int color) {
  if (mesh_points < MESH_POINTS)
    mesh[mesh_points++] = point(x, y, color);
}

static void shape_end(SceGxmPrimitiveType mode, int first) {
  if (mesh_draws == MESH_DRAWS || mesh_points == first)
    return;
  mesh_draw[mesh_draws].mode = mode;
  mesh_draw[mesh_draws].first = first;
  mesh_draw[mesh_draws++].count = mesh_points - first;
}

/* The points of a curve, with the direction across it. */
#define CURVE_MAX 40
static float curve_x[CURVE_MAX], curve_y[CURVE_MAX], across_x[CURVE_MAX], across_y[CURVE_MAX];
static int curve_n;

static void curve(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, int n) {
  curve_n = n;
  for (int i = 0; i < n; i++) {
    float s = (float)i / (n - 1), u = 1.0f - s;
    curve_x[i] = u * u * u * x0 + 3 * u * u * s * x1 + 3 * u * s * s * x2 + s * s * s * x3;
    curve_y[i] = u * u * u * y0 + 3 * u * u * s * y1 + 3 * u * s * s * y2 + s * s * s * y3;
  }
  for (int i = 0; i < n; i++) {
    int a = i > 0 ? i - 1 : i, b = i < n - 1 ? i + 1 : i;
    float dx = curve_x[b] - curve_x[a], dy = curve_y[b] - curve_y[a], l = sqrtf(dx * dx + dy * dy);
    if (l < 1e-6f)
      l = 1.0f;
    across_x[i] = -dy / l;
    across_y[i] = dx / l;
  }
}

/* Rows along the curve, at these distances from it and with these opacities. */
static void band(const float *at, const float *alpha, int count, rgb color, float strength) {
  int first = mesh_points;
  for (int k = 0; k + 1 < count; k++) {
    unsigned int a = paint(color, strength * alpha[k]), b = paint(color, strength * alpha[k + 1]);
    for (int i = 0; i < curve_n; i++) {
      float x = curve_x[i] + across_x[i] * at[k], y = curve_y[i] + across_y[i] * at[k];
      if (k > 0 && i == 0)
        put(x, y, a);   /* joins the row before: triangles without a surface */
      put(x, y, a);
      put(curve_x[i] + across_x[i] * at[k + 1], curve_y[i] + across_y[i] * at[k + 1], b);
    }
    if (k + 2 < count && mesh_points > first && mesh_points < MESH_POINTS) {
      mesh[mesh_points] = mesh[mesh_points - 1];
      mesh_points++;
    }
  }
  shape_end(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, first);
}

static void fill_right(float alpha) {
  static const rgb white = {255, 255, 255};
  int first = mesh_points;
  for (int i = 0; i < curve_n; i++) {
    put(curve_x[i], curve_y[i], paint(white, alpha));
    put(980, curve_y[i], paint(white, alpha));
  }
  shape_end(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, first);
}

/* From #12151C to #08090C along a line at 160 degrees, reached at 70 % of it. */
static unsigned int dusk(float x, float y) {
  const float angle = 160.0f * TWO_PI / 360.0f, dx = sinf(angle), dy = -cosf(angle);
  const float length = fabsf(SCREEN_W * dx) + fabsf(SCREEN_H * dy);
  float t = ((x - SCREEN_W / 2) * dx + (y - SCREEN_H / 2) * dy) / length + 0.5f;
  t = t < 0 ? 0 : t / 0.7f > 1 ? 1 : t / 0.7f;
  return RGBA8((int)(0x12 + (0x08 - 0x12) * t + 0.5f), (int)(0x15 + (0x09 - 0x15) * t + 0.5f),
               (int)(0x1C + (0x0C - 0x1C) * t + 0.5f), 255);
}

/* A near-black diagonal, two faint panels on the right and one thread of light. It breathes and
 * sways slowly. */
static void build_light(float t, const waves_color *c) {
  mesh_points = mesh_draws = 0;
  for (int j = 0; j < 6; j++) {
    for (int i = 0; i < 8; i++) {
      float x0 = SCREEN_W * i / 8, x1 = SCREEN_W * (i + 1) / 8, y0 = SCREEN_H * j / 6, y1 = SCREEN_H * (j + 1) / 6;
      put(x0, y0, dusk(x0, y0));
      put(x1, y0, dusk(x1, y0));
      put(x0, y1, dusk(x0, y1));
      put(x1, y0, dusk(x1, y0));
      put(x1, y1, dusk(x1, y1));
      put(x0, y1, dusk(x0, y1));
    }
  }
  shape_end(SCE_GXM_PRIMITIVE_TRIANGLES, 0);
  const float sway = 10.0f * sinf(TWO_PI * t / 16.0f), breath = 0.85f + 0.15f * sinf(TWO_PI * t / 7.0f);
  curve(690, -20, 815 + sway, 118, 848 + sway, 330, 752, 564, 28);
  fill_right(0.035f);
  curve(772, -20, 884 + sway * 0.7f, 140, 904 + sway * 0.7f, 332, 834, 564, 28);
  fill_right(0.03f);
  curve(731, -20, 852 + sway, 128, 878 + sway, 332, 793, 564, 40);
  static const float glow_at[5] = {-26.0f, -11.7f, 0, 11.7f, 26.0f}, glow_alpha[5] = {0, 0.42f, 1, 0.42f, 0};
  static const float line_at[4] = {-1.6f, -0.6f, 0.6f, 1.6f}, line_alpha[4] = {0, 1, 1, 0};
  band(glow_at, glow_alpha, 5, c->accent, 0.14f * breath);
  band(line_at, line_alpha, 4, c->accent, 0.9f);
}

/* ---------------- both ---------------- */

/* Computed 30 times a second; the slack lets a frame that comes just before count. */
#define EVERY_US   (33333 - 8000)
#define STILL_AT_S 3.0f               /* a pleasant moment of each */

void waves_draw(int scene, int color, bool moving) {
  static int built_scene = -1, built_color = -1;
  static bool built_moving = false;
  static SceUInt64 built_us = 0;
  const waves_color *c = color_of(color);
  SceUInt64 now = sceKernelGetProcessTimeWide();
  bool changed = scene != built_scene || color != built_color || moving != built_moving;
  if (changed || (moving && now - built_us >= EVERY_US)) {
    float seconds = moving ? (float)((double)now / 1e6) : STILL_AT_S;
    if (scene == WAVES_LIGHT) {
      build_light(seconds, c);
    } else {
      if (changed) {
        build_sky(c);
        build_shade(c);
      }
      for (int i = 0; i < RIBBONS; i++)
        build_ribbon(i, seconds * 1000.0f, c);
      build_dust(seconds * 1000.0f);
    }
    built_scene = scene;
    built_color = color;
    built_moving = moving;
    built_us = now;
  }
  if (scene == WAVES_LIGHT) {
    for (int i = 0; i < mesh_draws; i++)
      draw_points(mesh_draw[i].mode, &mesh[mesh_draw[i].first], mesh_draw[i].count);
  } else {
    draw_waves();
  }
}
