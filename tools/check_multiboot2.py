#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Verify that an ELF kernel carries a valid Multiboot2 header.

A stand-in for `grub-file --is-x86-multiboot2` for machines without GRUB.
Checks: magic, architecture, length, checksum, 8-byte alignment, tag layout,
end tag, and that the header lies within the first 32 KiB of a loaded segment.
"""
import struct
import sys

MAGIC = 0xE85250D6
SEARCH_LIMIT = 32768
PT_LOAD = 1


def fail(msg):
    print(f"Multiboot2 header: FAIL - {msg}")
    sys.exit(1)


def main(path):
    data = open(path, "rb").read()
    if data[:4] != b"\x7fELF" or data[4] != 2:
        fail("not a 64-bit ELF file")

    e_phoff, = struct.unpack_from("<Q", data, 0x20)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 0x36)

    # Find the first PT_LOAD segment; GRUB searches the first 32 KiB of the image.
    for i in range(e_phnum):
        base = e_phoff + i * e_phentsize
        p_type, _flags, p_offset, p_vaddr, p_paddr, p_filesz, _memsz, _align = \
            struct.unpack_from("<IIQQQQQQ", data, base)
        if p_type == PT_LOAD:
            image = data[p_offset:p_offset + p_filesz]
            break
    else:
        fail("no PT_LOAD segment")

    found = None
    for off in range(0, min(len(image), SEARCH_LIMIT) - 16, 8):
        magic, arch, length, checksum = struct.unpack_from("<IIII", image, off)
        if magic == MAGIC:
            found = (off, arch, length, checksum)
            break
    if not found:
        fail("magic 0xE85250D6 not found at an 8-byte boundary in the first 32 KiB")

    off, arch, length, checksum = found
    if (MAGIC + arch + length + checksum) & 0xFFFFFFFF:
        fail("checksum does not add up to zero")
    if arch != 0:
        fail(f"architecture {arch} is not i386 (0)")
    if off + length > len(image):
        fail("header length runs past the segment")

    pos, end, tags = off + 16, off + length, []
    while pos < end:
        if pos % 8:
            fail(f"tag at offset {pos:#x} is not 8-byte aligned")
        ttype, flags, size = struct.unpack_from("<HHI", image, pos)
        if size < 8:
            fail(f"tag type {ttype} has invalid size {size}")
        tags.append((ttype, size))
        if ttype == 0:
            break
        pos += (size + 7) & ~7
    else:
        fail("no end tag")

    if pos + 8 != end:
        fail("end tag is not the last thing in the header")

    names = {0: "end", 5: "framebuffer"}
    desc = ", ".join(names.get(t, f"type {t}") + f"({s}B)" for t, s in tags)
    print(f"Multiboot2 header: OK (offset {off:#x}, {length} bytes, tags: {desc})")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: check_multiboot2.py <kernel.elf>")
    main(sys.argv[1])
