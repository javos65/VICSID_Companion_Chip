"""Generate custom_IP/mkr_link/memory_map.xml from the APB register list of mkr_link_core.v."""
import os
import sys

REGS = [
    # name, offset, access, width, description
    ("ID", 0x00, "read-only", 32, "Identifier 0x4D4B4C31 (MKL1)"),
    ("CTRL", 0x04, "read-write", 2, "[0] CPU ready (reported to the MKR), [1] LEDs owned by the MKR (firmware convention)"),
    ("MKR_RST", 0x08, "read-write", 5, "W: [0] hold MKR in reset, [1] reset pulse, [2] bootloader double pulse. R: [0] hold [1] busy [2] DIP bypass [3] auto released [4] pin asserted"),
    ("STATUS", 0x0C, "read-only", 10, "[7:0] MKR status byte, [9:8] DIP switches"),
    ("RX_DATA", 0x10, "read-only", 9, "Read pops the RX FIFO: [7:0] data, [8] valid"),
    ("RX_LEVEL", 0x14, "read-only", 16, "Bytes in the RX FIFO (MKR to CPU)"),
    ("TX_DATA", 0x18, "write-only", 8, "Write pushes one byte into the TX FIFO (CPU to MKR)"),
    ("TX_LEVEL", 0x1C, "read-only", 32, "[15:0] committed TX FIFO level, [31:16] free bytes"),
    ("MBOX_IN", 0x20, "read-only", 32, "Mailbox written by the MKR (registers 0x14..0x17)"),
    ("MBOX_OUT", 0x24, "read-write", 32, "Mailbox to the MKR; a write sets MKR IRQ_STAT[2]"),
    ("IRQ_STAT", 0x28, "read-write", 3, "[0] RX data (level), [1] mailbox in (write 1 to clear), [2] error (level)"),
    ("IRQ_EN", 0x2C, "read-write", 3, "Interrupt enables for IRQ_STAT"),
    ("ERR", 0x30, "read-write", 4, "Write 1 to clear: [0] RX overflow [1] TX underflow [2] bad opcode [3] TX FIFO full on write"),
    ("CNT_RX", 0x34, "read-only", 32, "Bytes received into the RX FIFO"),
    ("CNT_TX", 0x38, "read-only", 32, "Bytes sent from the TX FIFO"),
    ("CNT_TRANS", 0x3C, "read-only", 32, "SPI transactions"),
    ("MKR_LED", 0x40, "read-only", 4, "LED register written by the MKR"),
    ("INFO", 0x44, "read-only", 16, "[7:0] FIFO address width, [15:8] version"),
    ("FIFO_CTRL", 0x48, "write-only", 2, "[0] RX FIFO reset, [1] TX FIFO reset"),
]

REG_T = """            <lsccip:register>
                <lsccip:name>{n}</lsccip:name>
                <lsccip:displayName>{n}</lsccip:displayName>
                <lsccip:description>{d}</lsccip:description>
                <lsccip:addressOffset>0x{o:X}</lsccip:addressOffset>
                <lsccip:size>32</lsccip:size>
                <lsccip:volatile>true</lsccip:volatile>
                <lsccip:access>{a}</lsccip:access>
                <lsccip:field>
                    <lsccip:name>{n}</lsccip:name>
                    <lsccip:displayName>{n}</lsccip:displayName>
                    <lsccip:description>{d}</lsccip:description>
                    <lsccip:bitOffset>0</lsccip:bitOffset>
                    <lsccip:bitWidth>{w}</lsccip:bitWidth>
                    <lsccip:volatile>true</lsccip:volatile>
                    <lsccip:access>{a}</lsccip:access>
                </lsccip:field>
            </lsccip:register>
"""

def main(out):
    body = "".join(REG_T.format(n=n, o=o, a=a, w=w, d=d) for n, o, a, w, d in REGS)
    xml = (
        '<lsccip:memoryMaps xmlns:lsccip="http://www.latticesemi.com/XMLSchema/Radiant/ip">\n'
        "    <lsccip:memoryMap>\n"
        "        <lsccip:name>apb_mkr_link</lsccip:name>\n"
        "        <lsccip:displayName>apb_mkr_link</lsccip:displayName>\n"
        "        <lsccip:description>MKR_Link registers (SPI target link to the Arduino MKR1000)</lsccip:description>\n"
        "        <lsccip:addressBlock>\n"
        "            <lsccip:name>LinkRegisters</lsccip:name>\n"
        "            <lsccip:displayName>LinkRegisters</lsccip:displayName>\n"
        "            <lsccip:description>Control, FIFOs, mailboxes, statistics</lsccip:description>\n"
        "            <lsccip:baseAddress>0</lsccip:baseAddress>\n"
        "            <lsccip:range>256</lsccip:range>\n"
        "            <lsccip:width>32</lsccip:width>\n"
        + body +
        "        </lsccip:addressBlock>\n"
        "    </lsccip:memoryMap>\n"
        "</lsccip:memoryMaps>\n"
    )
    with open(out, "w", encoding="ascii", newline="\n") as f:
        f.write(xml)
    print("written", out, len(REGS), "registers")

if __name__ == "__main__":
    main(sys.argv[1])
