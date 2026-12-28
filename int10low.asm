; UltraWinEFI Loader - INT 10h / VESA handler, low-memory layout (PBX Software)
; Written from the VESA VBE 3.0 specification.
;
; For Windows XP x64 / Server 2003 x64 (NT 5.2). Their HAL's x86 BIOS emulator
; only sees physical 0000-07FF (a copy taken at HAL init), its own transfer
; buffer and the KSEG0 window, which LH winload leaves unmapped at C0000. So
; the handler, everything it reads and every far pointer it hands out live in
; 02D0-03FF (unused vectors B4h-FFh) and 0500-07FF. Vector: 0000:0500.
;
; Same calls as int10.asm. Data is stored compactly: a 34-byte VbeInfoBlock
; header and the first 42h bytes of each ModeInfoBlock; the rest of the
; caller's buffer is zero-filled.
;
; Assemble: nasm -f bin -o int10low.bin int10low.asm

bits 16
cpu 8086                    ; plain 8086 code only, like int10.asm (no 386 near jumps)
org 0x0500

CURMODE   equ 0x02D0        ; word: current mode
MODELIST  equ 0x02D2        ; words: VBE mode numbers, 0xFFFF terminated (2 modes max)
VBEHDR    equ 0x02D8        ; 34 bytes: VbeInfoBlock up to OemProductRevPtr
MODEINFO  equ 0x0300        ; MI_LEN bytes per mode
MI_LEN    equ 0x42          ; ModeInfoBlock fields through MaxPixelClock
STRINGS   equ 0x0384        ; OEM / vendor / product / revision strings (to 03FF)
HDR_LEN   equ 34

int10:
        cmp     ah, 0x4F
        je      vbe
        test    ah, ah
        je      setmode
        cmp     ah, 0x0F
        je      getmode
        cmp     ah, 0x12
        je      altsel
        cmp     ax, 0x1A00
        je      dcc
        iret

setmode:
        push    ax
        and     al, 0x7F
        mov     [cs:CURMODE], al
        mov     byte [cs:CURMODE+1], 0
        pop     ax
        iret

getmode:
        mov     ax, 0x5003
        mov     bh, 0
        iret

altsel:
        cmp     bl, 0x10
        jne     .done
        mov     bx, 0x0003
        xor     cx, cx
.done:  iret

dcc:
        mov     al, 0x1A
        mov     bx, 0x0008
        iret

vbe:
        cmp     al, 0x00
        je      vbe00
        cmp     al, 0x01
        je      vbe01
        cmp     al, 0x02
        je      vbe02
        cmp     al, 0x03
        je      vbe03
        mov     ax, 0x014F
        iret

; copy CX bytes DS:SI -> ES:DI, then zero-fill ES:DI up to DX bytes in total.
; changes AX, CX, SI, DI
copyfill:
        sub     dx, cx
        cld
        rep     movsb
        mov     cx, dx
        xor     al, al
        rep     stosb
        ret

; 4F00h: VbeInfoBlock at ES:DI (256 bytes, or 512 if the caller set "VBE2")
vbe00:
        push    cx
        push    dx
        push    si
        push    di
        push    ds
        push    cs
        pop     ds
        mov     dx, 256
        cmp     word [es:di], 0x4256    ; "VB"
        jne     .go
        cmp     word [es:di+2], 0x3245  ; "E2"
        jne     .go
        mov     dx, 512
.go:    mov     si, VBEHDR
        mov     cx, HDR_LEN
        call    copyfill
        pop     ds
        pop     di
        pop     si
        pop     dx
        pop     cx
        mov     ax, 0x004F
        iret

; 4F01h: ModeInfoBlock for mode CX at ES:DI (256 bytes)
vbe01:
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    ds
        mov     bx, cx
        call    findmode
        jc      .fail
        push    cs
        pop     ds
        mov     cx, MI_LEN
        mov     dx, 256
        call    copyfill
        mov     ax, 0x004F
        jmp     .out
.fail:  mov     ax, 0x014F
.out:   pop     ds
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        iret

; 4F02h: set mode BX
vbe02:
        push    bx
        push    si
        push    dx
        mov     dx, bx
        and     bx, 0x01FF
        cmp     bx, 0x0003
        je      .ok
        call    findmode
        jc      .fail
.ok:    and     dx, 0x41FF
        mov     [cs:CURMODE], dx
        pop     dx
        pop     si
        pop     bx
        mov     ax, 0x004F
        iret
.fail:  pop     dx
        pop     si
        pop     bx
        mov     ax, 0x014F
        iret

; 4F03h: current mode in BX
vbe03:
        mov     bx, [cs:CURMODE]
        mov     ax, 0x004F
        iret

; in: BX = mode. out: CF clear and SI = its ModeInfoBlock, or CF set. changes BX, SI
findmode:
        push    ax
        push    di
        and     bx, 0x01FF
        mov     di, MODELIST
        mov     si, MODEINFO
.next:  mov     ax, [cs:di]
        cmp     ax, 0xFFFF
        je      .none
        cmp     ax, bx
        je      .found
        add     di, 2
        add     si, MI_LEN
        jmp     .next
.none:  stc
        jmp     .out
.found: clc
.out:   pop     di
        pop     ax
        ret

end_of_code:
%if end_of_code - int10 > 0x300
%error "handler does not fit in 0500-07FF"
%endif
