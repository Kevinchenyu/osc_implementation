#ifndef PAGE_H
#define PAGE_H

#include "../lib/list.h"
#include <stdbool.h>
#include <stdint.h>

#define PAGE_SHIFT 12
#define PAGE_SIZE (1 << PAGE_SHIFT)

#define ALIGN_DOWN(addr) ((uintptr_t) (addr) & ~(PAGE_SIZE-1))
#define ALIGN_UP(addr) (((uintptr_t) (addr) + PAGE_SIZE - 1) & ~(PAGE_SIZE-1))

#define SZ_ALIGN_UP(sz) (((uint64_t) (sz) + PAGE_SIZE - 1) & ~(PAGE_SIZE-1))

typedef enum {
    PAGE_FREE,
    PAGE_BUDDY,
    PAGE_SLAB,
} page_type;

struct slab {
    void* base;
    void** head;
    uint32_t inuse;
    uint32_t objects;
    struct slab_pool* pool;
    struct list_head node;
};

struct page {
  page_type type;
  uint32_t order;
  int ref_count;
  struct list_head node;
  struct slab slab_info;
};

void region_init(void);
void region_reserve(uintptr_t base, uintptr_t size);
void pool_init(uintptr_t base_addr, uint32_t size);
void free_init();
void* alloc_by_size(size_t size);
void free(void* ptr);
void slab_pool_init();
void page_get(uint64_t pa);
void page_put(uint64_t pa);

#endif