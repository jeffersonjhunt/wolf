"""Write VIDCAP.COM: a DOS program that toggles DOSBox-X's video capture through its integration device
(I/O ports 28h-2Ah, register C54010h, bit 1), then exits. Run it before and after the program to record.

    python3 -I vidcap.py OUT.COM
"""
import sys

def out(port, value):
    return bytes([0xB0, value, 0xE6, port])          # mov al,value / out port,al

code = out(0x2A, 0x00)                               # reset the register latches
for b in (0x10, 0x40, 0xC5, 0x00):                   # select register C54010h, low byte first
    code += out(0x28, b)
for b in (0x02, 0x00, 0x00, 0x00):                   # write 2: toggle video capture
    code += out(0x29, b)
code += bytes([0xB8, 0x00, 0x4C, 0xCD, 0x21])        # mov ax,4C00h / int 21h

with open(sys.argv[1], "wb") as f:
    f.write(code)
