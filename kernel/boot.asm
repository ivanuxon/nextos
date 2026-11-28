; SPDX-License-Identifier: MIT
; Garmony clean x86_64 bootstrap using Multiboot2.
BITS 32

MB2_HEADER_MAGIC equ 0xE85250D6
MB2_BOOT_MAGIC   equ 0x36D76289

section .multiboot2
align 8
mb2_header:
    dd MB2_HEADER_MAGIC
    dd 0
    dd mb2_header_end - mb2_header
    dd -(MB2_HEADER_MAGIC + (mb2_header_end - mb2_header))
    ; Request a 32-bit RGB framebuffer. GRUB menu gfxmode selects dimensions.
    dw 5, 0
    dd 20
    dd 0, 0, 32
    ; Tags must start on 8-byte boundaries: pad the 20-byte tag to 24.
    align 8, db 0
    ; End header tag.
    dw 0, 0
    dd 8
mb2_header_end:

section .bss
align 4096
pml4:       resb 4096
pdpt:       resb 4096
pd0:        resb 4096
pd1:        resb 4096
pd2:        resb 4096
pd3:        resb 4096
stack_bottom:
    resb 32768
stack_top:
align 8
global mb_fb_addr, mb_fb_pitch, mb_fb_width, mb_fb_height, mb_fb_bpp, mb_fb_type
mb_fb_addr:   resq 1
mb_fb_pitch:  resd 1
mb_fb_width:  resd 1
mb_fb_height: resd 1
mb_fb_bpp:    resd 1
mb_fb_type:   resd 1
mb_info_ptr:  resd 1

section .text
global _start
extern kernel_main

_start:
    cli
    cld
    mov esp, stack_top

    ; Multiboot2 entry: EAX = magic, EBX = information structure.
    ; The serial helpers below clobber EAX (they use AL), so park the magic in
    ; EBP first. EBX is never touched by them.
    mov ebp, eax

    ; Initialize COM1 and report entry.
    call serial_init32
    mov esi, msg_entry
    call serial_string32

    cmp ebp, MB2_BOOT_MAGIC
    jne .bad_magic
    test ebx, ebx
    jz .bad_magic
    mov [mb_info_ptr], ebx

    ; Clear framebuffer metadata.
    mov dword [mb_fb_addr], 0
    mov dword [mb_fb_addr+4], 0
    mov dword [mb_fb_pitch], 0
    mov dword [mb_fb_width], 0
    mov dword [mb_fb_height], 0
    mov dword [mb_fb_bpp], 0
    mov dword [mb_fb_type], 0

    ; Walk aligned Multiboot2 tags.
    mov ebx, [mb_info_ptr]
    mov ecx, [ebx]              ; total_size
    cmp ecx, 16
    jb .bad_info
    lea edi, [ebx+8]
    add ecx, ebx
    jc .bad_info
.tag_loop:
    lea eax, [edi+8]
    cmp eax, ecx
    ja .bad_info
    mov eax, [edi]              ; tag type
    mov edx, [edi+4]            ; tag size
    cmp edx, 8
    jb .bad_info
    cmp eax, 0
    je .tags_done
    mov esi, edi                ; the whole tag must lie inside the info block
    add esi, edx
    jc .bad_info
    cmp esi, ecx
    ja .bad_info
    cmp eax, 8                  ; framebuffer tag
    jne .next_tag
    cmp edx, 32
    jb .next_tag
    mov eax, [edi+8]
    mov [mb_fb_addr], eax
    mov eax, [edi+12]
    mov [mb_fb_addr+4], eax
    mov eax, [edi+16]
    mov [mb_fb_pitch], eax
    mov eax, [edi+20]
    mov [mb_fb_width], eax
    mov eax, [edi+24]
    mov [mb_fb_height], eax
    movzx eax, byte [edi+28]
    mov [mb_fb_bpp], eax
    movzx eax, byte [edi+29]
    mov [mb_fb_type], eax
.next_tag:
    add edx, 7
    and edx, 0xFFFFFFF8
    add edi, edx
    jmp .tag_loop
.tags_done:
    mov esi, msg_tags
    call serial_string32

    ; CPU must support CPUID and 64-bit Long Mode.
    pushfd
    pop eax
    mov ecx, eax
    xor eax, 1 << 21
    push eax
    popfd
    pushfd
    pop eax
    push ecx
    popfd
    cmp eax, ecx
    je .no_long_mode
    mov eax, 0x80000000
    cpuid
    cmp eax, 0x80000001
    jb .no_long_mode
    mov eax, 0x80000001
    cpuid
    test edx, 1 << 29
    jz .no_long_mode

    ; Identity-map 0..4 GiB using 2 MiB pages.
    mov eax, pd0
    or eax, 3
    mov [pdpt], eax
    mov eax, pd1
    or eax, 3
    mov [pdpt+8], eax
    mov eax, pd2
    or eax, 3
    mov [pdpt+16], eax
    mov eax, pd3
    or eax, 3
    mov [pdpt+24], eax
    mov eax, pdpt
    or eax, 3
    mov [pml4], eax

    mov edi, pd0
    xor ebx, ebx
    mov edx, 4
.map_directory:
    xor ecx, ecx
.map_page:
    mov eax, ebx
    or eax, 0x83                ; present, writable, 2 MiB page
    mov [edi+ecx*8], eax
    mov dword [edi+ecx*8+4], 0
    add ebx, 0x200000
    inc ecx
    cmp ecx, 512
    jne .map_page
    add edi, 4096
    dec edx
    jnz .map_directory

    mov eax, pml4
    mov cr3, eax
    mov eax, cr4
    or eax, 1 << 5              ; PAE
    mov cr4, eax
    mov ecx, 0xC0000080         ; EFER
    rdmsr
    or eax, 1 << 8              ; LME
    wrmsr
    lgdt [gdt64.pointer]
    mov eax, cr0
    or eax, 1 << 31             ; paging
    mov cr0, eax
    jmp gdt64.code:long_mode_entry

.bad_magic:
    mov esi, msg_bad_magic
    call serial_string32
    jmp halt32
.bad_info:
    mov esi, msg_bad_info
    call serial_string32
    jmp halt32
.no_long_mode:
    mov esi, msg_no_lm
    call serial_string32
halt32:
    cli
    hlt
    jmp halt32

serial_init32:
    mov dx, 0x3F9
    xor al, al
    out dx, al
    mov dx, 0x3FB
    mov al, 0x80
    out dx, al
    mov dx, 0x3F8
    mov al, 1
    out dx, al
    mov dx, 0x3F9
    xor al, al
    out dx, al
    mov dx, 0x3FB
    mov al, 3
    out dx, al
    mov dx, 0x3FA
    mov al, 0xC7
    out dx, al
    mov dx, 0x3FC
    mov al, 0x0B
    out dx, al
    ret

serial_string32:
    lodsb
    test al, al
    jz .done
    push eax
.wait:
    mov dx, 0x3FD
    in al, dx
    test al, 0x20
    jz .wait
    pop eax
    mov dx, 0x3F8
    out dx, al
    jmp serial_string32
.done:
    ret

BITS 64
long_mode_entry:
    ; Set flat data selectors before using stack or calling C.
    mov ax, gdt64.data
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov rsp, stack_top
    and rsp, -16
    cld
    lea rsi, [rel msg_long_mode]
    call serial_string64
    call kernel_main
.hang:
    cli
    hlt
    jmp .hang

serial_string64:
    lodsb
    test al, al
    jz .done
    push rax
.wait:
    mov dx, 0x3FD
    in al, dx
    test al, 0x20
    jz .wait
    pop rax
    mov dx, 0x3F8
    out dx, al
    jmp serial_string64
.done:
    ret

section .rodata
msg_entry:     db 'GARMONY: Multiboot2 entry reached',13,10,0
msg_tags:      db 'GARMONY: Multiboot2 tags parsed',13,10,0
msg_bad_magic: db 'GARMONY ERROR: invalid Multiboot2 magic',13,10,0
msg_bad_info:  db 'GARMONY ERROR: invalid Multiboot2 info tags',13,10,0
msg_no_lm:     db 'GARMONY ERROR: CPU has no x86_64 Long Mode',13,10,0
msg_long_mode: db 'GARMONY: entered x86_64 Long Mode',13,10,0

align 8
gdt64:
    dq 0
.code equ $ - gdt64
    dq (1<<43) | (1<<44) | (1<<47) | (1<<53)
.data equ $ - gdt64
    dq (1<<41) | (1<<44) | (1<<47)
.pointer:
    dw $ - gdt64 - 1
    dq gdt64

; Mark the stack as non-executable (silences the linker warning).
section .note.GNU-stack noalloc noexec nowrite progbits
