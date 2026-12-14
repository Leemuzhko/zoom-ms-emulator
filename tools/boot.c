/* c6xboot: run Zoom MS firmware (main OS AIS image + flash parts from the
   same folder) in the system model.

   usage: c6xboot DIR/129_main_OS.bin [options]
     -s SEC              emulated seconds to run (default 5)
     -press MS:PIN[:DUR[:LVL]]   drive input PIN to LVL (default 0, active low) at MS for DUR ms (default 120)
     -in MS:PIN:LVL      set input PIN to LVL at MS
     -turn MS:PA:PB:N    quadrature encoder on pins PA/PB, N steps (sign = direction)
     -snap MS:FILE.png   LCD snapshot at MS
     -fb FILE            final VRAM frame (1024 B, 8 pages x 128 columns)
     -fb MS:FILE         VRAM frame at MS (several timed dumps allowed)
     -lcd FILE.png       final LCD snapshot (default lcd.png)
     -sine HZ AMP        input signal (main input: AXR5, first slot)
     -sine2 HZ AMP       second input (any other RX serializer: AXR4 = the MS-70CDR's R jack ADC)
     -out FILE.wav       captured output (default out.wav)
     -gpio BANKPAIR HEX  override input register value of a bank pair
     -t CYC [-tl N]      instruction trace from cycle CYC (trace.txt)
     -usb                attach a USB host: enumerates the pedal (usb.txt), MIDI log midi.txt
     -winhost            optional: Windows-style host enumeration sequence with retry policy (winhost.txt);
                         implies -usb; default host script unchanged
     -winhostfail STEP   diagnostic: force failure at a Windows enumeration step (see winhost.txt)
     -winhost-inherit    optional with -winhost: host already enumerated by bootloader; firmware must do a
                         visible disconnect/reinit after JumpClose or the old instance goes stale (Code 43)
     -winhostcppipair    optional with -winhost-inherit: require C0/C1 TX+RX ARM pairs before SETUP
                         (0x000C0019/0x000C401B) and log bus reset -> SETUP delay
     -winhostorder       deprecated alias of -winhostseq (kept for old scripts)
     -winhostseq         optional with -winhost-inherit: log the order of CTRLR, INTCLRR, EOIR,
                         FADDR, CSR0, PSC1, CFGCHIP2, CPPI, SOFTCONN writes at the inherit
                         boundary and after bus reset; diagnostic only, never fatal
     -usbwav FILE        capture UAC isochronous IN to WAV (implies -usb)
     -usbphy             log USB PHY writes and CFGCHIP2/PSC1 readbacks to usbphy_log.txt
     -readback           print final CFGCHIP2/PSC1/DEVCTL readbacks (use with -usbphy)
     -usbvbus N|ok|fault|sense  DEVCTL VBUS level bits 4:3; sense = honor CFGCHIP2.VBUSSENSE
     -usbpinmux           optional: require PINMUX9 USB0_DRVVBUS mux bits 7:4 = 1h
     -usbrefclk           optional: require PINMUX9[11:8] = 4h (USB_REFCLKIN)
     -usbphypol           optional: require CFGCHIP2 DATPOL=1 and PHY_PLLON=1
     -suspend             optional: model POWER.SUSPENDM; SETUP is withheld until RESUME or INTRUSB read
     -inheritenum        optional: host already configured by bootloader; skip SET_ADDRESS/GET_DESCRIPTOR/SET_CONFIGURATION
     -usbpath full       optional: TI-documented full attach path (VBUS 1h, session, reset, EP0); default off
     -powerhsmode         optional: report POWER.HSMODE bit4 as read-only status
     -csr0rxbit           optional: require RXPKTRDY bit0 with SERV_RXPKTRDY (A/B with 0x40 vs 0x41)
     -ep0prereq           optional: withhold SETUP until SOFTCONN/INTRUSBE/INTRTXE/INTRRXE/FLUSHFIFO are set
     -ep0fifolanes        optional: require EP0 FIFO byte lanes 0x20/21/22/23 in order
     -reattachgap         optional: block re-enumeration when SOFTCONN off->on gap exceeds 2 ms
     -wrapirq             optional: require INTMSKSETR + INTCLRR wrapper IRQ setup before attach
     -sdramgarbage        optional: fill SDRAM with 0xA5A5A5A5 before AIS load (catch missing .bss zero-init)
     -usbphystrict       optional TI Example 31-1 ordering checks (diagnostic only)
     -sysex MS:HEX       send a MIDI/SysEx message at MS (implies -usb), e.g. 4000:F07E000601F7
     -midifile FILE      lines "MS HEX..." to send at MS, or "w HEX..." to send after the
                         pedal answered the previous message (# comments)
     -saveflash FILE     write the 4 MB flash image at the end
     -usbout FILE        inject raw host->device bytes into bulk OUT endpoint (implies -usb)
     -nocache            no cache/SDRAM stalls (every access 1 cycle, as before)
     -cachelog           log every cache stall to cache_log.txt (cycle, PC, type, address)
     -cachepen P1:P2:P3:P4   override L1D->L2SRAM, L1D->L2cache, L2 fill, uncached stall cycles
     -flashfast          flash program / erase take no time (default: typical chip times)
     -emif MHZ           SDRAM clock instead of the one from PLL0 / CFGCHIP3 (stock 133.3)
     -adc N              battery ADC reading 0..255 (default 0xF0 = external power)
     -lcdlog             log each LCD page select (page 0 = frame start) with time, PC, B3 (lcdlog.txt)
     -led                log LED (GPIO 0) changes with time and PC (led.txt)
     -dma                log EDMA transfers to dma_log.txt
     -spi                log SPI0 words, device and SCK to spi_log.txt
     -flashlog           log SPI flash program/erase transactions to flash_log.txt
     -stwtrace FILE[,ADDR:LEN]  trace STW writes into the output buffer (default 11F04100:40)
     -spilimit LCD:FLASH warn when actual SPI0 SCK exceeds these MHz (0 = off)
     -loadflash FILE     load a saved 4 MB flash image before the run
     -gpiolog            log all GPIO pin changes to gpio_log.txt
     -prof T1:T2         PC histogram only in this time window (seconds)
     -call ADDR          log every entry into ADDR: cycle, PC, return address, A4/B4
     -audioload          measure cycles in the L2 ZDL audio dispatcher (after 3 s)
     -watch ADDR:VAL     log (and stop) when the 32-bit word at ADDR equals VAL
     -poke MS:ADDR:VAL   write a 32-bit word at pedal time MS (diagnostic stand-in for an input not modelled)
     -gpio MS:PIN=V      set input pin PIN to V at pedal time MS (cable detect, straps; edges raise GPIO events)
     -mmiohist           summarize mmio.txt by register address (use with -m)
     -regtrace FILE      log every register write: cycle, reg, old->new, PC (regtrace file)
     -brtrace FILE       log every branch: cycle, from, to, kind (imm/irp/nrp)
     -regrecord FILE     record register writes to file (like -regtrace, separate stream)
     -regreplay FILE     replay recorded register writes for debugging
     -spi1fast           SPI1 words instant (old model; default now models shift time)
     -adclog             log SPI1 SPIDAT1/0 writes and GPIO42 ADC CS edges
                         with time, PC, raw value (adc_trace.log)
     -m                  log MMIO writes (mmio.txt)    -w LO HI  log MMIO reads in range
     -ww LO HI CYC       log RAM writes in range from cycle CYC (ww.txt)
     -textwatch STR [LO:HI]  log when ASCII STR appears in RAM writes (textwatch.txt)
                          default range 11800000:C0800000; optional A/B diagnostic
     -p ADDR             probe: print A4/B4/A6/B6/B3 at packet ADDR (probe.txt)
     -b ADDR             stop at packet ADDR
     -dump ADDR LEN      hex dump at the end
     -stack ADDR         set B15 at AIS JumpClose (e.g. C00F7000 for DU6 bootmini)
     -cachejump          invalidate L1D/L2/L1P at AIS JumpClose (default)
     -no-cachejump       disable the default cache invalidation at JumpClose (A/B only)
     -zdl FILE           host-side: load a ZDL into the emulated OS and install it in a slot
     -slot N             target slot 0..5 for -zdl (default 0)
     -fxid ID            optional: patch the ZDL header fxid (catalog id) before install
     -patch MS           install the ZDL at MS seconds (default: right after AIS load)
     -setparam MS:SLOT:PARAM:VAL  set a ZDL knob at MS; SLOT 0..5, PARAM 0..9, VAL 0..100 (%)
     -staleicode [ADDR:LEN] stale instruction fetch after self-modifying code load (default C0300000:10000)
     -no-staleicode      disable the default stale-instruction model (A/B only)
     -bootflash          load AIS from the assembled flash at 0x40000 (host-side BIN/136 path)
     -eventcost N        optional: add N stall cycles per EVENT_POST call (diagnostic)
     -edmacontend        optional: add 30% L2/SDRAM miss stall while EDMA is active
     -hwclose            hardware-close start (default): require SPIFMT writes, model boot-ROM residue
     -no-hwclose         disable the default hardware-close model (A/B only)
     -muxstrict          honor PINMUX7 CS ownership (LCD needs mux 8, flash needs 0/1)
     -muxhalt            fatal stop when -muxstrict blocks an LCD write
     -flashfault MODE     optional hardware-close SPI flash faults: wp,wip,rx,long,mux
                          wp=ignore WREN, wip=WIP never clears, rx=SPIBUF RX never ready,
                          long=long reads return 0xFF, mux=bad CS writes are dropped
     -hwlcdlimit MHZ     fatal LCD SCK threshold for -hwclose (default 25, diagnostic only)
     -romrepaint MS      synthetic boot-logo repaint period for -hwclose (diagnostic only)
     -bootlog            log bootmini checkpoints and FWIMG copy writes to boot_log.txt
     -otacheck FILE A/B  compare flash slot with FWIMG after the run
     -q                  short report */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sys.h"
#include "../zdl.h"

static double g_cyc_per_ms = 300000.0;   /* set by -mhz */
#define MS(x) ((uint64_t)((x) * g_cyc_per_ms))

typedef struct { uint32_t pc; uint32_t n; } hot;

static uint32_t brks[16];
static int nbrks;
static uint64_t g_total;   /* run end in cycles; C6X_BPTRACE moves it */
static FILE *probef, *wwf;
static uint64_t ww_from;
static FILE *textwatchf;                    /* -textwatch */
static uint8_t g_twpat[64]; static int g_twpat_len;
static uint8_t g_twbuf[64]; static int g_twbuf_n;
static int g_cachepen[4] = { -1, -1, -1, -1 };  /* -cachepen overrides: 1D->2SRAM, 1D->2C, L2 fill, uncached */
static FILE *callf;                       /* -call */
static struct { uint64_t at; uint32_t addr, val; } g_pokes[16];   /* -poke */
static int g_npokes;
static struct { uint64_t at; int pin, val; } g_gpios[16];   /* -gpio */
static int g_ngpios;
static FILE *bootlogf;                    /* -bootlog */
static uint32_t g_calls[16]; static int g_ncalls;
static uint64_t g_prof_from, g_prof_to;   /* -prof window, CPU cycles */
static double g_prof_sec0, g_prof_sec1;   /* as entered, for reporting */
static uint64_t g_prof_samples;
static uint32_t g_watch_addr, g_watch_val; static int g_watch_on, g_watch_hit;
static int g_nobox;
static int g_mmiohist;
static int g_readback;
static const char *g_loadflash;
static char g_otacheck_path[512]; static int g_otacheck_slot = -1;
static int g_oc_warned;
static const char *g_stwtrace;
static const char *g_staleicode = "C0300000:10000";
static uint32_t g_eventcost; static int g_edmacontend;

/* -zdl: host-side install of one ZDL into the running OS */
static const char *g_zdl_file; static int g_zdl_slot; static int g_zdl_fxid = -1;
static double g_zdl_patch_at = -1.0;
static uint32_t g_zdl_entry, g_zdl_text_base, g_zdl_const_base, g_zdl_ctx;
static char g_zdl_name[16];
/* -setparam: host-side knob edit inside full c6xboot */
typedef struct { uint64_t at; uint32_t slot, param, bits; int done; } setparam_t;
static setparam_t g_setparams[64]; static int g_nsetparams;
static uint32_t g_zdl_slot_addr, g_zdl_par, g_zdl_onbits;
static int g_zdl_installed;


/* -audioload: cycle-accurate cost of the L2 ZDL dispatcher calls */
typedef struct { uint32_t addr; uint64_t calls, cycles; } audiorec;
static int g_audioload;
static c6x_sys *g_sys;
static uint64_t g_audio_t0 = ~0ULL, g_audio_idle0;
static uint64_t g_audio_start, g_audio_idle_start;
static uint64_t g_audio_busy, g_audio_calls;
static uint32_t g_audio_target;
static int g_audio_active;
static audiorec g_arec[64]; static int g_narec;

static void on_ww(c6x_sys *s, uint32_t addr, int size, uint32_t val)
{
    if (cpu_now(&s->cpu) < ww_from) return;
    fprintf(wwf, "%10llu pc=%08X W%d %08X = %08X\n", (unsigned long long)cpu_now(&s->cpu), s->cpu.cr[CR_PCE1], size, addr, val);
}

/* -textwatch: detect an ASCII byte pattern appearing in RAM writes.
   Only enabled by the flag; default behavior untouched.  Keeps a rolling
   window of the last 64 bytes written in the watched range and reports the
   PC/cycle/address of the write that completed the pattern. */
static void on_textwatch(c6x_sys *s, uint32_t addr, int size, uint32_t val)
{
    if (wwf && cpu_now(&s->cpu) >= ww_from)
        fprintf(wwf, "%10llu pc=%08X W%d %08X = %08X\n",
                (unsigned long long)cpu_now(&s->cpu), s->cpu.cr[CR_PCE1], size, addr, val);
    for (int b = 0; b < size && b < 4; b++) {
        uint8_t c = (uint8_t)(val >> (8 * b));
        /* shift rolling window left by one byte */
        if (g_twbuf_n >= (int)sizeof g_twbuf) {
            memmove(g_twbuf, g_twbuf + 1, sizeof g_twbuf - 1);
            g_twbuf_n = (int)sizeof g_twbuf - 1;
        }
        g_twbuf[g_twbuf_n++] = c;
        if (g_twbuf_n >= g_twpat_len && g_twpat_len > 0) {
            int ok = 1;
            for (int k = 0; k < g_twpat_len; k++)
                if (g_twbuf[g_twbuf_n - g_twpat_len + k] != g_twpat[k]) { ok = 0; break; }
            if (ok) {
                fprintf(textwatchf,
                        "%10llu pc=%08X TEXT '%s' addr=%08X byte=%02X\n",
                        (unsigned long long)cpu_now(&s->cpu), s->cpu.cr[CR_PCE1],
                        (const char *)g_twpat, (uint32_t)(addr - (g_twpat_len - 1 - b)), c);
                /* avoid flooding: drop the window after a hit */
                g_twbuf_n = 0;
            }
        }
    }
}

static void on_bp(c6x_cpu *c, uint32_t addr)
{
    int audio_addr = 0;
    if (g_audioload) {
        if (addr == 0x1181BE28u) {
            audio_addr = 1;
            if (!g_audio_active && c->cycle >= g_audio_t0) {
                g_audio_active = 1;
                g_audio_start = c->cycle;
                g_audio_idle_start = g_sys ? g_sys->idle_cycles : 0;
                g_audio_target = c->r[1][4];
            }
        } else if (addr == 0x1181BE26u) {
            audio_addr = 1;
            if (g_audio_active) {
                uint64_t d = c->cycle - g_audio_start;
                uint64_t di = g_sys ? (g_sys->idle_cycles > g_audio_idle_start ? g_sys->idle_cycles - g_audio_idle_start : 0) : 0;
                if (di > d) di = d;
                uint64_t busy = d - di;
                g_audio_busy += busy;
                g_audio_calls++;
                int k = 0;
                while (k < g_narec && g_arec[k].addr != g_audio_target) k++;
                if (k == g_narec && g_narec < 64) { g_arec[k].addr = g_audio_target; g_narec++; }
                if (k < g_narec) { g_arec[k].calls++; g_arec[k].cycles += busy; }
                g_audio_active = 0;
            }
        }
    }
    for (int i = 0; i < g_ncalls; i++)
        if (g_calls[i] == addr) {
            fprintf(callf, "%10llu call %08X pc=%08X ret=%08X A4=%08X B4=%08X\n",
                    (unsigned long long)c->cycle, addr, c->cr[CR_PCE1], c->r[1][3], c->r[0][4], c->r[1][4]);
            {   /* C6X_CALLDUMP=OFF dumps 32 bytes at B15 + OFF (hex) */
                const char *e = getenv("C6X_CALLDUMP");
                if (e && g_sys) {
                    uint32_t at = c->r[1][15] + (uint32_t)strtoul(e, NULL, 16);
                    fprintf(callf, "    [B15+%s = %08X]", e, at);
                    for (int k = 0; k < 32; k++) fprintf(callf, " %02X", mem_rd(&g_sys->mem, at + (uint32_t)k, 1));
                    fprintf(callf, "\n");
                }
            }
            return;   /* a call probe never stops the run */
        }
    for (int i = 0; i < nbrks; i++) if (brks[i] == addr) {
        /* C6X_BPFROM=seconds: a -b breakpoint stops only after that time */
        static double bp_from = -1;
        if (bp_from < 0) { const char *e = getenv("C6X_BPFROM"); bp_from = e ? atof(e) : 0; }
        if ((double)c->cycle < bp_from * g_cyc_per_ms * 1000.0) return;
        /* C6X_BPTRACE=N: instead of stopping, log register writes to
           bptrace.txt for N more cycles, then end the run */
        const char *t = getenv("C6X_BPTRACE");
        if (t && !c->regtrace) {
            c->regtracef = fopen("bptrace.txt", "w");
            if (c->regtracef) { c->regtrace = 1; g_total = c->cycle + strtoull(t, NULL, 0); }
            return;
        }
        if (t) return;
        c->bp_hit = 1; return;
    }
    if (audio_addr) return;
    fprintf(probef ? probef : stdout, "%10llu probe %08X A4=%08X B4=%08X A6=%08X B6=%08X B3=%08X A1=%08X A2=%08X\n",
            (unsigned long long)c->cycle, addr, c->r[0][4], c->r[1][4], c->r[0][6], c->r[1][6], c->r[1][3], c->r[0][1], c->r[0][2]);
}

/* -mmiohist: summarize mmio.txt (written by -m) by register address */
static void mmio_hist(void)
{
    FILE *f = fopen("mmio.txt", "r");
    if (!f) { printf("mmiohist: no mmio.txt (add -m)\n"); return; }
    struct { uint32_t addr, rd, wr; } tab[4096];
    int n = 0;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char *eq = strstr(line, " = ");
        if (!eq || eq <= line) continue;
        char *p = eq - 1;
        while (p > line && *p != ' ') p--;
        uint32_t a = (uint32_t)strtoul(p + 1, NULL, 16);
        int is_rd = strstr(line, " R ") || strstr(line, " R%");
        int idx = -1;
        for (int i = 0; i < n; i++) if (tab[i].addr == a) { idx = i; break; }
        if (idx < 0 && n < 4096) { idx = n++; tab[idx].addr = a; tab[idx].rd = tab[idx].wr = 0; }
        if (idx >= 0) { if (is_rd) tab[idx].rd++; else tab[idx].wr++; }
    }
    fclose(f);
    uint64_t total = 0;
    for (int i = 0; i < n; i++) total += tab[i].rd + (uint64_t)tab[i].wr;
    printf("mmiohist: %d distinct addresses, %llu total accesses\n", n, (unsigned long long)total);
    for (int k = 0; k < 20; k++) {
        int best = -1;
        for (int i = 0; i < n; i++)
            if (best < 0 || (tab[i].rd + tab[i].wr) > (tab[best].rd + tab[best].wr)) best = i;
        if (best < 0 || !(tab[best].rd + tab[best].wr)) break;
        printf("  %08X reads=%u writes=%u\n", tab[best].addr, tab[best].rd, tab[best].wr);
        tab[best].rd = tab[best].wr = 0;
    }
}

/* Host-side ZDL install into the running OS: load code/const with zdl_load(),
   then point the OS slot table at the audio function and mark params[0] on.
   This mirrors what the firmware's own Effect Manager does, but from the host
   so our ZDL can be tested without a custom CFW hook. */
/* Host-side ZDL install into the running OS. The reliable path is an in-place
   overlay: let the OS create its descriptor/ctx/params for the stock effect,
   then overwrite that effect's code with our ZDL relocated to the SAME base.
   The slot table and OS-side descriptor stay untouched and valid. */
/* Read the coordinate blocks of effectTypeImageInfo from the ZDL payload.
   Layout: 0x14 picture pointer, 0x18/0x1C header words, 0x20 count,
   0x24 + 16*k: kid, x, y, knob-info pointer. Only the first three blocks are
   visible on the Play/edit screens. */
static void zdl_read_value_boxes(c6x_sys *s, const uint8_t *buf, size_t len)
{
    static const uint8_t head[] = {
        0,0,0,0, 1,0,0,0, 0,0,0,0, 0x80,0,0,0, 0x40,0,0,0
    };
    s->ui_box_n = 0;
    if (g_nobox) return;
    for (size_t i = 0; i + 212 <= len; i++) {
        if (memcmp(buf + i, head, sizeof head)) continue;
        uint32_t cnt = 0;
        memcpy(&cnt, buf + i + 0x20, 4);
        for (uint32_t k = 0; k < cnt && k < 3; k++) {
            uint32_t kid = 0, x = 0, y = 0;
            memcpy(&kid, buf + i + 0x24 + 16*k, 4);
            memcpy(&x, buf + i + 0x28 + 16*k, 4);
            memcpy(&y, buf + i + 0x2C + 16*k, 4);
            if (!kid || x > 10000 || y > 10000) continue;
            int n = s->ui_box_n++;
            s->ui_box_kid[n] = (uint8_t)kid;
            s->ui_box_x[n] = (uint16_t)x;
            s->ui_box_y[n] = (uint16_t)y;
        }
        return;
    }
}

static void install_zdl(c6x_sys *s)
{
    FILE *f = fopen(g_zdl_file, "rb");
    if (!f) { fprintf(stderr, "-zdl: cannot open %s\n", g_zdl_file); return; }
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)len);
    if (!buf || fread(buf, 1, (size_t)len, f) != (size_t)len) { fclose(f); free(buf); fprintf(stderr, "-zdl: read failed\n"); return; }
    fclose(f);
    if (g_zdl_fxid >= 0 && len > 66) { buf[64] = (uint8_t)g_zdl_fxid; buf[65] = (uint8_t)((unsigned)g_zdl_fxid >> 8); }

    uint32_t slot_addr = 0xC00EE930u + 4u * (uint32_t)g_zdl_slot;
    uint32_t stock = mem_rd(&s->mem, slot_addr, 4);
    if (stock < 0xC0000000u || stock >= 0xC0800000u) {
        fprintf(stderr, "-zdl: slot %d has no loaded effect (table %08X); use -patch after the OS loads a preset\n",
                g_zdl_slot, stock);
        free(buf); return;
    }

    /* First pass at a scratch base just learns the audio-function offset. */
    zdl_info probe;
    if (zdl_load(&s->mem, buf, (uint32_t)len, 0xC0640000u, 0xC05D0000u, 0xC0011000u, &probe)) {
        fprintf(stderr, "-zdl: zdl_load probe failed\n"); free(buf); return;
    }
    const zdl_sym *fn0 = zdl_audio_func(&probe);
    if (!fn0) { fprintf(stderr, "-zdl: no audio function\n"); free(buf); return; }
    uint32_t off = zdl_map(&probe, fn0->value) - 0xC0640000u;
    uint32_t base = stock - off;              /* our function lands exactly on stock pointer */
    uint32_t cst = 0xC05D0000u;

    /* Second pass: relocate for the real base, overwriting the stock effect's
       pool image. Keep 0xC00EE930[slot] and the OS descriptor unchanged. */
    zdl_info z;
    int r = zdl_load(&s->mem, buf, (uint32_t)len, base, cst, 0xC0011000u, &z);
    if (r) { fprintf(stderr, "-zdl: zdl_load final failed %d\n", r); free(buf); return; }
    /* Our code was just written into a region the default stale-I model arms.
       Invalidate it the same way the real boot ROM does after a code copy. */
    mem_stale_clear(&s->mem);
    if (s->cpu.cache) cache_invalidate_all(s->cpu.cache);
    zdl_read_value_boxes(s, buf, (size_t)len);
    const zdl_sym *fn = zdl_audio_func(&z);
    g_zdl_entry = zdl_map(&z, fn->value);
    g_zdl_text_base = base; g_zdl_const_base = cst;
    g_zdl_slot_addr = slot_addr;
    g_zdl_installed = 1;
    /* The OS keeps the patch-effect name at 0xC009BF58 + 44*slot. The first
       word is the on/off flag, the second packs fxid/gid and the next words
       are the knob labels. Replace the fxid with our ZDL's header fxid so the
       Play view shows the new effect instead of the stock one. */
    uint32_t pe = 0xC009BF58u + 44u * (uint32_t)g_zdl_slot;
    uint32_t hdr_fxid = (uint32_t)buf[64] | ((uint32_t)buf[65] << 8);
    uint32_t w = mem_rd(&s->mem, pe + 4, 4);
    mem_wr(&s->mem, pe + 4, 4, (w & ~0xFFu) | (hdr_fxid & 0xFFu));
    /* Keep a host-side name for the report; the on-screen glyphs come from the
       ZDL's picture in the overlay, which we do not patch here. */
    const char *nm = g_zdl_file + strlen(g_zdl_file);
    while (nm > g_zdl_file && nm[-1] != '/' && nm[-1] != '\\') nm--;
    snprintf(g_zdl_name, sizeof g_zdl_name, "%-8.8s", nm);
    fprintf(stderr, "ZDLINSTALL: file %s slot %d %s @ %08X (was %08X), base %08X const %08X, "
            "name %.8s fxid=%u, relocs %d/%d bad, table unchanged\n",
            g_zdl_file, g_zdl_slot, fn->name, g_zdl_entry, stock, base, cst,
            g_zdl_name, hdr_fxid, z.nrel, z.nrel_bad);
    free(buf);
}

static struct { uint64_t at; char file[256]; } snaps[64];
static int nsnaps;
static struct { uint64_t at; char file[256]; } fbs[64];
static int nfbs;
/* g_total is declared near brks */

/* dump the 1024-byte VRAM frame (8 pages x 128 columns, bit 0 = top pixel) */
static void sys_fb_dump(c6x_sys *s, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    for (int p = 0; p < 8; p++) {
        uint8_t row[128];
        memcpy(row, s->lcd_vram[p] + 4, 128);
        for (int k = 0; k < s->ui_box_n; k++) {
            int bx = s->ui_box_x[k], by = s->ui_box_y[k];
            for (int y = by; y < by + 15 && y < 64; y++) {
                if ((y >> 3) != p) continue;
                for (int x = bx; x < bx + 20 && x < 128; x++) {
                    int edge = (x == bx || x == bx + 19 || y == by || y == by + 14);
                    uint8_t mask = (uint8_t)(1u << (y & 7));
                    if (edge) row[x] |= mask;
                    else row[x] &= (uint8_t)~mask;
                }
            }
        }
        fwrite(row, 1, 128, f);
    }
    fclose(f);
}

/* -wav: a PCM WAV (16 or 24 bit, first channel) as the main input, looped; replaces -sine */
static int load_input_wav(c6x_sys *s, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    uint8_t h[12], ck[8];
    int ch = 0, bits = 0, ok = 0;
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) { fclose(f); return -1; }
    while (fread(ck, 1, 8, f) == 8) {
        uint32_t n = ck[4] | ck[5] << 8 | ck[6] << 16 | (uint32_t)ck[7] << 24;
        if (!memcmp(ck, "fmt ", 4)) {
            uint8_t fm[16];
            if (n < 16 || fread(fm, 1, 16, f) != 16) break;
            ch = fm[2] | fm[3] << 8;
            bits = fm[14] | fm[15] << 8;
            fseek(f, (long)(n - 16 + (n & 1)), SEEK_CUR);
        } else if (!memcmp(ck, "data", 4) && ch && (bits == 16 || bits == 24)) {
            uint32_t bps = bits / 8, frames = n / (bps * ch);
            uint8_t *raw = malloc(n);
            int16_t *in = calloc((size_t)frames * 2, sizeof *in);   /* interleaved: slot 0 = main input */
            if (raw && in && fread(raw, 1, n, f) == n) {
                for (uint32_t k = 0; k < frames; k++)
                    in[2 * k] = (int16_t)(raw[(size_t)k * bps * ch + bps - 2] | raw[(size_t)k * bps * ch + bps - 1] << 8);
                s->asp.in = in;
                s->asp.nin = frames * 2;
                ok = 1;
            }
            free(raw);
            break;
        } else fseek(f, (long)(n + (n & 1)), SEEK_CUR);
    }
    fclose(f);
    return ok ? 0 : -1;
}

/* the firmware changed the core clock: later snapshots and the end keep their wall time */
static void on_clock(c6x_sys *s, uint64_t now, double r)
{
    for (int k = 0; k < nsnaps; k++)
        if (snaps[k].at > now) snaps[k].at = now + (uint64_t)((snaps[k].at - now) * r);
    if (g_total > now) g_total = now + (uint64_t)((g_total - now) * r);
    g_cyc_per_ms *= r;
    fprintf(stderr, "%.3f s: core clock %.1f -> %.1f MHz\n", sys_wall(s), s->cpu_hz / 1e6, s->cpu_hz * r / 1e6);
    if (!g_oc_warned && s->cpu_hz * r > 375e6) {
        g_oc_warned = 1;
        /* Higher core clocks are usable when the LCD/flash dividers are adjusted
           (LCD 1.00 MHz, flash 40.8 MHz at 408 MHz). Older failures at 384/408 MHz
           were caused by the original dividers, not by the core itself. */
        fprintf(stderr, "note: core %.0f MHz, SPI0/SYSCLK2 electrical limits are not modeled; "
                        "current CFW uses safe dividers\n", s->cpu_hz * r / 1e6);
    }
}

/* ---------------- -live (GUI) ----------------
   stdout: "F W H HEX" (screen, 1 bit per pixel row-major, MSB first, 1 = dark) when it changes,
           "G T HEX0 .. HEX4" (time in ms, GPIO OUT banks 0..4, IN banks after them).
   stdin:  "p PIN LEVEL" (input pin now), "h PIN MS" (hold low for MS of pedal time), "t PIN_A PIN_B STEPS"
           (encoder detents), "a VALUE" (battery / pedal ADC), "w MS" (answers "W <ms>" once MS of pedal time passed),
           "s FILE.png" (snapshot, answers "S FILE"), "x HEX" (USB-MIDI SysEx from the host), "q" (quit). */
#ifdef _WIN32
#include <windows.h>
#include <process.h>
static CRITICAL_SECTION g_live_mx;
#define LIVE_LOCK() EnterCriticalSection(&g_live_mx)
#define LIVE_UNLOCK() LeaveCriticalSection(&g_live_mx)
#else
#include <pthread.h>
static pthread_mutex_t g_live_mx = PTHREAD_MUTEX_INITIALIZER;
#define LIVE_LOCK() pthread_mutex_lock(&g_live_mx)
#define LIVE_UNLOCK() pthread_mutex_unlock(&g_live_mx)
#endif
static char g_live_q[256][160];
static volatile int g_live_head, g_live_tail, g_live_eof;
static int g_live;
static uint64_t g_live_wait;
static int g_live_waiting;

#ifdef _WIN32
static void live_reader(void *arg)
#else
static void *live_reader(void *arg)
#endif
{
    (void)arg;
    char line[160];
    while (fgets(line, sizeof line, stdin)) {
        LIVE_LOCK();
        if ((g_live_tail + 1) % 256 != g_live_head) { strcpy(g_live_q[g_live_tail], line); g_live_tail = (g_live_tail + 1) % 256; }
        LIVE_UNLOCK();
    }
    g_live_eof = 1;
#ifndef _WIN32
    return NULL;
#endif
}

static void live_start(void)
{
#ifdef _WIN32
    InitializeCriticalSection(&g_live_mx);
    _beginthread(live_reader, 0, NULL);
#else
    pthread_t t; pthread_create(&t, NULL, live_reader, NULL);
#endif
}

static int g_turn_lvl[256], g_turn_known[256];
static void schedule_turn(c6x_sys *s, uint64_t at, int pa, int pb, int steps)
{
    /* One step = one detent = half a quadrature cycle: the pedal's encoders rest at 11 or 00. From the
       pins' current levels, + moves A first then B, - moves B first; 2 ms per edge. */
    if (pa < 0 || pa > 255 || pb < 0 || pb > 255) return;
    for (int p = 0; p < 2; p++) {
        int pin = p ? pb : pa;
        if (!g_turn_known[pin]) { g_turn_lvl[pin] = (s->gpio_in[pin / 32] >> (pin % 32)) & 1; g_turn_known[pin] = 1; }
    }
    int n = steps < 0 ? -steps : steps;
    int first = steps < 0 ? pb : pa, second = steps < 0 ? pa : pb;
    for (int k = 0; k < n; k++) {
        g_turn_lvl[first] ^= 1;
        sys_schedule_input(s, at + MS(4.0 * k), first, g_turn_lvl[first]);
        g_turn_lvl[second] ^= 1;
        sys_schedule_input(s, at + MS(4.0 * k + 2.0), second, g_turn_lvl[second]);
    }
}

/* returns 1 to quit */
static int live_poll(c6x_sys *s, uint64_t *next_frame)
{
    for (;;) {
        char line[160];
        LIVE_LOCK();
        int have = g_live_head != g_live_tail;
        if (have) { strcpy(line, g_live_q[g_live_head]); g_live_head = (g_live_head + 1) % 256; }
        LIVE_UNLOCK();
        if (!have) break;
        int a, b, c; char f[150];
        uint64_t now = cpu_now(&s->cpu);
        if (sscanf(line, "p %d %d", &a, &b) == 2 && a >= 0 && a < 256) {
            static uint64_t down_at[256];             /* a release comes at least 120 ms (pedal time) after the press */
            uint64_t at = now;
            if (b && down_at[a] && down_at[a] + MS(120) > at) at = down_at[a] + MS(120);
            if (!b) down_at[a] = now;
            sys_schedule_input(s, at, a, b);
        }
        else if (sscanf(line, "t %d %d %d", &a, &b, &c) == 3) schedule_turn(s, now, a, b, c);
        else if (sscanf(line, "a %d", &a) == 1) s->adc_value = (uint32_t)a;
        else if (sscanf(line, "k %d %d", &a, &b) == 2 && a >= 0 && a < 8) s->a3_knob[a] = (uint32_t)b;   /* A3 knob by mux code, 0..255 */
        else if (sscanf(line, "h %d %d", &a, &b) == 2) {   /* hold PIN for MS of pedal time (agents: no real-time race) */
            sys_schedule_input(s, now, a, 0);
            sys_schedule_input(s, now + MS(b), a, 1);
        }
        else if (line[0] == 'x' && line[1] == ' ') {   /* USB-MIDI SysEx from the host now (needs -usb); replies print "MIDI ... <-" */
            if (!s->usb.enabled) usb_init(s);
            char *e = line + strlen(line); while (e > line && (e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
            usb_queue_sysex(s, now, line + 2, 0);
        }
        else if (sscanf(line, "w %d", &a) == 1) { g_live_wait = now + MS(a); g_live_waiting = 1; }   /* "W ms" when pedal time passed */
        else if (sscanf(line, "s %149s", f) == 1) { sys_lcd_dump_png(s, f, 3); printf("S %s\n", f); fflush(stdout); }
        else if (line[0] == 'q') return 1;
    }
    if (g_live_eof) return 1;
    if (g_live_waiting && cpu_now(&s->cpu) >= g_live_wait) {
        g_live_waiting = 0;
        printf("W %.0f\n", sys_wall(s) * 1000.0); fflush(stdout);
    }
    if (cpu_now(&s->cpu) >= *next_frame) {
        static uint8_t pix[4 * 136 * 64], last[4 * 136 * 64 / 8];
        static int lastn = -1;
        static uint32_t lastg[10];
        int w, h;
        *next_frame = cpu_now(&s->cpu) + MS(20);
        if (!sys_screen(s, pix, (int)sizeof pix, &w, &h)) {
            int nb = (w * h + 7) / 8;
            uint8_t packed[sizeof last];
            memset(packed, 0, (size_t)nb);
            for (int i = 0; i < w * h; i++) if (pix[i]) packed[i >> 3] |= (uint8_t)(0x80 >> (i & 7));
            if (nb != lastn || memcmp(packed, last, (size_t)nb)) {
                memcpy(last, packed, (size_t)nb); lastn = nb;
                printf("F %d %d ", w, h);
                for (int i = 0; i < nb; i++) printf("%02X", packed[i]);
                printf("\n");
            }
        }
        uint32_t g[10];
        for (int k = 0; k < 5; k++) { g[k] = s->gpio_out[k]; g[5 + k] = s->gpio_in[k]; }
        if (memcmp(g, lastg, sizeof g) || 1) {
            memcpy(lastg, g, sizeof g);
            printf("G %.0f", sys_wall(s) * 1000.0);
            for (int k = 0; k < 10; k++) printf(" %08X", g[k]);
            printf("\n");
        }
        fflush(stdout);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: c6xboot DIR/129_main_OS.bin [options]  (see source header; -adclog = trace ADC SPI1 polls)\n"); return 1; }
    {
        static const char *legacy[] = {
            "-usbtrace", "-usblog", "-midilog", "-cachelogall",
            "-hwclose=0", "-hwclose=1", NULL
        };
        const char *legacy_name = NULL, *replacement = NULL;
        for (int k = 1; k < argc; k++) {
            for (int j = 0; legacy[j]; j++)
                if (!strcmp(argv[k], legacy[j])) { legacy_name = argv[k]; break; }
            if (legacy_name) break;
        }
        if (legacy_name) {
            if (!strncmp(legacy_name, "-usb", 4) || !strncmp(legacy_name, "-midi", 5))
                replacement = "logs are written always; use -q for a short report";
            else if (!strncmp(legacy_name, "-cache", 6)) replacement = "-cachelog with an optional T1:T2 window";
            else replacement = "-hwclose / -no-hwclose";
            fprintf(stderr,
                    "LEGACY OPTION %s: this form worked before v1.1. Current version: v1.1.\n"
                    "The emulator now starts with hardware-close, cache invalidation and stale-code\n"
                    "model enabled by default; -no-hwclose, -no-cachejump and -no-staleicode are\n"
                    "A/B ablations only. Use: %s\n",
                    legacy_name, replacement);
            return 0;
        }
    }
    int sdram_garbage = 0;
    for (int i = 2; i < argc; i++)
        if (!strcmp(argv[i], "-sdramgarbage")) sdram_garbage = 1;
    for (int i = 1; i + 1 < argc; i++)          /* options needed before sys_create */
        if (!strcmp(argv[i], "-board")) {
            if (!sys_board_sdram_mb(argv[i + 1])) { fprintf(stderr, "unknown board %s (ms, a3, g3n, g1four)\n", argv[i + 1]); return 1; }
            g_sys_sdram_mb = (uint32_t)sys_board_sdram_mb(argv[i + 1]);
        }
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "-sdram")) g_sys_sdram_mb = (uint32_t)atoi(argv[i + 1]);
    c6x_sys *s = sys_create();
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "-board")) sys_set_board(s, argv[i + 1]);
    g_sys = s;
    uint32_t jump_stack = 0;
    int jump_cache = 1, boot_flash = 0, hwclose = !s->board[0] || !strcmp(s->board, "ms") || !strcmp(s->board, "a3");   /* -hwclose checks are MS-specific */
    double rom_repaint = 0;
    if (sdram_garbage) {
        sys_sdram_fill_garbage(s, 0xA5A5A5A5u);
        fprintf(stderr, "RAM garbage fill: pattern A5A5A5A5 in L1/L2/SHRAM/SDRAM before AIS load\n");
    }
    if (sys_load_ais(s, argv[1])) { fprintf(stderr, "load failed: %s\n", argv[1]); return 1; }
    /* DSP clock: from the image's PLL setup, -mhz overrides */
    for (int i = 2; i + 1 < argc; i++)
        if (!strcmp(argv[i], "-mhz")) s->cpu_hz = (uint32_t)(atof(argv[i + 1]) * 1e6);
        else if (!strcmp(argv[i], "-emif")) s->emif_force = atof(argv[i + 1]);
    sys_update_clocks(s);
    g_cyc_per_ms = s->cpu_hz / 1000.0;
    fprintf(stderr, "DSP clock %.1f MHz\n", s->cpu_hz / 1e6);
    sys_sdram_check(s, stderr);
    {
        char dir[512];
        snprintf(dir, sizeof dir, "%s", argv[1]);
        char *sl = strrchr(dir, '/'), *bs = strrchr(dir, '\\');
        if (bs > sl) sl = bs;
        if (sl) *sl = 0; else strcpy(dir, ".");
        if (sys_load_flash_parts(s, dir)) fprintf(stderr, "warning: flash image incomplete\n");
    }
    double secs = 5;
    uint64_t trace_from = ~0ULL, trace_len = 2000000;
    const char *lcd = "lcd.png", *wav = "out.wav";
    int quiet = 0;
    for (int i = 2; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-s") && i + 1 < argc) secs = atof(argv[++i]);
        else if (!strcmp(a, "-stack") && i + 1 < argc) jump_stack = (uint32_t)strtoull(argv[++i], NULL, 0);
        else if (!strcmp(a, "-cachejump")) jump_cache = 1;
        else if (!strcmp(a, "-no-cachejump")) jump_cache = 0;
        else if (!strcmp(a, "-staleicode")) {
            g_staleicode = "C0300000:10000";
            if (i + 1 < argc && argv[i + 1][0] != '-' && strchr(argv[i + 1], ':')) g_staleicode = argv[++i];
        }
        else if (!strcmp(a, "-no-staleicode")) g_staleicode = NULL;
        else if (!strcmp(a, "-zdl") && i + 1 < argc) g_zdl_file = argv[++i];
        else if (!strcmp(a, "-slot") && i + 1 < argc) {
            g_zdl_slot = (int)strtol(argv[++i], NULL, 0);
            if (g_zdl_slot < 0 || g_zdl_slot > 5) { fprintf(stderr, "-slot must be 0..5\n"); return 1; }
        }
        else if (!strcmp(a, "-setparam") && i + 1 < argc && g_nsetparams < 64) {
            double ms; unsigned sl, pa, va;
            if (sscanf(argv[++i], "%lf:%u:%u:%u", &ms, &sl, &pa, &va) == 4 && sl < 6 && pa <= 9) {
                float f = (float)va / 100.0f; uint32_t bits; memcpy(&bits, &f, 4);
                g_setparams[g_nsetparams].at = (uint64_t)(ms * 1000.0); /* wall ms, converted at apply time */
                g_setparams[g_nsetparams].slot = sl; g_setparams[g_nsetparams].param = pa;
                g_setparams[g_nsetparams].bits = bits; g_nsetparams++;
            } else fprintf(stderr, "-setparam: expected MS:SLOT:PARAM:VAL (0..5,0..9,0..100)\n");
        }
        else if (!strcmp(a, "-fxid") && i + 1 < argc) g_zdl_fxid = (int)strtol(argv[++i], NULL, 0);
        else if (!strcmp(a, "-patch") && i + 1 < argc) g_zdl_patch_at = atof(argv[++i]);
        else if (!strcmp(a, "-bootflash")) boot_flash = 1;
        else if (!strcmp(a, "-eventcost") && i + 1 < argc) {
            g_eventcost = (uint32_t)strtoul(argv[++i], NULL, 0);
            s->event_cost_model = 1; s->event_cost_cycles = g_eventcost;
        }
        else if (!strcmp(a, "-edmacontend")) {
            g_edmacontend = 1; s->cache.contention_model = 1;
        }
        else if (!strcmp(a, "-hwclose")) hwclose = 1;
        else if (!strcmp(a, "-no-hwclose")) hwclose = 0;
        else if (!strcmp(a, "-muxstrict")) s->muxstrict = 1;
        else if (!strcmp(a, "-flashfault") && i + 1 < argc) {
            const char *m = argv[++i];
            uint32_t mask = 0;
            for (; *m; m++) {
                if (*m == ',' || *m == '-') continue;
                else if (!strcmp(m, "wp")) { mask |= 1; m++; }
                else if (!strcmp(m, "wip")) { mask |= 2; m += 2; }
                else if (!strcmp(m, "rx")) { mask |= 4; m++; }
                else if (!strcmp(m, "long")) { mask |= 8; m += 3; }
                else if (!strcmp(m, "mux")) { mask |= 16; m += 2; }
                else { fprintf(stderr, "-flashfault: unknown mode '%s'\n", m); return 1; }
            }
            s->flash_fault = mask;
        }
        else if (!strcmp(a, "-muxhalt")) { s->muxstrict = 1; s->muxhalt = 1; }
        else if (!strcmp(a, "-hwlcdlimit") && i + 1 < argc) {
            double mhz = atof(argv[++i]);
            if (mhz > 0) s->hw_lcd_max_mhz = mhz;
            else fprintf(stderr, "-hwlcdlimit: ignored non-positive %.2f\n", mhz);
        }
        else if (!strcmp(a, "-romrepaint") && i + 1 < argc) rom_repaint = atof(argv[++i]);
        else if (!strcmp(a, "-bootlog")) bootlogf = fopen("boot_log.txt", "w");
        else if (!strcmp(a, "-otacheck") && i + 2 < argc) {
            const char *file = argv[++i], *slot = argv[++i];
            if (slot[0] && (slot[0] == 'A' || slot[0] == 'a' || slot[0] == 'B' || slot[0] == 'b')) {
                g_otacheck_slot = (slot[0] == 'B' || slot[0] == 'b');
                snprintf(g_otacheck_path, sizeof g_otacheck_path, "%s", file);
            }
        }
        else if (!strcmp(a, "-t") && i + 1 < argc) trace_from = strtoull(argv[++i], NULL, 0);
        else if (!strcmp(a, "-tl") && i + 1 < argc) trace_len = strtoull(argv[++i], NULL, 0);
        else if (!strcmp(a, "-m")) s->logf = fopen("mmio.txt", "w");
        else if (!strcmp(a, "-led")) s->ledf = fopen("led.txt", "w");
        else if (!strcmp(a, "-lcdlog")) s->lcdf = fopen("lcdlog.txt", "w");
        else if (!strcmp(a, "-adclog")) s->adcf = fopen("adc_trace.log", "w");
        else if (!strcmp(a, "-evlog")) s->evf = fopen("ev_trace.log", "w");
        else if (!strcmp(a, "-q")) quiet = 1;
        else if (!strcmp(a, "-gpio") && i + 1 < argc && g_ngpios < 16) {   /* -gpio MS:PIN=V sets an input level at pedal time MS */
            double ms; int pin, v;
            if (sscanf(argv[++i], "%lf:%d=%d", &ms, &pin, &v) == 3) { g_gpios[g_ngpios].at = (uint64_t)(ms * g_cyc_per_ms) + 1; g_gpios[g_ngpios].pin = pin; g_gpios[g_ngpios].val = v; g_ngpios++; }
        }
        else if (!strcmp(a, "-poke") && i + 1 < argc && g_npokes < 16) {   /* -poke MS:ADDR:VAL writes a word at pedal time MS */
            double ms; unsigned ad, v;
            if (sscanf(argv[++i], "%lf:%x:%x", &ms, &ad, &v) == 3) { g_pokes[g_npokes].at = (uint64_t)(ms * g_cyc_per_ms); g_pokes[g_npokes].addr = ad; g_pokes[g_npokes].val = v; g_npokes++; }
        }
        else if (!strcmp(a, "-w") && i + 2 < argc) {
            s->watch_lo = (uint32_t)strtoul(argv[++i], NULL, 16);
            s->watch_hi = (uint32_t)strtoul(argv[++i], NULL, 16);
            if (!s->logf) s->logf = fopen("mmio.txt", "w");
        } else if (!strcmp(a, "-ww") && i + 3 < argc) {
            s->mem.wwatch_lo = (uint32_t)strtoul(argv[++i], NULL, 16);
            s->mem.wwatch_hi = (uint32_t)strtoul(argv[++i], NULL, 16);
            ww_from = strtoull(argv[++i], NULL, 0);
            if (!textwatchf) s->mem.on_wwatch = on_ww;
            wwf = fopen("ww.txt", "w");
        } else if (!strcmp(a, "-textwatch") && i + 1 < argc) {
            const char *pat = argv[++i];
            g_twpat_len = (int)strlen(pat);
            if (g_twpat_len < 1 || g_twpat_len > (int)sizeof g_twpat) {
                fprintf(stderr, "-textwatch: pattern length must be 1..64\n"); return 1;
            }
            memcpy(g_twpat, pat, g_twpat_len);
            s->mem.wwatch_lo = 0x11800000u; s->mem.wwatch_hi = 0xC0800000u;
            if (i + 1 < argc && strchr(argv[i + 1], ':')) {
                unsigned lo, hi;
                if (sscanf(argv[++i], "%x:%x", &lo, &hi) == 2) {
                    s->mem.wwatch_lo = lo; s->mem.wwatch_hi = hi;
                }
            }
            s->mem.on_wwatch = on_textwatch;
            textwatchf = fopen("textwatch.txt", "w");
            if (!textwatchf) { perror("textwatch.txt"); return 1; }
        } else if (!strcmp(a, "-b") && i + 1 < argc) {
            brks[nbrks++] = s->cpu.bp[s->cpu.nbp++] = (uint32_t)strtoul(argv[++i], NULL, 16);
        } else if (!strcmp(a, "-p") && i + 1 < argc) {
            s->cpu.bp[s->cpu.nbp++] = (uint32_t)strtoul(argv[++i], NULL, 16);
            if (!probef) probef = fopen("probe.txt", "w");
        } else if (!strcmp(a, "-lcd") && i + 1 < argc) lcd = argv[++i];
        else if (!strcmp(a, "-out") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(a, "-wav") && i + 1 < argc) {
            if (load_input_wav(s, argv[++i])) { fprintf(stderr, "cannot read %s (PCM 16/24 bit)\n", argv[i]); return 1; }
        } else if (!strcmp(a, "-sine2") && i + 2 < argc) {
            s->asp.gen2_freq = atof(argv[++i]);
            s->asp.gen2_amp = atof(argv[++i]);
        } else if (!strcmp(a, "-sine") && i + 2 < argc) {
            s->asp.gen_freq = atof(argv[++i]);
            s->asp.gen_amp = atof(argv[++i]);
        } else if (!strcmp(a, "-usb")) {
            usb_init(s);
        } else if (!strcmp(a, "-winhost")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.winhost = 1;
            s->usb.wh_step = 0;
            s->usb.wh_deadline = 0;
            s->usb.winlog = fopen("winhost.txt", "w");
            if (!s->usb.winlog) { perror("winhost.txt"); return 1; }
        } else if (!strcmp(a, "-winhost-inherit")) {
            if (!s->usb.enabled) usb_init(s);
            if (!s->usb.winhost) { s->usb.winhost = 1; s->usb.winlog = fopen("winhost.txt", "w"); }
            s->usb.winhost = 1;
            s->usb.wh_inherit = 1;
        } else if (!strcmp(a, "-winhostorder") || !strcmp(a, "-winhostseq")) {
            if (!s->usb.enabled) usb_init(s);
            if (!s->usb.winhost) { s->usb.winhost = 1; s->usb.winlog = fopen("winhost.txt", "w"); }
            s->usb.wh_order_model = 1;
        } else if (!strcmp(a, "-winhostcppipair")) {
            if (!s->usb.enabled) usb_init(s);
            if (!s->usb.winhost) { s->usb.winhost = 1; s->usb.winlog = fopen("winhost.txt", "w"); }
            s->usb.wh_pair_model = 1;
        } else if (!strcmp(a, "-winhostfail") && i + 1 < argc) {
            if (!s->usb.enabled) usb_init(s);
            if (!s->usb.winhost) { s->usb.winhost = 1; s->usb.winlog = fopen("winhost.txt", "w"); }
            s->usb.wh_fail_step = (int)strtol(argv[++i], NULL, 0);
        } else if (!strcmp(a, "-usbwav") && i + 1 < argc) {
            if (!s->usb.enabled) usb_init(s);
            if (usb_iso_wav_open(s, argv[++i])) { fprintf(stderr, "cannot open %s for UAC WAV\n", argv[i]); return 1; }
        } else if (!strcmp(a, "-usbvbus") && i + 1 < argc) {
            const char *m = argv[++i];
            if (!strcmp(m, "ok")) s->usb.vbus_level = 3;
            else if (!strcmp(m, "fault")) s->usb.vbus_level = 1;
            else if (!strcmp(m, "sense")) s->usb.vbus_sense_model = 1;
            else {
                char *end = NULL;
                long lv = strtol(m, &end, 10);
                if (end == m || *end || lv < 0 || lv > 3) {
                    fprintf(stderr, "-usbvbus: use 0..3, ok, fault or sense\n");
                    return 1;
                }
                s->usb.vbus_level = (int)lv;
            }
        } else if (!strcmp(a, "-wrapirq")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.wrapirq_model = 1;
        } else if (!strcmp(a, "-reattachgap")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.reattach_gap_model = 1;
        } else if (!strcmp(a, "-ep0fifolanes")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.ep0_lanes_model = 1;
        } else if (!strcmp(a, "-ep0prereq")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.ep0_prereq = 1;
        } else if (!strcmp(a, "-sdramgarbage")) {
            /* applied before sys_load_ais(); accepted here as an option */
        } else if (!strcmp(a, "-csr0rxbit")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.csr0_rxbit_required = 1;
        } else if (!strcmp(a, "-powerhsmode")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.power_hsmode = 1;
        } else if (!strcmp(a, "-usbpinmux")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.pinmux9_required = 1;
        } else if (!strcmp(a, "-usbrefclk")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.usbrefclk_model = 1;
        } else if (!strcmp(a, "-usbphypol")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.usbphy_polarity_model = 1;
        } else if (!strcmp(a, "-suspend")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.suspend_model = 1;
        } else if (!strcmp(a, "-usbpath") && i + 1 < argc && !strcmp(argv[i + 1], "full")) {
            i++;
            if (!s->usb.enabled) usb_init(s);
            s->usb.full_path = 1;
            s->usb.vbus_level = 1;   /* SPRUFM9H VBUS 1h: above SessionEnd, below AValid */
        } else if (!strcmp(a, "-inheritenum")) {
            if (!s->usb.enabled) usb_init(s);
            s->usb.inherit_enum = 1;
            s->usb.inherit_addr = 0x3A;
            s->usb.faddr = 0x3A;
        } else if (!strcmp(a, "-usbphy")) {
            if (!s->usbphy_logf) s->usbphy_logf = fopen("usbphy_log.txt", "w");
        } else if (!strcmp(a, "-usbphystrict")) {
            s->usbphy_strict = 1;
            if (!s->usbphy_logf) s->usbphy_logf = fopen("usbphy_log.txt", "w");
        } else if (!strcmp(a, "-sysex") && i + 1 < argc) {
            double t; char *colon = strchr(argv[++i], ':');
            if (!s->usb.enabled) usb_init(s);
            if (colon && sscanf(argv[i], "%lf", &t) == 1) usb_queue_sysex(s, MS(t), colon + 1, 0);
        } else if (!strcmp(a, "-usbout") && i + 1 < argc) {
            FILE *uf = fopen(argv[++i], "rb");
            if (!s->usb.enabled) usb_init(s);
            if (!uf) { fprintf(stderr, "cannot open %s\n", argv[i]); return 1; }
            uint8_t buf[1024]; size_t got;
            while ((got = fread(buf, 1, sizeof buf, uf)) > 0) {
                c6x_usb *u = &s->usb;
                if (u->nout >= u->outcap) {
                    int cap = u->outcap ? 2 * u->outcap : 256;
                    usb_msg *n = realloc(u->out, (size_t)cap * sizeof *n);
                    if (!n) { fprintf(stderr, "usbout: oom\n"); fclose(uf); return 1; }
                    u->out = n; u->outcap = cap;
                }
                usb_msg *m = &u->out[u->nout++];
                m->len = 0; m->at = 0; m->wait = 0;
                for (size_t k = 0; k < got && m->len < (int)sizeof m->data; k++)
                    m->data[m->len++] = buf[k];
            }
            fclose(uf);
        } else if (!strcmp(a, "-midifile") && i + 1 < argc) {
            FILE *mf = fopen(argv[++i], "r");
            char line[8192];
            if (!s->usb.enabled) usb_init(s);
            if (!mf) { fprintf(stderr, "cannot open %s\n", argv[i]); return 1; }
            double tlast = 0;
            while (fgets(line, sizeof line, mf)) {
                double t; int n = 0;
                if (line[0] == '#') continue;
                if (line[0] == 'w' || line[0] == 'W') {
                    if (usb_queue_sysex(s, MS(tlast), line + 1, 1)) fprintf(stderr, "midifile: message not queued: %.40s\n", line);
                    continue;
                }
                if (sscanf(line, "%lf%n", &t, &n) != 1) continue;
                usb_queue_sysex(s, MS(t), line + n, 0);
                tlast = t;
            }
            fclose(mf);
        } else if (!strcmp(a, "-live")) {
            g_live = 1;
        } else if ((!strcmp(a, "-sdram") || !strcmp(a, "-board")) && i + 1 < argc) {
            i++;                                    /* read before sys_create */
        } else if (!strcmp(a, "-loadflash") && i + 1 < argc) {
            g_loadflash = argv[++i];
        } else if (!strcmp(a, "-flashfast")) {
            s->fl_instant = 1;
        } else if (!strcmp(a, "-spi1fast")) {
            s->spi1_timing = 0;
        } else if (!strcmp(a, "-nocache")) {
            s->cpu.cache = NULL;
        } else if (!strcmp(a, "-cachelog")) {
            if (s->cpu.cache) {
                s->cpu.cache->logf = fopen("cache_log.txt", "w");
                /* optional -cachelog 1.0:2.0 = log only this wall-time window (seconds) */
                if (i + 1 < argc && strchr(argv[i + 1], ':')) {
                    double t0 = 0, t1 = 0;
                    if (sscanf(argv[++i], "%lf:%lf", &t0, &t1) == 2) {
                        s->cpu.cache->log_from = (uint64_t)(t0 * g_cyc_per_ms * 1000.0);
                        s->cpu.cache->log_to = (uint64_t)(t1 * g_cyc_per_ms * 1000.0);
                    }
                }
            }
        } else if (!strcmp(a, "-gpiolog")) {
            s->gpiolf = fopen("gpio_log.txt", "w");
        } else if (!strcmp(a, "-dma")) {
            s->dmalf = fopen("dma_log.txt", "w");
        } else if (!strcmp(a, "-spi")) {
            s->spilf = fopen("spi_log.txt", "w");
        } else if (!strcmp(a, "-flashlog")) {
            s->flashlogf = fopen("flash_log.txt", "w");
        } else if (!strcmp(a, "-stwtrace") && i + 1 < argc) {
            g_stwtrace = argv[++i];
        } else if (!strcmp(a, "-spilimit") && i + 1 < argc) {
            double lcd = 0, flash = 0;
            if (sscanf(argv[++i], "%lf:%lf", &lcd, &flash) == 2) {
                s->spi_lcd_max = lcd; s->spi_flash_max = flash;
            }
        } else if (!strcmp(a, "-call") && i + 1 < argc && g_ncalls < 16) {
            g_calls[g_ncalls++] = (uint32_t)strtoul(argv[++i], NULL, 16);
            if (!callf) callf = fopen("call_log.txt", "w");
        } else if (!strcmp(a, "-audioload")) {
            g_audioload = 1;
            if (s->cpu.nbp + 2 <= 16) {
                s->cpu.bp[s->cpu.nbp++] = 0x1181BE28u;
                s->cpu.bp[s->cpu.nbp++] = 0x1181BE26u;
            } else fprintf(stderr, "-audioload: no free breakpoint slots\n");
        } else if (!strcmp(a, "-prof") && i + 1 < argc) {
            double t0 = 0, t1 = 0;
            if (sscanf(argv[++i], "%lf:%lf", &t0, &t1) == 2) {
                g_prof_from = (uint64_t)(t0 * g_cyc_per_ms * 1000.0);
                g_prof_to = (uint64_t)(t1 * g_cyc_per_ms * 1000.0);
                g_prof_sec0 = t0; g_prof_sec1 = t1;
            }
        } else if (!strcmp(a, "-nobox")) {
            g_nobox = 1;
        } else if (!strcmp(a, "-watch") && i + 1 < argc) {
            if (sscanf(argv[++i], "%x:%x", &g_watch_addr, &g_watch_val) == 2) g_watch_on = 1;
        } else if (!strcmp(a, "-mmiohist")) {
           g_mmiohist = 1;
        } else if (!strcmp(a, "-readback")) {
           g_readback = 1;
        } else if (!strcmp(a, "-regtrace") && i + 1 < argc) {
            s->cpu.regtrace = 1;
            s->cpu.regtracef = fopen(argv[++i], "w");
            if (!s->cpu.regtracef) { fprintf(stderr, "cannot open %s\n", argv[i]); return 1; }
        } else if (!strcmp(a, "-brtrace") && i + 1 < argc) {
            s->cpu.brtrace = 1;
            s->cpu.brtracef = fopen(argv[++i], "w");
            if (!s->cpu.brtracef) { fprintf(stderr, "cannot open %s\n", argv[i]); return 1; }
        } else if (!strcmp(a, "-regrecord") && i + 1 < argc) {
            s->cpu.regrecord = 1;
            s->cpu.regrecordf = fopen(argv[++i], "w");
            if (!s->cpu.regrecordf) { fprintf(stderr, "cannot open %s\n", argv[i]); return 1; }
        } else if (!strcmp(a, "-regreplay") && i + 1 < argc) {
            s->cpu.regreplay = 1;
            s->cpu.regreplayf = fopen(argv[++i], "r");
            if (!s->cpu.regreplayf) { fprintf(stderr, "cannot open %s\n", argv[i]); return 1; }
        } else if (!strcmp(a, "-cachepen") && i + 1 < argc) {
            char spec[128]; snprintf(spec, sizeof spec, "%s", argv[++i]);
            int n = sscanf(spec, "%d:%d:%d:%d", &g_cachepen[0], &g_cachepen[1], &g_cachepen[2], &g_cachepen[3]);
            if (n != 4) { fprintf(stderr, "-cachepen needs P1:P2:P3:P4\n"); return 1; }
        } else if (!strcmp(a, "-emif") && i + 1 < argc) {
            i++;                                    /* read above, before the run */
        } else if (!strcmp(a, "-adc") && i + 1 < argc) {
            s->adc_value = (uint32_t)strtoul(argv[++i], NULL, 0);
        } else if (!strcmp(a, "-gpio") && i + 2 < argc) {
            int k = atoi(argv[++i]);
            s->gpio_in[k] = (uint32_t)strtoul(argv[++i], NULL, 16);
        } else if (!strcmp(a, "-in") && i + 1 < argc) {
            double t; int pin, lvl;
            if (sscanf(argv[++i], "%lf:%d:%d", &t, &pin, &lvl) == 3) sys_schedule_input(s, MS(t), pin, lvl);
        } else if (!strcmp(a, "-press") && i + 1 < argc) {
            double t, dur = 120; int pin, lvl = 0;   /* keys and footswitch are active low */
            int n = sscanf(argv[++i], "%lf:%d:%lf:%d", &t, &pin, &dur, &lvl);
            if (n >= 2) { sys_schedule_input(s, MS(t), pin, lvl); sys_schedule_input(s, MS(t + dur), pin, !lvl); }
        } else if (!strcmp(a, "-turn") && i + 1 < argc) {
            double t; int pa, pb, steps;
            if (sscanf(argv[++i], "%lf:%d:%d:%d", &t, &pa, &pb, &steps) == 4) {
                /* One step = one detent = half a quadrature cycle: the pedal's encoders rest
                   at 11 or 00 (pin dump at rest). From the pins' current levels, + moves A
                   first then B, - moves B first; 2 ms per edge. Levels are tracked across
                   -turn options, so consecutive turns continue where the last one ended. */
                static int lvl[256], known[256];
                if (pa < 0 || pa > 255 || pb < 0 || pb > 255) continue;
                for (int p = 0; p < 2; p++) {
                    int pin = p ? pb : pa;
                    if (!known[pin]) { lvl[pin] = (s->gpio_in[pin / 32] >> (pin % 32)) & 1; known[pin] = 1; }
                }
                int n = steps < 0 ? -steps : steps;
                int first = steps < 0 ? pb : pa, second = steps < 0 ? pa : pb;
                for (int k = 0; k < n; k++) {
                    lvl[first] ^= 1;
                    sys_schedule_input(s, MS(t + 4.0 * k), first, lvl[first]);
                    lvl[second] ^= 1;
                    sys_schedule_input(s, MS(t + 4.0 * k + 2.0), second, lvl[second]);
                }
            }
        } else if (!strcmp(a, "-snap") && i + 1 < argc && nsnaps < 64) {
            double t; char f[256];
            if (sscanf(argv[++i], "%lf:%255s", &t, f) == 2) { snaps[nsnaps].at = MS(t); strcpy(snaps[nsnaps].file, f); nsnaps++; }
        } else if (!strcmp(a, "-fb") && i + 1 < argc && strchr(argv[i + 1], ':') && nfbs < 64) {
            double t; char f[256];
            if (sscanf(argv[++i], "%lf:%255s", &t, f) == 2) { fbs[nfbs].at = MS(t); strcpy(fbs[nfbs].file, f); nfbs++; }
        } else if (!strcmp(a, "-dump")) i += 2;
        else if (!strcmp(a, "-fb") || !strcmp(a, "-mhz") || !strcmp(a, "-saveflash")) i += 1;
         else if (a[0] == '-') {
             static const char *legacy[] = {
                 "-usbtrace", "-usblog", "-midilog", "-cachelogall",
                 "-hwclose=0", "-hwclose=1", NULL
             };
             const char *replacement = NULL;
             for (int k = 0; legacy[k]; k++)
                 if (!strcmp(a, legacy[k])) {
                    if (!strncmp(a, "-usb", 4) || !strncmp(a, "-midi", 5)) replacement = "logs are written always; use -q for a short report";
                     else if (!strncmp(a, "-cache", 6)) replacement = "-cachelog with an optional T1:T2 window";
                     else replacement = "-hwclose / -no-hwclose";
                     break;
                 }
             if (replacement) {
                 fprintf(stderr,
                         "LEGACY OPTION %s: this form worked before v1.1. Current version: v1.1.\n"
                         "The emulator now starts with hardware-close, cache invalidation and stale-code\n"
                         "model enabled by default; use -no-hwclose, -no-cachejump and -no-staleicode\n"
                         "only for A/B ablations. Use: %s\n",
                         a, replacement);
                 fprintf(stderr, "Run without a firmware argument to see the full help.\n");
                 return 0;
             }
             fprintf(stderr, "unknown option %s\n", a);
             return 1;
         }
        else secs = atof(a) / 300.0;  /* legacy: Mcycles */
    }
    if (bootlogf) s->bootlogf = bootlogf;
    sys_set_hwclose(s, hwclose, rom_repaint);
    sys_set_jump_stack(s, jump_stack);
    sys_set_jump_cache(s, jump_cache);
    sys_hwclose_jump_reset(s);
    if (rom_repaint > 0) s->hw_rom_repaint_ms = rom_repaint;
    if (hwclose && s->cpu.cache) {
        s->cpu.cache->hw_lcd_failed = s->hw_lcd_failed;
        s->cpu.cache->hw_pending_irq = s->hw_pending_irq;
        s->cpu.cache->hw_irq_seen = s->hw_irq_seen;
        s->cpu.cache->hw_spifmt0_written = s->hw_spifmt0_written;
        s->cpu.cache->hw_spifmt1_written = s->hw_spifmt1_written;
        s->cpu.cache->hw_edma_seen = s->hw_edma_seen;
        s->cpu.cache->hw_mcasp_seen = s->hw_mcasp_seen;
        s->cpu.cache->hw_usb_seen = s->hw_usb_seen;
        s->cpu.cache->hw_residual = s->hw_residual;
        s->cpu.cache->hw_repaints = s->hw_repaints;
        s->cpu.cache->hw_residual_cycles = s->hw_residual_cycles;
    }
    if (s->cpu.cache) {
        if (g_cachepen[0] >= 0) s->cpu.cache->p_l1d_l2sram = g_cachepen[0];
        if (g_cachepen[1] >= 0) s->cpu.cache->p_l1d_l2c = g_cachepen[1];
        if (g_cachepen[2] >= 0) s->cpu.cache->p_l2_fill = g_cachepen[2];
        if (g_cachepen[3] >= 0) s->cpu.cache->p_uncached = g_cachepen[3];
        if (g_cachepen[0] >= 0 || g_cachepen[1] >= 0 || g_cachepen[2] >= 0 || g_cachepen[3] >= 0)
            fprintf(stderr, "cache penalties: 1D2SRAM=%d 1D2C=%d L2FILL=%d UNCACHED=%d\n",
                    s->cpu.cache->p_l1d_l2sram, s->cpu.cache->p_l1d_l2c,
                    s->cpu.cache->p_l2_fill, s->cpu.cache->p_uncached);
    }
    if (g_loadflash) {
        FILE *ff = fopen(g_loadflash, "rb");
        if (!ff) { fprintf(stderr, "loadflash: cannot open %s\n", g_loadflash); return 1; }
        size_t got = fread(s->flash, 1, s->flash_size, ff);
        fclose(ff);
        fprintf(stderr, "loadflash: %s (%zu bytes)\n", g_loadflash, got);
    }
    if (boot_flash) {
        uint32_t flen = 0;
        if (sys_load_ais_from_flash(s, 0x40000, 0xB0000, &flen))
        { fprintf(stderr, "bootflash: no valid AIS at flash 0x40000\n"); return 1; }
        cpu_reset(&s->cpu, s->boot_info_flash.entry);
        sys_set_jump_stack(s, jump_stack);
        sys_set_jump_cache(s, jump_cache);
        fprintf(stderr, "bootflash: parsed AIS from flash 0x40000 (%u bytes), entry 0x%08X, %d section(s)\n",
                flen, s->boot_info_flash.entry, s->boot_info_flash.nsections);
    }
    for (int i = 0; i < g_ncalls; i++) s->cpu.bp[s->cpu.nbp++] = g_calls[i];
    s->cpu.on_bp = on_bp;
    s->on_clock = on_clock;
    g_total = MS(secs * 1000);
    if (g_zdl_file && g_zdl_patch_at <= 0) { g_zdl_patch_at = 3.5; }
    if (!s->board[0] || !strcmp(s->board, "ms") || !strcmp(s->board, "a3")) {
        /* USB cable detect GPIO 78: 1 = connected, so it follows the host (-usb, -sysex, ...). The stock
           MS-70CDR 2.10 starts USB on 0 -> 1 and stops it on 1 -> 0 (emulator result); the A3 reads 1 on USB.
           -gpio MS:78=V plugs or pulls the cable during a run. */
        if (s->usb.enabled) s->gpio_in[78 >> 5] |= 1u << (78 & 31);
        else s->gpio_in[78 >> 5] &= ~(1u << (78 & 31));
    }
    uint64_t live_next = 0;
    if (g_live) { g_total = UINT64_MAX / 16; live_start(); }   /* clock changes rescale g_total: keep headroom */
    if (g_staleicode) {
        const char *colon = strchr(g_staleicode, ':');
        uint32_t lo = 0xC0300000u, len = 0x10000u;
        if (colon) {
            char *end;
            unsigned long long a = strtoull(g_staleicode, &end, 16);
            if (end == g_staleicode || end != colon) { fprintf(stderr, "-staleicode: bad address\n"); return 1; }
            unsigned long long l = strtoull(colon + 1, &end, 16);
            if (end == colon + 1 || *end || !l) { fprintf(stderr, "-staleicode: bad length\n"); return 1; }
            lo = (uint32_t)a; len = (uint32_t)l;
        }
        if (!len || lo + len < lo) { fprintf(stderr, "-staleicode: invalid range\n"); return 1; }
        mem_stale_region(&s->mem, lo, len);
        fprintf(stderr, "STALEICODE: icode region %08X..%08X, armed\n", lo, lo + len - 1);
        /* Default also covers every ZDL executable pool the CFW may copy code
           into. Ranges are kept disjoint from the running OS image so the
           stock boot is not poisoned; each arms independently on its own write. */
        if (!strcmp(g_staleicode, "C0300000:10000")) {
            static const struct { uint32_t lo, len; } pools[] = {
                { 0xC0198000u, 0x00008000u },
                { 0xC0640000u, 0x00060000u }, { 0xC0700000u, 0x00060000u },
            };
            for (unsigned i = 0; i < sizeof pools / sizeof pools[0]; i++) {
                mem_stale_region(&s->mem, pools[i].lo, pools[i].len);
                fprintf(stderr, "STALEICODE: ZDL pool region %08X..%08X, armed\n",
                        pools[i].lo, pools[i].lo + pools[i].len - 1);
            }
        }
    }
    if (g_stwtrace && !cpu_stwtrace_open(&s->cpu, g_stwtrace)) return 1;
    static hot hist[1 << 16];
    uint64_t win_c0 = 0, win_i0 = 0, win_samples = 0, win_idle = 0;
    uint64_t step = 997;
    while (cpu_now(&s->cpu) < g_total && !s->cpu.halted && !s->cpu.bp_hit) {
        if (cpu_now(&s->cpu) >= trace_from && !s->cpu.trace) { s->cpu.trace = 2; s->cpu.tracef = fopen("trace.txt", "w"); }
        if (s->cpu.trace && cpu_now(&s->cpu) >= trace_from + trace_len) { s->cpu.trace = 0; fclose(s->cpu.tracef); s->cpu.tracef = NULL; trace_from = ~0ULL; }
        if (g_zdl_file && g_zdl_patch_at > 0 && !g_zdl_installed && sys_wall(s) >= g_zdl_patch_at)
            install_zdl(s);
        for (int k = 0; k < g_nsetparams; k++) {
            setparam_t *q = &g_setparams[k];
            if (!q->done && (uint64_t)(sys_wall(s) * 1000.0) >= q->at) {
                uint32_t st = 0x11F03000u + 212u * q->slot;
                /* ABI: ctx[0] = state pointer, ctx[1] = params table pointer. */
                uint32_t par = mem_rd(&s->mem, st + 4, 4);
                if (par < 0x11800000u || par >= 0xC0800000u) par = st + 8u;
                mem_wr(&s->mem, par + 4u * q->param, 4, q->bits);
                q->done = 1;
                float printed; memcpy(&printed, &q->bits, 4);
                fprintf(stderr, "SETPARAM: %.3f s slot=%u param=%u value=%.3f @ %08X\n",
                        sys_wall(s), q->slot, q->param, (double)printed, par + 4u * q->param);
            }
        }
        for (int k = 0; k < nsnaps; k++)
            if (snaps[k].at && cpu_now(&s->cpu) >= snaps[k].at) { sys_lcd_dump_png(s, snaps[k].file, 3); snaps[k].at = 0; }
        for (int k = 0; k < g_ngpios; k++)
            if (g_gpios[k].at && cpu_now(&s->cpu) >= g_gpios[k].at) {
                sys_gpio_input(s, g_gpios[k].pin, g_gpios[k].val);
                fprintf(stderr, "gpio %.1f ms: GPIO %d = %d\n", cpu_now(&s->cpu) / g_cyc_per_ms, g_gpios[k].pin, g_gpios[k].val);
                g_gpios[k].at = 0;
            }
        for (int k = 0; k < g_npokes; k++)
            if (g_pokes[k].at && cpu_now(&s->cpu) >= g_pokes[k].at) {
                mem_wr(&s->mem, g_pokes[k].addr, 4, g_pokes[k].val);
                fprintf(stderr, "poke %.1f ms: [%08X] = %08X\n", cpu_now(&s->cpu) / g_cyc_per_ms, g_pokes[k].addr, g_pokes[k].val);
                g_pokes[k].at = 0;
            }
        for (int k = 0; k < nfbs; k++)
            if (fbs[k].at && cpu_now(&s->cpu) >= fbs[k].at) { sys_fb_dump(s, fbs[k].file); fbs[k].at = 0; }
        if (!win_c0 && cpu_now(&s->cpu) >= MS(3000)) {
            win_c0 = cpu_now(&s->cpu); win_i0 = s->idle_cycles;
            if (g_audioload) { g_audio_t0 = win_c0; g_audio_idle0 = s->idle_cycles; }
        }
        uint64_t n = sys_run(s, step);
        if (g_live && live_poll(s, &live_next)) break;
        uint32_t pc = s->cpu.pc;
        if (win_c0) {   /* load estimate: PC samples outside the OS idle paths (IDLE, scheduler poll) */
            int idle = pc == 0x1181A8C4u || pc == 0xC00B8C80u || (pc >= 0xC00D2D82u && pc < 0xC00D2D9Cu) || (pc >= 0xC00E0780u && pc < 0xC00E07E0u);
            win_samples++; win_idle += idle;
        }
        if (g_watch_on && !g_watch_hit && mem_rd(&s->mem, g_watch_addr, 4) == g_watch_val) {
            g_watch_hit = 1;
            printf("watch hit at %llu: [%08X] = %08X pc=%08X\n",
                   (unsigned long long)cpu_now(&s->cpu), g_watch_addr, g_watch_val, pc);
            if (callf) fprintf(callf, "watch hit at %llu\n", (unsigned long long)cpu_now(&s->cpu));
        }
        hot *h = &hist[(pc >> 1) & 0xFFFF];
        if (!g_prof_from || (cpu_now(&s->cpu) >= g_prof_from && cpu_now(&s->cpu) <= g_prof_to)) {
            if (h->pc != pc) { h->pc = pc; h->n = 0; }
            h->n++;
            g_prof_samples++;
        }
        if (n == 0) break;
    }
    c6x_cpu *c = &s->cpu;
    {   /* C6X_DUMPREG=ADDR,ADDR,... prints those words after the run */
        const char *e = getenv("C6X_DUMPREG");
        while (e && *e) {
            char *end; uint32_t a = (uint32_t)strtoul(e, &end, 16);
            printf("REG %08X = %08X\n", a, mem_rd(&s->mem, a, 4));
            e = *end ? end + 1 : end;
        }
    }
    printf("time=%.3fs cycles=%llu (stall %llu) packets=%llu insns=%llu pc=%08X idle=%d halted=%d bp=%d\n",
           sys_wall(s), (unsigned long long)cpu_now(c), (unsigned long long)c->stall_total,
           (unsigned long long)c->packets, (unsigned long long)c->insns, c->pc, c->idle, c->halted, c->bp_hit);
    if (c->cache) cache_report(c->cache, stdout);
    if (s->event_cost_model || g_edmacontend)
        printf("MODEL: EVENT_POST=%llu event_stall=%llu, EDMA contention stall=%llu\n",
               (unsigned long long)s->event_posts, (unsigned long long)s->event_stall,
               (unsigned long long)c->cache->contention_stall);
    usb_report(s, stdout);
    usb_iso_wav_close(s);
    if (c->err[0]) printf("ERROR: %s\n", c->err);
    if (!quiet) {
        cpu_dump(c, stdout);
        hot top[20] = { 0 };
        for (int i = 0; i < (1 << 16); i++)
            for (int k = 0; k < 20; k++)
                if (hist[i].n > top[k].n) { memmove(&top[k + 1], &top[k], (19 - k) * sizeof(hot)); top[k] = hist[i]; break; }
        printf("hot PCs:\n");
        for (int k = 0; k < 20 && top[k].n; k++) printf("  %08X  %u\n", top[k].pc, top[k].n);
        sys_report_mmio(s, stdout);
    }
    printf("LCD: cmds=%u data=%u contrast=%u  LED(GPIO0)=%u\n", s->lcd_cmds, s->lcd_data, s->lcd_contrast, s->gpio_out[0] & 1);
    if (bootlogf) {
        fprintf(bootlogf, "bootmini: last checkpoint=%d pc=%08X, FWIMG copy %u bytes from %08X to %08X\n",
                s->boot_cp, s->boot_cp_pc, s->boot_copy_bytes, s->boot_copy_first, s->boot_copy_last);
        printf("BOOTMINI: last checkpoint=%d, FWIMG copy %u bytes %08X..%08X -> boot_log.txt\n",
               s->boot_cp, s->boot_copy_bytes, s->boot_copy_first, s->boot_copy_last);
    }
    printf("FLASH: reads=%u writes=%u erases=%u\n", s->fl_reads, s->fl_writes, s->fl_erases);
    if (s->flash_fault)
        printf("FLASHFAULT: mask=%u events=%llu WIP=%u\n",
               s->flash_fault, (unsigned long long)s->flash_fault_events, s->fl_status & 1);
    if (s->muxstrict)
        printf("MUXSTRICT: lcd_drop=%u flash_drop=%u\n", s->mux_lcd_drop, s->mux_flash_drop);
    if (s->mem.stale_n) {
        printf("STALEICODE: fetches=%llu active_ranges=%d\n",
               (unsigned long long)s->mem.stale_fetches_total, s->mem.stale_n);
        for (int r = 0; r < s->mem.stale_n; r++)
            printf("  range %d: %08X..%08X active=%u fetches=%llu\n", r,
                   s->mem.stale_lo[r], s->mem.stale_hi[r] - 1, s->mem.stale_active[r],
                   (unsigned long long)s->mem.stale_fetches[r]);
    }
    printf("SPI0: shifting %.1f ms of %.1f ms; flash program/erase %.1f ms\n", s->spi_busy * 1000.0 / s->cpu_hz,
           cpu_now(&s->cpu) * 1000.0 / s->cpu_hz, s->fl_busy * 1000.0 / s->cpu_hz);
    printf("EDMA: events=%u transfers=%u errors=%u\n", s->edma.events, s->edma.transfers, s->edma.errors);
    printf("AUDIO: frames=%u underruns=%u overruns=%u\n", s->asp.nout / 2, s->asp.underruns, s->asp.overruns);
    if (win_samples)
        printf("DSP load after 3 s: %.1f%% (PC samples outside the OS idle paths; stock 3.10 addresses)\n",
               100.0 * (double)(win_samples - win_idle) / (double)win_samples);
    if (win_c0 && cpu_now(c) > win_c0) {
        uint64_t total = cpu_now(c) - win_c0;
        uint64_t idle = s->idle_cycles > win_i0 ? s->idle_cycles - win_i0 : 0;
        if (idle > total) idle = total;
        printf("DSP load after 3 s: %.1f%% (IDLE cycles; firmware-independent)\n",
               100.0 * (double)(total - idle) / (double)total);
    }
    if (g_audioload && g_audio_t0 != ~0ULL && cpu_now(c) > g_audio_t0) {
        uint64_t total = cpu_now(c) - g_audio_t0;
        uint64_t idle = s->idle_cycles > g_audio_idle0 ? s->idle_cycles - g_audio_idle0 : 0;
        if (idle > total) idle = total;
        uint64_t busy = total - idle;
        printf("AUDIO load after 3 s: %.1f%% of non-idle cycles (%llu calls, %.1f cycles/call)\n",
               busy ? 100.0 * (double)g_audio_busy / (double)busy : 0.0,
               (unsigned long long)g_audio_calls,
               g_audio_calls ? (double)g_audio_busy / (double)g_audio_calls : 0.0);
        for (int i = 0; i < g_narec; i++)
            for (int j = i + 1; j < g_narec; j++)
                if (g_arec[j].cycles > g_arec[i].cycles) {
                    audiorec t = g_arec[i]; g_arec[i] = g_arec[j]; g_arec[j] = t;
                }
        for (int i = 0; i < g_narec && i < 8; i++)
            if (g_arec[i].calls)
                printf("  %08X  %6.1f%%  %llu calls  %.1f cycles/call\n",
                       g_arec[i].addr,
                       busy ? 100.0 * (double)g_arec[i].cycles / (double)busy : 0.0,
                       (unsigned long long)g_arec[i].calls,
                       (double)g_arec[i].cycles / (double)g_arec[i].calls);
    }
    for (int i = 2; i + 1 < argc; i++)
        if (!strcmp(argv[i], "-saveflash")) {
            FILE *ff = fopen(argv[i + 1], "wb");
            if (ff) { fwrite(s->flash, 1, s->flash_size, ff); fclose(ff); }
        }
    if (g_otacheck_slot >= 0 && g_otacheck_path[0]) {
        FILE *ff = fopen(g_otacheck_path, "rb");
        if (!ff) fprintf(stderr, "otacheck: cannot open %s\n", g_otacheck_path);
        else {
            fseek(ff, 0, SEEK_END); long n = ftell(ff); fseek(ff, 0, SEEK_SET);
            uint8_t *img = malloc((size_t)n + 1);
            if (fread(img, 1, (size_t)n, ff) != (size_t)n) { n = 0; }
            fclose(ff);
            uint32_t base = g_otacheck_slot ? 0x80000u : 0x50000u;
            size_t bad = 0, have_bad = 0; size_t lim = (size_t)n;
            if (base + lim > s->flash_size) lim = s->flash_size - base;
            for (size_t k = 0; k < lim; k++) if (s->flash[base + k] != img[k]) { bad = k; have_bad = 1; break; }
            printf("OTACHECK: slot %c file %s bytes=%ld mismatch=%s first_bad=%zu\n",
                   g_otacheck_slot ? 'B' : 'A', g_otacheck_path, n,
                   have_bad ? "YES" : "NO", bad);
            if (bootlogf) fprintf(bootlogf, "otacheck: slot %c bytes=%ld first_bad=%zu\n",
                                  g_otacheck_slot ? 'B' : 'A', n, bad);
            free(img);
        }
    }
    sys_lcd_dump_png(s, lcd, 3);
    sys_write_wav(s, wav);
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "-fb") && i + 1 < argc && !strchr(argv[i + 1], ':'))
            sys_fb_dump(s, argv[i + 1]);   /* final frame, 1024 B; MS:FILE is written during the run */
    }
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "-dump") && i + 2 < argc) {
            uint32_t a = (uint32_t)strtoul(argv[i + 1], NULL, 16), n = (uint32_t)strtoul(argv[i + 2], NULL, 0);
            for (uint32_t k = 0; k < n; k += 4) {
                if ((k & 31) == 0) printf("%s%08X:", k ? "\n" : "", a + k);
                printf(" %08X", mem_rd(&s->mem, a + k, 4));
            }
            printf("\n");
        }
    }
    if (g_readback && s->usbphy_logf) {
        fprintf(s->usbphy_logf, "READBACK CFGCHIP2=%08X MDCTL1=%08X MDSTAT1=%08X PTSTAT=%08X DEVCTL=%08X\n",
                sys_readback32(s, 0x01C14184u), sys_readback32(s, 0x01E27A04u),
                sys_readback32(s, 0x01E27804u), sys_readback32(s, 0x01E27128u),
                sys_readback32(s, 0x01E00460u));
    }
    usb_iso_wav_close(s);
    if (s->usb.winlog) { fclose(s->usb.winlog); s->usb.winlog = NULL; }
    if (g_mmiohist) mmio_hist();
    if (g_prof_from) printf("profile window: %.3f..%.3f s (%llu samples)\n",
                            g_prof_sec0, g_prof_sec1, (unsigned long long)g_prof_samples);
    if (callf) fclose(callf);
    if (s->gpiolf) fclose(s->gpiolf);
    if (s->dmalf) fclose(s->dmalf);
    if (s->spilf) fclose(s->spilf);
    if (s->flashlogf) fclose(s->flashlogf);
    if (s->usbphy_logf) fclose(s->usbphy_logf);
    if (s->cpu.stwtracef) {
        printf("STWTRACE writes=%llu range=%08X..%08X\n", (unsigned long long)s->cpu.stw_writes,
               s->cpu.stw_base, s->cpu.stw_end - 1);
        fclose(s->cpu.stwtracef);
        s->cpu.stwtracef = NULL;
    }
    if (s->logf) fclose(s->logf);
    if (s->evf) fclose(s->evf);
    if (s->adcf) fclose(s->adcf);
    if (s->cpu.regtracef) fclose(s->cpu.regtracef);
    if (s->cpu.brtracef) fclose(s->cpu.brtracef);
    if (s->cpu.regrecordf) fclose(s->cpu.regrecordf);
    if (s->cpu.regreplayf) fclose(s->cpu.regreplayf);
    if (wwf) fclose(wwf);
    if (textwatchf) fclose(textwatchf);
    if (probef) fclose(probef);
    if (s->cpu.cache && s->cpu.cache->logf) fclose(s->cpu.cache->logf);
    if (c->tracef) fclose(c->tracef);
    return c->halted ? 2 : 0;
}
