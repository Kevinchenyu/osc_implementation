#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>
#include "thread.h"
#include "../lib/list.h"

#define TIMER_FREQ 10000000
#define TIMER_INTR_FREQ 312500

struct timer_t {
    struct thread* thread;
    uint64_t time;
    struct list_head node;
};

void timerinit();
void sleep(struct thread* thread, uint32_t microsec);
struct timer_t* get_first_timer();

#endif