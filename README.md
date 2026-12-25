# BridgeOS
A 32-bit x86 kernel written from scratch in C and assembly. 
![BridgeOS demo](docs/demo.gif)
## Quick Start 
Ensure QEMU and netcat are installed. Installation varies based on OS and distro. For Windows, use WSL:
```sh
sudo apt install qemu-system-x86 netcat-openbsd
```
1. Download [`bridgeos.iso`](https://github.com/RolfsonS/BridgeOS/releases/download/v0.1.0-rc1/bridgeos.iso).
2. Boot it with the following command:
``` 
qemu-system-i386 -cdrom bridgeos.iso -netdev user,id=n0,net=192.168.100.0/24,host=192.168.100.1,hostfwd=udp::5555-192.168.100.2:5555 -device e1000,netdev=n0
```
3. From another WSL terminal, run
```
nc -u 127.0.0.1 5555
``` 
Observe the packet traced throughout the BridgeOS kernel networking stack. The message will also echo back as shown in demo.

## Current Features
- **Boot**: Multiboot via GRUB, followed by a jump to a higher half kernel
- **CPU Setup**: GDT, IDT, PIC remapping, timer and devices interrupts
- **Memory**: Physical page allocator, Virtual Memory, and a slab allocator
- **Scheduling**: Preemptive O(1) scheduler for kernel threads (32 priorities)
- **Drivers**: PCI, Intel e1000 NIC (with DMA), VGA
- **Networking**: Ethernet, ARP, IPv4, ICMP echo (ping), and UDP

## Layout 
|Path | Contents |
|---|---|
| `arch/i386/` | Boot code, GDT/IDT, interrupts, context switch, paging |
| `drivers/` | e1000, PCI, VGA terminal |
| `kernel/` | Entry point and scheduler |
| `lib/` | Print and string functions |
| `mm/` | Page allocator and heap |
| `net/` | Ethernet, ARP, IPv4, ICMP, UDP |

## Future Work
- Packet processing outside of interrupt handler (NAPI-style)
- Full adoption of SLAB allocator for `kmalloc`
- TCP
- Userspace
- Multicore Support
- 64 bit architecture support
