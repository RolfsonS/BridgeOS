# BridgeOS
A 32-bit x86 kernel written from scratch in C and assembly. 
![BridgeOS demo](docs/demo.gif)
### Quick Start 
Ensure QEMU and netcat are installed. Installation varies based on OS and distro. For Windows, use WSL:
```sh
sudo apt install qemu-system-x86 netcat-openbsd
```
1. Download `bridgeos.iso` in Releases. 
2. Boot it with the following command:
``` 
qemu-system-i386 -cdrom bridgeos.iso -netdev user,id=n0,net=192.168.100.0/24,host=192.168.100.1,hostfwd=udp::5555-192.168.100.2:5555 -device e1000,netdev=n0
```
3. From another WSL terminal, run
```
nc -u 127.0.0.1 5555
``` 
Observe the packet traced throughout the BridgeOS kernel networking stack. The message will also echo back.
