#include "uart.h"
#include "palloc.h"
#include "test.h"

void test_alloc_1() {
    uartwrite_buf("Testing memory allocation...\n", 64);
    char *ptr1 = (char *)palloc_by_size(4000);
    char *ptr2 = (char *)palloc_by_size(8000);
    char *ptr3 = (char *)palloc_by_size(4000);
    char *ptr4 = (char *)palloc_by_size(4000);

    uartwrite_buf("ptr1 address : ", 16);
    print_hex((uintptr_t) ptr1);
    uartwrite_buf("ptr2 address : ", 16);
    print_hex((uintptr_t) ptr2);
    uartwrite_buf("ptr3 address : ", 16);
    print_hex((uintptr_t) ptr3);
    uartwrite_buf("ptr4 address : ", 16);
    print_hex((uintptr_t) ptr4);

    free(ptr1);
    free(ptr2);
    free(ptr3);
    free(ptr4);

    /* Test kmalloc */
    uartwrite_buf("Testing dynamic allocator...\n", 64);
    char *kmem_ptr1 = (char *)palloc_by_size(16);
    char *kmem_ptr2 = (char *)palloc_by_size(32);
    char *kmem_ptr3 = (char *)palloc_by_size(64);
    char *kmem_ptr4 = (char *)palloc_by_size(128);

    uartwrite_buf("kmem_ptr1 address : ", 32);
    print_hex((uintptr_t) kmem_ptr1);
    uartwrite_buf("kmem_ptr2 address : ", 32);
    print_hex((uintptr_t) kmem_ptr2);
    uartwrite_buf("kmem_ptr3 address : ", 32);
    print_hex((uintptr_t) kmem_ptr3);
    uartwrite_buf("kmem_ptr4 address : ", 32);
    print_hex((uintptr_t) kmem_ptr4);

    free(kmem_ptr1);
    free(kmem_ptr2);
    free(kmem_ptr3);
    free(kmem_ptr4);

    char *kmem_ptr5 = (char *)palloc_by_size(16);
    char *kmem_ptr6 = (char *)palloc_by_size(32);

    uartwrite_buf("kmem_ptr5 address : ", 32);
    print_hex((uintptr_t) kmem_ptr5);
    uartwrite_buf("kmem_ptr6 address : ", 32);
    print_hex((uintptr_t) kmem_ptr6);

    free(kmem_ptr5);
    free(kmem_ptr6);

    // Test allocate new page if the cache is not enough
    void *kmem_ptr[102];
    for (int i=0; i<100; i++) {
        kmem_ptr[i] = (char *)palloc_by_size(128);
    }
    for (int i=0; i<100; i++) {
        free(kmem_ptr[i]);
    }

    // Test exceeding the maximum size
    char *kmem_ptr7 = (char *)palloc_by_size(MAX_ALLOC_SIZE + 1);
    if (kmem_ptr7 == NULL) {
        uartwrite_buf("Allocation failed as expected for size > MAX_ALLOC_SIZE\n", 128);
    }
    else {
        uartwrite_buf("Unexpected allocation success for size > MAX_ALLOC_SIZE\n", 128);
        free(kmem_ptr7);
    }
}