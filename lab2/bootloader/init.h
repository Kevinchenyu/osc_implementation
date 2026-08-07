#ifndef INIT_H
#define INIT_H

#include "string.h"

typedef enum {
    CMD_UNKNOWN = 0,
    CMD_LOAD,
} CmdType;

CmdType parse_cmd(char *str, char* c_arr[], int* size);
void open_shell();

#endif