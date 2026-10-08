#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>
#include "../lib/list.h"

struct timer_t {
    void (*callback) (void*);
    void* arg;
    uint64_t time;
    struct list_head node;
};

void timerinit();
void add_timer(void (*callback)(void*), void* arg, int sec);
struct timer_t* get_first_timer();

#endif