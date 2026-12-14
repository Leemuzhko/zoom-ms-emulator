English translation. The Russian [CONTRIBUTING.md](CONTRIBUTING.md) is the source of truth.

# How to contribute

## Bug reports

- Say which firmware is loaded (stock OS or custom).
- Give the run command and its options.
- Attach a part of the log (usb.txt, midi.txt, trace.txt or cache_log.txt).
- Give the firmware version and the pedal model (MS-50G / MS-60B / MS-70CDR).

## Pull requests

- Build with `sh build.sh` (zig must be in PATH).
- Check that the firmwares still load and that USB works.
- Do not commit firmwares, logs, dumps or binaries (see .gitignore).

## Build

```
zig cc -O2 -std=gnu11 -Iopcode -o build/c6xboot.exe tools/boot.c zdl.c cpu.c exec.c decode.c mem.c ais.c cache.c sys.c usb.c elf.c am57.c
zig cc -O2 -std=gnu11 -Iopcode -o build/c6xzdl.exe tools/zdlstand.c zdl.c cpu.c exec.c decode.c mem.c ais.c cache.c sys.c usb.c elf.c am57.c
```

## License

GPL v3. See [LICENSE](LICENSE). Parts of the code (`decode.c`, `opcode/`) are
a port of binutils (GPL v3, Free Software Foundation).
