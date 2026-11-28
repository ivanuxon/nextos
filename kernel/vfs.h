/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_VFS_H
#define NEXTOS_VFS_H
#define VFS_NODES 48
#define VFS_PATH 96
#define VFS_DATA 512
struct vfs_node { int used, directory; char path[VFS_PATH]; char data[VFS_DATA]; };
void vfs_init(void);
int vfs_mkdir(const char *path);
int vfs_touch(const char *path);
int vfs_write(const char *path,const char *data);
const char *vfs_read(const char *path);
int vfs_remove(const char *path);
int vfs_exists(const char *path);
int vfs_isdir(const char *path);
unsigned vfs_list(const char *path,const char **names,unsigned max);
#endif
