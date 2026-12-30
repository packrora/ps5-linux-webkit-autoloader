/* Host-side test for src/linux_config.c; paths come from -D flags. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "linux_config.h"

static void put(const char *name, const void *data, size_t n) {
  char p[512];
  snprintf(p, sizeof p, "%s/%s", LINUX_PAYLOAD_SRC_DIR, name);
  for (char *c = p + strlen(LINUX_PAYLOAD_SRC_DIR) + 1; *c; c++)
    if (*c == '/') { *c = 0; mkdir(p, 0777); *c = '/'; }
  FILE *f = fopen(p, "wb"); assert(f); fwrite(data, 1, n, f); fclose(f);
}

static int slurp(const char *path, char *buf, size_t cap) {
  FILE *f = fopen(path, "rb"); if (!f) return -1;
  size_t n = fread(buf, 1, cap - 1, f); fclose(f); buf[n] = 0; return (int)n;
}

int main(void) {
  char json[4096], buf[8192], path[512];
  const unsigned char elf[] = {0x7f, 'E', 'L', 'F', 1, 2, 3, 4};
  mkdir(LINUX_PAYLOAD_SRC_DIR, 0777);

  /* Empty directory: valid JSON, empty list, nothing configured. */
  assert(linux_cfg_list_json(json, sizeof json) > 0);
  assert(strstr(json, "\"current\":null") && strstr(json, "\"payloads\":[]"));
  assert(!linux_cfg_ready());

  put("linux.elf", elf, sizeof elf);
  put("other loader.elf", elf, sizeof elf);
  put("notes.txt", "x", 1);
  put("bad#name.elf", elf, sizeof elf);
  put("fake.elf", "NOTELF!!", 8);
  assert(linux_cfg_list_json(json, sizeof json) > 0);
  assert(strstr(json, "\"linux.elf\"") && strstr(json, "\"other loader.elf\""));
  assert(!strstr(json, "notes.txt") && !strstr(json, "bad#name"));
  assert(linux_cfg_list_json(json, 20) == -1); /* too small, no overrun */

  /* Folders: two levels are searched, a third is not; hidden entries are skipped. */
  put("linux/v1.elf", elf, sizeof elf);
  put("linux/deep/v2.elf", elf, sizeof elf);
  put("linux/deep/toodeep/v3.elf", elf, sizeof elf);
  put(".hidden/h.elf", elf, sizeof elf);
  put("bad#dir/x.elf", elf, sizeof elf);
  assert(linux_cfg_list_json(json, sizeof json) > 0);
  assert(strstr(json, "\"linux/v1.elf\"") && strstr(json, "\"linux/deep/v2.elf\""));
  assert(!strstr(json, "v3.elf") && !strstr(json, "h.elf") && !strstr(json, "bad#dir"));
  assert(strstr(json, "\"linux.elf\"") < strstr(json, "\"linux/v1.elf\"")); /* sorted */

  /* Rejections. */
  assert(linux_cfg_select("linux/../linux.elf") == LINUX_CFG_BAD_NAME);
  assert(linux_cfg_select("/linux.elf") == LINUX_CFG_BAD_NAME);
  assert(linux_cfg_select("linux//v1.elf") == LINUX_CFG_BAD_NAME);
  assert(linux_cfg_select("linux/deep/toodeep/v3.elf") == LINUX_CFG_BAD_NAME);
  assert(linux_cfg_select("linux/.v1.elf") == LINUX_CFG_BAD_NAME);
  assert(linux_cfg_select("../etc/passwd.elf") == LINUX_CFG_BAD_NAME);
  assert(linux_cfg_select("a/b.elf") == LINUX_CFG_NOT_FOUND); /* legal path, absent file */
  assert(linux_cfg_select(".hidden.elf") == LINUX_CFG_BAD_NAME);
  assert(linux_cfg_select("notes.txt") == LINUX_CFG_BAD_NAME);
  assert(linux_cfg_select("missing.elf") == LINUX_CFG_NOT_FOUND);
  assert(linux_cfg_select("fake.elf") == LINUX_CFG_NOT_ELF);
  assert(!linux_cfg_ready());

  /* Success: copy, config, ready, listed as current. */
  assert(linux_cfg_select("linux.elf") == LINUX_CFG_OK);
  snprintf(path, sizeof path, "%s/linux.elf", LINUX_AUTOLOAD_DIR);
  assert(slurp(path, buf, sizeof buf) == (int)sizeof elf && !memcmp(buf, elf, sizeof elf));
  snprintf(path, sizeof path, "%s/autoload.txt", LINUX_AUTOLOAD_DIR);
  assert(slurp(path, buf, sizeof buf) > 0 && !strcmp(buf, "linux.elf\n"));
  assert(linux_cfg_ready());
  assert(linux_cfg_list_json(json, sizeof json) > 0 && strstr(json, "\"current\":\"linux.elf\""));

  /* A nested pick is copied flat under its bare file name. */
  assert(linux_cfg_select("linux/deep/v2.elf") == LINUX_CFG_OK);
  assert(slurp(path, buf, sizeof buf) > 0 && !strcmp(buf, "v2.elf\n"));
  snprintf(path, sizeof path, "%s/v2.elf", LINUX_AUTOLOAD_DIR);
  assert(slurp(path, buf, sizeof buf) == (int)sizeof elf);
  snprintf(path, sizeof path, "%s/autoload.txt", LINUX_AUTOLOAD_DIR);
  assert(linux_cfg_list_json(json, sizeof json) > 0 && strstr(json, "\"current\":\"v2.elf\""));

  /* Re-selecting replaces the config; no temp files are left behind. */
  assert(linux_cfg_select("other loader.elf") == LINUX_CFG_OK);
  assert(slurp(path, buf, sizeof buf) > 0 && !strcmp(buf, "other loader.elf\n"));
  snprintf(path, sizeof path, "%s/.payload.tmp", LINUX_AUTOLOAD_DIR);
  assert(slurp(path, buf, sizeof buf) < 0);
  snprintf(path, sizeof path, "%s/.config.tmp", LINUX_AUTOLOAD_DIR);
  assert(slurp(path, buf, sizeof buf) < 0);

  puts("linux_config: ok");
  return 0;
}
