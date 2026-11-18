#include "palloc.h"
#include "uart.h"
#include "riscv.h"
#include "vm.h"

#define MAX_ORDER 11
#define MAX_RESERVED 128
#define MAX_SLAB_POOL 9

#define BLOCK_SIZE(order) (PAGE_SIZE << (order))
#define BUDDY_INDEX(idx, order) (((size_t)(idx)) ^ (1UL << (order)))

#define INIT_LIST_HEAD(ptr) do { (ptr)->next = (ptr); (ptr)->prev = (ptr);} while (0)

#define PFN_TO_ADDR(base, index) ((base) + ((index) << PAGE_SHIFT))
#define ADDR_TO_PFN(base, addr) ((((uintptr_t) ((addr) - (base))) >> PAGE_SHIFT))

static const size_t slab_sizes[] = {
    8,
    16,
    32,
    64,
    128,
    256,
    512,
    1024,
    2048,
};

static const size_t slab_object_cnt[] = {
    512,
    256,
    128,
    64,
    32,
    16,
    8,
    4,
    2,
};

struct region {
  uintptr_t base;
  uint32_t size;
};

struct memregion {
  struct region* regions;
  int cnt;
  int max;
};

struct pool {
  uintptr_t base;
  uintptr_t end;
  size_t page_cnt; 
  struct page* pages; // all page
  struct list_head block_free_list[MAX_ORDER]; // buddy
  unsigned long nr_free[MAX_ORDER];
};

struct slab_pool {
  size_t slab_cnt;
  size_t object_size;
  unsigned int order;
  struct list_head free;
};

uint32_t get_order(size_t size);
static bool is_page_reserved(uintptr_t addr);
static void free_page_by_idx(uint32_t idx);
static void free_pages(uint32_t idx, uint32_t order);
static void free_pages_print(uint32_t idx, uint32_t order);
static struct page* allocate_by_page_order(uint32_t order);
static void init_slab_head(struct slab* slab, uint32_t size);
static void* allocate_by_slab(uint32_t size);
static void free_by_slab(uint32_t idx, void* addr_pa);
static uint32_t get_slab_pool_idx(size_t size);

static struct memregion reserved;
static struct region init_regions[MAX_RESERVED];
static struct pool memory_pool;
struct slab_pool slab_pools[MAX_SLAB_POOL];

uint32_t page_to_index(struct page* page) {
  return page - memory_pool.pages;
}

void* page_to_pa_addr(struct page* page) {
  return (void*) ptov(PFN_TO_ADDR(memory_pool.base, page - memory_pool.pages));
}

void* page_to_va_addr(struct page* page) {
  return (void*) ptov(PFN_TO_ADDR(memory_pool.base, page - memory_pool.pages));
}

struct page* addr_to_page(uint64_t addr) {
  int idx = ADDR_TO_PFN(memory_pool.base, addr);
  struct page *p = &memory_pool.pages[idx];
  return p;
}

void region_init() {
  reserved.regions = &init_regions[0];
  reserved.cnt = 0;
  reserved.max = MAX_RESERVED;
}

void region_reserve(uintptr_t base, uintptr_t size) {
   uartwrite_buf("region_reserve\n", 32);
    if (size == 0) return;

    uintptr_t end = base + size;
    // oversize
    if (end < base) return;

    uintptr_t aligned_base = ALIGN_DOWN(base); 
    uintptr_t aligned_end = ALIGN_UP(end);

    uintptr_t aligned_size = aligned_end - aligned_base;
    int i;

    for (i = 0; i < reserved.cnt; i++) {
        uintptr_t r_base = reserved.regions[i].base;
        uintptr_t r_end  = r_base + reserved.regions[i].size;

        if (aligned_end < r_base) {
            break;
        }

        if (aligned_base <= r_end && aligned_end >= r_base) {
            uintptr_t new_base = (aligned_base < r_base) ? aligned_base : r_base;
            uintptr_t new_end  = (aligned_end > r_end)   ? aligned_end  : r_end;

            reserved.regions[i].base = new_base;
            reserved.regions[i].size = new_end - new_base;

            int j = i + 1;
            while (j < reserved.cnt) {
                uintptr_t next_base = reserved.regions[j].base;
                uintptr_t next_end  = next_base + reserved.regions[j].size;

                if (new_end >= next_base) {
                    if (next_end > new_end) {
                        new_end = next_end;
                        reserved.regions[i].size = new_end - new_base;
                    }
                    for (int k = j; k < reserved.cnt - 1; k++) {
                        reserved.regions[k] = reserved.regions[k + 1];
                    }
                    reserved.cnt--;
                } else {
                    break;
                }
            }
            return;
        }
    }

    if (reserved.cnt >= reserved.max) {
        return;
    }

    for (int j = reserved.cnt; j > i; j--) {
        reserved.regions[j] = reserved.regions[j - 1];
    }

    reserved.regions[i].base = aligned_base;
    reserved.regions[i].size = aligned_size;
    reserved.cnt++;
}

/* buddy page */

void pool_init(uintptr_t base_addr, uint32_t size) {
  extern uint64_t addr_start_h;

  uintptr_t real_base = base_addr; 
  uint64_t real_sz = size;
  if (KERNEL_BASE > base_addr) {
    real_base = KERNEL_BASE;
    real_sz -= (KERNEL_BASE - base_addr);
  }
    
  uint32_t pages = size / PAGE_SIZE;
  memory_pool.page_cnt = pages;
  memory_pool.base = real_base;
  memory_pool.end = real_base + real_sz;

  // init remain pgtable
  uintptr_t cur_addr = KERNEL_BASE + NUM_INIT_PAGES * PMD_SIZE;
  while (cur_addr < memory_pool.end) {
    init_address_space(ptov(cur_addr), cur_addr);
    cur_addr += PMD_SIZE;
  }

  uint64_t pages_start = addr_start_h;
  memory_pool.pages = (struct page*) ptov(pages_start);
  size_t i;
  for (i = 0; i < pages; i++) {
    struct page* p = &memory_pool.pages[i];
    p->order = -1;
    p->type = PAGE_FREE;
    p->ref_count = 0;
  }
  uintptr_t pages_end = pages_start + pages * sizeof(struct page);
  region_reserve(KERNEL_BASE, pages_end - KERNEL_BASE);
}

static bool is_page_reserved(uintptr_t addr) {
  for (int i = 0; i < reserved.cnt; i++) {
    uintptr_t r_base = reserved.regions[i].base;
    uintptr_t r_end = r_base + reserved.regions[i].size;
    if (addr >= r_base && addr < r_end) {
      return true;
    }    
  }
  return false;
}

void free_init() {
  for (int order = 0; order < MAX_ORDER; order++) {
    INIT_LIST_HEAD(&memory_pool.block_free_list[order]);
  }
  int i = 0;
  while (i < memory_pool.page_cnt) {
    if (!is_page_reserved(PFN_TO_ADDR(memory_pool.base, i))) {
      free_pages(i, 0);
    }
    i++;
  }
}

// ptr is va address
void free(void* ptr) {
  uintptr_t addr = (uintptr_t) ptr;
  void* addr_start = (void*) ALIGN_DOWN(addr);
  uint64_t addr_pa = vtop((uint64_t) addr_start);
  if (addr_pa < memory_pool.base || addr_pa > memory_pool.end)
    return;
  int idx = ADDR_TO_PFN(memory_pool.base, addr_pa);
  struct page *p = &memory_pool.pages[idx];
  if (p->type == PAGE_FREE) {
    return; 
  }  
  if (p->type == PAGE_SLAB) {
    free_by_slab(idx, ptr);
  } else {
    uint8_t order = p->order; 
    free_pages_print(idx, order);
  }
}

static void free_page_by_idx(uint32_t idx) {
    struct page *p = &memory_pool.pages[idx];
    if (p->type == PAGE_FREE) {
        return; 
    }
    uint8_t order = p->order; 
    free_pages(idx, order);
}

static void free_pages_print(uint32_t idx, uint32_t order) {
  // uartwrite_buf("free idx : ", 16);
  // print_num(idx);
  // print_next_line();
  struct page* p = &memory_pool.pages[idx];
  uint32_t buddy_idx;
  while (order < MAX_ORDER - 1) {
    buddy_idx = BUDDY_INDEX(idx, order);
    // uartwrite_buf("buddy idx : ", 16);
    // print_num(buddy_idx);
    // print_next_line();
    if (buddy_idx >= memory_pool.page_cnt) {
      break;
    }
    struct page* buddy = &memory_pool.pages[buddy_idx];
    if (buddy->type != PAGE_FREE || buddy->order != order) {
      break;
    }

    list_del(&buddy->node);

    buddy->type = PAGE_BUDDY;
    buddy->order = -1;
    if (buddy_idx < idx) {
      idx = buddy_idx;
      p = buddy;
    }
    order++;
  }
  p->order = order;
  p->type = PAGE_FREE;
  // uartwrite_buf("end free order : ", 32);
  // print_num(order);
  list_add(&p->node, &memory_pool.block_free_list[order]);
}

static void free_pages(uint32_t idx, uint32_t order) {
  struct page* p = &memory_pool.pages[idx];
  uint32_t buddy_idx;
  while (order < MAX_ORDER - 1) {
    buddy_idx = BUDDY_INDEX(idx, order);
    if (buddy_idx >= memory_pool.page_cnt) {
      break;
    }
    struct page* buddy = &memory_pool.pages[buddy_idx];
    if (buddy->type != PAGE_FREE || buddy->order != order) {
      break;
    }

    list_del(&buddy->node);

    buddy->type = PAGE_BUDDY;
    buddy->order = 0;
    if (buddy_idx < idx) {
      idx = buddy_idx;
      p = buddy;
    }
    order++;
  }
  p->order = order;
  p->type = PAGE_FREE;
  list_add(&p->node, &memory_pool.block_free_list[order]);
}

void* alloc_by_size(size_t size) {
  if (size <= (PAGE_SIZE >> 1)) {
    return allocate_by_slab(get_slab_pool_idx(size));
  }
  struct page* req_page = allocate_by_page_order(get_order(size));
  if (req_page == NULL) {
    // uartwrite_buf("get pfn : ", 16);
    // print_num(0);
    return NULL;
  }
  uint32_t pfn = req_page - memory_pool.pages;
  // uartwrite_buf("get pfn : ", 16);
  // print_num(pfn);
  return (void*) ptov(PFN_TO_ADDR(memory_pool.base, pfn));
}

uint32_t get_order(size_t size) {
    size_t pages_req = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    
    uint32_t order = 0;
    size_t pages = 1;
    while (pages < pages_req) {
        pages <<= 1;
        order++;
    }
    // uartwrite_buf("allocate order : ", 32);
    // print_num(order);
    return order;
}

static struct page* allocate_by_page_order(uint32_t order) {
  struct page* p = NULL;
  uint32_t cur_order;
  for (cur_order = order; cur_order < MAX_ORDER; cur_order++) {
    struct list_head* head = &memory_pool.block_free_list[cur_order];
    if (list_empty(&memory_pool.block_free_list[cur_order])) {
      continue;
    }
    p = list_first_entry(head, struct page, node);
    p->type = PAGE_BUDDY;
    
    list_del(&p->node);
    struct page* buddy;
    while (cur_order > order) {
      cur_order--;
      uint32_t buddy_idx = BUDDY_INDEX(page_to_index(p), cur_order);
      buddy = &memory_pool.pages[buddy_idx];
      buddy->order = cur_order;
      buddy->type = PAGE_FREE;
      list_add(&buddy->node, &memory_pool.block_free_list[cur_order]);
    }
    p->order = order;
    break;
  }
  // uartwrite_buf("page address : ", 32);
  // print_hex((uintptr_t) p);
  return p;
}

/* slab */

void slab_pool_init() {
  struct slab_pool* pool;
  for (int i = 0; i < MAX_SLAB_POOL; i++) {
    pool = &slab_pools[i];
    pool->slab_cnt = 0;
    pool->object_size = slab_sizes[i];
    pool->order = 0;
    INIT_LIST_HEAD(&pool->free);
  }
}

static void* allocate_by_slab(uint32_t pool_idx) {
  struct slab_pool* pool = &slab_pools[pool_idx];
  struct slab* free_slab;
  if (list_empty(&pool->free)) {
    struct page* req_page = allocate_by_page_order(pool->order);
    req_page->type = PAGE_SLAB;
    free_slab = &req_page->slab_info;
    free_slab->objects = slab_object_cnt[pool_idx];
    free_slab->inuse = 0;
    free_slab->base = page_to_va_addr(req_page);
    free_slab->pool = pool;
    list_add(&free_slab->node, &pool->free);
    init_slab_head(free_slab, slab_sizes[pool_idx]);
  } else {
    struct list_head* head = &pool->free;
    free_slab = list_first_entry(head, struct slab, node);
  }
  /* allocate */
  void** free_ptr = free_slab->head;
  if (free_ptr == NULL)
    return NULL;

  free_slab->head = (void**)*free_ptr;  
  free_slab->inuse++;

  if (free_slab->inuse == free_slab->objects) {
    list_del(&free_slab->node);
  }
  
  return (void*) free_ptr;
}

static uint32_t get_slab_pool_idx(size_t size) {
  uint32_t idx = 0;
  while (idx < MAX_SLAB_POOL) {
    if (slab_sizes[idx] >= size) {
      break;
    }
    idx++;
  }
  return idx;
}

static void init_slab_head(struct slab* slab, uint32_t size) {
  slab->head = (void **) slab->base;

  /* Create a NULL-terminated slab freelist */
  char* item = (char *) slab->head;
  for (unsigned i = 0; i < slab->objects; ++i) {
      *((void **) item) = item + size;
      item += size;
  }
  *((void **) item) = NULL;
}

static void free_by_slab(uint32_t idx, void* addr_va) {
  struct page* p = &memory_pool.pages[idx];
  struct slab* slab = &p->slab_info;
  
  void** cur_head = slab->head;
  *(void**)addr_va = cur_head;
  slab->head = (void**)addr_va;

  if (slab->inuse == slab->objects) {
    list_add(&slab->node, &slab->pool->free);
  }
  slab->inuse--;
  if (slab->inuse == 0) {
    list_del(&slab->node);
    free_pages(idx, slab->pool->order);
  }
}

void page_get(uint64_t pa)
{
    struct page *p = addr_to_page(pa);
    p->ref_count++;
}

void page_put(uint64_t pa)
{
  struct page *p = addr_to_page(pa);

  if (--p->ref_count == 0)
    free((void*)pa);  
}