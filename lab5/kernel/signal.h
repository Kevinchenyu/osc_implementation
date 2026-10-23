#ifndef SIGNAL_H
#define SIGNAL_H

#include "proc.h"

struct signal_frame {
    struct trapframe saved_tf;
};

long signal(int signum, uint64_t handler);
void sigreturn();
int kill(long pid, int signum);

#endif