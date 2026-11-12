#include "ramdisk.h"
#include "uart.h"
#include "../lib/string.h"

static const char *cpio_end_text = "TRAILER!!!";

static void* base_addr_start = (void*) 0;
static void* base_addr_end = (void*) 0;

static uint32_t hex_to_int(const char *str, int len);
static void* cpio_next_entry(const struct cpio_newc_header* header);
uint32_t cpio_get_filesize(const struct cpio_newc_header* header);

static inline uint8_t* align4(uint8_t* ptr)
{
    return (uint8_t *)(((uintptr_t)ptr + 3) & ~(uintptr_t)3);
}

void init_cpio_addr(uintptr_t addr_s, uintptr_t addr_e) {
    base_addr_start = (void*) addr_s;
    base_addr_end = (void*) addr_e;
};

void cpio_read_all_file(const char* read_buf[], int* size) {
    const struct cpio_newc_header* header = (const struct cpio_newc_header*) base_addr_start;
    uint32_t namesize;
    uint32_t filesize;
    char* data;
    const char* name = ".";
    while ((void *)header < base_addr_end) {
        if (strcmp(name, cpio_end_text) == 0) {
            break;
        }
        read_buf[*size] = name;
        (*size)++;
        void* next_entry = cpio_next_entry(header);
        header = (const struct cpio_newc_header*) next_entry;   
        name = cpio_get_name(header);
    }    
}

uint32_t cpio_find_file(char* file_name, char* read_buf) {
    const struct cpio_newc_header* header = (const struct cpio_newc_header*) base_addr_start;
    uint32_t filesize;
    char* data;
    const char* name = ".";
    while (strcmp(name, cpio_end_text) != 0 && (void *)header < base_addr_end) {
        if (strcmp(name, file_name) == 0) {
            filesize = hex_to_int(header->c_filesize, 8);
            if (filesize > 511) 
                filesize = 511;
            data = cpio_get_data(header);
            memcpy(read_buf, data, filesize);
            read_buf[filesize] = '\0';
            return filesize;
        } 
        void* next_entry = cpio_next_entry(header);
        header = (const struct cpio_newc_header*) next_entry;   
        name = cpio_get_name(header);
    }    
    return 0;
}

void* cpio_find_file_address(const char* file_name, uint32_t* filesize) {
    const struct cpio_newc_header* header = (const struct cpio_newc_header*) base_addr_start;
    char* addr;
    const char* name = ".";
    while (strcmp(name, cpio_end_text) != 0 && (void *)header < base_addr_end) {
        if (strcmp(name, file_name) == 0) {
            addr = cpio_get_data(header);
            *filesize = cpio_get_filesize(header);
            return (void *) addr;
        } 
        void* next_entry = cpio_next_entry(header);
        header = (const struct cpio_newc_header*) next_entry;   
        name = cpio_get_name(header);
    }    
    return (void *) 0;
}

static void* cpio_next_entry(const struct cpio_newc_header* header) {
    uint32_t namesize = hex_to_int(header->c_namesize, 8);
    uint32_t filesize = hex_to_int(header->c_filesize, 8);
    char* ptr = (char*) header;
    ptr+= CPIO_HEADER_SIZE;
    ptr+= namesize;
    ptr = align4(ptr);
    ptr+= filesize;
    ptr = align4(ptr);

    return (void *) ptr;
}

const char* cpio_get_name(const struct cpio_newc_header* header) {
    const char *filename = ((const char *)header) + CPIO_HEADER_SIZE;
    return filename;
}

char* cpio_get_data(const struct cpio_newc_header* header) {
    uint32_t namesize = hex_to_int(header->c_namesize, 8);
    uint8_t* ptr = (uint8_t*) header;
    ptr+= CPIO_HEADER_SIZE;
    ptr+= namesize;
    ptr = align4(ptr);
    return (char *) ptr;
}

uint32_t cpio_get_filesize(const struct cpio_newc_header* header) {
    uint32_t filesize = hex_to_int(header->c_filesize, 8);
    return filesize;
}

static uint32_t hex_to_int(const char *str, int len)
{
    uint32_t value = 0;

    for (int i = 0; i < len; i++) {
        value <<= 4;
        if (str[i] >= '0' && str[i] <= '9')
            value += str[i] - '0';
        else if (str[i] >= 'A' && str[i] <= 'F')
            value += str[i] - 'A' + 10;
        else if (str[i] >= 'a' && str[i] <= 'f')
            value += str[i] - 'a' + 10;
    }
    return value;
}