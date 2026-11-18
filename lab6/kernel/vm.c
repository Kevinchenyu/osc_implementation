#include "vm.h"
#include "uart.h"
#include "riscv.h"
#include "palloc.h"
#include "thread.h"
#include "../lib/string.h"

static int va_bound(uint64_t va);
static int leaf(pte_t* pte);
void initpage_table(pagetable_t pagetable, uint64_t pa);
int kvmmap(pagetable_t kpgtbl, uint64_t va, uint64_t pa, uint64_t sz, int flags, int leaf_l);
int map_pages(pagetable_t pagetable, uint64_t va, uint64_t pa, uint64_t size, int flags, int init, int leaf_l);
pte_t* walk(pagetable_t pagetable, uint64_t va, int alloc, int init, int leaf_l);
void free_pagetable(pagetable_t pagetable, int level);
pagetable_t duplicate_pagetable(pagetable_t pagetable, int level);
int isstack_extend(struct thread* t, uint64_t va);
pte_t is_cow(pagetable_t pagetable, uint64_t va);

__attribute__((aligned(PAGE_SIZE)))
static uint64_t kernel_pgd[512];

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
    initpage_table((pagetable_t) kernel_pgd, KERNEL_BASE + i * PMD_SIZE);
  }
  w_satp_flush((uint64_t) kernel_pgd);
}

uint64_t init_mmio_addr(uint64_t pa, uint64_t sz) {
  pa = ALIGN_DOWN(pa);
  uint64_t va = PA_TO_VA(pa);
  uint64_t total_sz = SZ_ALIGN_UP(sz);
  kvmmap((pagetable_t) kernel_pgd, va, pa, total_sz, PTE_MMIO, 0);
  return va;
};

uint64_t init_dma_addr(uint64_t pa, uint64_t sz) {
  pa = ALIGN_PMD_DOWN(pa);
  uint64_t va = PA_TO_VA(pa);
  uint64_t total_sz = SZ_ALIGN_UP(sz);
  kvmmap((pagetable_t) kernel_pgd, va, pa, total_sz, PTE_MMIO, 1);
  return va;
};

void init_address_space(uint64_t va, uint64_t pa) {
  kvmmap((pagetable_t) kernel_pgd, va, pa, PMD_SIZE, PTE_KERNEL, 1);
};

void init_kernel_space(uint64_t va, uint64_t pa, uint64_t sz) {
  kvmmap((pagetable_t) kernel_pgd, va, pa, sz, PTE_KERNEL, 0);
};

void drop_identity_map(void)
{
    int idx;
    for (int i = 0; i < NUM_INIT_PAGES; i++) {
      idx = PX(2, KERNEL_BASE + i * PMD_SIZE);
      kernel_pgd[idx] = 0;     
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
    *pte = MAKE_PTE(pa, PTE_KERNEL);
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
    *pte = MAKE_PTE(pa, PTE_KERNEL);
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
  pa = PTE2VA(*pte);
  return pa;
}

uint64_t unmapaddr(pagetable_t pagetable, uint64_t va)
{
  pte_t *pte;
  uint64_t v_pa;

  if(!va_bound(va))
    return 0;

  pte = walk(pagetable, va, 0, 0, 0);
  if(pte == 0)
    return 0;
  if((*pte & PTE_V) == 0)
    return 0;
  if((*pte & PTE_U) == 0)
    return 0;
  v_pa = PTE2VA(*pte);
  free((void*)v_pa);
  *pte = 0;
  return 1;
}

// create an empty user page table.
// returns 0 if out of memory.
pagetable_t
upagetable_create()
{
  pagetable_t pagetable;
  pagetable = (pagetable_t) alloc_by_size(PAGE_SIZE);
  if(pagetable == 0)
    return 0;
  memset(pagetable, 0, PAGE_SIZE);
  return pagetable;
}

bool pagetable_set_page(pagetable_t pagetable, uint64_t uva_page, uint64_t kpa_page, int perm) {
  int flags = PTE_USER | perm;
  return map_pages(pagetable, uva_page, kpa_page, PAGE_SIZE, flags, 0, 0) == 0;
}

pagetable_t dup_pgtble(pagetable_t pagetable) {
  return duplicate_pagetable(pagetable, 2);
}

pagetable_t duplicate_pagetable(pagetable_t pagetable, int level) {
  pagetable_t dup_p = upagetable_create();
  if (dup_p == 0)
    return 0;
  for(int i = 0; i < 512; i++) {
    pte_t pte = pagetable[i];
    if (!(pte & PTE_V))
      continue;
    if (!leaf(&pte)) {
      pagetable_t child_p = (pagetable_t) PTE2VA(pte);
      pagetable_t dup_c_p = duplicate_pagetable(child_p, level - 1);
      if (dup_c_p == 0) {
        free_pagetable(dup_p, level);
        return 0;
      }
      dup_p[i] = MAKE_PTE(VA_TO_PA(dup_c_p), PTE_V);
    } else {
      if (pte & PTE_U) {
        if (pte & PTE_W) {
            pte = (pte & ~PTE_W) | PTE_COW;
            pagetable[i] = pte;
        }
        uint64_t pa = PTE2PA(pte);
        page_get(pa);
      }
      dup_p[i] = pte;
    }
  }
  return dup_p;
}

void free_table(pagetable_t pagetable) {
  free_pagetable(pagetable, 2);
}

void free_pagetable(pagetable_t pagetable, int level) {
  if (level < 0) 
    return;
  for(int i = 0; i < 512; i++) {
    pte_t pte = pagetable[i];
    if (!(pte & PTE_V))
      continue;
    if (!(pte & PTE_LEAF)) {
      pagetable_t child_p = (pagetable_t) PTE2VA(pte);
      free_pagetable(child_p, level - 1);
      pagetable[i] = 0;
    } else if (pte & PTE_U) {
      uint64_t v_pa = PTE2VA(pte);
      page_put(vtop(v_pa));
      pagetable[i] = 0;
    }
  }
  free((void*) pagetable);
}

uint64_t
useraddr_trans(pagetable_t pagetable, uint64_t srcva)
{
  uint64_t n, uva0, kva0;
  uva0 = ALIGN_DOWN(srcva);
  kva0 = walkaddr(pagetable, uva0);
  if(kva0 == 0)
    return 0;
  return kva0 + (srcva - uva0);
}

int
copyinstr(pagetable_t pagetable, char *dst, uint64_t srcva, uint64_t max)
{
  uint64_t n, uva0, kva0;
  int end = 0;

  while(end == 0 && max > 0){
    uva0 = ALIGN_DOWN(srcva);
    kva0 = walkaddr(pagetable, uva0);
    if(kva0 == 0)
      return -1;
    n = PAGE_SIZE - (srcva - uva0);
    if(n > max)
      n = max;

    char *p = (char *) (kva0 + (srcva - uva0));
    while(n > 0){
      if(*p == '\0'){
        *dst = '\0';
        end = 1;
        break;
      } else {
        *dst = *p;
      }
      --n;
      --max;
      p++;
      dst++;
    }

    srcva = uva0 + PAGE_SIZE;
  }
  if(end){
    return 0;
  } else {
    return -1;
  }
}

uint64_t
vmfault(pagetable_t pagetable, uint64_t va, int read)
{
  uint64_t mem;
  struct thread* t = thread_current();
  
  va = ALIGN_DOWN(va);

  // cow check
  pte_t cur_pte = is_cow(pagetable, va); 

  // stack extand check
  int is_stack_ex = 0;
  if (cur_pte == 0)
    is_stack_ex = isstack_extend(t, va);
  struct va_map* va_map = NULL;
 
  if (is_stack_ex) {
    // nothing
  } else if (cur_pte != 0) {
    printk("[Permission fault]: %lx\n", va);
  } else if (va >= t->va_cur_base || (va_map = find_vma(t, va)) == NULL) {
    printk("[Segmentation fault]: Kill Process\n");
    return 0;
  } else {
    printk("[Translation fault]: %lx\n", va);
  }

  int flags;
  
  mem = (uint64_t) alloc_by_size(PAGE_SIZE);
  if(mem == 0)
    return 0;
  
  if (!read && cur_pte != 0) {
    uint64_t old_v_pa = PTE2VA(cur_pte);
    memcpy((void* )mem, (void*)old_v_pa, PAGE_SIZE);
    flags = (cur_pte & PTE_FLAG) | PTE_W;
    page_put(vtop(old_v_pa));
  } else {
    flags = PTE_USER | (is_stack_ex ? PTE_R | PTE_W | PTE_U : va_map->flags);
    memset((void *) mem, 0, PAGE_SIZE);
  }
    
  if (map_pages(t->pagetable, va, vtop(mem), PAGE_SIZE, flags, 0, 0) != 0) {
    free((void *)mem);
    return 0;
  }
  if (is_stack_ex) {
    uint64_t sz = t->ustack_base - va;
    if (reserve_va(t, &va, sz, flags) == 0) {
      free((void *)mem);
      unmapaddr(pagetable, va);
      return 0;
    } 
    t->ustack_base = va;
  }
  page_get(vtop(mem));
  sfence_vma();
  return mem;
}

int
ismapped(pagetable_t pagetable, uint64_t va) {
  pte_t* pte = walk(pagetable, va, 0, 0, 0);
  if (pte == 0) {
    return 0;
  }
  if (*pte & PTE_V){
    return 1;
  }
  return 0;
}

pte_t is_cow(pagetable_t pagetable, uint64_t va)
{
  pte_t* pte = walk(pagetable, va, 0, 0, 0);
  if (pte == NULL || !(*pte & PTE_V))
    return 0;
  return (*pte & PTE_COW) ? (*pte & ~PTE_COW) : 0;
}

int isstack_extend(struct thread* t, uint64_t va) {
  return t->trapframe->sp >=va && t->ustack_base > va && va >= USER_STACK_LIMIT;
}