#pragma once

#include <stddef.h>

/* Linux loader selection: lists candidate ELFs from Payload Manager's payload
 * directory and installs the chosen one into the Linux autoloader directory.
 * The paths are overridable at compile time so the logic can be tested on a
 * development machine. */
#ifndef LINUX_PAYLOAD_SRC_DIR
#define LINUX_PAYLOAD_SRC_DIR "/data/pldmgr/payloads"
#endif
#ifndef LINUX_AUTOLOAD_DIR
#define LINUX_AUTOLOAD_DIR "/data/ps5_autoloader_linux"
#endif
#define LINUX_AUTOLOAD_CONFIG "autoload.txt"

enum {
  LINUX_CFG_OK = 0,
  LINUX_CFG_BAD_NAME = -1,    /* unsafe or non-.elf name */
  LINUX_CFG_NOT_FOUND = -2,   /* not present in the payload directory */
  LINUX_CFG_NOT_ELF = -3,     /* missing ELF magic */
  LINUX_CFG_IO = -4           /* mkdir/copy/write failure */
};

/* How many folder levels below LINUX_PAYLOAD_SRC_DIR are searched. */
#define LINUX_SCAN_DEPTH 2
#define LINUX_SCAN_MAX_ENTRIES 512

/* Writes a JSON document into out:
 *   {"dir":"...","current":"x.elf"|null,"payloads":[{"name":"sub/x.elf","size":N}]}
 * "name" is the path relative to the payload directory (sorted); "current" is
 * the bare file name in autoload.txt. Paths that are not safe are left out. Returns the
 * length written, or -1 if the buffer is too small. A missing payload
 * directory yields an empty list, not an error. */
int linux_cfg_list_json(char *out, size_t cap);

/* Copies <src dir>/<name> (a relative path as listed above) into the Linux
 * directory under its bare file name and makes that the only entry of
 * autoload.txt. The ELF and the config are each written to a temporary file
 * and renamed, so a failure never leaves a half-written file behind. */
int linux_cfg_select(const char *name);

/* 1 if autoload.txt exists and names a file that is present in the directory. */
int linux_cfg_ready(void);
