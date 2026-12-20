/* ---------------------------------------------------------------------------
 * Minimal in-RAM filesystem
 * ------------------------------------------------------------------------- */
#ifndef LINO_VFS_H
#define LINO_VFS_H

#include "types.h"

#define VFS_NAME_LEN    32
#define VFS_CONTENT_LEN 256
#define VFS_MAX_NODES   64

#define VFS_DIR  0
#define VFS_FILE 1

int vfs_init(void);
int vfs_mkdir(const char *path);
int vfs_touch(const char *path);
int vfs_write(const char *path, const char *content);
int vfs_read(const char *path, char *buffer, u64 capacity);
int vfs_remove(const char *path);
int vfs_exists(const char *path);
void vfs_ls(const char *path);
void vfs_selftest(void);
u64 vfs_node_count(void);

#endif /* LINO_VFS_H */
