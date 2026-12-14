English translation. The Russian [HOWTO.md](HOWTO.md) is the source of truth.

# How to use the c6x emulator

A step-by-step guide for someone seeing the emulator for the first time.
Details of the internal design and accuracy are in [README.en.md](README.en.md).

The emulator runs the firmware of Zoom MultiStomp pedals (MS-50G, MS-70CDR
and their custom builds) on a PC, plus individual ZDL effects. The pedal is
not needed and nothing is written to it: the flash is emulated in PC memory
and disappears when the program exits.

## 1. What you need

| What | Why | Where to get it |
|---|---|---|
| zig 0.11 or newer | C compiler to build the emulator | ziglang.org, unpack anywhere |
| Git Bash (Windows) or any sh | to run `build.sh` and the examples | comes with Git for Windows |
| Python 3.10+ | utilities in `tools/` | python.org |
| a Zoom firmware updater (`.exe`) or firmware parts | what we are going to run | Zoom website or your own custom build |

## 2. Build

```bash
# Run from the repository root: build.sh is at the top level.
sh build.sh
```

If zig is not in `PATH`, specify it explicitly, for example `ZIG=/path/to/zig.exe sh build.sh`.
The programs appear in `build/`:

| Program | What it does |
|---|---|
| `c6xboot` | runs the whole firmware: LCD, buttons, audio, flash |
| `c6xzdl` | runs a single ZDL effect on an audio file, measures load |
| `c6xtest` | runs a test `.out` program (checks the emulator itself) |
| `c6xdis` | disassembler, cross-check against `dis6x` |
| `aisinfo` | shows what an AIS image consists of |

## 3. Get a firmware

A firmware is a folder with four files: `129_main_OS.bin` (OS),
`133_data_133.bin`, `136_bootloader.bin`, `137_file_system.bin` (effects and
patches).

From an updater (stock or custom):

```bash
python -I tools/extract_updater.py "ZOOM MS-50G System v3.10 Updater.exe" run/ms50g
```

If the parts already exist as separate files (as for MS-70CDR in the external firmware repository),
rename them: `Main.bin` →
`129_main_OS.bin`, `FS.bin` → `137_file_system.bin`, `Preset.bin` →
`133_data_133.bin`, `boot.bin` → `136_bootloader.bin`.

## 4. First run

**For stock MS-70CDR 2.10:** the Play screen appears at about 5–6 s with `-flashfast` and about 21 s without it. The screen is blank white until then — this is normal. A ready recipe for 70CDR is just below; the `-s 6` example is for 50G 3.10.

```bash
mkdir -p run/try && cd run/try
../../build/c6xboot.exe ../ms50g/129_main_OS.bin -s 6 -q -sine 220 0.3
```

The example assumes the `run/try` working directory: from there the program is at `../../build/c6xboot.exe`. If you use a different folder, adjust the relative path.

Ready-made recipe for MS-70CDR 2.10 (firmware parts together in a folder such as `../fw70`):

```bash
../../build/c6xboot.exe ../fw70/129_main_OS.bin -s 8 -q -flashfast -snap 6000:play.png -press 7000:24 -snap 7600:menu.png
```

- `-s 6` — emulate 6 seconds of pedal operation (about 25–40 seconds on a PC; on 70CDR with cache, about 5–7 times slower);
- `-q` — no register dump at the end;
- `-sine 220 0.3` — feed a 220 Hz sine into the pedal input.

Files in the current folder:

| File | What it is |
|---|---|
| `lcd.png` | the pedal screen at the stop moment (3x larger) |
| `out.wav` | audio from the pedal output, 44.1 kHz stereo |

`-snap MS:file.png` takes a snapshot at the given millisecond; `lcd.png` is the screen at the moment the emulator stops.

The console prints a final summary. What to look at:

- `time=6.000s ... halted=0` — the firmware did not crash (`halted=1` plus an
  `ERROR` line means it did);
- `AUDIO: ... underruns=0` — audio ran without buffer underruns;
- `DSP load after 3 s` — two estimates: IDLE-cycle based (firmware-independent) and the legacy PC-sample one (see §8).

## 5. Press buttons and turn knobs

All actions are scheduled in advance, in milliseconds from power-on.

| Option | What it does | Example |
|---|---|---|
| `-press MS:PIN` | short press (120 ms) | `-press 4000:6` — button on pin 6 at second 4 |
| `-press MS:PIN:DURATION` | press of given length | `-press 4000:35:800` — hold footswitch 0.8 s |
| `-in MS:PIN:0` from moment 0 | hold a button from startup | `-in 0:5:0 -in 0:7:0` — pins 5 and 7, update mode |
| `-turn MS:A:B:STEPS` | turn a knob by STEPS clicks (minus = counter-clockwise); one click is half a quadrature cycle from the current pin state | `-turn 5000:26:28:-3` |
| `-in MS:PIN:LEVEL` | just set a GPIO pin level | `-in 3000:35:0` |
| `-snap MS:file.png` | screen snapshot at that moment | `-snap 4500:after.png` |

Pin numbers are confirmed by the bootloader code; on MS-70CDR the cursor,
effect type and knob 1 were checked:

| Control | GPIO pin |
|---|---|
| cursor buttons | 4 / 6 |
| effect-type buttons | 5 / 7 |
| knob 1 (MENU) / 2 (MEMORY) / 3 (page) press | 24 / 25 / 27 |
| knob 1 / 2 / 3 (encoder) | 17+30 / 18+29 / 26+28 |
| footswitch (effect on/off) | 35 |

Physical directions of the cursor and effect-type buttons on MS-70CDR were not
verified, so the examples use pin numbers rather than "left/right/up/down".
When outputting to the pedal, check the result against a screen snapshot.

All buttons and the footswitch are active low: idle is 1 on the pin, pressing
pulls it to 0 (this is how the bootloader reads them, and this is also what a register dump
from the pedal shows). `-press` does this automatically.

Example: wait for boot, open MENU, make a snapshot:

```bash
../../build/c6xboot.exe ../ms50g/129_main_OS.bin -s 6 -q -press 4500:24 -snap 5500:menu.png
```

For 70CDR, 4500 ms is too early. Confirm the Play screen with a snapshot first, then press:

```bash
../../build/c6xboot.exe ../fw70/129_main_OS.bin -s 10 -q -flashfast -snap 6000:play.png -press 6500:24 -snap 7500:menu.png
```

## 6. USB: MIDI, SysEx, Effect Manager, re-flashing

`-usb` connects a "computer" to the pedal. It waits until the firmware enables
USB, resets the bus, performs enumeration (like Windows), then exchanges
USB-MIDI over bulk OUT 03 and IN 84. Everything the pedal sends is printed as
`MIDI ... <-` and written to `midi.txt`; enumeration and descriptors go to
`usb.txt`.

| Option | What it does | Example |
|---|---|---|
| `-usb` | connect the host | |
| `-usbwav FILE` | capture UAC isochronous IN to WAV (44.1 kHz, 16-bit stereo; implies `-usb`) | `-usbwav uac.wav` |
| `-sysex MS:HEX` | send a message at MS (implies `-usb`) | `-sysex 4000:F07E000601F7` |
| `-gpio MS:PIN=V` | input PIN level at MS; GPIO 78 is the cable detect: 1 = connected (`-usb` sets 1, 0 without a host) | `-gpio 4000:78=1` |
| `-midifile FILE` | script: lines `MS HEX` or `w HEX` (send after pedal reply) | see below |
| `-saveflash FILE` | save the 4 MB flash after the run | `-saveflash after.bin` |

An Effect Manager session script:

```
4000 F0 7E 00 06 01 F7      # Identity Request -> F0 7E 00 06 02 52 58 00 00 00 "3.10" F7
4030 F0 52 00 58 01 F7      # -> F0 52 00 58 00 0B F7 (normal mode)
4100 F0 52 00 58 50 F7      # editor mode
4200 F0 52 00 58 33 F7      # -> B0 00 00, B0 20 00, C0 <patch>
4400 F0 52 00 58 29 F7      # -> F0 52 00 58 28 + current patch (146 bytes)
```

`w HEX` sends its command only after the pedal replies to the previous line.
The preceding command must produce a reply: `01` and `29` do, while `50`
(editor mode) does not. Give `50` an explicit time instead of `w`.

`C0 05` switches the patch, a patch from `28 ...` is written into the pedal.
In editor mode turning a knob gives `F0 52 00 58 31 ...`. Model byte: 0x58 —
MS-50G, 0x61 — MS-70CDR.

Recordings from a real pedal (USBPcap, `.pcapng`) are converted into a script:

```bash
python -I tools/pcap2midi.py "recording.pcapng" em.txt --from f052005850 --to f052005851
```

### Re-flashing without a pedal

The bootloader (`136_bootloader.bin`) starts just like the OS. Holding
pins 5 and 7 enters update mode (FIRMWARE UPDATE screen, Identity answers
"1.10"). Then an updater script writes the emulator flash, and `-saveflash`
saves the result:

```bash
python -I tools/pcap2midi.py "update.pcapng" upd.txt --from f05200580a --to f052005804 --wait
build/c6xboot.exe run/start/136_bootloader.bin -s 11 -q -nocache -in 0:5:0 -in 0:7:0 -midifile upd.txt -saveflash after.bin
```

Verified: the flash of a custom firmware after replaying a recorded update
matches the recorded image byte for byte (OS 0x40000–0xF0000 and logo
0x3FD000–0x400000), the bootloader is untouched. This lets you run your own
CFW through the real bootloader and real protocol before flashing the pedal.

## 7. Check your own CFW

1. Build the CFW updater as usual.
2. Extract the parts: `python -I tools/extract_updater.py MyCFW.exe run/mycfw`.
3. Run it and make the screen snapshots you need (`-snap`), listen to `out.wav`.
4. Compare the screen with a pedal snapshot. The `-fb frame.bin` option saves
   the last frame: 1024 bytes, 8 pages of 128 columns, bit 0 is the top pixel.

```bash
../../build/c6xboot.exe ../mycfw/129_main_OS.bin -s 6 -q -press 4500:24 -fb menu.bin
```

If the firmware crashes (`halted=1`), the `ERROR` line contains an address.
Then see §10.

## 8. Check a ZDL effect

The `c6xzdl` bench is intended for effects that have a C source: the effect is
compiled by the TI compiler, loaded into the emulator and called block by
block, 8 samples per block. Input is a 44.1 kHz WAV, output is raw float32
plus a DSP load estimate. Stock Zoom effects call OS functions and do not run
in the standalone bench — use a full firmware run through `c6xboot` for them.

Command details and knob values are in the built-in help: `c6xzdl -h`.
To find unwanted writes into the output buffer, use
`--stwtrace FILE[,ADDR:LEN]`: the log separates `left i` from `right i` and
watches the `11F04100:40` window by default. To compare code placement, use `--text-base HEX`: the default is `C0400000`,
while `11E00000` loads code into L1P SRAM and sets L1PCFG=0. In such a comparison
`out.f32` must stay bit-identical; only the cost of instruction fetches changes.

### Memory modes (`--cache`)

On the pedal an effect is not alone: other effects and the OS run between its
calls and evict its code and data from the cache. Load therefore depends on
the mode:

| Mode | What it models | When to look |
|---|---|---|
| `l1cold` (default) | L1 emptied before each block, L2 warm | a normal chain of several effects, main estimate |
| `warm` | one effect, warm cache | lower bound |
| `cold` | both L1 and L2 empty | upper bound, worst case |
| `off` | memory without delays (as before) | comparison with the PC, debugging |

Look at the difference between modes, not at absolute percentages — numbers
depend on the effect. For stock effects that need the OS, use a full firmware
run through `c6xboot`.

`max` in the first block is always large: the code is not yet loaded into any cache.

## 9. Whole-pedal load and overclocking

`c6xboot` accounts for cache and SDRAM delays by default. The `CACHE:` summary
shows misses and how many cycles the CPU stalled.

| Option | What it does |
|---|---|
| `-nocache` | memory without delays (faster, for finding logic bugs) |
| `-emif MHZ` | SDRAM frequency instead of the one computed from PLL0 / CFGCHIP3 (stock 133.3 = VCO 600 / 4.5) |
| `-flashfast` | flash program/erase without delay (by default — typical chip time) |
| `-mhz MHZ` | core frequency; without the option it is taken from the PLL setup in the firmware |

At startup the emulator prints the clocks and SDRAM timings and warns if
something is out of spec:

```
CLOCKS: VCO 600.0 MHz, core 300.0 MHz, SDRAM 133.3 MHz (VCO/4.5)
SDRAM: CL3 tRCD 22.5 tRP 22.5 tRC 67.5 tRAS 52.5 tRFC 67.5 tWR 15.0 tRRD 15.0 ns, refresh 15.59 us
```

Overclocking is done by patching AIS commands in the OS image — PLL, SDRAM
clock source and refresh together (`set_pll.py` patches only the PLL and leaves
the memory out of spec):

```bash
python -I tools/overclock.py run/cdr/129_main_OS.bin run/oc360/129_main_OS.bin --core 360
```

(copy the other three parts into `run/oc360` as well). The emulator shows whether the firmware works at the
new frequency and what the load is. It does **not** show whether the chip and
SDRAM survive on a real board — that is hardware-only.

Two estimates are printed. The main one is `IDLE cycles; firmware-independent`:
the share of cycles in which the CPU executed `IDLE` with no pending interrupts;
it is not tied to any firmware addresses. The `PC samples` line is kept for
compatibility: it uses MS-50G 3.10 idle addresses and may differ for other
firmwares. For the full picture, check `CACHE: ... stall` and the ZDL load too.

The `-audioload` option gives a separate number for audio processing itself. It
counts cycles inside the L2 ZDL dispatcher: on 70CDR the audio function is called
at `0x1181BE28` and returns to `0x1181BE26`. The summary prints the non-idle
cycle share after 3 s, the call count and a breakdown by audio function address.
Address `0x1181BEC0` is the empty-slot stub: its percentage is dispatcher
overhead, not useful effect work.

## 10. Debugging

| Option | What it does | Where it writes |
|---|---|---|
| `-t CYCLE [-tl N]` | instruction and register-write trace from CYCLE, N cycles | `trace.txt` |
| `-b ADDR` | stop when execution reaches ADDR | summary on console |
| `-p ADDR` | probe: A4, B4, A6, B6, B3 on every entry to ADDR; **stops the run** on a hit | `probe.txt` |
| `-call ADDR` | log entries into a function with return address and A4/B4, **without stopping** | `call_log.txt` |
| `-m` | all peripheral register writes with the instruction address | `mmio.txt` |
| `-w LO HI` | peripheral reads in an address range | `mmio.txt` |
| `-ww LO HI CYCLE` | all memory writes in a range from CYCLE | `ww.txt` |
| `-dump ADDR LEN` | show memory at the end | console |
| `-stack ADDR` | set `B15` right after AIS JumpClose, e.g. `C00F7000` for DU6 bootmini | console |
| `-cachejump` | L1D, L2 and L1P invalidation right after JumpClose is on by default; `-no-cachejump` disables it | console |
| `-bootflash` | parse AIS from the assembled 4 MB flash at `0x40000` instead of the argument file; closer to the BIN/136 path | console |
| `-hwclose` | hardware-close start is on by default: stop without SPIFMT0/1 writes, diagnostic 25 MHz LCD SPI threshold, synthetic native IRQ residue without `DINT`, model boot-ROM peripheral residue; `-no-hwclose` disables it. This is an emulator threshold, not a measured hardware limit | stderr |
| `-hwlcdlimit MHZ` | override the diagnostic LCD SPI threshold for `-hwclose`; default 25 MHz | stderr |
| deprecated pre-`v1.1` calls | `-usbtrace`, `-usblog`, `-midilog`, `-cachelogall`, `-hwclose=0/1`: print help, the current version `v1.1` and a replacement hint instead of an error | stderr |
| `-usbvbus 0..3\|ok\|fault\|sense` | VBUS level in bits 4:3 of `DEVCTL`: 3/`ok` — VBusValid, 1/`fault` — low level without enumeration; `sense` — optional `CFGCHIP2.VBUSSENSE` model (bit 16=1 forces level 3, bit 16=0 keeps the selected level); default 3 | stdout |
| `-usbphy` | log of USB PHY writes and changing reads of `CFGCHIP2`/`PSC1`/`DEVCTL` in `usbphy_log.txt` | stdout |
| `-readback` | final reads of `CFGCHIP2`, `PSC1 MDCTL1/MDSTAT1/PTSTAT`, `DEVCTL` in `usbphy_log.txt` (with `-usbphy`) | stdout |
| `-usbpinmux` | optional: require `PINMUX9[7:4]=1h` (`USB0_DRVVBUS`) for device attach; disabled by default | stdout |
| `-usbrefclk` | optional: require `PINMUX9[11:8]=4h` (`USB_REFCLKIN`); disabled by default | stdout |
| `-usbphypol` | optional: require `CFGCHIP2 DATPOL=1` and `PHY_PLLON=1`; disabled by default | stdout |
| `-suspend` | optional: model `POWER.SUSPENDM` (bit 1); SETUP is withheld while the bit is active; released by an `INTRUSB` read or a `POWER.RESUME` pulse; disabled by default | stdout |
| `-inheritenum` | optional: the host is already configured by the bootloader; skip EP0 requests, address `0x3A`, bulk `ep3`/`ep4` at 64 bytes; disabled by default | stdout |
| `-usbpath full` | optional TI full-path model: `VBUS 1h → Session → SOFTCONN → Bus Reset → EP0 → SET_ADDRESS → SET_CONFIGURATION`; without `VBusValid` no SETUP is sent, `FADDR=00`; disabled by default | stdout |
| `-powerhsmode` | optional: read `POWER.HSMODE` (bit 4) as a read-only status; a write of `0x40` reads back as `0x50`, attach is not affected | stdout |
| `-csr0rxbit` | optional: require `RXPKTRDY` bit 0 together with `SERV_RXPKTRDY` 0x40; A/B for `0x40` versus stock `0x41/0x49` | stdout |
| `-sdramgarbage` | optional: fill SDRAM with the `A5A5A5A5` pattern before the AIS load; catches missing `.bss`/`.common` zero-init; memory is zeroed by default | stderr |
| `-ep0prereq` | optional: withhold SETUP until `POWER.SOFTCONN`, `INTRUSBE`, `INTRTXE`, `INTRRXE` and `CSR0.FLUSHFIFO` are done; reproduces the hardware `ep0_setup_count=0` symptom | usb.txt/stdout |
| `-ep0fifolanes` | optional: require FIFO0 byte lanes `0x20/21/22/23` from the start of every IN packet; the old write of all bytes to `0x20` causes STALL | usb.txt/stdout |
| `-reattachgap` | optional: block enumeration if the `POWER.SOFTCONN off→on` gap exceeds 2 ms; hardware removes the device at 1400 ms, stock holds 0.186 ms | usb.txt/stdout |
| `-wrapirq` | optional: require writes to `INTMSKSETR` (`0x01E00030`) and `INTCLRR` (`0x01E00028`) before attach; stock passes with `-wrapirq`, sandbox builds without them are blocked | usb.txt/stdout |
| `-muxstrict` | honor CS ownership through PINMUX7: LCD requires mux 8, flash 0/1; blocked words are counted. Recommended for all bare-metal runs | stdout |
| `-muxhalt` | same as `-muxstrict`, plus fatal on an LCD write with the wrong mux; quickly catches firmware that did not restore the LCD mux after flash_read | stdout |
| `-flashfault wp,wip,rx,long,mux` | optional SPI flash faults: `wp` ignores WREN, `wip` does not clear WIP, `rx` does not prepare SPIBUF RX, `long` returns FF in a long read, `mux` blocks a flash word under a foreign CS/mux; disabled by default | stdout |
| `-romrepaint MS` | synthetic boot-logo repaint period for `-hwclose`; diagnostic parameter, not a hardware fact | stderr |
| `-bootlog` | capture bootmini checkpoints from uniform LCD frames and log FWIMG copying | `boot_log.txt` |
| `-otacheck FILE A/B` | compare the A/B slot contents with FWIMG after an OTA run | stdout |
| without `-q` | CPU registers, 20 hottest addresses, peripheral accesses, `USB CTRLR resets` counter | console |

### New diagnostic options

| Option | What it does | Where it writes |
|---|---|---|
| `-cachelog [T1:T2]` | cache stalls and EDMA hits on a cached line | `cache_log.txt` |
| `-cachepen P1:P2:P3:P4` | override L1D/L2/SDRAM penalties; for the test firmware at 408 MHz — `5:3:385:40` | stderr |
| `-dma` | every EDMA transfer: cycle, channel, SRC/DST, size | `dma_log.txt` |
| `-spi` | every SPI0 word: device, PC, format, actual SCK | `spi_log.txt` |
| `-flashlog` | real SPI flash program/erase transactions: cycle, `fl_addr`, `fl_cmd`, `fl_writes`, written address/byte or erase range; distinguishes an actual `FW_META` rewrite from stale bootmini reads | `flash_log.txt` |
| `-stwtrace FILE[,ADDR:LEN]` | each `STW` in the output-buffer window: cycle, PC, `left i` or `right i`, address, source register, value and float; default `11F04100:40` | chosen file |
| `-staleicode [ADDR:LEN]` | instruction fetch from the loaded-code region returns pre-copy bytes until an L1P/L2 invalidate; on by default, `-no-staleicode` disables it | stdout |
| `-spilimit LCD:FLASH` | two MHz limits separated by a colon, e.g. `1:50`; `0` disables the check. Recommended explicitly: at 408 MHz with stock dividers SPI0 flash can reach 68 MHz, while the emulator does not treat this as a failure by default | stderr |
| `-gpiolog` | all GPIO pin changes with time and PC | `gpio_log.txt` |
| `-prof T1:T2` | PC histogram only inside a time window | stdout |
| `-audioload` | non-idle cycle share inside the L2 audio dispatcher, split by audio function address | stdout |
| `-watch ADDR:VALUE` | wait until a 32-bit word equals VALUE, then continue | stdout |
| `-mmiohist` | top MMIO addresses from `mmio.txt` (needs `-m`) | stdout |
| `-loadflash FILE` | load a saved 4 MB flash image | stderr |
| `-spi1fast` | old SPI1 model without word delay, bit-exact with the old emulator | — |

`usb.txt` and `midi.txt` are always written; there is no separate option for them.
In `midi.txt`, `->` is a PC → pedal command and `<-` is a pedal → PC reply,
including SysEx. Send SysEx after USB is ready, e.g. `-usb -sysex 4000:F052005850F7`.
For MS-70CDR the model byte is `61`; to get a reply from the pedal use
`-usb -sysex 5000:F052006101F7 -sysex 7000:F052006150F7 -sysex 9000:F052006129F7`.
`midi.txt` then contains `-> F0 52 00 61 29 F7` and `<- F0 52 00 61 28 ... F7`
with the current patch.

Do not run several `c6xboot` instances in one working folder: `probe.txt`, `call_log.txt`, `ww.txt` and other logs are opened from the start and overwritten. If a session was interrupted, check `Get-Process c6xboot` — a leftover process keeps holding the file, and the next run may show old or empty contents. Use separate folders for parallel checks.

Cycles are the same everywhere: emulation time × core frequency, including
memory stalls. The core is 300 MHz, so 1 second is 300,000,000 cycles.

Typical crash-hunting order:

1. Run without `-q`, find the cycle and address of the crash in the summary.
2. Repeat with `-t <cycle − 500000> -tl 600000` and read the end of `trace.txt`.
3. If memory is corrupted (e.g. the stack), find who writes it: `-ww LO HI CYCLE`.
4. Compare with a firmware disassembly (an OS listing obtained from the updater or
   from the external firmware repository).

If the firmware crashes only with cache but works with `-nocache`, it is
almost certainly a race in the emulator, not in the firmware: please send the
trace.

## 11. Battery

The battery is measured by an external 8-bit ADC on SPI1 (chip select is GPIO
42). The reading is set by `-adc N` (0..255, default 240 — external power).

How stock MS-50G 3.10 converts the reading to a level (functions `0xC00DB6E0`
and `0xC00D7828`):

| ADC reading | Level |
|---|---|
| 154 and above | 5 — external power |
| 100–153 | 4 |
| 88–99 | 3 |
| 77–87 | 2 |
| 73–76 | 1 |
| 72 and below | 0 — "Low Battery!" window on the next UI action |

These are thresholds for battery type 0 (default, apparently Alkaline) when
moving down; moving up has hysteresis (77, 88, 100, 112). Type 1 (Ni-MH) has
its own thresholds: 87, 90, 95, 97. The last reading is a byte at `0xC00EFD32`,
the level is a word at `0xC00EFED4` (MS-50G 3.10 addresses): custom firmware
can read them there without touching SPI1.

## 12. What the emulator cannot do yet

- USB models a full-speed device plus a scripted host. OUT data stage with
  `SERV_RXPKTRDY`, UAC `GET_CUR`/`SET_CUR`, isochronous IN and `-usbwav` capture
  are supported. A full USB host mode and complete firmware-side handling of
  every UAC class request are not modelled. Flash writes are instant, so updates
  run faster than on the pedal (6 s versus 24).
- Cache and SDRAM delays are calibrated on hardware with the test firmware at 408 MHz
  (`-cachepen 5:3:385:40`, L2 and SDRAM within 1-3% of the pedal). For other
  frequencies and firmwares the penalties must be recalculated; compare variants
  rather than the last percent.
- Stale cache before DMA was checked with the test firmware: over 8 s and 1.4 million
  EDMA transfers the `n_dma_snoop` counter found 0 hits in cached L1D lines, so
  the effect does not occur in the current workload. Model data is always fresh;
  a CFW that performs EDMA into L2 SRAM will trigger the counter immediately.
- Flash changes (saved patches) live only until the program exits.

## 13. Troubleshooting

| Symptom | What to check |
|---|---|
| `lcd.png` and every `-snap` are blank white | Check the `LCD: cmds=... data=...` line in the summary. `cmds=0` means the firmware has not initialized the display yet: increase `-s`, add `-flashfast`, move `-snap` later. A white screen during boot is normal. |
| A `-snap` at exactly `-s` is not created | Snapshots are written only during the run. Put `-snap` strictly before the stop time; the final frame is always available as `lcd.png`. |
| You need to catch a screen transition in an unfamiliar firmware | Take a series of `-snap` every 1–3 s, then every 50–100 ms around the transition, with `-flashfast`. Check the `LCD: cmds=... data=...` line and join frames with `python -I tools/montage.py out.png 3 s1.png s2.png ...`. |
| Boot takes too long | Add `-flashfast`: without it, flash program and erase can take a large part of the run. Check the `FLASH: ... program/erase` line in the summary. |
| `sh` or `zig` is not in PATH | Run Git Bash by full path, for example `& "C:\Program Files\Git\bin\sh.exe" -c "cd '<folder>' && ZIG=/c/.../zig.exe sh build.sh"`, or run the `zig cc` commands from `build.sh` manually. |
| `-press` does not change the screen | The emulator only drives a GPIO level; the meaning of a press is defined by the firmware and the current screen. Confirm the target screen with a snapshot first, then repeat the press. For stock 70CDR the Play screen appears at about 5–6 s with `-flashfast` and about 21 s without it. |
| Every snapshot is identical | If they are blank, see above. If they are not blank but identical, check that `-press` happened after the Play screen and that the run reached the requested `-s`: `halted=0`, `time=` equals the requested time. |
| `load failed: -h` | `c6xboot` has no `-h` option. The full key list is in README, "Diagnostic options", and in HOWTO sections 5, 9 and 10. |
| `flash: missing ...` | The firmware parts must sit together and be named `129_main_OS.bin`, `133_data_133.bin`, `136_bootloader.bin`, `137_file_system.bin`. |
| An effect is silent in `c6xzdl` | For effects that need firmware initialization, use `c6xboot` with the full firmware: the OS calls `_init` itself. The standalone `c6xzdl` does not do this, so silence there does not mean the effect is broken. |
| DU5.92 with default staleicode crashes before `-patch` | The current DU5.92 image gives `halted=1` at 2.969 s, `pc=C0864EA8`, before the ZDL install time. Invalidation after the overlay is too late. Use `-no-staleicode` for this image. This is a property of the firmware model, not a `-zdl`/`-setparam` bug. |
| `halted=1`, `ERROR` | This is a crash, not an "emulator limitation". Stop and report it. Do not use `-q` for diagnosis: it removes `hot PCs`. If the line contains `indirect branch from ... to ...`, a zero/garbage function pointer was used; the branch target is shown. |
| `AUDIO: frames=0`, `DSP load after 3 s: 100.0%` early in boot | With `halted=0` and no `ERROR` this can be a normal startup stage, especially without `-flashfast`. Treat `halted=1` or `ERROR` as a crash. |
| A button press "did not stick" | `-press` holds for 120 ms by default. Give the duration explicitly: `-press 4500:24:500`. |
| Cannot find the logs | All log files are written to the current working directory where `c6xboot.exe` was started. Use `-lcdlog` to write `lcdlog.txt` for display checks. |
| `../../build/...` path not found | HOWTO examples assume the `run/try` folder. From another folder the path to `build/c6xboot.exe` differs — adjust it. |
| `DSP clock`, `CLOCKS`, `CACHE` lines are red in PowerShell | This is stderr output, not an error. The main success sign is `halted=0` in the final summary. |
| Windows sees the descriptors on hardware but our EP0 handler sees no SETUP | The native bootloader may have enumerated the device before JumpClose. Firmware must do a fresh attach: `POWER.SOFTCONN 0` → delay → `FADDR=0` → `POWER.SOFTCONN 0x40`. In `usb.txt`, `SETUP` and `configured` should appear only after that reattach. |
| A `POWER 0 → 0x40` reattach makes the device disappear from USBPcap | The off-to-on gap is far too long. Stock keeps the pull-up down for only **0.186 ms** (55,710 cycles at 300 MHz). A 1400 ms gap looks like device removal to Windows. Keep the gap near 0.2 ms, then `FADDR=0` and `POWER=0x40`. A physical cable replug after boot is a clean check. |

| USB does not enumerate on a direct AIS run | Compare with `-bootflash` and an assembled flash image: a direct start does not inherit USB state from the bootloader. Use `-usbpath full` for the scripted full path or `-inheritenum` for the inherited scenario. |
| A SysEx reply is parsed as `program_change` or `note_on` | Every byte inside SysEx must be 7-bit. Encode values >=0x80 as pairs: low 7 bits and the high bit. |
| Periodic telemetry hangs on hardware | Do not call a low-level sender from poll/timer context without an initialized queue; use the firmware's existing reply path. |
| DEVCTL shows one value but the VBUS scenario shows another | DEVCTL bits 4:3 are the last written value; the effective VBUS level is separate in the full path model. Do not mix them when comparing with hardware. |
| The screen freezes after flash operations | Check chip-select ownership: `-muxstrict` counts blocked words, `-muxhalt` makes them fatal. |

A stock firmware does spend time in idle paths between events — that is normal. A button press **after the Play screen** changes the screen; if it does not, check the timing before concluding that the UI is broken.
