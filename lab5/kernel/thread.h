#ifndef THREAD_H
#define THREAD_H

#include <stdint.h>
#include "../lib/list.h"

struct context {
  uint64_t ra;
  uint64_t sp;

  uint64_t s0;
  uint64_t s1;
  uint64_t s2;
  uint64_t s3;
  uint64_t s4;
  uint64_t s5;
  uint64_t s6;
  uint64_t s7;
  uint64_t s8;
  uint64_t s9;
  uint64_t s10;
  uint64_t s11;
};

struct thread {
    struct context context;
    int pid;
    void (*func)(void);
    uint64_t stack_base;
    struct list_head node;
};

void thread_init(void);
struct thread* thread_create(void (*func)(void));
struct thread* thread_current();
void yield(void);

#endif