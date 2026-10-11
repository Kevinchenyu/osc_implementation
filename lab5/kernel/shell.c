#include "shell.h"
#include "sbi.h"
#include "uart.h"
#include "ramdisk.h"
#include "riscv.h"
#include "trap.h"
#include "palloc.h"
#include "timer.h"
#include "../lib/string.h"

static char read_buf[256];
static char data_buf[512];
const char *start_text = "# ";
const char *help_text = 
    "Available commands:\r\n"
    "help          - show all commands.\r\n"
    "hello         - print Hello world.\r\n"
    "info          - print system info.\r\n"
    "ls            - list files.\r\n"
    "cat           - show file content.\r\n"
    "exec          - execute user program.\r\n"
    "settimeout    - show text after x sec.\r\n";
const char *info_text_pt1 = 
    "Available commands:\r\n"
    "   OpenSBI specification version: ";
const char *info_text_pt2 =     
    "   implementation ID: ";
const char *info_text_pt3 =     
    "   implementation version: "; 
const char *hello_txt = "Hello world!\n";
const char *wrong_h_txt = "Wrong Header!\n";
const char *un_txt = "Unknown command: ";
const char *un_file_txt = "Unknown file: ";

void exec_proc(const char* exec_file);
void print_msg(void* args);
void set_timeout(char* cmd);

CmdType parse_cmd(char *str, char* c_arr[], int* size) {
    char *cmd = str;
    int is_last_space = 1;
    int is_first = 1;
    int is_words = 0;
    while(*cmd != '\0') {
        if (*cmd == ' ') {
            is_last_space = 1;
            *cmd = '\0';
            if (is_first) {
                if (strcmp(c_arr[0], "settimeout") == 0) {
                    is_words = 1;
                }
            }
        }
        else if (is_last_space) {
            is_last_space = 0;
            c_arr[*size] = cmd;
            (*size)++;
            if (is_words) {
                break;
            }
        }
        cmd++;
    }
    c_arr[*size] = NULL;
    if (c_arr[0] == NULL) return CMD_UNKNOWN;
    if (strcmp(c_arr[0], "help") == 0) return CMD_HELP;
    if (strcmp(c_arr[0], "hello")  == 0) return CMD_HELLO;
    if (strcmp(c_arr[0], "info") == 0) return CMD_INFO;
    if (strcmp(c_arr[0], "ls") == 0) return CMD_LS;
    if (strcmp(c_arr[0], "cat") == 0) return CMD_CAT;
    if (strcmp(c_arr[0], "test") == 0) return CMD_TEST;
    if (strcmp(c_arr[0], "exec") == 0) return CMD_EXEC;
    if (strcmp(c_arr[0], "settimeout") == 0) return CMD_SETTIMEOUT;
    return CMD_UNKNOWN;
}

void open_shell() {
    while(1) {
        // read_data
        uartwrite_buf(start_text, 2);
        uartread_write(read_buf, 128);
        char* c_arr[10];
        int cmd_size = 0;
        switch(parse_cmd(read_buf, c_arr, &cmd_size)) {
            case CMD_HELP:
                uartwrite_buf(help_text, 512);
                break;
            case CMD_HELLO:
                uartwrite_buf(hello_txt, 256);
                break;
            case CMD_INFO:
                long spec_version = sbi_get_spec_version();
                uartwrite_buf(info_text_pt1, 256);
                print_hex(spec_version);
                print_next_line();
                long implem_id = sbi_get_impl_id();
                uartwrite_buf(info_text_pt2, 256);
                print_hex(implem_id);
                print_next_line();
                long implem_ver = sbi_get_impl_version();
                uartwrite_buf(info_text_pt3, 256);
                print_hex(implem_ver);
                print_next_line();
                break;
            case CMD_LS:
                /* read header */
                if (cmd_size == 1) {
                    const char* f_arr[64];
                    int file_count = 0;
                    int i = 0;
                    cpio_read_all_file(f_arr, &file_count);
                    while (file_count > i) {
                        uartwrite_buf(f_arr[i], 256);
                        print_next_line();
                        i++;
                    }
                }
                break; 
            case CMD_CAT:
                /* read header */
                if (cmd_size < 2)
                    break;
                uint32_t data_size = cpio_find_file(c_arr[1], data_buf);
                if (data_size > 0)
                    uartwrite_buf(data_buf, data_size);
                print_next_line();
                break;
            case CMD_EXEC:
                if (cmd_size < 2)
                    break;
                char* exec_file = c_arr[1];
                exec_proc(exec_file);
                break;   
            case CMD_SETTIMEOUT:  
                if (cmd_size != 2)
                    break;
                set_timeout(c_arr[1]);
                break;       
            default:
                uartwrite_buf(un_txt, 256);
                uartwrite_buf(read_buf, 256);
                uartwrite_buf("\n", 2);
        }
    }
};

void exec_proc(const char* exec_file) {
    void* proc_addr = cpio_find_file_address(exec_file);
    if (proc_addr == 0) {
      uartwrite_buf(un_file_txt, 256);
      uartwrite_buf(exec_file, 256);
      print_next_line();
    } else {
      proc_exec(proc_addr);
    }
}

void set_timeout(char* cmd) {
    char* c_arr[2];
    int size = 0;
    c_arr[size] = cmd;
    size++;
    int is_last_space = 0;
    while(*cmd != '\0') {
        if (*cmd == ' ') {
            *cmd = '\0';  
            is_last_space = 1;
        }
        else if (is_last_space) {
            is_last_space = 0;
            c_arr[size] = cmd;
            size++;
            break;
        }
        cmd++;
    }
    if (size != 2) 
        return;
    int time = atoi(c_arr[0]);
    char* msg_start = (char*) alloc_by_size(PAGE_SIZE);
    int len = strlen(c_arr[1]);
    memcpy(msg_start, c_arr[1], len + 1);
    add_timer(&print_msg, (void*) msg_start, time);
}

void print_msg(void* args) {
    char* msg = (char*) args;
    uartwrite_buf(msg, PAGE_SIZE);
    free(args);
    print_next_line();
    uartwrite_buf(start_text, 3);
}
