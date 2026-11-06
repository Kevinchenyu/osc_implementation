# -*- makefile -*-
CFLAGS = -ggdb3 -O0 -fno-pic -fno-inline -fno-stack-protector -mcmodel=medany
# CFLAGS += -I../lib

CC            = riscv64-unknown-elf-gcc
LD            = riscv64-unknown-elf-ld
OBJCOPY       = riscv64-unknown-elf-objcopy

LINKER=linker.ld
TARGET_ELF    = kernel.elf
TARGET_IMG    = kernel.bin

SRCS_C_ALL := $(shell find . ../lib -type f -name "*.c")
SRCS_S_ALL := $(shell find . ../lib -type f -name "*.S")

SRCS_C     := $(filter-out ../rootfs/%, $(SRCS_C_ALL))
SRCS_S     := $(filter-out ../rootfs/%, $(SRCS_S_ALL))

OBJS = $(SRCS_S:.S=.o) $(SRCS_C:.c=.o)

all: $(TARGET_IMG)

$(TARGET_IMG): $(TARGET_ELF)
	$(OBJCOPY) -O binary $< $@

$(TARGET_ELF): $(OBJS)
	$(LD) -T $(LINKER) -o $@ $^ /usr/lib/gcc/riscv64-unknown-elf/13.2.0/libgcc.a

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@	

clean:
	rm -f *.o $(TARGET_ELF) $(TARGET_IMG)