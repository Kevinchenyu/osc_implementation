#ifndef RAMDISK_H
#define RAMDISK_H

#include <stdint.h>

#define CPIO_HEADER_SIZE 110

struct cpio_newc_header {
    char c_magic[6];
    char c_ino[8];
    char c_mode[8];
    char c_uid[8];
    char c_gid[8];
    char c_nlink[8];
    char c_mtime[8];
    char c_filesize[8];
    char c_devmajor[8];
    char c_devminor[8];
    char c_rdevmajor[8];
    char c_rdevminor[8];
    char c_namesize[8];
    char c_check[8];
};

void init_cpio_addr(uintptr_t addr_s, uintptr_t addr_e);
uint32_t cpio_find_file(char* file_name, char* read_buf);
char* cpio_get_data(const struct cpio_newc_header* header);
const char* cpio_get_name(const struct cpio_newc_header* header);
void cpio_read_all_file(const char* read_buf[], int* size);
void* cpio_find_file_address(const char* file_name, uint32_t* filesize);

#endif