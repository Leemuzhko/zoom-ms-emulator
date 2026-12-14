English: [PEDALS.en.md](PEDALS.en.md).

# Другие педали и новые инструменты

Всё ниже — результаты эмулятора, а не проверка на железе. Прошивки и дампы в репозиторий
не входят: нужен свой дамп флеша педали (`-loadflash`) или образ из апдейтера.

**Важно:** A3, G3n и G1 FOUR проверены только в эмуляторе. Железные прогоны только для семейства MS-50G / MS-60B / MS-70CDR. Тайминги SPI, SDRAM, кэша и частоты ядра для A3, G3n и G1 FOUR на педали не измерены; их нельзя считать проверенным фактом железа.

## Платы (`-board`)

| Плата | Педали | Что проверено на стоковой прошивке |
|---|---|---|
| `ms` (по умолчанию) | MS-50G / 60B / 70CDR | как раньше: рабочий патч, звук, USB |
| `a3` | A3 (тот же DSP, что MS-70CDR, плюс панель) | A3 1.00, полный дамп 4 МиБ с BOOT: главный экран, звук; ручки через внешний мультиплексор SPI1 (код = GPIO67*4 + GPIO66*2 + GPIO65), BODY — GPIO 0..3, PICKUP 38/39. MASTER 128 → 20 даёт −16.7 дБ, BODY меняет гармоники |
| `g3n` | G3n / G3Xn / B3n | G3n 2.20, дамп 8 МиБ: рабочий экран на трёх дисплеях 128 x 32 (SPI0, CS 24/25/26), звук. GPIO 30 = 0 (иначе «Can't use this adapter»), GPIO 61 = 0 (иначе «Model different») — это умолчания платы |
| `g1four` | G1 FOUR / B1X FOUR | B1X FOUR 2.00, дамп: экран патча и звук. I2C0/I2C1 без устройства с событиями EDMA, McASP1, дисплей 128 x 64 (как SH1106) на SPI0 (CS 91, D/C 92) |

`-sdram MB` задаёт размер SDRAM, `C6X_GPIOIN="PIN=V,..."` — уровни входов после умолчаний платы.
`tools/gn_flash.py` собирает образ G3n 8 МиБ из частей апдейтера (без BOOT).

Найденные при этом исправления общего кода:
- SPI: пока SPIGCR1.SPIEN = 0, запись в SPIDAT1 только меняет поля, слово не уходит; формат выбирается по DFSEL;
  слово, записанное во время сдвига предыдущего, встаёт в очередь (SPIBUF отдаёт старое первым);
  SPIPC4/SPIPC5 ставят и снимают выходы.
- EDMA CER (0x18) на чипе только для чтения: на платах `g3n` / `g1four` запись туда больше не запускает канал.
  SPI0/SPI1 с DMAREQEN выдают события 14/15 и 18/19.
- Ёмкость JEDEC флеша по её размеру; выбор флеша по GPIO 84 (PINMUX7 = 8), подъём GPIO 84 завершает команду.
- Несколько дисплеев на SPI с выбором по GPIO; `-lcd` рисует их рядом.
- Детект USB-кабеля GPIO 78 (платы `ms`, `a3`): 1 = кабель подключён, уровень следует за хостом (`-usb`, `-sysex`),
  без хоста — 0. Стоковый MS-70CDR 2.10 включает USB по фронту 0 → 1 и выключает по 1 → 0 (результат эмулятора);
  на A3 при USB читается 1. `-in MS:PIN:V` меняет уровень входа в момент MS (вставить / вынуть кабель).
- `CLOCK:` в stderr при каждой смене частоты; `C6X_FLASHCMDLOG=1` печатает команды флеша.

## Ядро

- RCPSP / RSQRSP считаются по таблице, как в симуляторе TI CCS: результат зависит только от старших 8 бит
  мантиссы (`rcptab.h`). На 69 664 входах совпадает с симуляторами C672x и C6745 бит в бит; RCPDP/RSQRDP не менялись.
- Кэш декодирования 16K → 64K пакетов; счётчики `dc_miss` / `dc_stale`.
- Опция: выборки из памяти с MAR = 0 всё равно идут через L1P (`c6x_cache.l1p_ext_always`).

## Инструменты

- `c6xrun`: стенд для ELF с моделью кэша: такты на вызов функции (`--call`), худшие вызовы, профиль по
  функциям (`--prof`), `--load` / `--dump` / `--sym`, JSON. `--mar 192=0` делает SDRAM некэшируемой, как в
  симуляторе CCS.
- `c6xboot -live`: работает до «q», кадры экрана и GPIO в stdout, клавиши / энкодеры / АЦП из stdin.
- `tools/gui.py --board ms|a3|g3n -- <аргументы c6xboot>`: окно с экраном, клавишами, энкодерами, LED.
- `tools/pedal.py`: управление по именам из `tools/boards/<board>.json` для скриптов, всё время — время педали:
  `press`, `turn`, `knob`, `switch`, `sysex`, `wait`, `snap`.
- `-in MS:PIN:V`, `-poke MS:ADDR:VAL`; `C6X_BPFROM=SECONDS` и `C6X_BPTRACE=N` для точек останова; `C6X_DUMPREG`, `C6X_CALLDUMP`.
- `b.cmd`: сборка всех инструментов через MSVC (Windows без zig).

---

# English version

English translation. The Russian [PEDALS.md](PEDALS.md) is the source of truth.

# Other pedals and new tools

Everything below is an emulator result, not a hardware check. Firmwares and dumps are not part of the
repository: you need your own flash dump of the pedal (`-loadflash`) or an image built from the updater.

**Important:** A3, G3n and G1 FOUR are checked in the emulator only. Hardware runs and timing calibrations were done only for the MS-50G / MS-60B / MS-70CDR family. SPI, SDRAM, cache and core-clock timings for A3, G3n and G1 FOUR have not been measured on the pedal and must not be treated as hardware facts.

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
  the A3 reads 1 on USB. `-in MS:PIN:V` sets an input level at time MS (plug / pull the cable).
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
- `-in MS:PIN:V`, `-poke MS:ADDR:VAL`; `C6X_BPFROM=SECONDS` and `C6X_BPTRACE=N` for breakpoints; `C6X_DUMPREG`, `C6X_CALLDUMP`.
- `b.cmd`: builds all tools with MSVC (Windows without zig).
