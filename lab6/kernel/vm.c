#include "vm.h"
#include "uart.h"
#include "riscv.h"
#include "palloc.h"
#include "../lib/string.h"

static int va_bound(uint64_t va);
static int leaf(pte_t* pte);
void initpage_table(pagetable_t pagetable, uint64_t pa);
int kvmmap(pagetable_t kpgtbl, uint64_t va, uint64_t pa, uint64_t sz, int flags, int leaf_l);
int map_pages(pagetable_t pagetable, uint64_t va, uint64_t pa, uint64_t size, int flags, int init, int leaf_l);
pte_t* walk(pagetable_t pagetable, uint64_t va, int alloc, int init, int leaf_l);

__attribute__((aligned(PAGE_SIZE)))
static uint64_t init_pgd[512];

extern char _kernel_end[];
uint64_t addr_start_h;
uint64_t addr_start_i;

#define PA_TO_VA(pa) ((uint64_t)(pa) + VA_OFFSET)
#define VA_TO_PA(va) ((uint64_t)(va) - VA_OFFSET)

#define MAKE_PTE(pa, flags) ((((unsigned long)(pa)) >> 12) << 10 | (flags))

#define PXMASK          0x1FF
#define PXSHIFT(level)  (PGSHIFT+(9*(level)))
#define PX(level, va) ((((uint64_t) (va)) >> PXSHIFT(level)) & PXMASK)

#define PTE2PA(pte) (((pte) >> 10) << 12)
#define PTE2VA(pte) ((((pte) >> 10) << 12) + VA_OFFSET)

#define PTE_V (1L << 0) // valid
#define PTE_R (1L << 1) // read
#define PTE_W (1L << 2) // write
#define PTE_X (1L << 3) // exec
#define PTE_U (1L << 4) // user
#define PTE_G (1L << 5) // global
#define PTE_A (1L << 6) // access
#define PTE_D (1L << 7) // dirty

#define PTE_KERNEL (PTE_V | PTE_R | PTE_W | PTE_X | PTE_G | PTE_A | PTE_D)
#define PTE_MMIO (PTE_V | PTE_R | PTE_W | PTE_G | PTE_A | PTE_D)

#define PTE_LEAF (PTE_R | PTE_W | PTE_X)

uint64_t vtop(uint64_t va)
{
    return (uint64_t) VA_TO_PA(va);
}

uint64_t ptov(uint64_t pa)
{
    return (uint64_t) PA_TO_VA(pa);
}

static int va_bound(uint64_t va)
{
    uint64_t upper = va >> 39;
    uint64_t sign = (va >> 38) & 1;

    return upper == (sign ? 0x1ffffff : 0);
}

static int leaf(pte_t* pte)
{
    return *pte & PTE_LEAF;
}

static uint64_t alloc_init_table_i(void)
{
    uint64_t pa = addr_start_i;
    addr_start_i += PAGE_SIZE;

    memset((void *)pa, 0, PAGE_SIZE);
    return pa;
}

static uint64_t alloc_init_table_h(void)
{
    uint64_t pa = addr_start_h;
    addr_start_h += PAGE_SIZE;

    return pa;
}

pte_t* allocate_pgtbl(int init) {
    void* ptr = init ? (void*) PA_TO_VA(alloc_init_table_h())
                     : alloc_by_size(PAGE_SIZE);
    return (pte_t*) ptr;
}

void setup_vm() {
  addr_start_h = (uint64_t) _kernel_end;
  addr_start_i = addr_start_h + PAGE_SIZE * NUM_INIT_PAGES;
  for (int i = 0; i < NUM_INIT_PAGES; i++) {
    initpage_table((pagetable_t) init_pgd, KERNEL_BASE + i * PMD_SIZE);
  }
  w_satp_flush((uint64_t) init_pgd);
}

uint64_t init_mmio_addr(uint64_t pa, uint64_t sz) {
  pa = ALIGN_DOWN(pa);
  uint64_t va = PA_TO_VA(pa);
  uint64_t total_sz = SZ_ALIGN_UP(sz);
  kvmmap((pagetable_t) init_pgd, va, pa, total_sz, PTE_MMIO, 0);
  return va;
};

uint64_t init_kernel_space(uint64_t pa) {
  pa = ALIGN_DOWN(pa);
  uint64_t va = PA_TO_VA(pa);
  kvmmap((pagetable_t) init_pgd, va, pa, PMD_SIZE, PTE_KERNEL, 1);
  return va;
};

void drop_identity_map(void)
{
    int idx;
    for (int i = 0; i < NUM_INIT_PAGES; i++) {
      idx = PX(2, KERNEL_BASE + i * PMD_SIZE);
      init_pgd[idx] = 0;     
    }
    asm("sfence.vma");
}

// add a mapping to the kernel page table.
// only used when booting.
// does not flush TLB or enable paging.
int kvmmap(pagetable_t kpgtbl, uint64_t va, uint64_t pa, uint64_t sz, int flags, int leaf_l)
{
  if(map_pages(kpgtbl, va, pa, sz, flags, 1, leaf_l) == 0)
    sfence_vma();
  return 0;
}

// add a mapping to the kernel page table.
// only used when booting.
// does not flush TLB or enable paging.
void initpage_table(pagetable_t pagetable, uint64_t pa)
{ 
  pagetable_t cur_pagetable = pagetable;
  uint64_t page_addr;
  uint64_t va_identity;
  uint64_t va_higer_half;
  pte_t* pte;
  va_identity = pa;
  va_higer_half = PA_TO_VA(pa);
  // identity
  pte = &pagetable[PX(2, va_identity)];
  if (!(*pte & PTE_V)) {
    page_addr = alloc_init_table_i();
    *pte = MAKE_PTE(page_addr, PTE_V);
  } 
  cur_pagetable = (pagetable_t) PTE2PA(*pte);
  pte = &cur_pagetable[PX(1, va_identity)];
  if (!(*pte & PTE_V)) {
    *pte = MAKE_PTE(pa, PTE_V | PTE_R | PTE_W | PTE_X | PTE_G | PTE_A | PTE_D);
  }    

  // higher half
  pte = &pagetable[PX(2, va_higer_half)];
  if (!(*pte & PTE_V)) {
    page_addr = alloc_init_table_h();
    memset((void *)page_addr, 0, PAGE_SIZE);
    *pte = MAKE_PTE(page_addr, PTE_V);
  } 
  cur_pagetable = (pagetable_t) PTE2PA(*pte);
  pte = &cur_pagetable[PX(1, va_higer_half)];
  if (!(*pte & PTE_V)) {
    *pte = MAKE_PTE(pa, PTE_V | PTE_R | PTE_W | PTE_X | PTE_G | PTE_A | PTE_D);
  }    
}

int map_pages(pagetable_t pagetable, uint64_t va, uint64_t pa, uint64_t size, int flags, int init, int leaf_l)
{
  uint64_t pte_sz;
  if (leaf_l)
    pte_sz = PMD_SIZE;
  else
    pte_sz = PAGE_SIZE;
  if((va % pte_sz) != 0)
    return -1;

  if((size % pte_sz) != 0)
    return -1;

  if(size == 0)
    return -1;

  uint64_t cur_va = va;
  uint64_t last = va + size - pte_sz;

  pte_t* pte;
  for (;;) {
    if((pte = walk(pagetable, cur_va, 1, init, leaf_l)) == 0)
      return -1;
    *pte = MAKE_PTE(pa, flags);
    if(cur_va == last)
       break;
    cur_va += pte_sz;
    pa += pte_sz;
  }
  return 0;
}

pte_t*
walk(pagetable_t pagetable, uint64_t va, int alloc, int init, int leaf_l)
{
  if(!va_bound(va))
    return 0;

  for(int level = 2; level > leaf_l; level--) {
    pte_t* pte = &pagetable[PX(level, va)];
    if (leaf(pte)) 
      return 0;
    if(*pte & PTE_V) {
      pagetable = (pagetable_t)PTE2VA(*pte);
    } else {
      if(!alloc || (pagetable = allocate_pgtbl(init)) == 0)
        return 0;
      memset(pagetable, 0, PAGE_SIZE);
      *pte = MAKE_PTE(VA_TO_PA(pagetable), PTE_V);
    }
  }
  return &pagetable[PX(0, va)];
}

// Look up a virtual address, return the physical address,
// or 0 if not mapped.
// Can only be used to look up user pages.
uint64_t
walkaddr(pagetable_t pagetable, uint64_t va)
{
  pte_t *pte;
  uint64_t pa;

  if(!va_bound(va))
    return 0;

  pte = walk(pagetable, va, 0, 0, 0);
  if(pte == 0)
    return 0;
  if((*pte & PTE_V) == 0)
    return 0;
  if((*pte & PTE_U) == 0)
    return 0;
  pa = PTE2PA(*pte);
  return pa;
}