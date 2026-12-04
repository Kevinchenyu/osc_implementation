#ifndef THREAD_H
#define THREAD_H

#include <stdint.h>
#include "proc.h"
#include "../lib/list.h"

#define SIGNUM 16

enum threadstate { STOPPED, SLEEPING, RUNNABLE, RUNNING, ZOMBIE };

struct thread {
    struct context context;
    struct trapframe* trapframe;
    pagetable_t pagetable;       // User page table
    enum threadstate state;
    int pid;
    void (*func)(void);
    uint64_t kstack_base;
    uint64_t kstack_size;
    uint64_t ustack_base;
    uint64_t va_cur_base;
    struct list_head va_maps;
    int exit_code;
    void* chan;
    int sig_pending;
    int pending_signum;
    uint64_t sig_handler[SIGNUM];
    struct thread* parent;
    struct list_head all_node;
    struct list_head child_l; // child process
    struct list_head node;
    struct list_head child_node;
};

void schedule();
void prepare_return(void);
void thread_init(void);
struct thread* thread_create(void (*func)(void));
struct thread* thread_current();
void thread_unblock(struct thread* t);
void yield(void);
long kfork(void);
int kexec(const char* path);
int kfork_exec(const char* path);
long waitpid(long pid);
void kexit(int status);
int stop(long pid);
struct thread* find_by_pid(long pid);
bool load_file(uint32_t filesize, void* proc_addr, struct thread* t);
bool setup_stack(pagetable_t pagetable, struct thread* t);
void* mmap(void* addr, unsigned long length, int prot, int flags);
struct va_map* find_vma(struct thread* t, uint64_t addr);
int reserve_va(struct thread* t, uint64_t* addr, unsigned long size, int flags);

#endif