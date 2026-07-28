#include "shell.h"
#include "sbi.h"
#include "uart.h"
#include "lib/string.h"

static char read_buf[128];
const char *help_text = 
    "Available commands:\r\n"
    "help    - show all commands.\r\n"
    "hello   - print Hello world.\r\n"
    "info    - print system info.\r\n";
const char *info_text_pt1 = 
    "Available commands:\r\n"
    "   OpenSBI specification version: ";
const char *info_text_pt2 =     
    "   implementation ID: ";
const char *info_text_pt3 =     
    "   implementation version: "; 
const char *hello_txt = "Hello world!\n";
const char *un_txt = "Unknown command: ";

CmdType parse_cmd(const char *str) {
    if (strcmp(str, "help") == 0) return CMD_HELP;
    if (strcmp(str, "hello")  == 0) return CMD_HELLO;
    if (strcmp(str, "info") == 0) return CMD_INFO;
    return CMD_UNKNOWN;
}

void open_shell() {
    uartinit();
    while(1) {
        // read_dada
        uartread(read_buf, 128);
        switch(parse_cmd(read_buf)) {
            case CMD_HELP:
                uartwrite(help_text, 512);
                break;
            case CMD_HELLO:
                uartwrite(hello_txt, 256);
                break;
            case CMD_INFO:
                long spec_version = sbi_get_spec_version();
                uartwrite(info_text_pt1, 256);
                print_hex(spec_version);
                uartwrite("\r\n", 2);
                long implem_id = sbi_get_impl_id();
                uartwrite(info_text_pt2, 256);
                print_hex(implem_id);
                uartwrite("\r\n", 2);
                long implem_ver = sbi_get_impl_version();
                uartwrite(info_text_pt3, 256);
                print_hex(implem_ver);
                uartwrite("\r\n", 2);
                break;
            default:
                uartwrite(un_txt, 256);
                uartwrite(read_buf, 256);
                uartwrite("\n", 2);
        }
    }
};