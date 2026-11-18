#ifndef VM_H
#define VM_H

#include <stdint.h>
#include <stdbool.h>
#include "../lib/list.h"

#define NUM_INIT_PAGES 64

#define PGDIR_SHIFT 30
#define PGDIR_SIZE  (1UL << PGDIR_SHIFT)

#define PMD_SHIFT   21
#define PMD_SIZE    (1UL << PMD_SHIFT)

#define ALIGN_PMD_DOWN(addr) ((uintptr_t) (addr) & ~(PMD_SIZE-1))

#define PTE_FLAG 0xFF

#define PTE_V (1L << 0) // valid
#define PTE_R (1L << 1) // read
#define PTE_W (1L << 2) // write
#define PTE_X (1L << 3) // exec
#define PTE_U (1L << 4) // user
#define PTE_G (1L << 5) // global
#define PTE_A (1L << 6) // access
#define PTE_D (1L << 7) // dirty
#define PTE_COW (1L << 8) // cow

#define PTE_USER (PTE_V | PTE_A | PTE_D)

#define PROT_NONE  0
#define PROT_READ  1
#define PROT_WRITE 2
#define PROT_EXEC  4

#define PROT_ALL (PROT_READ | PROT_WRITE | PROT_EXEC)

#define MAP_ANONYMOUS 0x20
#define MAP_POPULATE  0x8000

typedef uint64_t pte_t;
typedef uint64_t* pagetable_t; 

struct va_map {
    uint64_t start;
    uint64_t end;
    int flags;
    struct list_head node;
};

uint64_t init_mmio_addr(uint64_t pa, uint64_t sz);
uint64_t init_dma_addr(uint64_t pa, uint64_t sz);
void init_address_space(uint64_t va, uint64_t pa);
void init_kernel_space(uint64_t va, uint64_t pa, uint64_t sz);
uint64_t vtop(uint64_t va);
uint64_t ptov(uint64_t pa);
pagetable_t upagetable_create(void);
bool pagetable_set_page(pagetable_t pagetable, uint64_t uva_page, uint64_t kpa_page, int perm);
int map_pages(pagetable_t pagetable, uint64_t va, uint64_t pa, uint64_t size, int flags, int init, int leaf_l);
uint64_t useraddr_trans(pagetable_t pagetable, uint64_t va);
void free_table(pagetable_t pagetable);
pagetable_t dup_pgtble(pagetable_t pagetable);
int copyinstr(pagetable_t pagetable, char *dst, uint64_t srcva, uint64_t max);
uint64_t vmfault(pagetable_t, uint64_t, int);

#endif