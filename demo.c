#include "fs.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    char data[21000], output[21000];
    char names[FS_MAX_FILES][FS_MAX_NAME + 1];
    for (int i = 0; i < 21000; i++) data[i] = (char)(i % 127);
    if (argc != 2 || (strcmp(argv[1], "write") && strcmp(argv[1], "read"))) {
        fprintf(stderr, "Usage: %s write|read\n", argv[0]);
        return 1;
    }
    if (!strcmp(argv[1], "write")) {
        assert(make_fs("demo.disk") == 0);
        assert(mount_fs("demo.disk") == 0);
        assert(fs_create("original") == 0);
        int fd = fs_open("original");
        assert(fd >= 0 && fs_write(fd, data, sizeof data) == sizeof data);
        assert(fs_close(fd) == 0);
        printf("Wrote 21000 bytes; free blocks: %d\n", fs_free_blocks());
    } else {
        assert(mount_fs("demo.disk") == 0);
        int fd = fs_open("original");
        assert(fd >= 0);
        int offsets[] = {0, 4090, 8190, 20000};
        for (int i = 0; i < 4; i++) {
            assert(fs_lseek(fd, offsets[i]) == 0);
            assert(fs_read(fd, output, 100) == 100);
            assert(!memcmp(output, data + offsets[i], 100));
        }
        assert(fs_lseek(fd, 0) == 0);
        assert(fs_read(fd, output, sizeof output) == sizeof output);
        assert(!memcmp(data, output, sizeof data));
        assert(fs_create("copy") == 0);
        int copy = fs_open("copy");
        assert(copy >= 0 && fs_write(copy, output, sizeof output) == sizeof output);
        assert(fs_lseek(copy, 0) == 0);
        assert(fs_read(copy, output, sizeof output) == sizeof output);
        assert(!memcmp(data, output, sizeof data));
        printf("Copy verified; free blocks before deletion: %d\n", fs_free_blocks());
        assert(fs_close(copy) == 0 && fs_close(fd) == 0);
        assert(fs_delete("original") == 0);
        assert(fs_listfiles(names, FS_MAX_FILES) == 1 && !strcmp(names[0], "copy"));
        assert(fs_free_blocks() == 4090);
        printf("Remaining file: %s; free blocks: %d\n", names[0], fs_free_blocks());
    }
    assert(umount_fs("demo.disk") == 0);
    return 0;
}
