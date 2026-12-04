/* SPDX-License-Identifier: MIT
 * NextOS RAM VFS v2. This is a namespace/filesystem layer, not disk storage.
 * Paths are canonical absolute paths. Operations reject overflow and truncation.
 */
#include "vfs.h"

static struct vfs_node nodes[VFS_NODES];

static size_t str_len(const char *s) {
    size_t n = 0;
    if (!s) return 0;
    while (s[n]) ++n;
    return n;
}

static int str_eq(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static void str_copy(char *dst, const char *src, size_t n) {
    size_t i = 0;
    while (i + 1 < n && src[i]) { dst[i] = src[i]; ++i; }
    dst[i] = 0;
}

static int normalize_into(const char *input, char *out, size_t cap) {
    size_t in = 0, used = 1;
    if (!input || !out || cap < 2) return 0;
    out[0] = '/'; out[1] = 0;
    while (input[in] == '/') ++in;
    while (input[in]) {
        size_t begin = in, len;
        while (input[in] && input[in] != '/') ++in;
        len = in - begin;
        while (input[in] == '/') ++in;
        if (!len || (len == 1 && input[begin] == '.')) continue;
        if (len == 2 && input[begin] == '.' && input[begin + 1] == '.') {
            if (used > 1) {
                while (used > 1 && out[used - 1] != '/') --used;
                if (used > 1) --used;
                out[used] = 0;
            }
            continue;
        }
        if (len > VFS_NAME_MAX || used + len + (used > 1 ? 1u : 0u) >= cap) return 0;
        if (used > 1) out[used++] = '/';
        for (size_t j = 0; j < len; ++j) out[used++] = input[begin + j];
        out[used] = 0;
    }
    return 1;
}

int vfs_normalize(const char *input, char output[VFS_PATH]) {
    return normalize_into(input, output, VFS_PATH);
}

static int find_canonical(const char *path) {
    for (unsigned i = 0; i < VFS_NODES; ++i)
        if (nodes[i].used && str_eq(nodes[i].path, path)) return (int)i;
    return -1;
}

static int find_path(const char *path, char canonical[VFS_PATH]) {
    return vfs_normalize(path, canonical) ? find_canonical(canonical) : -1;
}

static int free_slot(void) {
    for (unsigned i = 0; i < VFS_NODES; ++i)
        if (!nodes[i].used) return (int)i;
    return -1;
}

static int parent_exists(const char *path) {
    char parent[VFS_PATH];
    size_t n = str_len(path);
    if (str_eq(path, "/")) return 0;
    str_copy(parent, path, sizeof parent);
    while (n > 1 && parent[n - 1] != '/') --n;
    if (n <= 1) return find_canonical("/") >= 0;
    parent[n - 1] = 0;
    int i = find_canonical(parent);
    return i >= 0 && nodes[i].directory;
}

static int is_descendant(const char *parent, const char *candidate) {
    size_t n = str_len(parent);
    if (!str_eq(parent, "/")) {
        for (size_t i = 0; i < n; ++i) if (parent[i] != candidate[i]) return 0;
        return candidate[n] == '/';
    }
    return candidate[0] == '/' && candidate[1] != 0;
}

static int create_node(const char *canonical, int directory) {
    if (find_canonical(canonical) >= 0 || !parent_exists(canonical)) return 0;
    int slot = free_slot();
    if (slot < 0) return 0;
    struct vfs_node *node = &nodes[slot];
    node->used = 1;
    node->directory = directory ? 1 : 0;
    node->size = 0;
    str_copy(node->path, canonical, sizeof node->path);
    node->data[0] = 0;
    return 1;
}

void vfs_init(void) {
    for (unsigned i = 0; i < VFS_NODES; ++i) {
        nodes[i].used = 0;
        nodes[i].directory = 0;
        nodes[i].size = 0;
        nodes[i].path[0] = 0;
        nodes[i].data[0] = 0;
    }
    nodes[0].used = 1;
    nodes[0].directory = 1;
    str_copy(nodes[0].path, "/", sizeof nodes[0].path);

    (void)vfs_mkdir("/system");
    (void)vfs_mkdir("/system/apps");
    (void)vfs_mkdir("/system/bin");
    (void)vfs_mkdir("/home");
    (void)vfs_mkdir("/home/guest");
    (void)vfs_mkdir("/documents");
    (void)vfs_mkdir("/downloads");
    (void)vfs_mkdir("/tmp");
    (void)vfs_mkdir("/etc");
    (void)vfs_write("/etc/os-release", "NAME=NextOS\nVERSION=0.2-dev\nARCH=x86_64\n");
    (void)vfs_write("/documents/Welcome.txt", "Welcome to NextOS.\n");
    (void)vfs_write("/system/apps/README.txt", "Native GUI applications will use the NextOS application API.\n");
}

int vfs_exists(const char *path) { char p[VFS_PATH]; return find_path(path, p) >= 0; }
int vfs_isdir(const char *path) { char p[VFS_PATH]; int i = find_path(path, p); return i >= 0 && nodes[i].directory; }

int vfs_mkdir(const char *path) {
    char p[VFS_PATH];
    return vfs_normalize(path, p) && create_node(p, 1);
}

int vfs_touch(const char *path) {
    char p[VFS_PATH];
    if (!vfs_normalize(path, p)) return 0;
    int i = find_canonical(p);
    if (i >= 0) return !nodes[i].directory;
    return create_node(p, 0);
}

int vfs_write_n(const char *path, const void *data, size_t length) {
    char p[VFS_PATH];
    if ((!data && length) || length >= VFS_DATA || !vfs_normalize(path, p)) return 0;
    if (!vfs_touch(p)) return 0;
    int i = find_canonical(p);
    if (i < 0 || nodes[i].directory) return 0;
    const unsigned char *src = (const unsigned char *)data;
    for (size_t j = 0; j < length; ++j) nodes[i].data[j] = (char)src[j];
    nodes[i].data[length] = 0;
    nodes[i].size = (uint32_t)length;
    return 1;
}

int vfs_write(const char *path, const char *data) {
    if (!data) return 0;
    size_t n = str_len(data);
    return vfs_write_n(path, data, n);
}

const char *vfs_read(const char *path) {
    char p[VFS_PATH]; int i = find_path(path, p);
    return i >= 0 && !nodes[i].directory ? nodes[i].data : 0;
}

int vfs_read_n(const char *path, void *buffer, size_t capacity, size_t *length) {
    char p[VFS_PATH]; int i = find_path(path, p);
    if (i < 0 || nodes[i].directory || (!buffer && capacity)) return 0;
    if (length) *length = nodes[i].size;
    if (capacity < nodes[i].size) return 0;
    for (size_t j = 0; j < nodes[i].size; ++j) ((unsigned char *)buffer)[j] = (unsigned char)nodes[i].data[j];
    return 1;
}

size_t vfs_size(const char *path) {
    char p[VFS_PATH]; int i = find_path(path, p);
    return i >= 0 && !nodes[i].directory ? nodes[i].size : 0;
}

int vfs_remove(const char *path) {
    char p[VFS_PATH]; int i = find_path(path, p);
    if (i < 0 || str_eq(p, "/")) return 0;
    for (unsigned j = 0; j < VFS_NODES; ++j)
        if (nodes[j].used && (int)j != i && is_descendant(p, nodes[j].path)) return 0;
    nodes[i].used = 0;
    return 1;
}

int vfs_rename(const char *old_path, const char *new_path) {
    char oldp[VFS_PATH], newp[VFS_PATH];
    if (!vfs_normalize(old_path, oldp) || !vfs_normalize(new_path, newp)) return 0;
    int i = find_canonical(oldp);
    if (i < 0 || str_eq(oldp, "/") || find_canonical(newp) >= 0 || !parent_exists(newp)) return 0;
    if (nodes[i].directory && is_descendant(oldp, newp)) return 0;
    size_t old_len = str_len(oldp), new_len = str_len(newp);
    if (new_len >= VFS_PATH) return 0;
    /* Validate every descendant before changing anything (atomic rename). */
    for (unsigned j = 0; j < VFS_NODES; ++j) {
        if (!nodes[j].used || (int)j == i || !is_descendant(oldp, nodes[j].path)) continue;
        size_t tail_len = str_len(nodes[j].path + old_len);
        if (new_len + tail_len >= VFS_PATH) return 0;
        char candidate[VFS_PATH];
        str_copy(candidate, newp, sizeof candidate);
        str_copy(candidate + new_len, nodes[j].path + old_len, sizeof candidate - new_len);
        int collision = find_canonical(candidate);
        if (collision >= 0 && collision != (int)j) return 0;
    }
    str_copy(nodes[i].path, newp, sizeof nodes[i].path);
    for (unsigned j = 0; j < VFS_NODES; ++j) {
        if (!nodes[j].used || (int)j == i || !is_descendant(oldp, nodes[j].path)) continue;
        char candidate[VFS_PATH];
        str_copy(candidate, newp, sizeof candidate);
        str_copy(candidate + new_len, nodes[j].path + old_len, sizeof candidate - new_len);
        str_copy(nodes[j].path, candidate, sizeof nodes[j].path);
    }
    return 1;
}

unsigned vfs_list(const char *path, const char **names, unsigned max) {
    char p[VFS_PATH];
    if (!names || !vfs_normalize(path, p)) return 0;
    int parent = find_canonical(p);
    if (parent < 0 || !nodes[parent].directory) return 0;
    unsigned count = 0;
    for (unsigned i = 0; i < VFS_NODES && count < max; ++i) {
        if (!nodes[i].used || (int)i == parent || !is_descendant(p, nodes[i].path)) continue;
        const char *tail = nodes[i].path + (str_eq(p, "/") ? 1 : str_len(p) + 1);
        int direct = 1;
        for (const char *q = tail; *q; ++q) if (*q == '/') { direct = 0; break; }
        if (direct) names[count++] = nodes[i].path;
    }
    return count;
}

unsigned vfs_free_nodes(void) {
    unsigned free_count = 0;
    for (unsigned i = 0; i < VFS_NODES; ++i) if (!nodes[i].used) ++free_count;
    return free_count;
}
