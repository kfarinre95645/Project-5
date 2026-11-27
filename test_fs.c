#include "fs.h"
#include "disk.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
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
