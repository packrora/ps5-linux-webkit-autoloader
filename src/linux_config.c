#include "linux_config.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define NAME_MAX_LEN 200

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

/* A path is usable only if it survives autoload.txt parsing unchanged (for its
 * final component) and cannot escape the payload directory: relative, at most
 * max_slashes folders deep, no empty/"."/".." components, no '#' (comment), no
 * leading '!', '@', '.' or space, no quotes/backslashes (JSON), no control
 * bytes, no trailing space, ".elf" suffix. */
static int path_is_safe(const char *name, int max_slashes) {
  size_t len = strlen(name);
  if (len < 5 || len > NAME_MAX_LEN) return 0;
  if (strcmp(name + len - 4, ".elf") != 0) return 0;
  int slashes = 0;
  size_t start = 0;
  for (size_t i = 0; i <= len; i++) {
    if (i < len) {
      unsigned char c = (unsigned char)name[i];
      if (c < 0x20 || c >= 0x7f) return 0;
      if (c == '\\' || c == '"' || c == '#') return 0;
      if (c != '/') continue;
      if (++slashes > max_slashes) return 0;
    }
    /* Component is name[start, i). */
    size_t clen = i - start;
    if (clen == 0) return 0;
    char first = name[start];
    if (first == '!' || first == '@' || first == '.' || first == ' ') return 0;
    if (name[i - 1] == ' ') return 0;
    start = i + 1;
  }
  return 1;
}

static int name_is_safe(const char *name) { return path_is_safe(name, 0); }

static int has_elf_magic(const char *path) {
  unsigned char m[4];
  int fd = open(path, O_RDONLY);
  if (fd < 0) return 0;
  ssize_t n = read(fd, m, 4);
  close(fd);
  return n == 4 && m[0] == 0x7f && m[1] == 'E' && m[2] == 'L' && m[3] == 'F';
}

static int read_current(char *name, size_t cap) {
  char path[512];
  snprintf(path, sizeof(path), "%s/%s", LINUX_AUTOLOAD_DIR, LINUX_AUTOLOAD_CONFIG);
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  char line[NAME_MAX_LEN + 8];
  int found = 0;
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    if (line[0] == '\0' || line[0] == '#' || line[0] == '!' || line[0] == '@') continue;
    if (name_is_safe(line)) {
      snprintf(name, cap, "%s", line);
      found = 1;
    }
    break;
  }
  fclose(f);
  return found;
}

int linux_cfg_ready(void) {
  char name[NAME_MAX_LEN + 8], path[512];
  struct stat st;
  pthread_mutex_lock(&lock);
  int ok = read_current(name, sizeof(name));
  if (ok) {
    snprintf(path, sizeof(path), "%s/%s", LINUX_AUTOLOAD_DIR, name);
    ok = stat(path, &st) == 0 && S_ISREG(st.st_mode);
  }
  pthread_mutex_unlock(&lock);
  return ok;
}

typedef struct {
  char name[NAME_MAX_LEN + 8];
  unsigned long long size;
} Entry;

static int by_name(const void *x, const void *y) {
  return strcmp(((const Entry *)x)->name, ((const Entry *)y)->name);
}

/* Collects .elf files under SRC/rel, descending at most `depth` more levels. */
static void scan(const char *rel, int depth, Entry *entries, int *count) {
  char dir[1024];
  if (rel[0]) snprintf(dir, sizeof(dir), "%s/%s", LINUX_PAYLOAD_SRC_DIR, rel);
  else snprintf(dir, sizeof(dir), "%s", LINUX_PAYLOAD_SRC_DIR);
  DIR *d = opendir(dir);
  if (!d) return;
  struct dirent *e;
  while ((e = readdir(d)) && *count < LINUX_SCAN_MAX_ENTRIES) {
    char relpath[NAME_MAX_LEN + 8], full[1024];
    struct stat st;
    if (e->d_name[0] == '.') continue; /* ".", "..", hidden */
    if (snprintf(relpath, sizeof(relpath), "%s%s%s", rel, rel[0] ? "/" : "", e->d_name)
        >= (int)sizeof(relpath)) continue;
    snprintf(full, sizeof(full), "%s/%s", LINUX_PAYLOAD_SRC_DIR, relpath);
    if (stat(full, &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      if (depth > 0) scan(relpath, depth - 1, entries, count);
    } else if (S_ISREG(st.st_mode) && path_is_safe(relpath, LINUX_SCAN_DEPTH)) {
      snprintf(entries[*count].name, sizeof(entries[*count].name), "%s", relpath);
      entries[*count].size = (unsigned long long)st.st_size;
      (*count)++;
    }
  }
  closedir(d);
}

int linux_cfg_list_json(char *out, size_t cap) {
  size_t len = 0;
  char current[NAME_MAX_LEN + 8];
  Entry *entries = malloc(sizeof(Entry) * LINUX_SCAN_MAX_ENTRIES);
  if (!entries) return -1;
  int count = 0;
  scan("", LINUX_SCAN_DEPTH, entries, &count);
  qsort(entries, (size_t)count, sizeof(Entry), by_name);

  pthread_mutex_lock(&lock);
  int have_current = read_current(current, sizeof(current));
  pthread_mutex_unlock(&lock);

  int n = snprintf(out, cap, "{\"dir\":\"%s\",\"current\":", LINUX_AUTOLOAD_DIR);
  if (n < 0 || (size_t)n >= cap) goto toosmall;
  len = (size_t)n;
  if (have_current) n = snprintf(out + len, cap - len, "\"%s\"", current);
  else n = snprintf(out + len, cap - len, "null");
  if (n < 0 || (size_t)n >= cap - len) goto toosmall;
  len += (size_t)n;
  n = snprintf(out + len, cap - len, ",\"payloads\":[");
  if (n < 0 || (size_t)n >= cap - len) goto toosmall;
  len += (size_t)n;
  for (int i = 0; i < count; i++) {
    n = snprintf(out + len, cap - len, "%s{\"name\":\"%s\",\"size\":%llu}",
                 i ? "," : "", entries[i].name, entries[i].size);
    if (n < 0 || (size_t)n >= cap - len) goto toosmall;
    len += (size_t)n;
  }
  n = snprintf(out + len, cap - len, "]}");
  if (n < 0 || (size_t)n >= cap - len) goto toosmall;
  len += (size_t)n;
  free(entries);
  return (int)len;
toosmall:
  free(entries);
  return -1;
}

static int mkdir_p(const char *path) {
  char tmp[512];
  snprintf(tmp, sizeof(tmp), "%s", path);
  for (char *p = tmp + 1; *p; p++) {
    if (*p != '/') continue;
    *p = '\0';
    if (mkdir(tmp, 0777) != 0 && errno != EEXIST) return -1;
    *p = '/';
  }
  if (mkdir(tmp, 0777) != 0 && errno != EEXIST) return -1;
  return 0;
}

static int copy_file(const char *src, const char *dst) {
  static unsigned char buf[65536]; /* guarded by lock */
  int in = open(src, O_RDONLY);
  if (in < 0) return -1;
  int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0777);
  if (out < 0) { close(in); return -1; }
  int rc = 0;
  for (;;) {
    ssize_t n = read(in, buf, sizeof(buf));
    if (n < 0) { rc = -1; break; }
    if (n == 0) break;
    for (ssize_t off = 0; off < n;) {
      ssize_t w = write(out, buf + off, (size_t)(n - off));
      if (w <= 0) { rc = -1; break; }
      off += w;
    }
    if (rc) break;
  }
  if (rc == 0 && fsync(out) != 0) rc = -1;
  if (close(out) != 0) rc = -1;
  close(in);
  if (rc) unlink(dst);
  return rc;
}

int linux_cfg_select(const char *name) {
  char src[512], dst[512], tmp[512], cfg[512], cfgtmp[512];
  struct stat st;
  if (!name || !path_is_safe(name, LINUX_SCAN_DEPTH)) return LINUX_CFG_BAD_NAME;
  const char *base = strrchr(name, '/');
  base = base ? base + 1 : name; /* the copy keeps only its file name */

  snprintf(src, sizeof(src), "%s/%s", LINUX_PAYLOAD_SRC_DIR, name);
  if (stat(src, &st) != 0 || !S_ISREG(st.st_mode)) return LINUX_CFG_NOT_FOUND;
  if (!has_elf_magic(src)) return LINUX_CFG_NOT_ELF;

  pthread_mutex_lock(&lock);
  int rc = LINUX_CFG_IO;
  if (mkdir_p(LINUX_AUTOLOAD_DIR) != 0) goto done;

  snprintf(dst, sizeof(dst), "%s/%s", LINUX_AUTOLOAD_DIR, base);
  snprintf(tmp, sizeof(tmp), "%s/.%s.tmp", LINUX_AUTOLOAD_DIR, "payload");
  snprintf(cfg, sizeof(cfg), "%s/%s", LINUX_AUTOLOAD_DIR, LINUX_AUTOLOAD_CONFIG);
  snprintf(cfgtmp, sizeof(cfgtmp), "%s/.%s.tmp", LINUX_AUTOLOAD_DIR, "config");

  if (copy_file(src, tmp) != 0) goto done;
  if (rename(tmp, dst) != 0) { unlink(tmp); goto done; }

  FILE *f = fopen(cfgtmp, "w");
  if (!f) goto done;
  int bad = fprintf(f, "%s\n", base) < 0;
  bad |= fflush(f) != 0;
  bad |= fsync(fileno(f)) != 0;
  bad |= fclose(f) != 0;
  if (bad || rename(cfgtmp, cfg) != 0) { unlink(cfgtmp); goto done; }
  rc = LINUX_CFG_OK;
done:
  pthread_mutex_unlock(&lock);
  return rc;
}
