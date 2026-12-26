/*
 * This file is part of VitaStream.
 *
 * VitaStream is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, version 3 of the License.
 *
 * See import.h.
 */
#include "import.h"
#include "app_info.h"

#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PATH_LEN  512
#define BIGGEST   (2 * 1024 * 1024)   /* the lists and the keys are small; a log or a package is not */
#define SETTINGS  APP_IMPORT_DATA_DIR ".conf"

/* What VitaMoon makes again by itself, or that only tells of its own runs. The
 * covers are read where they are until the first list of games that the PC gives. */
static const char *const k_left[] = {"logs", "update", "boxart"};
/* Of the statistics, only the last session of each game: the versions before 2.0 kept
 * it there, and Games and Sessions still read it (gui/games.c). */
#define STATS       "stats"
#define STATS_KEPT  "last_"

static bool there(const char *path) {
  SceIoStat st;
  return sceIoGetstat(path, &st) >= 0;
}

static bool left_there(const char *name) {
  if (name[0] == '.')
    return true;
  for (unsigned i = 0; i < sizeof(k_left) / sizeof(k_left[0]); i++)
    if (!strcmp(name, k_left[i]))
      return true;
  const char *dot = strrchr(name, '.');
  return dot && (!strcmp(dot, ".log") || !strcmp(dot, ".new") || !strcmp(dot, ".vpk"));
}

/* Written next to its place, then put in it once whole. */
static bool copy_file(const char *from, const char *to) {
  char part[PATH_LEN + 4];
  snprintf(part, sizeof(part), "%s.new", to);
  SceUID in = sceIoOpen(from, SCE_O_RDONLY, 0);
  if (in < 0)
    return false;
  SceUID out = sceIoOpen(part, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
  static char data[32 * 1024];
  int n = out < 0 ? -1 : 0;
  while (out >= 0 && (n = sceIoRead(in, data, sizeof(data))) > 0) {
    if (sceIoWrite(out, data, n) != n) {
      n = -1;
      break;
    }
  }
  sceIoClose(in);
  if (out >= 0 && sceIoClose(out) < 0)
    n = -1;
  if (n == 0 && sceIoRename(part, to) >= 0)
    return true;
  if (out >= 0)
    sceIoRemove(part);
  return false;
}

/* only: the start of the names that are copied, NULL: all of them. */
static int copy_folder(const char *from, const char *to, int depth, const char *only) {
  SceUID d = sceIoDopen(from);
  if (d < 0)
    return 0;
  int copied = 0;
  SceIoDirent entry;
  memset(&entry, 0, sizeof(entry));
  while (sceIoDread(d, &entry) > 0) {
    char a[PATH_LEN], b[PATH_LEN];
    const char *name = entry.d_name;
    if (!left_there(name) && !(depth == 0 && !strcmp(name, SETTINGS)) && (!only || !strncmp(name, only, strlen(only))) &&
        snprintf(a, sizeof(a), "%s/%s", from, name) < (int)sizeof(a) &&
        snprintf(b, sizeof(b), "%s/%s", to, name) < (int)sizeof(b)) {
      if (SCE_S_ISDIR(entry.d_stat.st_mode)) {
        if (depth == 0) {
          sceIoMkdir(b, 0777);
          copied += copy_folder(a, b, depth + 1, strcmp(name, STATS) ? NULL : STATS_KEPT);
        }
      } else if (entry.d_stat.st_size <= BIGGEST && copy_file(a, b)) {
        copied++;
      }
    }
    memset(&entry, 0, sizeof(entry));
  }
  sceIoDclose(d);
  return copied;
}

int import_vitamoon(const char *from, const char *to) {
  char settings[PATH_LEN], mine[PATH_LEN];
  snprintf(settings, sizeof(settings), "%s/%s", from, SETTINGS);
  snprintf(mine, sizeof(mine), "%s/" APP_DATA_DIR ".conf", to);
  if (there(mine) || !there(settings))
    return 0;
  int copied = copy_folder(from, to, 0, NULL);
  return copy_file(settings, mine) ? copied + 1 : -1;
}
