#ifndef VM_H
#define VM_H

#include <stdint.h>

#define NUM_INIT_PAGES 64

#define PGDIR_SHIFT 30
#define PGDIR_SIZE  (1UL << PGDIR_SHIFT)

#define PMD_SHIFT   21
#define PMD_SIZE    (1UL << PMD_SHIFT)

uint64_t init_mmio_addr(uint64_t pa, uint64_t sz);
uint64_t init_kernel_space(uint64_t pa);
uint64_t vtop(uint64_t va);
uint64_t ptov(uint64_t pa);

#endif