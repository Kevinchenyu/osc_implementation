#include "thread.h"
#include "palloc.h"
#include "riscv.h"
#include "uart.h"
#include "ramdisk.h"
#include "../lib/string.h"
#include "shell.h"
#include "signal.h"

#define KSTACK_SIZE 1
#define USTACK_SIZE 1

void switch_to(struct context*, struct context*);

static struct list_head all_list;
static struct list_head ready_list;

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
static struct thread* thread_schedule_fifo();
static void thread_enqueue(struct thread* t);

void thread_sleep(void *chan);
void wakeup(struct thread* t);

int allocpid()
{
  int pid;
  pid = nextpid;
  nextpid = nextpid + 1;
  return pid;
}

void thread_init() {
    INIT_LIST_HEAD(&all_list);
    INIT_LIST_HEAD(&ready_list);
    INIT_LIST_HEAD(&zombie_list);
    // init_thread = thread_create(&idle);
    idle_thread = thread_create(&idle);
    w_tp((uint64_t) idle_thread);
    struct thread* shell = thread_create(&open_shell);
    thread_enqueue(shell);
    intr_on();
}

struct thread* thread_current() {
    struct thread* c = (struct thread*) r_tp();
    return c;
}

struct thread* find_by_pid(long pid) {
  struct list_head* cur_node = all_list.next;
  struct thread* t;
  while (cur_node != &all_list) {
    t = list_entry(cur_node, struct thread, all_node);
    if (t->pid == pid)
      return t;
    cur_node = cur_node->next;
  }
  return NULL;
}

struct thread* thread_create(void (*func)(void)) {
    struct thread* new_thread = alloc_by_size(sizeof(struct thread));
    if (new_thread == NULL) {
        return NULL;
    }
    void* kstack_ptr = (void*) alloc_by_size(PAGE_SIZE);
    if (kstack_ptr == NULL) {
        free(new_thread);
        return NULL;
    }
    // Allocate a trapframe page.
    if((new_thread->trapframe = (struct trapframe *)alloc_by_size(sizeof(struct trapframe))) == NULL){
      free(kstack_ptr);
      free(new_thread);
      return NULL;
    }
    INIT_LIST_HEAD(&new_thread->child_l);
    INIT_LIST_HEAD(&new_thread->node);
    INIT_LIST_HEAD(&new_thread->child_node);
    INIT_LIST_HEAD(&new_thread->all_node);
    list_add_tail(&new_thread->all_node, &all_list);
    new_thread->pid = allocpid();
    new_thread->sig_pending = 0;
    new_thread->pending_signum = 0;
    new_thread->context.ra = (uintptr_t) thread_start;
    new_thread->context.sp = (uintptr_t) kstack_ptr + PAGE_SIZE;
    new_thread->kstack_base = (uintptr_t) kstack_ptr;
    new_thread->kstack_size = KSTACK_SIZE * PAGE_SIZE;
    new_thread->func = func;
    new_thread->state = RUNNABLE;
    for (int i = 0; i < SIGNUM; i++) {
      new_thread->sig_handler[i] = 0;
    }
    return new_thread;
}

void thread_unblock(struct thread* t) {
  uint64_t status = r_sstatus();
  intr_off();
  t->state = RUNNABLE;
  thread_enqueue(t);
  w_sstatus(status);
}

void idle() {
    while (1) {
        intr_on();
        intr_off();
        kill_zombies(); // recycle zombie threads
        schedule();     // switch to any other runnable thread
        asm volatile("wfi");
    }
}

void thread_start() {
    struct thread* thr = thread_current();
    intr_on();
    thr->func();
    thread_exit();
}

void process_start(void)
{
  extern char userret[];
  struct thread* c = thread_current();
  // return to user space
  prepare_return();
  ((void (*)(void))userret)();
}

void thread_exit() {
  intr_off();
  struct thread* c = thread_current();
  c->state = ZOMBIE;
  if (c->parent == NULL)
    list_add(&c->node, &zombie_list);
  struct thread* ch;
  struct list_head* cur_node = c->child_l.next;
  while (cur_node != &c->child_l) {
        ch = list_entry(cur_node, struct thread, child_node);
        cur_node = cur_node->next;
        list_del(&ch->child_node);
        if (ch->state == ZOMBIE)
          list_add(&ch->node, &zombie_list);
        else  
          ch->parent = NULL;
  }
  list_del(&c->all_node);
  schedule();
}

static struct thread* thread_schedule_fifo(void) {
  if (!list_empty(&ready_list)) {
    struct thread* n = list_first_entry(&ready_list, struct thread, node);
    list_del(&n->node);
    return n;
  } else
    return idle_thread;
}

static void thread_enqueue(struct thread* t) {
  list_add_tail(&t->node, &ready_list);
}

void kill_zombies() {
    struct thread* t;
    while(!list_empty(&zombie_list)) {
        t = list_first_entry(&zombie_list, struct thread, node);
        list_del(&t->node);
        free(t);
    } 
}

void schedule() {
    struct thread* c = thread_current();
    struct thread* n = thread_schedule_fifo();
    if (c != n)
      switch_to(&c->context, &n->context);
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

int kexec(const char* path)
{
  void* proc_addr = cpio_find_file_address(path);
  if (proc_addr == 0)
    return -1;
  struct thread* t = thread_current();
  t->trapframe->epc = (uint64_t) proc_addr;
  t->trapframe->sp = t->ustack_base + USTACK_SIZE * PAGE_SIZE; 
  return 0;
}

long kfork() {
  struct thread* pa = thread_current();
  struct thread* ch = thread_create(&process_start);
  if(ch == NULL){
    return -1;
  }
  void* ustack_base = (void*) alloc_by_size(USTACK_SIZE * PAGE_SIZE);
  if (ustack_base == NULL) {
    free((void*) ch->kstack_base);
    free(ch);
    return -1;
  }
  for (int i = 0; i < SIGNUM; i++) {
    ch->sig_handler[i] = pa->sig_handler[i];
  } 
  *(ch->trapframe) = *(pa->trapframe);
  ch->ustack_base = (uint64_t) ustack_base;
  ch->trapframe->sp = (pa->trapframe->sp - pa->ustack_base) + ch->ustack_base;
  memcpy((void*)ch->ustack_base, (void*)pa->ustack_base, USTACK_SIZE*PAGE_SIZE);
  ch->trapframe->a0 = 0;
  ch->parent = pa;
  list_add_tail(&ch->child_node, &pa->child_l);
  thread_unblock(ch);
  return ch->pid;
}

int kfork_exec(const char* path)
{
  void* proc_addr = cpio_find_file_address(path);
  if (proc_addr == 0)
    return -1;
  struct thread* t = thread_create(&process_start);
  if (t == NULL)
    return -1;
  void* ustack_base = (void*) alloc_by_size(USTACK_SIZE * PAGE_SIZE);
  if (ustack_base == NULL) {
    free((void*)t->kstack_base);
    free(t);
    return -1;
  }
  t->parent = thread_current();
  t->ustack_base = (uint64_t) ustack_base;
  t->trapframe->epc = (uint64_t) proc_addr;
  t->trapframe->sp = t->ustack_base + USTACK_SIZE * PAGE_SIZE; 
  intr_off();
  thread_unblock(t);
  thread_sleep(t->parent);
  intr_on();
  free(t);
  return 0;
}

long waitpid(long pid) {
  struct thread* pa = thread_current();
  struct thread* ch;
  struct list_head* cur_node = pa->child_l.next;
  while (cur_node != &pa->child_l) {
        ch = list_entry(cur_node, struct thread, child_node);
        if (ch->pid == pid) {
            break;
        }
        cur_node = cur_node->next;
  }
  if(cur_node == &pa->child_l) {
    return -1;
  }
  thread_sleep(pa);
  return ch->pid;
}

void kexit(int status)
{
  struct thread* c = thread_current();

  if(c == idle_thread)
    return;

  // Parent might be sleeping in wait().
  wakeup(c->parent);

  c->exit_code = status;

  free((void*)c->kstack_base);
  free((void*)c->ustack_base);
  // Jump into the scheduler, never to return.
  thread_exit();
}

// stop the process with the given pid.
int stop(long pid)
{
  printk("stop");
  struct thread* target = find_by_pid(pid);
  if (target == NULL) 
    return -1;
  target->state = STOPPED;
  return 0;
}

void thread_sleep(void *chan)
{
  struct thread *c = thread_current();

  // Go to sleep.
  c->state = SLEEPING;
  c->chan = chan;

  schedule();
  // wake
  c->chan = 0;
}

void wakeup(struct thread* t)
{
  uint64_t status = r_sstatus();
  intr_off();
  if (t != NULL && t->state == SLEEPING && t->chan == t)
    thread_unblock(t);
  w_sstatus(status);
}