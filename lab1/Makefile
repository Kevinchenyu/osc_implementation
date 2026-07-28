# -*- makefile -*-
CFLAGS = -ggdb3 -O0 -fno-pic -fno-inline -fno-stack-protector -mcmodel=medany

CC            = riscv64-unknown-elf-gcc
LD            = riscv64-unknown-elf-ld
OBJCOPY       = riscv64-unknown-elf-objcopy

LINKER=linker.ld
TARGET_ELF    = kernel.elf
TARGET_IMG    = kernel.bin

SRCS_C = $(shell find . -type f -name "*.c")
SRCS_S = $(shell find . -type f -name "*.S")

OBJS = $(SRCS_S:.S=.o) $(SRCS_C:.c=.o)

all: $(TARGET_IMG)

$(TARGET_IMG): $(TARGET_ELF)
	$(OBJCOPY) -O binary $< $@

$(TARGET_ELF): $(OBJS)
	$(LD) -T $(LINKER) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@	

clean:
	rm -f *.o $(TARGET_ELF) $(TARGET_IMG)