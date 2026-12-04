#include "timer.h"
#include "palloc.h"
#include "riscv.h"
#include "vm.h"
#include "thread.h"
#include "sbi.h"
#include "uart.h"

#define TIMER_MIROSEC 10000

static struct list_head timer_list; 

void timerinit() {
    INIT_LIST_HEAD(&timer_list);
    sbi_set_timer(rdtime());
}

void sleep(struct thread* thread, uint32_t microsec) {
    thread->state = SLEEPING;
    struct timer_t* new_timer  = (struct timer_t*) alloc_by_size(sizeof(struct timer_t));
    new_timer->thread = thread;
    new_timer->time = rdtime() + TIMER_MIROSEC * microsec;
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
    schedule();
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