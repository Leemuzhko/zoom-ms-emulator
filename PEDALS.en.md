English translation. The Russian [PEDALS.md](PEDALS.md) is the source of truth.

# Other pedals and new tools

Everything below is an emulator result, not a hardware check. Firmwares and dumps are not part of the
repository: you need your own flash dump of the pedal (`-loadflash`) or an image built from the updater.

## Boards (`-board`)

| Board | Pedals | What was checked with the stock firmware |
|---|---|---|
| `ms` (default) | MS-50G / 60B / 70CDR | as before: working patch, audio, USB |
| `a3` | A3 (the MS-70CDR DSP plus a panel) | A3 1.00, full 4 MiB dump from its BOOT: main screen, audio; knobs through an external SPI1 mux (code = GPIO67*4 + GPIO66*2 + GPIO65), BODY on GPIO 0..3, PICKUP 38/39. MASTER 128 → 20 gives −16.7 dB, BODY changes the harmonics |
| `msp` | MS-50G+ / 60B+ / 70CDR+ / 80IR+ | MS-80IR+ 1.10, 8 MiB dump from its BOOT, `-no-staleicode`: patch, chain, audio, keys, settings saved to flash. W25Q64 flash and a 160 x 128 display (ST75256-like commands) on SPI1; model straps by `C6X_MSP_MODEL` (0 50G+, 1 60B+, 3 70CDR+, 4 80IR+). 50G+/60B+/70CDR+ need a full dump of each model |
| `g3n` | G3n / G3Xn / B3n | G3n 2.20, 8 MiB dump: working screen on three 128 x 32 displays (SPI0, CS 24/25/26), audio. GPIO 30 = 0 (else "Can't use this adapter"), GPIO 61 = 0 (else "Model different"), the board defaults |
| `g3` | G3 / G3X (G3v2) / B3 | G3v2, 1 MiB dump: BOOT loads MAIN, ZOOM logo; then MAIN rewrites the panel MCU ("Sub System Writing"): the bridge's 0x81 answer is not modelled. Three 128 x 64 displays on SPI0 (CS 89/90/91, C/D 37), panel bridge on UART2 |
| `g1four` | G1 FOUR / B1X FOUR | B1X FOUR 2.00, dump: patch screen and audio. I2C0/I2C1 without a device, with EDMA events, McASP1, a 128 x 64 display (SH1106-like) on SPI0 (CS 91, D/C 92) |
| `g11` | G11, C66x DSP (AM5708 DSP1) | `DSP_C66x.out` 2.00 + 16 MiB NOR dump: boot, audio, six 128 x 32 OLEDs. Details below |

`-sdram MB` sets the SDRAM size, `C6X_GPIOIN="PIN=V,..."` sets input levels after the board defaults.
`tools/gn_flash.py` builds an 8 MiB G3n image from the updater parts (no BOOT).

Fixes to shared code found on the way:
- SPI: while SPIGCR1.SPIEN = 0 a write to SPIDAT1 only sets its fields, no word goes out; the format is picked by
  DFSEL; a word written while the previous one shifts is queued (SPIBUF gives the older one first);
  SPIPC4/SPIPC5 set and clear the outputs.
- EDMA CER (0x18) is read-only on the chip: on boards `msp` / `g3n` a write there no longer starts a channel.
  SPI0/SPI1 with DMAREQEN raise events 14/15 and 18/19.
- Flash JEDEC capacity follows its size; flash select by GPIO 84 (PINMUX7 = 8), GPIO 84 going high ends the command.
- Several displays on SPI selected by GPIO; `-lcd` draws them side by side.
- `CLOCK:` on stderr at every clock change; `C6X_FLASHCMDLOG=1` prints the flash commands.

## G11 (C66x DSP)

```
C6X_G11IN=1.14=0,2.26=0 C6X_G11HOST=1 build/c6xboot DSP_C66x.out -board g11 -loadflash flash.bin -s 8 -sine 220 0.3 -lcd g11.png
```

- The C66x instructions found in `DSP_C66x.out` run (FADDSP, FSUBSP, FADDDP, FMPYDP, DADD, DSADD, DINTSP,
  DADDSP, DMPYSP, DAND/DOR/DXOR and others; MFENCE and MARK as NOP). `c6xdis` reads ELF and on all 214 061
  instructions agrees with `dis6x -mv6600` except MFENCE/MARK.
- DSP1 memory map (L2 288 KB, DDR window 0x90000000), ELF loading, no cache model. `am57.c`: DMTimer,
  McSPI1..4, GPIO1..8, UART1..10, DSP1 EDMA3, McASP1 with AFIFO, System Mailbox 5.
- 16 MiB NOR on McSPI1 (CS GPIO7_10). The sub-MCU on UART4 is a stub: it answers the version, ID, key and
  ADC requests (`C6X_G11AD="v0,v1,v2"`, 80 % by default).
- `C6X_G11IN`: GPIO1_14 = 0 (else the pedal powers off), GPIO2_26 = 0 (no BTA-1 adapter; else the init waits
  30 s for it).
- A15 host → DSP: rpmsg/MessageQ through the vrings and Mailbox 5 (event 57). `-midi MS:HEX` sends MIDI to the DSP
  queue 0x00040080; `C6X_MBXLOG=1` prints the traffic. The SysEx device ID is 6E.
- `C6X_G11HOST=1`: the host stub itself sends `F0 52 00 6E 04 F7` at 0.5 s (end of the update check) and
  52 / 56 / 53 at 5.4 / 5.6 / 6.0 s (enter PC async, DisableAudioProcess, exit → EnableAudioProcess →
  mute released). A 220 Hz sine at 0.3 comes out at about 1190 peak from ~6.06 s. The sequence is read from the
  DSP code, not captured from the A15.
- Six 128 x 32 OLEDs (SSD1306-like commands) on McSPI2 ch0, CS = GPIO7 bits 12, 13, 22–25, D/C = bit 17;
  `-lcd` draws them side by side. A boot logo shows, then a full fill. The 5" touchscreen belongs to the A15 and is not here.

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
- `tools/gui.py --board ms|a3|g3n|msp -- <c6xboot arguments>`: a window with the screen, keys, encoders, LEDs.
- `tools/pedal.py`: control by names from `tools/boards/<board>.json` for scripts, all times are pedal time:
  `press`, `turn`, `knob`, `switch`, `sysex`, `wait`, `snap`.
- `-poke MS:ADDR:VAL`; `C6X_BPFROM=SECONDS` and `C6X_BPTRACE=N` for breakpoints; `C6X_DUMPREG`, `C6X_CALLDUMP`.
- `b.cmd`: builds all tools with MSVC (Windows without zig).
