#ifndef SHELL_H
#define SHELL_H

typedef enum {
    CMD_UNKNOWN = 0,
    CMD_HELP,
    CMD_HELLO,
    CMD_INFO
} CmdType;

void open_shell();

#endif