/* What test_safe_file.c needs of the PC's <sys/stat.h>, whose names clash with
 * those of the Vita's headers. */
#include <fcntl.h>
#include <stdbool.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

int safe_test_mkdir(const char *path) { return mkdir(path, 0777); }

int safe_test_is_folder(const char *path) {
  struct stat st;
  return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* While on, no file can be opened: the places are all taken. */
void safe_test_no_more_files(bool on) {
  static struct rlimit usual;
  if (on) {
    getrlimit(RLIMIT_NOFILE, &usual);
    struct rlimit none = usual;
    none.rlim_cur = open("/dev/null", O_RDONLY);
    close(none.rlim_cur);
    setrlimit(RLIMIT_NOFILE, &none);
  } else {
    setrlimit(RLIMIT_NOFILE, &usual);
  }
}

#undef rename   /* vita_rename elsewhere (run.sh) */
int rename(const char *from, const char *to);
int safe_test_rename(const char *from, const char *to) { return rename(from, to); }

/* -1 when it does not exist. */
long safe_test_size(const char *path) {
  struct stat st;
  return stat(path, &st) == 0 ? (long)st.st_size : -1;
}

int safe_test_open(const char *path, bool to_write) {
  return open(path, to_write ? O_WRONLY | O_CREAT | O_TRUNC : O_RDONLY, 0666);
}
