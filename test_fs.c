#include "fs.h"
#include "disk.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int test_final(void) {
    const int capacity = 4096 * 4096;
    char *data = malloc(capacity + 1), *out = malloc(capacity);
    assert(data && out);
    for (int i = 0; i <= capacity; i++) data[i] = (char)(i % 251);
    assert(make_fs("final.disk") == 0 && mount_fs("final.disk") == 0);
    assert(fs_create("big") == 0 && fs_create("small") == 0);
    int a = fs_open("big"), b = fs_open("big"), c = fs_open("small");
    assert(a >= 0 && b >= 0 && c >= 0);
    assert(fs_write(a, data, capacity + 1) == capacity);
    assert(fs_free_blocks() == 0 && fs_write(c, data, 1) == 0);
    assert(fs_read(b, out, capacity) == capacity && !memcmp(data, out, capacity));
    assert(fs_truncate(a, capacity + 1) == -1 && fs_truncate(a, -1) == -1);
    assert(fs_truncate(a, 8192) == 0 && fs_free_blocks() == 4094);
    assert(fs_read(b, out, 1) == 0 && fs_get_filesize(b) == 8192);
    assert(fs_write(b, data + 8192, 10) == 10);
    assert(fs_get_filesize(a) == 8202 && fs_free_blocks() == 4093);
    assert(fs_truncate(a, 4097) == 0 && fs_free_blocks() == 4094);
    assert(fs_write(b, data + 4097, 100) == 100);
    assert(fs_lseek(a, 0) == 0 && fs_read(a, out, 4197) == 4197);
    assert(!memcmp(data, out, 4197));
    assert(fs_truncate(a, 0) == 0 && fs_free_blocks() == 4096);
    assert(fs_write(b, data, capacity) == capacity);
    assert(fs_close(a) == 0 && fs_close(b) == 0 && fs_delete("big") == 0);
    assert(fs_free_blocks() == 4096 && fs_write(c, data, 1) == 1);
    assert(fs_close(c) == 0 && fs_delete("small") == 0);
    char name[16];
    for (int i = 0; i < 64; i++) { snprintf(name, sizeof name, "file%d", i); assert(fs_create(name) == 0); }
    assert(fs_create("overflow") == -1);
    assert(umount_fs("final.disk") == 0);
    free(data); free(out);
    puts("Final edge-case tests passed");
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "final")) return test_final();
    char data[21000], output[21000];
    for (int i = 0; i < (int)sizeof data; i++) data[i] = (char)(i % 127);
    if (argc == 2 && !strcmp(argv[1], "read")) {
        assert(mount_fs("week2.disk") == 0);
        int fd = fs_open("sample");
        assert(fd >= 0);
        memset(data + 4090, 'X', 20);
        assert(fs_read(fd, output, sizeof output) == sizeof output);
        assert(!memcmp(data, output, sizeof data));
        assert(fs_delete("sample") == -1);
        assert(fs_close(fd) == 0);
        assert(fs_delete("sample") == 0);
        assert(fs_free_blocks() == 4096);
        assert(umount_fs("week2.disk") == 0);
    } else {
        assert(make_disk("week2.disk") == 0);
        assert(mount_fs("week2.disk") == -1);
        assert(make_fs("week2.disk") == 0);
        assert(mount_fs("week2.disk") == 0);
        assert(fs_create("") == -1);
        assert(fs_create("1234567890123456") == -1);
        assert(fs_create("sample") == 0);
        assert(fs_create("sample") == -1);
        char names[64][16];
        assert(fs_listfiles(names, 64) == 1 && !strcmp(names[0], "sample"));
        int fd = fs_open("sample"), second = fs_open("sample");
        assert(fd >= 0 && second >= 0 && fd != second);
        assert(fs_write(fd, data, sizeof data) == sizeof data);
        assert(fs_free_blocks() == 4090);
        assert(fs_read(second, output, 100) == 100 && !memcmp(data, output, 100));
        assert(fs_lseek(fd, 4090) == 0);
        memset(data + 4090, 'X', 20);
        assert(fs_write(fd, data + 4090, 20) == 20);
        assert(fs_get_filesize(second) == sizeof data);
        assert(fs_lseek(second, 4080) == 0);
        assert(fs_read(second, output, 50) == 50 && !memcmp(data + 4080, output, 50));
        for (int i = 2; i < 32; i++) assert(fs_open("sample") >= 0);
        assert(fs_open("sample") == -1);
        assert(umount_fs("week2.disk") == 0);
    }
    puts("Tests passed");
    return 0;
}
