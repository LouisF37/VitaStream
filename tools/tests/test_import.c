/*
 * PC-side test of what the first start brings over from VitaMoon (src/import.c), on two
 * folders of the PC: what is copied, what is left there, and that nothing of VitaMoon's
 * changes.
 */
#include "test.h"

#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "import.h"

#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>

int safe_test_mkdir(const char *path);
int safe_test_is_folder(const char *path);
int safe_test_rename(const char *from, const char *to);
long safe_test_size(const char *path);
int safe_test_open(const char *path, bool to_write);

/* ---------------- the Vita's file calls, on the PC's ---------------- */

static int refuse_write = 0;   /* the card is full */
static const char *written_outside = NULL;
static char from[200], to[200];

static void only_inside(const char *path) {
  if (strncmp(path, to, strlen(to)) != 0)
    written_outside = path;
}

SceUID sceIoOpen(const char *path, int flags, SceMode mode) {
  bool writes = (flags & SCE_O_WRONLY) != 0;
  if (writes)
    only_inside(path);
  return safe_test_open(path, writes);
}
int sceIoClose(SceUID fd) { return close(fd); }
SceSSize sceIoRead(SceUID fd, void *data, SceSize n) { return read(fd, data, n); }
SceSSize sceIoWrite(SceUID fd, const void *data, SceSize n) { return refuse_write ? -1 : write(fd, data, n); }
int sceIoRemove(const char *path) { only_inside(path); return unlink(path); }
int sceIoRename(const char *a, const char *b) {
  only_inside(b);
  return access(b, F_OK) == 0 ? -1 : safe_test_rename(a, b);
}
int sceIoMkdir(const char *path, SceMode mode) { only_inside(path); return safe_test_mkdir(path); }
int sceIoGetstat(const char *path, SceIoStat *st) {
  long size = safe_test_size(path);
  if (size < 0)
    return -1;
  st->st_size = size;
  return 0;
}

static DIR *open_dirs[8];
static char open_names[8][300];
SceUID sceIoDopen(const char *path) {
  for (int i = 0; i < 8; i++) {
    if (open_dirs[i])
      continue;
    if (!(open_dirs[i] = opendir(path)))
      return -1;
    snprintf(open_names[i], sizeof(open_names[i]), "%s", path);
    return 100 + i;
  }
  return -1;
}
int sceIoDread(SceUID fd, SceIoDirent *out) {
  struct dirent *e = readdir(open_dirs[fd - 100]);
  if (!e)
    return 0;
  snprintf(out->d_name, sizeof(out->d_name), "%s", e->d_name);
  char path[600];
  snprintf(path, sizeof(path), "%s/%s", open_names[fd - 100], e->d_name);
  out->d_stat.st_mode = safe_test_is_folder(path) ? SCE_S_IFDIR : SCE_S_IFREG;
  out->d_stat.st_size = safe_test_size(path);
  return 1;
}
int sceIoDclose(SceUID fd) {
  int ret = closedir(open_dirs[fd - 100]);
  open_dirs[fd - 100] = NULL;
  return ret;
}

/* ---------------- the folders ---------------- */

static void put(const char *name, const char *text) {
  char path[300];
  snprintf(path, sizeof(path), "%s/%s", from, name);
  FILE *f = fopen(path, "w");
  fputs(text, f);
  fclose(f);
}

static bool holds(const char *folder, const char *name, const char *text) {
  char path[300], got[200] = "";
  snprintf(path, sizeof(path), "%s/%s", folder, name);
  FILE *f = fopen(path, "r");
  if (!f)
    return false;
  size_t n = fread(got, 1, sizeof(got) - 1, f);
  got[n] = 0;
  fclose(f);
  return strcmp(got, text) == 0;
}

static bool there(const char *name) {
  char path[300];
  snprintf(path, sizeof(path), "%s/%s", to, name);
  return access(path, F_OK) == 0;
}

static void folder(const char *name) {
  char path[300];
  snprintf(path, sizeof(path), "%s/%s", from, name);
  safe_test_mkdir(path);
}

static void vitamoon(void) {
  static const char *const k_folders[] = {"MINI-PC", "stats", "logs", "boxart", "update"};
  for (int i = 0; i < 5; i++)
    folder(k_folders[i]);
  put("vitamoon.conf", "theme = 4\n");
  put("favorites.txt", "1000\n");
  put("sessions.txt", "vitamoon-sessions 1\n");
  put("vitamoon.log", "a log\n");
  put("devices.new", "half written");
  put("MINI-PC/client.pem", "certificate");
  put("MINI-PC/key.pem", "key");
  put("MINI-PC/device.ini", "paired = true\n");
  put("stats/last_1000.txt", "600;700;1;900;2026-12-20 21:00");
  put("stats/2026-12-20.csv", "a long table");
  put("logs/2026-12-20.txt", "a log");
  put("boxart/1000.png", "a cover");
  put("update/VitaMoon.vpk", "a package");
}

int main(void) {
  TEST_BEGIN("import");
  char base[] = "/tmp/vitastream-import-XXXXXX", command[300];
  THAT(mkdtemp(base) != NULL);
  snprintf(from, sizeof(from), "%s/vitamoon", base);
  snprintf(to, sizeof(to), "%s/vitastream", base);

  /* no VitaMoon on this Vita */
  safe_test_mkdir(to);
  THAT(import_vitamoon(from, to) == 0);

  /* its folder, without settings: nothing to bring */
  safe_test_mkdir(from);
  put("favorites.txt", "1000\n");
  THAT(import_vitamoon(from, to) == 0);
  THAT(!there("favorites.txt"));

  /* the card is full: it is not taken for done, and nothing half written stays */
  vitamoon();
  refuse_write = 1;
  THAT(import_vitamoon(from, to) == -1);
  THAT(!there("vitastream.conf") && !there("vitastream.conf.new") && !there("favorites.txt.new"));
  refuse_write = 0;

  /* the pairings, the lists, the settings under the new name, the last session of each game */
  THAT(import_vitamoon(from, to) == 7);
  THAT(holds(to, "vitastream.conf", "theme = 4\n") && !there("vitamoon.conf"));
  THAT(holds(to, "favorites.txt", "1000\n") && holds(to, "sessions.txt", "vitamoon-sessions 1\n"));
  THAT(holds(to, "MINI-PC/client.pem", "certificate") && holds(to, "MINI-PC/key.pem", "key"));
  THAT(holds(to, "MINI-PC/device.ini", "paired = true\n"));
  THAT(holds(to, "stats/last_1000.txt", "600;700;1;900;2026-12-20 21:00"));
  /* what only tells of VitaMoon's own runs stays there */
  THAT(!there("stats/2026-12-20.csv") && !there("logs") && !there("boxart") && !there("update"));
  THAT(!there("vitamoon.log") && !there("devices.new"));

  /* once only: what VitaStream has written since is never replaced */
  put("vitamoon.conf", "theme = 0\n");
  THAT(import_vitamoon(from, to) == 0);
  THAT(holds(to, "vitastream.conf", "theme = 4\n"));

  /* VitaMoon's folder is as it was */
  THAT(written_outside == NULL);
  THAT(holds(from, "MINI-PC/key.pem", "key") && holds(from, "update/VitaMoon.vpk", "a package"));

  snprintf(command, sizeof(command), "rm -rf '%s'", base);
  if (system(command) != 0)
    fprintf(stderr, "%s stays\n", base);
  return TEST_END();
}
