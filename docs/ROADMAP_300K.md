# NextOS 300K source roadmap

The 300,000-line figure is a long-term planning target, not a requirement to inflate the repository. Count production code, tests, build tools, and maintained documentation separately so generated assets and vendored code do not distort progress.

| Area | Target lines | Planned scope |
|---|---:|---|
| Kernel and architecture | 35,000 | Memory manager, virtual memory, scheduler, processes, syscalls, IPC, synchronization, security boundaries |
| Hardware drivers | 45,000 | PCI, USB/xHCI, HID, storage, NVMe, SATA, audio, graphics, power and ACPI |
| Graphics and desktop | 40,000 | Compositor, window manager, input routing, themes, font services, accessibility and display management |
| Filesystems and storage | 25,000 | VFS, block layer, partitions, FAT32, exFAT, ext2, caching, journaling and recovery |
| Networking | 25,000 | Ethernet, ARP, IPv4/IPv6, ICMP, UDP, TCP, DNS, DHCP, sockets and network services |
| NAP and NAPI ecosystem | 30,000 | Package metadata, dependency solving, installation transactions, repositories, signing and SDK tooling |
| System applications | 40,000 | File manager, settings, terminal, text editor, calculator, system monitor, archive manager and browser groundwork |
| Libraries and SDK | 25,000 | C library, graphics API, application ABI, runtime, headers, examples and developer tools |
| Tests and documentation | 35,000 | Unit/integration tests, hardware test harnesses, debugging utilities, manuals and architecture documentation |
| **Total** | **300,000** | |

## Development gates

1. Stabilize the current boot, framebuffer, keyboard, mouse, and test baseline.
2. Add a real allocator and virtual memory before expanding process and driver complexity.
3. Introduce a block-device layer and persistent storage before claiming a disk-backed VFS.
4. Define a stable syscall and user-mode application ABI before moving NAP applications out of the kernel.
5. Add driver interfaces and hardware tests before broadening device support.
6. Build networking and system services on documented interfaces.
7. Grow NAP/NAPI, SDK, and native applications against stable system APIs.
8. Track production, tests, tools, and docs independently; reject generated or duplicated code as progress toward the target.

The current archive is an early kernel prototype. Reaching 300K should follow real subsystem milestones and quality gates, not be attempted by mechanically expanding existing files.
