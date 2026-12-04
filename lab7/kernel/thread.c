#include "vm.h"
#include "thread.h"
#include "palloc.h"
#include "riscv.h"
#include "uart.h"
#include "ramdisk.h"
#include "../lib/string.h"
#include "shell.h"
#include "signal.h"


extern char trampoline[];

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
pagetable_t thread_pagetable(struct thread *t);

void thread_sleep(void *chan);
void wakeup(struct thread* t);

uint64_t alloc_reserve_vma(struct thread* t, unsigned long size, int flags);
int find_target_area_free(struct thread* t, uint64_t addr, unsigned long size, int flags);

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
    void* kstack_ptr = alloc_by_size(PAGE_SIZE);
    if (kstack_ptr == NULL) {
        free(new_thread);
        return NULL;
    }
    // Allocate a trapframe page.
    if((new_thread->trapframe = (struct trapframe *)alloc_by_size(PAGE_SIZE)) == NULL){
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


// Create a user page table for a given process, with no user memory,
// but with trampoline and trapframe pages.
pagetable_t
thread_pagetable(struct thread *t)
{
  pagetable_t pagetable;

  // An empty page table.
  pagetable = upagetable_create();
  if(pagetable == 0)
    return 0;

  // map the trampoline code (for system call return)
  // at the highest user virtual address.
  // only the supervisor uses it, on the way
  // to/from user space, so not PTE_U.
  if(!pagetable_set_page(pagetable, TRAMPOLINE, vtop((uint64_t)trampoline), PTE_R | PTE_X)){
    free_table(pagetable);
    return 0;
  }

  // map the trapframe page just below the trampoline page, for
  // trampoline.S.
  if(!pagetable_set_page(pagetable, TRAPFRAME, vtop((uint64_t)(t->trapframe)), PTE_R | PTE_W) < 0){
    free_table(pagetable);
    return 0;
  }
  return pagetable;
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
  uint64_t pg_pa = vtop((uint64_t) (c->pagetable));
  uint64_t satp = MAKE_SATP(pg_pa);
  uint64_t trampoline_userret = TRAMPOLINE + (userret - trampoline);
  ((void (*)(uint64_t))trampoline_userret)(satp);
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
        free(t->pagetable);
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
  uint32_t filesize;
  void* proc_addr = cpio_find_file_address(path, &filesize);
  if (proc_addr == 0)
    return -1;
  struct thread* t = thread_current();
  bool success = true;
  success = load_file(filesize, proc_addr, t);
  if (!success)
    return -1;
  return 0;
}

long kfork() {
  struct thread* pa = thread_current();
  struct thread* ch = thread_create(&process_start);
  if(ch == NULL){
    return -1;
  }
  // void* ustack_base = (void*) alloc_by_size(USTACK_SIZE * PAGE_SIZE);
  // if (ustack_base == NULL) {
  //   free((void*) ch->kstack_base);
  //   free(ch);
  //   return -1;
  // }
  ch->ustack_base = pa->ustack_base;
  pagetable_t new_pgtbl = dup_pgtble(pa->pagetable);
  if (new_pgtbl == 0) {
    // free((void*) ch->ustack_base);
    free((void*) ch->kstack_base);
    free(ch);
    return -1;
  }
  // map the trapframe page just below the trampoline page, for
  if(!pagetable_set_page(new_pgtbl, TRAPFRAME, vtop((uint64_t)(ch->trapframe)), PTE_R | PTE_W) < 0){
    free_table(new_pgtbl);
    // free((void*) ch->ustack_base);
    free((void*) ch->kstack_base);
    free(ch);
    return -1;
  }
  ch->pagetable = new_pgtbl;
  bool success = setup_stack(new_pgtbl, ch);
  if (!success) {
    free_table(new_pgtbl);
    // free((void*) ch->ustack_base);
    free((void*) ch->kstack_base);
    free(ch);
    return false;
  }
  for (int i = 0; i < SIGNUM; i++) {
    ch->sig_handler[i] = pa->sig_handler[i];
  } 

  // duplicate data
  *(ch->trapframe) = *(pa->trapframe);
  ch->trapframe->sp = pa->trapframe->sp;
  ch->va_cur_base = pa->va_cur_base;
  // memcpy((void*)ch->ustack_base, (void*)pa->ustack_base, USTACK_SIZE*PAGE_SIZE);
  ch->trapframe->a0 = 0;
  ch->parent = pa;
  list_add_tail(&ch->child_node, &pa->child_l);
  thread_unblock(ch);
  return ch->pid;
}

int kfork_exec(const char* path)
{
  uint32_t filesize;
  void* proc_addr = cpio_find_file_address(path, &filesize);
  if (proc_addr == 0)
    return -1;
  struct thread* t = thread_create(&process_start);
  if (t == NULL)
    return -1;
  INIT_LIST_HEAD(&t->va_maps);
  // void* ustack_base = (void*) alloc_by_size(USTACK_SIZE * PAGE_SIZE);
  // if (ustack_base == NULL) {
  //   free((void*)t->kstack_base);
  //   free(t);
  //   return -1;
  // }
  t->ustack_base = USER_STACK_START;
  t->pagetable = 0;
  bool success = load_file(filesize, proc_addr, t);
  if (!success) {
    // free((void*)t->ustack_base);
    free((void*)t->kstack_base);
    free(t);
    return -1;
  }
  t->parent = thread_current();
  intr_off();
  thread_unblock(t);
  thread_sleep(t->parent);
  intr_on();
  return 0;
}

// create new pgtble and replace after success
bool load_file(uint32_t filesize, void* proc_addr, struct thread* t) {
  pagetable_t pagetable = thread_pagetable(t);
  if (pagetable == 0)
    return false;
  void* dup_addr_start = alloc_by_size(filesize);
  if (dup_addr_start == NULL) {
    free_table(pagetable);
    return false;
  }
  memcpy(dup_addr_start, proc_addr, filesize);
  uint64_t sz;
  uint64_t uva = USER_VA_BASE;
  uint64_t upa = vtop((uint64_t) dup_addr_start);
  bool success;
  for (sz = 0; sz < filesize; sz+= PAGE_SIZE) {
    success = pagetable_set_page(pagetable, uva, upa, PTE_U | PTE_R | PTE_X);
    if (!success) {
      free_table(pagetable);
      return false;
    }
    page_get(upa);
    uva += PAGE_SIZE;
    upa += PAGE_SIZE;
  }
  success = setup_stack(pagetable, t);
  if (!success) {
    free_table(pagetable);
    return false;
  }
  if (t->pagetable != 0)
    free_table(t->pagetable);
  t->pagetable = pagetable;
  t->va_cur_base = uva;
  t->trapframe->epc = (uint64_t) USER_VA_BASE;
  return true;
}

bool setup_stack(pagetable_t pagetable, struct thread* t)
{
  bool success = true;
  // uint64_t stack_base_va = USER_STACK_START;
  // for (int i = 0; i < USTACK_SIZE; i++) {
  //   uint64_t stack_cur_pa = t->ustack_base + i * PAGE_SIZE;
  //   memset((void*) stack_cur_pa, 0, PAGE_SIZE);
  //   success = pagetable_set_page(pagetable, stack_base_va + i* PAGE_SIZE, vtop(stack_cur_pa), PTE_R | PTE_W | PTE_U);
  //   if (!success)
  //     break;
  // } 
  t->trapframe->sp = USER_STACK_START; 
  return success;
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

void* mmap(void* addr, unsigned long length, int prot, int flags) {
  struct thread* t = thread_current();
  uint64_t return_addr = (uint64_t) addr;
  unsigned long length_align = SZ_ALIGN_UP(length);

  if (reserve_va(t, &return_addr, length_align, prot) == 0) {
    return NULL;
  }
  int is_populate = (flags & MAP_POPULATE) != 0 ? 1 : 0;

  int pte_flags = prot;

  if (is_populate) {
    void* va;
    if ((va = alloc_by_size(length_align)) == NULL)
      return NULL;
    uint64_t pa = vtop((uint64_t)va);
    uint64_t pages = length_align / PAGE_SIZE;
    for (unsigned long i = 0; i < pages; i++) {
      uint64_t offset = i*PAGE_SIZE;
      if(pagetable_set_page(t->pagetable, return_addr + offset, pa + offset, pte_flags) < 0) {
        return NULL;
      }
      page_get(pa + offset);
    }
  }  
  return (void*) return_addr;
}

int reserve_va(struct thread* t, uint64_t* addr, unsigned long size, int flags) {
  if (*addr == 0) {
    uint64_t alloc = alloc_reserve_vma(t, size, flags);
    if (alloc = 0)
      return 0;
    *addr = alloc;
    return 1;
  }
  return find_target_area_free(t, *addr, size, flags);
}


uint64_t alloc_reserve_vma(struct thread* t, unsigned long size, int flags) {
    unsigned long size_align = SZ_ALIGN_UP(size);
    struct va_map* va_map;
    struct list_head* cur_node = t->va_maps.next;
    uint64_t start = t->va_cur_base;
    uint64_t end;
    while (cur_node != &t->va_maps) {
      va_map = list_entry(cur_node, struct va_map, node);
      end = start + size_align;
      if (end <= va_map->start)
        break;
      if (start < va_map->end) {
        start = va_map->end;
      }
      cur_node = cur_node->next;
    }
    if (end > t->ustack_base)
      return 0;
    struct va_map* new_map =  (struct va_map*) alloc_by_size(sizeof(struct va_map));
    if (new_map == NULL)
      return 0;
    new_map->start = start;
    new_map->end = end;
    INIT_LIST_HEAD(&new_map->node);
    new_map->flags = flags;
    list_add(&new_map->node, cur_node->prev);
    return start;
}

int find_target_area_free(struct thread* t, uint64_t addr, unsigned long size, int flags) {
    uintptr_t aligned_base = ALIGN_DOWN(addr); 
    uintptr_t aligned_end = ALIGN_UP(aligned_base + size);
    uintptr_t aligned_size = aligned_end - aligned_base;
    struct va_map* new_map = (struct va_map*) alloc_by_size(sizeof(struct va_map));
    if (new_map == NULL)
      return 0;
    new_map->start = aligned_base;
    new_map->end = aligned_end;
    INIT_LIST_HEAD(&new_map->node);
    struct va_map* va_map;
    struct list_head* cur_node = t->va_maps.next;
    while (cur_node != &t->va_maps) {
      va_map = list_entry(cur_node, struct va_map, node);
      if (aligned_end <= va_map->start)
        break;
      if (aligned_base < va_map->end) {
        return 0;
      }
      cur_node = cur_node->next;
    }
    new_map->flags = flags;
    list_add(&new_map->node, cur_node->prev);
    return 1;
}

struct va_map* find_vma(struct thread* t, uint64_t addr) {
    struct va_map* va_map;
    struct list_head* cur_node = t->va_maps.next;
    while (cur_node != &t->va_maps) {
      va_map = list_entry(cur_node, struct va_map, node);
      if (va_map->start <= addr && va_map->end > addr)
        return va_map;
      cur_node = cur_node->next;
    }
    return NULL;
}