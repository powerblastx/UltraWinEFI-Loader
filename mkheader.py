#!/usr/bin/env python3
# makes int10.h from the two assembled INT 10h handlers
import sys
def arr(name, b):
    s = f"static const UINT8 {name}[{len(b)}] = {{\n"
    for i in range(0, len(b), 16): s += "    " + ", ".join(f"0x{x:02X}" for x in b[i:i+16]) + ",\n"
    return s + "};\n"
rom, low = (open(p, 'rb').read() for p in sys.argv[1:3])
open(sys.argv[3], 'w').write("/* generated from int10.asm and int10low.asm by nasm - do not edit */\n"
    + arr('int10_code', rom) + "\n/* low-memory layout (Int10Low=1): code at 0000:0500 */\n" + arr('int10_low_code', low))
