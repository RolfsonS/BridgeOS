CC = i686-elf-gcc
AS = i686-elf-as
LD = i686-elf-gcc

CFLAGS = -std=gnu99 -ffreestanding -O2 -Wall -Wextra -g -Iinclude
LDFLAGS = -ffreestanding -O2 -nostdlib

SRCS = arch/i386/boot/boot.s \
       arch/i386/cpu/gdt.c  arch/i386/cpu/gdt_setup.s arch/i386/cpu/idt.c arch/i386/cpu/idt_handlers.c arch/i386/cpu/idt_setup.s arch/i386/cpu/pic.c arch/i386/cpu/switch.s\
       arch/i386/mm/vmm.c \
       arch/i386/io.c \
       drivers/pci/pci.c drivers/video/terminal.c drivers/net/e1000.c\
       kernel/kernel.c kernel/sched.c\
       lib/kprintf.c lib/string.c \
       mm/heap.c mm/pmm.c \
       net/eth.c net/arp.c net/ip4.c net/icmp.c net/udp.c

LINK = arch/i386/boot/linker.ld

OBJS = $(addprefix build/, $(addsuffix .o, $(basename $(SRCS))))

build/myos.iso: build/myos 
	mkdir -p build/isodir/boot/grub
	cp build/myos build/isodir/boot/myos
	cp iso/boot/grub/grub.cfg build/isodir/boot/grub/grub.cfg
	grub-mkrescue -o build/myos.iso build/isodir

build/myos: $(OBJS) $(LINK)
	$(LD) -T $(LINK) -o build/myos $(LDFLAGS) $(OBJS) -lgcc

build/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

build/%.o: %.s
	mkdir -p $(dir $@)
	$(AS) $< -o $@

run-tap: build/myos.iso
	qemu-system-i386 -cdrom build/myos.iso \
 		-netdev tap,id=n0,ifname=tap0,script=no,downscript=no \
		-device e1000,netdev=n0,mac=52:54:00:12:34:56 \
		-object filter-dump,id=f0,netdev=n0,file=net.pcap &

run: build/myos.iso
	qemu-system-i386 -cdrom build/myos.iso \
		-netdev user,id=n0,net=192.168.100.0/24,host=192.168.100.1,hostfwd=udp::5555-192.168.100.2:5555 \
		-device e1000,netdev=n0,mac=52:54:00:12:34:56 \
		-object filter-dump,id=f0,netdev=n0,file=net.pcap

clean:
	rm -rf build

