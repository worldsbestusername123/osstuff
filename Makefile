# Uses Ubuntu WSL's system QEMU and RISC-V GCC
CC   := riscv64-linux-gnu-gcc
QEMU := qemu-system-riscv64

CFLAGS  := -march=rv64gc -mabi=lp64d -mcmodel=medany -ffreestanding -nostdlib -O2 -Wall -Wextra -Iinclude
LDFLAGS := -T linker.ld -nostdlib -Wl,--build-id=none

SRCS   := src/boot.S src/kernel.c
TARGET := build/kernel.elf

all: $(TARGET)

$(TARGET): $(SRCS) linker.ld
	mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) $(SRCS) -o $(TARGET)

run: $(TARGET)
	$(QEMU) -machine virt -bios default -nographic -kernel $(TARGET)

clean:
	rm -rf build
