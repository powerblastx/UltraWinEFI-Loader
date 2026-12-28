; LegacyUEFIShim Loader - INT 10h / VESA BIOS Extensions handler (PBX Software)
; Written from the VESA VBE 3.0 specification.
;
; Runs in real mode (on Windows: inside the HAL's x86 BIOS emulator) from the
; video ROM image the loader builds at C000:0000. The loader fills in the data
; areas below before Windows starts; this code only answers calls.
;
; Assemble: nasm -f bin -o int10.bin int10.asm

bits 16
org 0x0700

CURMODE   equ 0x0040        ; word: current mode (VBE number, or legacy mode)
MODELIST  equ 0x0044        ; words: VBE mode numbers, 0xFFFF terminated
VBEINFO   equ 0x0100        ; 512 bytes: VbeInfoBlock, ready to copy
MODEINFO  equ 0x0300        ; 256 bytes per mode: ModeInfoBlock, ready to copy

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

; AH=00h set video mode: accept and remember (AL bit 7 = keep screen)
setmode:
        push    ax
        and     al, 0x7F
        mov     [cs:CURMODE], al
        mov     byte [cs:CURMODE+1], 0
        pop     ax
        iret

; AH=0Fh get video mode: 80-column colour text, page 0
getmode:
        mov     ax, 0x5003
        mov     bh, 0
        iret

; AH=12h BL=10h EGA/VGA information: colour, 256 KB
altsel:
        cmp     bl, 0x10
        jne     .done
        mov     bx, 0x0003
        xor     cx, cx
.done:  iret

; AX=1A00h display combination: VGA with colour display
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
        mov     ax, 0x014F              ; other VBE functions: call failed
        iret

; 4F00h: return VBE controller information at ES:DI
vbe00:
        push    cx
        push    si
        push    di
        push    ds
        push    cs
        pop     ds
        mov     si, VBEINFO
        mov     cx, 256
        cmp     word [es:di], 0x4256    ; "VB"
        jne     .copy
        cmp     word [es:di+2], 0x3245  ; "E2" - caller gave a 512-byte buffer
        jne     .copy
        mov     cx, 512
.copy:  cld
        rep     movsb
        pop     ds
        pop     di
        pop     si
        pop     cx
        mov     ax, 0x004F
        iret

; 4F01h: return mode information for mode CX at ES:DI
vbe01:
        push    bx
        push    cx
        push    si
        push    di
        push    ds
        mov     bx, cx
        call    findmode
        jc      .fail
        push    cs
        pop     ds
        mov     cx, 256
        cld
        rep     movsb
        pop     ds
        pop     di
        pop     si
        pop     cx
        pop     bx
        mov     ax, 0x004F
        iret
.fail:  pop     ds
        pop     di
        pop     si
        pop     cx
        pop     bx
        mov     ax, 0x014F
        iret

; 4F02h: set mode BX (bit 14 = linear frame buffer, bit 15 = don't clear)
vbe02:
        push    bx
        push    si
        push    dx
        mov     dx, bx                  ; findmode changes BX and SI
        and     bx, 0x01FF
        cmp     bx, 0x0003              ; back to text mode: always fine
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

; 4F03h: return the current mode in BX
vbe03:
        mov     bx, [cs:CURMODE]
        mov     ax, 0x004F
        iret

; in: BX = mode number. out: CF clear and SI = its ModeInfoBlock, or CF set.
; changes BX and SI only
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
        add     si, 256
        jmp     .next
.none:  stc
        jmp     .out
.found: clc
.out:   pop     di
        pop     ax
        ret
