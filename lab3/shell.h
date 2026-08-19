#ifndef SHELL_H
#define SHELL_H

typedef enum {
    CMD_UNKNOWN = 0,
    CMD_HELP,
    CMD_HELLO,
    CMD_INFO,
    CMD_LOAD,
    CMD_LS,
    CMD_CAT,
    CMD_TEST,
} CmdType;

void open_shell();

#endif