/* SPDX-License-Identifier: MIT */
#include "check.h"
#include "vfs.h"

int main(void) {
    vfs_init();
    CHECK(vfs_exists("/"));
    CHECK(vfs_isdir("/system/../documents"));
    CHECK(vfs_exists("//documents///Welcome.txt"));
    CHECK(!vfs_exists("/documents/../../escape"));
    CHECK(vfs_mkdir("/home/guest/work"));
    CHECK(vfs_touch("/home/guest/work/a.txt"));
    CHECK(vfs_write("/home/guest/work/a.txt", "hello"));
    CHECK(vfs_size("/home/guest/work/a.txt") == 5);
    CHECK(vfs_read("/home/guest/work/a.txt") != 0);
    CHECK(vfs_list("/", (const char *[]){0}, 0) == 0);
    const char *items[VFS_NODES];
    unsigned n = vfs_list("/", items, VFS_NODES);
    CHECK(n > 0);
    int found_documents = 0;
    for (unsigned i = 0; i < n; ++i) if (items[i][0] == '/' && items[i][1] == 'd') found_documents = 1;
    CHECK(found_documents);
    CHECK(!vfs_write_n("/home/guest/work/a.txt", "x", VFS_DATA));
    CHECK(!vfs_mkdir("/home/guest/work/a.txt/child"));
    CHECK(!vfs_remove("/home/guest/work"));
    CHECK(vfs_remove("/home/guest/work/a.txt"));
    CHECK(vfs_remove("/home/guest/work"));
    CHECK(!vfs_normalize("/bad/" "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", (char[VFS_PATH]){0}));
    return check_report("vfs_test");
}
