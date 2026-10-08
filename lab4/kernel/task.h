#ifndef TASK_H
#define TASK_H

typedef void (*task_callback_t)(void *arg);
struct task_t {
    task_callback_t task;
    void *arg;
    int priority;
};

void add_task(task_callback_t callback, void *arg, int priority);

#endif