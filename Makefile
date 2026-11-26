CC      := gcc
AS      := nasm
LD      := ld
CFLAGS  := -std=gnu11 -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie -fno-asynchronous-unwind-tables -fno-unwind-tables -m64 -mno-red-zone -mno-mmx -mno-sse -mno-sse2 -msoft-float -mcmodel=kernel -Wall -Wextra -O2 -Ikernel
ASFLAGS := -f elf64
LDFLAGS := -m elf_x86_64 -T linker.ld -nostdlib -z max-page-size=0x1000
BUILD   := build
ISO     := $(BUILD)/nextos.iso
KERNEL  := $(BUILD)/kernel.bin
OBJS    := $(BUILD)/boot.o $(BUILD)/main.o $(BUILD)/nap.o

.PHONY: all clean run run-serial check test-nap
all: $(ISO)

$(BUILD):
	mkdir -p $(BUILD)/iso/boot/grub

$(BUILD)/boot.o: kernel/boot.asm | $(BUILD)
	$(AS) $(ASFLAGS) -o $@ $<

$(BUILD)/main.o: kernel/main.c kernel/nap.h | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/nap.o: kernel/nap.c kernel/nap.h | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(KERNEL): $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $^

$(ISO): $(KERNEL) grub/grub.cfg | $(BUILD)
	mkdir -p $(BUILD)/iso/boot/grub
	cp $(KERNEL) $(BUILD)/iso/boot/kernel.bin
	cp grub/grub.cfg $(BUILD)/iso/boot/grub/grub.cfg
	grub-mkrescue -o $@ $(BUILD)/iso
	@file $(KERNEL)
	@grub-file --is-x86-multiboot2 $(KERNEL) && echo "Multiboot2: OK"

clean:
	rm -rf $(BUILD)

test-nap: | $(BUILD)
	$(CC) -std=c11 -Wall -Wextra -Werror -Ikernel tests/nap_test.c kernel/nap.c -o $(BUILD)/nap_test
	$(BUILD)/nap_test

check: $(KERNEL) test-nap
	file $(KERNEL)
	readelf -h $(KERNEL)
	grub-file --is-x86-multiboot2 $(KERNEL) && echo "Multiboot2: OK"

run: $(ISO)
	qemu-system-x86_64 -cdrom $(ISO) -m 256M -vga std -serial stdio -no-reboot -no-shutdown

run-serial: $(ISO)
	qemu-system-x86_64 -cdrom $(ISO) -m 256M -vga std -serial stdio -display none -no-reboot -no-shutdown
