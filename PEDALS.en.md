English translation. The Russian [PEDALS.md](PEDALS.md) is the source of truth.

# Other pedals and new tools

Everything below is an emulator result, not a hardware check. Firmwares and dumps are not part of the
repository: you need your own flash dump of the pedal (`-loadflash`) or an image built from the updater.

## Boards (`-board`)

| Board | Pedals | What was checked with the stock firmware |
|---|---|---|
| `ms` (default) | MS-50G / 60B / 70CDR | as before: working patch, audio, USB |
| `a3` | A3 (the MS-70CDR DSP plus a panel) | A3 1.00, full 4 MiB dump from its BOOT: main screen, audio; knobs through an external SPI1 mux (code = GPIO67*4 + GPIO66*2 + GPIO65), BODY on GPIO 0..3, PICKUP 38/39. MASTER 128 → 20 gives −16.7 dB, BODY changes the harmonics |
| `g3n` | G3n / G3Xn / B3n | G3n 2.20, 8 MiB dump: working screen on three 128 x 32 displays (SPI0, CS 24/25/26), audio. GPIO 30 = 0 (else "Can't use this adapter"), GPIO 61 = 0 (else "Model different"), the board defaults |
| `g1four` | G1 FOUR / B1X FOUR | B1X FOUR 2.00, dump: patch screen and audio. I2C0/I2C1 without a device, with EDMA events, McASP1, a 128 x 64 display (SH1106-like) on SPI0 (CS 91, D/C 92) |

`-sdram MB` sets the SDRAM size, `C6X_GPIOIN="PIN=V,..."` sets input levels after the board defaults.
`tools/gn_flash.py` builds an 8 MiB G3n image from the updater parts (no BOOT).

Fixes to shared code found on the way:
- SPI: while SPIGCR1.SPIEN = 0 a write to SPIDAT1 only sets its fields, no word goes out; the format is picked by
  DFSEL; a word written while the previous one shifts is queued (SPIBUF gives the older one first);
  SPIPC4/SPIPC5 set and clear the outputs.
- EDMA CER (0x18) is read-only on the chip: on boards `g3n` / `g1four` a write there no longer starts a channel.
  SPI0/SPI1 with DMAREQEN raise events 14/15 and 18/19.
- Flash JEDEC capacity follows its size; flash select by GPIO 84 (PINMUX7 = 8), GPIO 84 going high ends the command.
- Several displays on SPI selected by GPIO; `-lcd` draws them side by side.
- USB cable detect GPIO 78 (boards `ms`, `a3`): 1 = cable connected; the level follows the host (`-usb`, `-sysex`),
  0 without a host. The stock MS-70CDR 2.10 starts USB on a 0 → 1 edge and stops it on 1 → 0 (emulator result);
  the A3 reads 1 on USB. `-gpio MS:PIN=V` sets an input level at time MS (plug / pull the cable).
- `CLOCK:` on stderr at every clock change; `C6X_FLASHCMDLOG=1` prints the flash commands.

## Core

- RCPSP / RSQRSP use a table, as the TI CCS simulator does: the result depends only on the top 8 mantissa bits
  (`rcptab.h`). On 69 664 inputs it matches the C672x and C6745 simulators bit for bit; RCPDP/RSQRDP are unchanged.
- Decode cache 16K → 64K packets; counters `dc_miss` / `dc_stale`.
- Option: fetches from MAR = 0 memory still go through L1P (`c6x_cache.l1p_ext_always`).

## Tools

- `c6xrun`: an ELF stand with the cache model: cycles per function call (`--call`), worst calls, per-function
  profile (`--prof`), `--load` / `--dump` / `--sym`, JSON. `--mar 192=0` makes SDRAM uncached, as in the CCS
  simulator.
- `c6xboot -live`: runs until "q", screen frames and GPIO on stdout, keys / encoders / ADC from stdin.
- `tools/gui.py --board ms|a3|g3n -- <c6xboot arguments>`: a window with the screen, keys, encoders, LEDs.
- `tools/pedal.py`: control by names from `tools/boards/<board>.json` for scripts, all times are pedal time:
  `press`, `turn`, `knob`, `switch`, `sysex`, `wait`, `snap`.
- `-gpio MS:PIN=V`, `-poke MS:ADDR:VAL`; `C6X_BPFROM=SECONDS` and `C6X_BPTRACE=N` for breakpoints; `C6X_DUMPREG`, `C6X_CALLDUMP`.
- `b.cmd`: builds all tools with MSVC (Windows without zig).
