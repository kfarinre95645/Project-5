#include "fs.h"
#include "disk.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define DATA_START 4096
#define DATA_COUNT 4096
#define FAT_START 1
#define DIR_START 5
#define FREE -1
#define END -2
#define MAGIC 0x46533035

typedef struct { uint32_t magic, fat_start, dir_start, data_start; } Super;
typedef struct { char name[16]; int32_t size, first, used; } Entry;
typedef struct { int used, file, offset; } Descriptor;
static Entry directory[FS_MAX_FILES];
static int32_t fat[DATA_COUNT];
static Descriptor descriptors[FS_MAX_FD];
static char *mounted;

static int metadata(int writing) {
    char buf[BLOCK_SIZE];
    for (int i = 0; i < 4; i++) {
        if (writing) {
            memcpy(buf, fat + i * 1024, BLOCK_SIZE);
            if (block_write(FAT_START + i, buf) < 0) return -1;
        } else {
            if (block_read(FAT_START + i, buf) < 0) return -1;
            memcpy(fat + i * 1024, buf, BLOCK_SIZE);
        }
    }
    if (writing) {
        memset(buf, 0, sizeof buf);
        memcpy(buf, directory, sizeof directory);
        return block_write(DIR_START, buf);
    }
    if (block_read(DIR_START, buf) < 0) return -1;
    memcpy(directory, buf, sizeof directory);
    return 0;
}

int make_fs(char *disk_name) {
    if (mounted || !disk_name || make_disk(disk_name) < 0 || open_disk(disk_name) < 0) return -1;
    Super super = {MAGIC, FAT_START, DIR_START, DATA_START};
    char buf[BLOCK_SIZE] = {0};
    memcpy(buf, &super, sizeof super);
    memset(directory, 0, sizeof directory);
    for (int i = 0; i < DATA_COUNT; i++) fat[i] = FREE;
    int result = block_write(0, buf);
    if (result == 0) result = metadata(1);
    if (close_disk() < 0) return -1;
    return result;
}

int mount_fs(char *disk_name) {
    if (mounted || !disk_name) return -1;
    char *name = malloc(strlen(disk_name) + 1);
    if (!name) return -1;
    strcpy(name, disk_name);
    if (open_disk(disk_name) < 0) { free(name); return -1; }
    char buf[BLOCK_SIZE] = {0};
    Super super;
    int result = block_read(0, buf);
    memcpy(&super, buf, sizeof super);
    if (result < 0 || super.magic != MAGIC || super.fat_start != FAT_START || super.dir_start != DIR_START || super.data_start != DATA_START || metadata(0) < 0) {
        close_disk(); free(name); return -1;
    }
    memset(descriptors, 0, sizeof descriptors);
    mounted = name;
    return 0;
}

int umount_fs(char *disk_name) {
    if (!mounted || !disk_name || strcmp(mounted, disk_name)) return -1;
    if (metadata(1) < 0 || close_disk() < 0) return -1;
    free(mounted);
    mounted = NULL;
    memset(descriptors, 0, sizeof descriptors);
    return 0;
}

static int find_file(char *name) {
    if (!mounted || !name) return -1;
    for (int i = 0; i < FS_MAX_FILES; i++)
        if (directory[i].used && !strcmp(directory[i].name, name)) return i;
    return -1;
}

int fs_create(char *name) {
    if (!mounted || !name || !strlen(name) || strlen(name) > FS_MAX_NAME || find_file(name) >= 0) return -1;
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (!directory[i].used) {
            directory[i] = (Entry){.first = END, .used = 1};
            strcpy(directory[i].name, name);
            return 0;
        }
    }
    return -1;
}

int fs_delete(char *name) {
    int file = find_file(name);
    if (file < 0) return -1;
    for (int i = 0; i < FS_MAX_FD; i++)
        if (descriptors[i].used && descriptors[i].file == file) return -1;
    int block = directory[file].first;
    while (block != END) {
        int next = fat[block];
        fat[block] = FREE;
        block = next;
    }
    memset(&directory[file], 0, sizeof(Entry));
    return 0;
}

int fs_listfiles(char names[][FS_MAX_NAME + 1], int max_names) {
    if (!mounted || max_names < 0 || (!names && max_names)) return -1;
    int count = 0;
    for (int i = 0; i < FS_MAX_FILES && count < max_names; i++)
        if (directory[i].used) strcpy(names[count++], directory[i].name);
    return count;
}

int fs_free_blocks(void) {
    if (!mounted) return -1;
    int count = 0;
    for (int i = 0; i < DATA_COUNT; i++) if (fat[i] == FREE) count++;
    return count;
}

static int valid_fd(int fd) {
    return mounted && fd >= 0 && fd < FS_MAX_FD && descriptors[fd].used;
}

int fs_open(char *name) {
    int file = find_file(name);
    if (file < 0) return -1;
    for (int i = 0; i < FS_MAX_FD; i++) {
        if (!descriptors[i].used) {
            descriptors[i] = (Descriptor){1, file, 0};
            return i;
        }
    }
    return -1;
}

int fs_close(int fildes) {
    if (!valid_fd(fildes)) return -1;
    descriptors[fildes].used = 0;
    return 0;
}

int fs_get_filesize(int fildes) {
    if (!valid_fd(fildes)) return -1;
    return directory[descriptors[fildes].file].size;
}

int fs_lseek(int fildes, off_t offset) {
    if (!valid_fd(fildes) || offset < 0 || offset > fs_get_filesize(fildes)) return -1;
    descriptors[fildes].offset = (int)offset;
    return 0;
}

static int free_block(void) {
    for (int i = 0; i < DATA_COUNT; i++) if (fat[i] == FREE) return i;
    return -1;
}

static int block_at(Entry *entry, int index, int *previous) {
    int block = entry->first;
    *previous = END;
    while (index-- > 0 && block != END) {
        *previous = block;
        block = fat[block];
    }
    return block;
}

int fs_read(int fildes, void *buf, size_t nbyte) {
    if (!valid_fd(fildes) || (!buf && nbyte)) return -1;
    Descriptor *fd = &descriptors[fildes];
    Entry *entry = &directory[fd->file];
    size_t available = entry->size - fd->offset;
    if (nbyte > available) nbyte = available;
    size_t done = 0;
    int previous;
    int block = block_at(entry, fd->offset / BLOCK_SIZE, &previous);
    while (done < nbyte) {
        char data[BLOCK_SIZE];
        int within = fd->offset % BLOCK_SIZE;
        size_t chunk = BLOCK_SIZE - within;
        if (chunk > nbyte - done) chunk = nbyte - done;
        if (block_read(DATA_START + block, data) < 0) return done ? (int)done : -1;
        memcpy((char *)buf + done, data + within, chunk);
        done += chunk;
        fd->offset += (int)chunk;
        block = fat[block];
    }
    return (int)done;
}

int fs_write(int fildes, void *buf, size_t nbyte) {
    if (!valid_fd(fildes) || (!buf && nbyte)) return -1;
    Descriptor *fd = &descriptors[fildes];
    Entry *entry = &directory[fd->file];
    size_t available = DATA_COUNT * BLOCK_SIZE - fd->offset;
    if (nbyte > available) nbyte = available;
    size_t done = 0;
    int previous;
    int block = block_at(entry, fd->offset / BLOCK_SIZE, &previous);
    while (done < nbyte) {
        char data[BLOCK_SIZE] = {0};
        int fresh = block == END;
        if (fresh) {
            block = free_block();
            if (block < 0) break;
        } else if (block_read(DATA_START + block, data) < 0) return done ? (int)done : -1;
        int within = fd->offset % BLOCK_SIZE;
        size_t chunk = BLOCK_SIZE - within;
        if (chunk > nbyte - done) chunk = nbyte - done;
        memcpy(data + within, (char *)buf + done, chunk);
        if (block_write(DATA_START + block, data) < 0) return done ? (int)done : -1;
        if (fresh) {
            fat[block] = END;
            if (previous == END) entry->first = block;
            else fat[previous] = block;
        }
        done += chunk;
        fd->offset += (int)chunk;
        if (fd->offset > entry->size) entry->size = fd->offset;
        previous = block;
        block = fat[block];
    }
    return (int)done;
}

int fs_truncate(int fildes, off_t length) {
    if (!valid_fd(fildes) || length < 0 || length > fs_get_filesize(fildes)) return -1;
    int file = descriptors[fildes].file;
    Entry *entry = &directory[file];
    int keep = (int)((length + BLOCK_SIZE - 1) / BLOCK_SIZE);
    int block = entry->first;
    if (keep == 0) {
        entry->first = END;
    } else {
        int previous;
        int last = block_at(entry, keep - 1, &previous);
        block = fat[last];
        fat[last] = END;
    }
    while (block != END) {
        int next = fat[block];
        fat[block] = FREE;
        block = next;
    }
    entry->size = (int)length;
    for (int i = 0; i < FS_MAX_FD; i++) {
        if (descriptors[i].used && descriptors[i].file == file && descriptors[i].offset > length)
            descriptors[i].offset = (int)length;
    }
    return 0;
}
