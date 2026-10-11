#include "thread.h"
#include "palloc.h"
#include "riscv.h"
#include "uart.h"

void switch_to(struct thread*, struct thread*);

static struct list_head all_list;

static struct list_head zombie_list;

/* init thread. */
static struct thread* init_thread;
/* Idle thread. */
static struct thread* idle_thread;

static int nextpid = 1;

int allocpid();
void idle();
void thread_start();
void thread_exit();
void kill_zombies();
void schedule();
static struct thread* thread_schedule_fifo();
static void thread_enqueue(struct thread* t);

void foo();
void test_thread();

int allocpid()
{
  int pid;
  pid = nextpid;
  nextpid = nextpid + 1;
  return pid;
}

void thread_init() {
    init_thread = thread_create(&idle);
    INIT_LIST_HEAD(&all_list);
    INIT_LIST_HEAD(&zombie_list);
    idle_thread = thread_create(&idle);
    w_tp((uint64_t) init_thread);
    intr_on();
    test_thread();
}

struct thread* thread_current() {
    struct thread* c = (struct thread*) r_tp();
    return c;
}

struct thread* thread_create(void (*func)(void)) {
    struct thread* new_thread = alloc_by_size(sizeof(struct thread));
    if (new_thread == NULL) {
        return NULL;
    }
    void* stack_ptr = (void*) alloc_by_size(PAGE_SIZE);
    if (stack_ptr == NULL) {
        free(new_thread);
        return NULL;
    }
    INIT_LIST_HEAD(&new_thread->node);
    new_thread->pid = allocpid();
    new_thread->context.ra = (uintptr_t) thread_start;
    new_thread->context.sp = (uintptr_t) stack_ptr + PAGE_SIZE;
    new_thread->stack_base = (uintptr_t) stack_ptr;
    new_thread->func = func;
    return new_thread;
}

void thread_start() {
    struct thread* thr = thread_current();
    thr->func();
    thread_exit();
    schedule();
}

void thread_exit() {
    struct thread* c = thread_current();
    list_add(&c->node, &zombie_list);
}

static struct thread* thread_schedule_fifo(void) {
  if (!list_empty(&all_list)) {
    struct thread* n = list_first_entry(&all_list, struct thread, node);
    list_del(&n->node);
    return n;
  } else
    return idle_thread;
}

static void thread_enqueue(struct thread* t) {
  list_add_tail(&t->node, &all_list);
}

void kill_zombies() {
    struct thread* t;
    if (list_empty(&zombie_list))
        return;
    while(!list_empty(&zombie_list)) {
        t = list_first_entry(&zombie_list, struct thread, node);
        list_del(&t->node);
        free((void *)t->stack_base);
        free(t);
    }
}

void schedule() {
    struct thread* c = thread_current();
    struct thread* n = thread_schedule_fifo();
    switch_to(c, n);
}

void yield(void)
{
  uint64_t status = r_sstatus();
  intr_off();
  struct thread* c = thread_current();
  if (c != idle_thread)
    thread_enqueue(c);
  schedule();
  w_sstatus(status);
}

void idle() {
    while (1) {
        kill_zombies(); // recycle zombie threads
        schedule();     // switch to any other runnable thread
    }
}

void foo() {
    for (int i = 0; i < 5; i++) {
        printk("Thread id: %d %d\n", thread_current()->pid, i);
        for (int j = 0; j < 100000000; j++);
        yield();
    }
}

void test_thread() {
    for (int i = 0; i < 3; i++) {
        struct thread* new = thread_create(foo);
        list_add(&new->node, &all_list);
    }
    schedule();
}