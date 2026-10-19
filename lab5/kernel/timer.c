#include "timer.h"
#include "palloc.h"
#include "riscv.h"
#include "sbi.h"
#include "uart.h"

#define TIMER_FREQ 10000000

static struct list_head timer_list; 

void timerinit() {
    INIT_LIST_HEAD(&timer_list);
    sbi_set_timer(rdtime());
}

void add_timer(void (*callback)(void*), void* arg, int sec) {
    struct timer_t* new_timer  = (struct timer_t*) alloc_by_size(sizeof(struct timer_t));
    new_timer->callback = callback;
    new_timer->arg = arg;
    new_timer->time = rdtime() + TIMER_FREQ * sec;
    struct list_head* cur_node = timer_list.next;
    struct timer_t* timer;
    while (cur_node != &timer_list) {
        timer = list_entry(cur_node, struct timer_t, node);
        if (timer->time > new_timer->time) {
            break;
        }
        cur_node = cur_node->next;
    }
    list_add(&new_timer->node, cur_node->prev);
    timer = list_first_entry(&timer_list, struct timer_t, node);
    sbi_set_timer(timer->time);
}

struct timer_t* get_first_timer() {
    struct list_head* head = &timer_list;
    if (list_empty(head))
        return NULL;
    uint64_t now = rdtime();
    struct timer_t* timer;
    timer = list_first_entry(head, struct timer_t, node);
    return timer;
}