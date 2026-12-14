English translation. The Russian [README.md](README.md) is the source of truth.

# c6x — a Zoom MS emulator (C6745 / C674x) in C

A full emulator of the Zoom MS pedal on a PC: it loads the real firmware and reproduces
the whole hardware — C674x CPU, screen, buttons, audio, flash, USB, cache and SDRAM. Its main
purpose is debugging custom firmware (CFW): boot, UI, MIDI handling, interrupts
and timers — before flashing the pedal. Speed is about 70 million DSP cycles
per second, that is roughly 1/4 of the pedal's real time (300 MHz). In practice, with the cache and the 70CDR flash delays, emulation runs about 4–7 times slower.

The package also includes the `c6xzdl` bench for testing C674x effects block by block — a separate
mode of the same emulator. The effect ABI and the ZDL format were documented by the community (see the
"Sources" section).

**How to use it, step by step: [HOWTO.en.md](HOWTO.en.md).** This file covers the design and accuracy. If something does not work, see section 13 in HOWTO.

**Other pedals** (A3, MS+, G3n, G3, G1 FOUR, G11) and the new tools (`c6xrun`, window, `pedal.py`) are in [PEDALS.en.md](PEDALS.en.md).

## Features

| What | Status |
|---|---|
| Stock MS-50G 3.10 OS | boots to the working screen; the firmware draws the screen itself over SPI |
| CFW | boots: its own ZOOM logo, then the working screen; sends register dumps over USB |
| Stock MS-70CDR 2.10 OS | boots to a working patch; buttons, knobs, audio, USB |
| Bootloader `boot.bin` | loads the OS from flash; with pins 5 and 7 held — update mode (FIRMWARE UPDATE) |
| Audio | McASP0 + EDMA3, 44.1 kHz, input is a sine or WAV, output is `out.wav` |
| Buttons and knobs | 6 keys, footswitch and 3 encoders; timed script of presses and turns |
| Flash | MX25L3233F 4 MB, assembled from updater parts, read/write/erase, `-saveflash` |
| USB | USB0 controller (MUSB + CPPI 4.1) and scripted host: enumeration, USB-MIDI, SysEx both ways |
| Cache and SDRAM | L1P/L1D/L2 model configured by the firmware, stalls on misses |
| ZDL bench | `.ZDL` or a build of an effect's C source; bit-exact comparison with the PC, DSP load |

## Build

```bash
# Run from the repository root: build.sh is at the top level.
sh build.sh          # zig in PATH or ZIG=/path/to/zig.exe
```

## Running firmware: `c6xboot`

A firmware is a folder with updater parts (`129_main_OS.bin`, `133_data_133.bin`,
`136_bootloader.bin`, `137_file_system.bin`). The parts of any updater
(stock or CFW) are extracted with `tools/extract_updater.py UPDATER.exe FOLDER`.
The first argument is usually the OS (`129_main_OS.bin`); the bootloader
(`136_bootloader.bin`) can be given instead, then it reads the OS from flash itself.

```bash
# 5 seconds of run time, screen snapshots at 1.5 and 4 s, final screen lcd.png, audio out.wav
build/c6xboot.exe ../../cfw/stock50g/129_main_OS.bin -s 5 -q -snap 1500:boot.png -snap 4000:home.png

# 220 Hz sine on the input, press the button on pin 6 at 4 s, turn knob 3 at 4.5 s
build/c6xboot.exe run/cfw/129_main_OS.bin -s 6 -sine 220 0.3 -press 4000:6 -turn 4500:26:28:3

# Identity Request over USB at second 5
build/c6xboot.exe run/cfw/129_main_OS.bin -s 6 -q -sysex 5000:F07E000601F7
```

Options: `-s SEC`, `-press MS:PIN[:DURATION[:LEVEL]]`, `-in MS:PIN:LEVEL`,
`-turn MS:PIN_A:PIN_B:STEPS`, `-snap MS:file.png` (only before `-s`), `-fb MS:file.bin` (1024-byte VRAM frame at a point in time; `-fb file.bin` — the final frame), `-lcd file.png`, `-sine HZ AMP`,
`-out file.wav`, `-gpio PAIR HEX`, `-fb file.bin` (1024-byte frame: 8 pages of 128 columns, bit 0 is the top pixel),
`-adc N` (battery), `-mhz`, `-nocache`, `-flashfast` (no flash delays), `-emif MHZ`, `-stack ADDR` (set `B15` after AIS JumpClose), `-cachejump` (cache invalidation after JumpClose, on by default; `-no-cachejump` disables it), `-staleicode [ADDR:LEN]` (model of stale instructions after a code load, on by default; `-no-staleicode` disables it), `-bootflash` (take the AIS from the assembled flash at `0x40000`), `-hwclose` (hardware-close start, on by default: requires SPIFMT0/1 writes, diagnostic LCD SPI threshold of 25 MHz, changed with `-hwlcdlimit`, synthetic native IRQ residue without `DINT`, residual peripheral state; `-no-hwclose` disables it), `-romrepaint MS` (period of the synthetic boot-logo repaint for `-hwclose`), `-hwlcdlimit MHZ` (LCD SPI threshold for `-hwclose`, default 25), legacy pre-`v1.1` calls (`-usbtrace`, `-usblog`, `-midilog`, `-cachelogall`, `-hwclose=0/1`) print help and the current version instead of an error, `-muxstrict` (honor the CS owner via PINMUX7; recommended for bare-metal runs), `-muxhalt` (fatal on an LCD write with the wrong mux; quickly catches firmware that does not restore the LCD mux after flash_read), `-usbvbus 0..3|ok|fault|sense` (VBUS level in bits 4:3 of `DEVCTL`; `3`/`ok` — VBusValid by default, `1`/`fault` — low VBUS without enumeration; `sense` — optional `CFGCHIP2.VBUSSENSE` model: with bit 16=1 the level is forced to 3, with 0 the selected one stays. The model is off by default; for the T2STAT fault specify `1` and `sense`), `-zdl FILE` (optional host-side ZDL load into the running OS: `zdl_load()` puts code/constants into SDRAM, the audio-function pointer is written into the slot table `0xC00EE930`), `-slot N` (slot 0..5, default 0), `-fxid ID` (overwrite the fxid in the ZDL header), `-setparam MS:SLOT:PARAM:VAL` (turn a ZDL knob in a full run: MS — time, SLOT 0..5, PARAM 0..9, VAL 0..100%; writes a float directly into the ctx array `0x11F03000 + 212*slot`, like the system SysEx `0x31` handler). `-patch SEC` (install time; default 3.5 s — after the OS loads a preset). The mode works as an in-place overlay: our ZDL code is placed at the address of the already loaded stock effect, the slot table and the OS descriptor stay unchanged. If the ZDL has `effectTypeImageInfo.count>0`, the emulator draws the same value boxes on the LCD at the coordinates of the first three blocks; `-nobox` disables this drawing for A/B. `-eventcost N` (optional cost of one EVENT_POST in cycles; the EVENT_POST counter is always printed), `-edmacontend` (optional: +30% to the L2/SDRAM miss stall while EDMA is active). `-winhost` (optional Windows-style enumeration model: 100 ms debounce, two port resets, SET_ADDRESS, device/config descriptors, retry and Code 43 verdict; log `winhost.txt`; does not replace the default host), `-winhost-inherit` (only with `-winhost`: the host has already enumerated the bootloader device; requires a CTRLR reset, CPPI re-init before SOFTCONN and a repeated CPPI re-arm (at least 8 channels) after bus reset; a single CTRLR/CPPI before SOFTCONN is not enough). `-winhostcppipair` (optional with `-winhost-inherit`: require TX+RX ARM pairs `0x000C0019`/`0x000C401B` before SETUP and log the bus reset → SETUP delay). `-winhostseq` (optional with `-winhost-inherit`: diagnostic log of the ORDER of CTRLR/INTCLRR/EOIR/FADDR/CSR0/PSC1/CFGCHIP2/CPPI/SOFTCONN writes in `winhost.txt`; does not change the verdict). `-winhostfail STEP` (diagnostic: forced failure at an enumeration step). `-flashfault wp,wip,rx,long,mux` (optional SPI flash faults: write protection, WIP never clears, SPIBUF never gets RX ready, a long read returns FF, a wrong CS/mux is blocked; off by default), `-bootlog` (bootmini checkpoints and the FWIMG copy map in `boot_log.txt`), `-otacheck FILE A/B` (compare a flash slot with FWIMG after the run), `-flashlog` (log of real SPI flash write/erase operations in `flash_log.txt`), `-stwtrace FILE[,ADDR:LEN]` (trace of `STW` into the output buffer: `left i` and `right i`); USB: `-usb`, `-usbwav FILE`, `-sysex MS:HEX`, `-usbphy` (log of writes and changing reads in `usbphy_log.txt`), `-readback` (final reads of `CFGCHIP2`, `PSC1 MDCTL1/MDSTAT1/PTSTAT`, `DEVCTL` in `usbphy_log.txt`, requires `-usbphy`), `-usbpinmux` (option: require `PINMUX9[7:4]=1h` / `USB0_DRVVBUS` for device attach; off by default, `-usbrefclk` (optional: require `PINMUX9[11:8]=4h` / `USB_REFCLKIN`; off by default), `-usbphypol` (optional: require `CFGCHIP2 DATPOL=1` and `PHY_PLLON=1`; off by default), `-suspend` (optional: model `POWER.SUSPENDM` (bit 1); SETUP is held while the bit is active and released by an `INTRUSB` read or a `POWER.RESUME` pulse; off by default), `-inheritenum` (optional: the host was already configured by the bootloader before JumpClose; skip `SET_ADDRESS`, `GET_DESCRIPTOR`, `SET_CONFIGURATION`, inherit address `0x3A` and ready bulk `ep3`/`ep4` of 64 bytes; off by default), `-usbpath full` (optional: a single model of the full TI path `VBUS 1h → Session → SOFTCONN → Bus Reset → EP0 SETUP → SET_ADDRESS → GET_DESCRIPTOR → SET_CONFIGURATION`; by default the level is `VBUS=1h`, as on hardware; until there is `VBusValid` the host sends no SETUP and the address stays `00`; the v1.1 default does not change)), `-powerhsmode` (option: read `POWER.HSMODE` bit 4 as a read-only status, report `POWER=50` on a 0x40 write; does not affect attach), `-csr0rxbit` (option: require the RXPKTRDY bit 0x01 together with SERV_RXPKTRDY 0x40; A/B for `0x40` versus stock `0x41/0x49`; off by default), `-sdramgarbage` (option: fill SDRAM with the pattern `A5A5A5A5` before the AIS load to catch firmware that does not zero `.bss`/`.common`; off by default, memory is zero), `-ep0prereq` (option: do not deliver SETUP until the stock prerequisites `POWER.SOFTCONN`, `INTRUSBE`, `INTRTXE`, `INTRRXE` and `CSR0.FLUSHFIFO` are met; off by default), `-ep0fifolanes` (option: require FIFO0 bytes to be written strictly through `0x01E00420/21/22/23` from the very start of each IN packet; off by default), `-reattachgap` (option: block re-enumeration if the `POWER.SOFTCONN off→on` gap exceeds 2 ms; the default does not break), `-wrapirq` (option: require writes of the `INTMSKSETR` and `INTCLRR` wrapper interrupts before attach; per SPRUFM9H the stock firmware writes them, sandbox builds do not; the default does not break),
`-midifile FILE`, `-saveflash FILE`. `-usbwav` writes the captured UAC isochronous stream to a WAV at 44.1 kHz / 16 bit / stereo. Debugging: `-t CYCLE [-tl N]` — trace of instructions and
register writes (`trace.txt`); `-p ADDRESS` — probe (A4/B4/A6/B6/B3 on entry into the
packet, `probe.txt`) and stop at this address; `-b ADDRESS` — stop; `-m` — MMIO write log; `-w LO HI` —
MMIO reads; `-ww LO HI CYCLE` — RAM writes with PC (`ww.txt`); `-textwatch STRING [LO:HI]` — catches an ASCII string appearing in RAM writes (`textwatch.txt`, off by default); `-dump ADDRESS LENGTH`.
Joining several PNGs: `tools/montage.py`.

**Important:** the `CACHE ... stall` metric accounts only for `CL/tRCD/tRP` and the CPU/EMIF ratio. `tRC/tRAS/tRFC/tWR/tRRD`, refresh, bank conflicts, row-buffer locality and mirror effects are not included. Therefore it cannot predict the hardware gain from changing SDRAM timings (DU5 5.92: 456/152-final versus 432/144-final works on hardware, but the emulator gives stall 499813794 versus 506093606, only about 1.2%).

### Diagnostic options

Several options can be given at once. Example of a full run:

```bash
build/c6xboot.exe path/to/firmware/129_main_OS.bin -s 3 -q -flashfast \
  -dma -spi -gpiolog -spilimit 1:50 -cachelog 1:2 \
  -cachepen 5:3:385:40 -prof 1:2 -call 1181A078 -mmiohist -m
```

| Option | File | What it gives |
|---|---|---|
| `-dma` | `dma_log.txt` | every EDMA transfer: cycle, channel, SRC/DST, size |
| `-spi` | `spi_log.txt` | every SPI0 word: device, PC, format, actual SCK |
| `-flashlog` | `flash_log.txt` | real SPI flash writes/erases: cycle, `fl_addr`, `fl_cmd`, `fl_writes`, write address/byte or erase range |
| `-stwtrace FILE[,ADDR:LEN]` | the given file | trace of `STW` in the output buffer: cycle, PC, `left i` / `right i`, address, source register, value and float; default window `11F04100:40` |
| `-staleicode [ADDR:LEN]` | stdout | after the first write into an executable code region, instruction fetch returns the old bytes until an L1P/L2 invalidation; on by default, `-no-staleicode` disables it |
| (stale ranges) | stdout | by default several independent regions: `C0300000:10000` plus the ZDL pools `C0198000:8000`, `C0640000:60000`, `C0700000:60000`; the stock pool `C0200000` is excluded on purpose so as not to break the boot |
| `-spilimit LCD:FLASH` | stderr | two limits in MHz separated by a colon, e.g. `1:50`; `0` disables the check. Setting `1:50` explicitly is recommended: when overclocked to 408 MHz with stock dividers SPI0 can give 68 MHz on the flash, and by default the emulator does not count this as a failure |
| `-gpiolog` | `gpio_log.txt` | all GPIO pin changes with time and PC |
| `-cachelog [T1:T2]` | `cache_log.txt` | cache stalls and EDMA hits on a cached line |
| `-cachepen P1:P2:P3:P4` | stderr | override the L1D/L2/SDRAM penalties; for 70CDR: `5:3:385:40` |
| `-prof T1:T2` | stdout | PC histogram only within a time window |
| `-audioload` | stdout | share of non-idle cycles in the L2 audio dispatcher and a breakdown by audio-function address |
| `-winhost` | `winhost.txt` | Windows-style USB port polling model: debounce, two resets, descriptors, retry, Code 43 verdict |
| `-call ADDR` | `call_log.txt` | every entry into a function: cycle, PC, return, A4/B4; does not stop the run |
| `-watch ADDR:VAL` | stdout | wait for a 32-bit word to reach the value and continue |
| `-mmiohist` | stdout | top MMIO addresses from `mmio.txt` (needs `-m`) |
| `-loadflash FILE` | stderr | load a saved 4 MB flash image |
| `-spi1fast` | — | old SPI1 model without word delay; bit-exactly repeats the old emulator's output |

`usb.txt` and `midi.txt` are always written. In `midi.txt` `->` marks a PC → pedal command, `<-` a pedal → PC reply, including SysEx. SysEx must be sent after USB is ready, e.g. `-usb -sysex 4000:F052005850F7`; at second 1 the logs will be empty. For MS-70CDR the model byte is `61`, e.g. a request for the current patch: `-usb -sysex 5000:F052006101F7 -sysex 7000:F052006150F7 -sysex 9000:F052006129F7`.

`-p ADDR` stops the run on a hit; `-call ADDR` only writes to `call_log.txt` and does not stop execution. Do not start several runs in one folder: logs are overwritten, and a `c6xboot` process left over after an interruption may hold a file.
`c6xzdl` understands `--cachepen 5:3:385:40`, `--text-base HEX` (including `11E00000` for L1P SRAM), `--probe-fx`, `--fw-stubs`, `--syms`, `--pedal-at T=N`.

### Controls

Found experimentally on stock 3.10; polarity confirmed by the bootloader code (it
decides whether to enter update mode) and by a register dump from the pedal (IN01 = `EB0600F1`
at rest).

| GPIO pin | What | Level |
|---|---|---|
| 4 / 6 | cursor buttons | 0 = pressed |
| 5 / 7 | effect-type select buttons | 0 = pressed |
| 24 / 25 / 27 | press of knob 1 (MENU) / 2 (MEMORY) / 3 (page) | 0 = pressed |
| 35 | footswitch (effect on/off, GPIO0 LED) | 0 = pressed |
| 17 + 30 / 18 + 29 / 26 + 28 | encoders of knobs 1 / 2 / 3 | quadrature, GPIO bank 1 interrupt |
| 78 | polled by the OS and the bootloader, purpose not found | |

The physical direction of the buttons on MS-70CDR was not checked: the examples specify them by pin numbers.

Bootloader update mode: 35, 24, 25, 27, 4, 6 released, 5 and 7 pressed.

The battery is measured by an external 8-bit ADC on SPI1 (chip select is GPIO 42,
value = (byte0 << 3) | (byte1 >> 5), as for the ADC081S family ADCs); default 0xF0
(external power), option `-adc N`. Level thresholds and variable addresses are in HOWTO, section 11.
The C6745 has no built-in ADC, so reading "ADC registers" in custom firmware returned garbage.

## USB (`usb.c`)

USB0 of the C6745: the TI wrapper (interrupts, `INTSRCR`/`INTMSKR`/`EOIR`), the Mentor MUSBMHDRC core in
full-speed device mode (EP0 via FIFO, `CSR0`, endpoint registers directly and
via `INDEX`) and CPPI 4.1 DMA: a queue manager (64 queues, `CTRLD` — push/pop a
descriptor, `PEND`, `QSTATA`), Tx/Rx channels 0–3 for endpoints 1–4 and 32-byte host packet
descriptors. The interrupt is DSP event 19 (INT7 on Zoom): `INTSRCR & INTMSKR`
or a non-empty completion queue 24–27.

How the Zoom firmware uses it: 4096 descriptors in free queue 28, receive into
queue 26 from free queues 1–4, transmit via queues 16–23 with return to 24,
software pools 32–35; EP0 is served in a task, completion queues directly in the ISR.

Host (`-usb`): waits for `POWER.SOFTCONN`, resets the bus after 100 ms, sends SOF every 1 ms,
reads the device, configuration and string descriptors, sets the address and configuration, then
every 50 µs sends a packet to bulk OUT and polls bulk IN. MIDI messages are converted to
USB-MIDI 1.0 packets (cable 0) and back.

Checked against recordings from a real pedal (`usb_results`, `ms 60b.pcapng`, `sysex.pcapng`):

| Check | Result |
|---|---|
| Descriptors | VID 1686, PID 01A1, bcdDevice 0100, "ZOOM Corporation" / "ZOOM MS Series", bulk OUT 03 and IN 84, 64 bytes each — as in the recording |
| Identity Request | `F0 7E 00 06 02 52 58 00 00 00 "3.10" F7` (50G), `... 61 ... "2.10"` (70CDR), `"1.10"` in update mode — as on the pedal |
| Effect Manager session (121 messages from the recording) | the same replies to all requests; only messages from knobs turned on the pedal during the recording differ |
| Patch read and write | `29` → `28` + 146 bytes; a patch written with another name reads back |
| CFW register dumps (TT 6–11) | PLL, PSC, SYSCFG, GPIO direction and outputs match the dump from the pedal |
| Re-flashing (361 commands from the updater recording) | after replay the flash with CFW matched the image from the recording byte for byte, the bootloader untouched |

## DSP frequency and overclocking

The emulator takes the frequency from the PLL setup in the firmware header (AIS, ROM function #5,
argument 0: bits 31:24 = PLLM, 23:16 = POSTDIV; frequency = 24 MHz × (PLLM+1) / (POSTDIV+1)).
Stock 3.10 gives exactly 300 MHz, which matches the PLL register dump taken from the pedal.
Option `-mhz` sets the frequency manually. Timers (24 MHz) and audio (its own crystal) do not
depend on the core clock.

`tools/set_pll.py IN OUT --pllm M --postdiv D` patches the PLL in a copy of the image (file only).
Example: PLLM=14, POSTDIV=0 → VCO 360 MHz, core 360 MHz (within the 375 MHz of the C6745
in your pedal and 300–600 MHz for the VCO).

What the emulator showed (sine on the input, with the cache model; SDRAM
is assumed to be clocked from the same PLL, so delays in core cycles do not change):

| Frequency | Result | DSP load after 3 s (old PC method) |
|---|---|---|
| 250 MHz | works (used to crash: an emulator bug with an interrupt in LDW slots, fixed) | 36.8% |
| 280 MHz | works | 32.5% |
| 300 MHz (stock) | works | 30.6% |
| 360 MHz (`set_pll.py --pllm 14 --postdiv 0`) | works, same screen and audio | 25.7% |
| 375 MHz | works | 24.3% |
| 456 MHz | works | 20.5% |

What the emulator does **not** check: electrical stability of the chip, SDRAM timings
(the SYSCLK of the SDRAM controller grows together with the core clock), SPI and UART speed from
SYSCLK2. These are checked only on hardware.

## Cache and SDRAM (`cache.c`)

The model stores only tags (data always come from the emulator's memory) and counts stalls:

| Level | Geometry | A miss costs |
|---|---|---|
| L1P | up to 32 KB, direct-mapped, 32 B line | 8 cycles from L2 |
| L1D | up to 32 KB, 2-way, LRU, 64 B line, read-allocate, write-back | 10 (L2 SRAM) / 12 (L2 cache) |
| L2 | up to 256 KB, 4-way, 128 B line, write-back | 164 cycles per line from SDRAM, 152 per dirty eviction |

Sizes are taken from the registers the firmware writes (Zoom: L2CFG=3 → 128 KB of cache,
L1PCFG=4 → 32 KB, L1DCFG=3 → 16 KB of cache and 16 KB of SRAM, MAR192 → SDRAM is cacheable).
Block and global cache operations (`L2WB`, `L2WBINV`, `L1PINV`, etc.) reset the tags
and add time for writing dirty lines. An EDMA write into L2 SRAM evicts L1D lines.

The cost of an SDRAM line is computed from the controller setup in the image (AIS, ROM function #2:
16-bit SDRAM, CL3, 4 banks, 256-word page): 72 bus cycles × (core / bus) + ~20 cycles
for the switch fabric and the L2 controller. The SDRAM bus frequency is not stored in the image; from the
refresh period (2079 cycles) it is 133–150 MHz, 150 is assumed (option `-emif`). A peripheral register
read is 20 cycles, an uncached SDRAM read is 40.

These numbers are calibrated against hardware on a test firmware at 408 MHz: the fit `-cachepen 5:3:385:40`
gives L2 and SDRAM agreement with the pedal within 1–3% (75/151/12475 cycles per 32 reads
for L1-hit/L2-hit/SDRAM). For other core and SDRAM frequencies the penalties must be recomputed.
Time in the emulator is "wall-clock": pipeline cycles plus stalls; timers, audio, USB and snapshots
run on it.

On the stock 50G the load grew from 25.8% to 30.6%, memory stalls take
about 6% of the time (misses: 7% of L1D accesses, 13% of L1P fetches, 0.7% of L2 accesses).

## Effect bench: `c6xzdl`

The main purpose of the emulator is debugging firmware (CFW) through `c6xboot`.
In addition, the package includes a bench for ready ELF/ZDL effects: it
loads an effect into the emulator and calls the audio function in blocks of 8 samples,
estimating the DSP load. The option `--text-base 11E00000` moves the effect code into L1P SRAM and automatically enables the L1PCFG=0 mode; this allows comparing the cost of fetches from SDRAM and from internal SRAM. Command details are in [HOWTO.en.md](HOWTO.en.md).

## How much to trust it

| Check | Result |
|---|---|
| Decoder versus `dis6x` (all of OS 3.10) | 99.997% of code instructions; the rest is data |
| `tests/lat.asm`: LD/MPY latencies, predicates, BNOP | matches the TI reference |
| `tests/t1.c`: integers, 64 bit, float/double, sprintf, qsort, SPLOOP | 400/400 as on the PC |
| `tests/t3.c`: SPLOOP with a small iteration count, while, nested | 2000/2000 |
| `tests/intr`: 135 intrinsics, TI compiler constant folding versus the emulator | 134/135 (in `_ldotp2` the folding itself is wrong) |
| A set of user effects built with TI versus the PC build | bit-exact for those whose PC build passes; isolated differences are caused by PC build errors or reads of firmware memory |
| Ready ZDLs from the effect set | bit-exact |
| MENU screen versus a snapshot from the pedal | matches to the pixel, except the last digit of the firmware version |
| MS-70CDR 2.10 | boots, buttons, knobs, audio and USB work; without cache — at 200–360 MHz, with cache — at SDRAM 100–300 MHz |
| USB | see the table in the USB section |

The TI reference SPRUFE8B is a Texas Instruments document and is not included in the repository.

## Interrupts (SPRUFE8B 2.8, 5, 7.13)

- Between accepting an interrupt and the first instruction of the handler 6 cycles pass (ISFP fetch),
  so pending register writes of the interrupted code (LD, MPY, DP) complete before the
  handler. Without this an interrupt in the LDW delay slots lost the loaded value
  (this is how 70CDR with cache and 50G at 250 MHz crashed).
- Inside SPLOOP an interrupt is accepted at a stage boundary: the loop drains through the epilogue,
  IRP = address of the SPLOOP packet, SPLX is set in ITSR; after `B IRP` the loop ramps up again through the
  prologue (instructions next to SPLOOP and SPMASK from memory — as NOP, SPLOOPD — as SPLOOP).
  SPLOOPW checks the exit condition during draining too. Without this 70CDR hung on the splash screen.
- TSR: GIE 0, SGIE 1, GEE 2, XEN 3, INT 9, EXC 10, SPLX 14, IB 15; SPLX, INT and IB are not
  written through MVC.

## Limitations

- **Memory delays are calibrated for a test firmware at 408 MHz** (`-cachepen 5:3:385:40`,
  L2 and SDRAM within 1–3% of hardware). For other frequencies and firmware the penalties
  must be recomputed; look at the difference between variants, not at the last percent.
- **Cache staleness before DMA** does not show up in the current workload: over 8 s and 1.4 million
  EDMA transfers the `n_dma_snoop` counter gave 0 hits on cached L1D lines.
  Data in the model are always fresh; if a CFW with EDMA into L2 SRAM appears, the counter will show
  it at once (see `-cachelog`).
- **USB** — a full-speed device and a scripted host are emulated. There is the EP0 OUT data stage with
  waiting for `SERV_RXPKTRDY`, UAC `GET_CUR`/`SET_CUR`, isochronous IN and stream capture via
  `-usbwav`. There is no full USB host mode and no full handling of all UAC class requests
  on the firmware side. Flash writes are instantaneous, so an update runs faster than
  on the pedal.
- Timer and GPIO event numbers, except the verified ones (EDMA = 8, TIMER64P1 = 40,
  GPIO bank 1 = 41, USB0 = 19), are taken by analogy.
- Levels of GPIO pins given to other peripherals are read from `-gpio`/default values,
  not from the peripheral itself. Checked on a test firmware: the firmware reads only pins 4–7, 24, 25,
  27, 35, 37, 59, 64, 78, 90 and 91; all differing bits belong to pins that
  it does not read, so this does not affect behavior.

## Known bugs

- **A direct AIS start does not reproduce the USB state after the bootloader.** For scenarios that rely on inheriting the interface, use `-bootflash` with an assembled flash or the scripted USB options.
- **DEVCTL is a read of the last written value, not always the effective VBUS.** In the full scenario the effective level is modeled separately; do not mix these values when comparing with hardware.
- **The SOFTCONN signature matters.** A 1400 ms pause looks to the host like a device removal; for the basic scenario keep the pause around 0.2 ms, then `FADDR=0` and `POWER=0x40`.
- **Periodic SysEx sending from a timer context can block the firmware.** Send replies from a context where the queue is already initialized; do not call the low-level sender again without the required state.
- **All SysEx bytes must be 7-bit.** Values >=0x80 are parsed by the host as channel messages; encode data as pairs of the low 7 bits and the high bit.
- **The exact LCD SPI limit is not measured.** Confirmed: ~1.36 MHz works, 68 MHz causes a hang; flash SPI at 68 MHz works. The `-hwlcdlimit` threshold is diagnostic, not a hardware fact.
- **Chip select must be restored after flash access.** If the CS owner is left wrong, the screen freezes; `-muxstrict` shows such cases, `-muxhalt` makes them fatal.

## FAQ

- **Why is there no SETUP in `usb.txt`?** Check whether enumeration was done before the current image started; for a scripted comparison use `-inheritenum` or the full path `-usbpath full`.
- **Why is SysEx parsed as `program_change` or `note_on`?** Check that all reply bytes are 7-bit. The high bit must be sent as a separate pair.
- **Why does a direct start not enumerate while an assembled flash does?** A direct AIS start does not inherit the USB state from the bootloader. Compare via `-bootflash` and `-loadflash`.
- **What counts as a crash?** `halted=1` or `ERROR` in the final summary. Slow boot and zeros in early snapshots are not a crash by themselves.

## Fixed binutils table errors (`opcode/`)

- Compact `SPKERNEL`: bit order of the fstg/fcyc field (SPRUFE8B, fig. H-7).
- Compact `LDNDW`/`STNDW` with `++`/`--`: the offset is scaled (C-13, C-15).
- `GMPY`: cross path allowed (`GMPY.M1X`, as in `dis6x`).
- RS (upper register set) applies to 3-bit fields and to pairs, but not to 5-bit ones.

## Files

`cache.c` — cache and SDRAM model; `usb.c` — USB0 and the host; `decode.c` — decoder (a port of
`tic6x-dis.c`); `exec.c` — instruction semantics; `cpu.c` — cycles, write pipeline, branches,
SPLOOP (with reload and interrupts), interrupts; `sys.c` — peripherals (INTC, timers,
GPIO, SPI0 LCD+flash, SPI1 ADC, EDMA3, McASP0, cache); `zdl.c` — ZDL loader; `ais.c`,
`elf.c` — image loaders; `tools/` — programs (`pcap2midi.py` — a script from a USB recording).


## Sources and libraries

The emulator was developed as an independent implementation based on open documentation
and publicly available specifications. None of the listed projects is a
dependency of the emulator — they are sources of knowledge and related work.

### Hardware documentation

- TI TMS320C674x DSP — architecture and instruction set: SPRUFE8B
  (a Texas Instruments document, not included in the repository)
- TI C674x megamodule — cache geometry and timings: SPRUG82
- MUSBMHDRC + CPPI 4.1 (USB0) — Mentor Graphics USB core and the
  CPPI 4.1 specification from Texas Instruments
- ST7565-family LCD controller (judging by the firmware's command set), 128x64 display
- MX25L3233F — 4 MB SPI flash, Macronix, chip datasheet
- EDMA3 — Enhanced Direct Memory Access 3, Texas Instruments
- McASP0 — Multichannel Audio Serial Port, Texas Instruments
- USB-MIDI 1.0 — USB Implementers Forum specification

### Source code and tools

- binutils (GNU, GPL v3, Joseph Myers / Bernd Schmidt) — `opcodes/tic6x-dis.c` and the opcode
  tables `opcode/tic6x-*.h`: the basis of the C674x decoder (`decode.c`). Strictly GPL v3 — see the license.
- The Zoom Multistomp community — documented effect ABI, descriptor
  and ZDL format, ctx and host-callback semantics; the basis for the `c6xzdl` bench.
- Early community projects — a context prototype for calling the audio function
  and the first ZDL linker: descriptor format and empirical constants.
- `zoom-fx-modding-ref` (CH_2.md) — analysis of the LineSel DSP loops.
- `ZoomPedalFun-main` (checkme.py; archived reference — the file was removed from the current HEAD of `shooking/ZoomPedalFun`) — an independent reverse engineering of the SonicStomp entry point layout.
- Zig — C compiler for the build (`zig cc`)

### Related projects (for reference, not dependencies)

- community / ZoomMultistompZDL — effects, linker, patch editor;
  the `main_os.dis` disassembly was used to cross-check disassembly
- another community emulator (berbasoft.com) — effect emulator, VST/CLAP adapters,
  offline renderer, recording and replay of an execution trace
- Leemuzhko / ZOOM_development — notes and research on Zoom pedals
- TI simulator — C674x CPU modeling only, without the pedal's peripherals

## License

GPL v3. Parts of the code (`decode.c`, `opcode/`) are a port of binutils (GPL v3,
Free Software Foundation), so the whole project is distributed under GPL v3.
See [LICENSE](LICENSE).
