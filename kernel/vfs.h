/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_VFS_H
#define NEXTOS_VFS_H

#include <stddef.h>
#include <stdint.h>

/* RAM-backed VFS v2. Limits are explicit; operations fail instead of truncating. */
#define VFS_NODES       128u
#define VFS_PATH        256u
#define VFS_DATA        4096u
#define VFS_NAME_MAX    63u

struct vfs_node {
    uint8_t used;
    uint8_t directory;
    uint16_t reserved;
    uint32_t size;
    char path[VFS_PATH];
    char data[VFS_DATA];
};

void vfs_init(void);
int vfs_normalize(const char *input, char output[VFS_PATH]);
int vfs_mkdir(const char *path);
int vfs_touch(const char *path);
int vfs_write(const char *path, const char *data);
int vfs_write_n(const char *path, const void *data, size_t length);
const char *vfs_read(const char *path);
int vfs_read_n(const char *path, void *buffer, size_t capacity, size_t *length);
int vfs_rename(const char *old_path, const char *new_path);
int vfs_remove(const char *path);
int vfs_exists(const char *path);
int vfs_isdir(const char *path);
size_t vfs_size(const char *path);
unsigned vfs_list(const char *path, const char **names, unsigned max);
unsigned vfs_free_nodes(void);

#endif
