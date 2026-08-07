#include "init.h"
#include "uart.h"

__attribute__ ((aligned (16))) char stack_start[1<< 8];

const char *wrong_h_txt = "Wrong Header!\n";
const char *start_text = "# ";
const char *un_txt = "Unknown command: ";

#define KERNEL_ADDR 0x82000000

static char read_buf[256];
void *dtb_ptr = (void *)0;

int main(void) {
  init_base_addr(0x10000000);
  open_shell();
}

CmdType parse_cmd(char *str, char* c_arr[], int* size) {
    char *cmd = str;
    int is_last_space = 1;
    while(*cmd != '\0') {
        if (*cmd == ' ') {
            is_last_space = 1;
            *cmd = '\0';
        }
        else if (is_last_space) {
            is_last_space = 0;
            c_arr[*size] = cmd;
            (*size)++;
        }
        cmd++;
    }
    c_arr[*size] = NULL;
    if (strcmp(c_arr[0], "load") == 0) return CMD_LOAD;
    return CMD_UNKNOWN;
}

void open_shell() {
    uartinit();
    while(1) {
        // read_data
        uartwrite_buf(start_text, 2);
        uartread_write(read_buf, 128);
        char* c_arr[10];
        int cmd_size = 0;
        switch(parse_cmd(read_buf, c_arr, &cmd_size)) {   
            case CMD_LOAD:
                /* read header */
                uint32_t magic = uart_recv_uint32();
                if (magic == MAGIC_HEADER) {
                    uartwrite_buf("right header\n", 16);
                    uint32_t kernel_size = uart_recv_uint32();
                    print_num(kernel_size);
                    uart_read_loader(kernel_size, dtb_ptr);
                }
                uartwrite_buf(wrong_h_txt, 256);
                break;    
            default:
                uartwrite_buf(un_txt, 256);
                uartwrite_buf(read_buf, 256);
                uartwrite_buf("\n", 2);
        }
    }
};



