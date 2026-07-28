#include "init.h"
#include "shell.h"

__attribute__ ((aligned (16))) char stack_start[4096];

int main(void) {
  open_shell();
}
