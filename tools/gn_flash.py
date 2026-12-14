"""Build an 8 MiB G3n / G3Xn / B3n flash image for c6xboot -board g3n from the parts of an official updater.

    python -I tools/extract_updater.py "ZOOM G3n System v2.20 Updater.exe" PARTS
    python -I tools/gn_flash.py PARTS flash.bin [--main OTHER_MAIN.bin]

Layout: BOOT 0x0 (not in the updater: left erased, run MAIN directly),
BIN133 at 0x23000, MAIN at 0x40000 (to 0xDF000), MAININFO 0xDF000, stock data 0xE0000..0x160000 (erased),
the linked-block filesystem (BIN136) at 0x160000..0x800000."""
import sys
from pathlib import Path

parts, out = Path(sys.argv[1]), Path(sys.argv[2])
main = Path(sys.argv[sys.argv.index('--main') + 1]) if '--main' in sys.argv else parts / '129_main_OS.bin'
f = bytearray(b'\xff' * 0x800000)
def put(at, data, end):
    if at + len(data) > end:
        sys.exit('%d bytes at %#x pass %#x' % (len(data), at, end))
    f[at:at + len(data)] = data
put(0x23000, (parts / '133_data_133.bin').read_bytes(), 0x40000)
put(0x40000, main.read_bytes(), 0xDF000)
put(0x160000, (parts / '136_bootloader.bin').read_bytes(), 0x800000)
out.write_bytes(f)
print('%s: 8 MiB, MAIN %s' % (out, main.name))
