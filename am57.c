/* AM5708 peripherals seen by the C66x DSP1 (board g11, G11 DSP_C66x.out).
   Emulator models, not hardware facts. Unknown registers read back what was written (0 at reset). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sys.h"
#include "am57.h"

/* DMTimer bases as the DSP sees them and the DSP event each raises, from the firmware's own
   ti_sysbios_timers_dmtimer device table (intNum, eventId, baseAddr) at run time. */
static const struct { uint32_t base; int event; } timer_dev[16] = {
    { 0x4AE18000, 0x3F }, { 0x48032000, 0x40 }, { 0x48034000, 0x41 }, { 0x48036000, 0x42 },
    { 0x48820000, 0x43 }, { 0x48822000, 0x44 }, { 0x48824000, 0x45 }, { 0x48826000, 0x46 },
    { 0x4803E000, 0x47 }, { 0x48086000, 0x48 }, { 0x48088000, 0x49 }, { 0x4AE20000, 0x4B },
    { 0x48828000, 0x4C }, { 0x4882A000, 0x4D }, { 0x4882C000, 0x4E }, { 0x4882E000, 0x51 },
};

typedef struct {
    uint32_t tclr, tldr, tmar, irqen, irqraw, val0, cfg;
    uint64_t ref;        /* CPU cycle at which the counter held val0 */
} dmtimer;

/* McSPI1..4 (DSP view) */
static const uint32_t spi_base[4] = { 0x48098000, 0x4809A000, 0x480B8000, 0x480BA000 };
/* GPIO1..8 */
static const uint32_t gpio_base[8] = { 0x4AE10000, 0x48055000, 0x48057000, 0x48059000, 0x4805B000, 0x4805D000, 0x48051000, 0x48053000 };

typedef struct {
    uint32_t conf[4], ctrl[4], rx[4], modulctrl, irqstat, irqen, sysconfig;
    int cs_on[4];
    int log;
} mcspi;

typedef struct {               /* SPI NOR (3-byte address commands), data in s->flash */
    uint8_t cmd, nb, wel, busy_reads;
    uint32_t addr, n;
} nor;

typedef struct { uint32_t oe, out, in_set, in_clr, irqen, irqstat; } gpiobank;

/* UART1..10 (DSP view) */
static const uint32_t uart_base[10] = { 0x4806A000, 0x4806C000, 0x48020000, 0x4806E000, 0x48066000,
                                        0x48068000, 0x48420000, 0x48422000, 0x48424000, 0x4AE2B000 };
typedef struct { uint32_t lcr, ier, mcr, scr, mdr1, sysc, spr; uint8_t rx[256]; int rh, rn; int log; uint32_t col; int event; } uart;

/* Sub-MCU on UART4 (G11 front panel). Protocol read from the DSP code (SubMcu_AnalyzeCmd/Data):
   a byte >= 0x80 starts a command, then a fixed number of 7-bit data bytes.
   DSP -> MCU: C8 version request, D0 unique ID, F2 all keys, F3 all AD values, A7/A8 LED/animation.
   MCU -> DSP: C9 + 9 (byte 0 unused, 1-4 and 5-8 two 4-char versions; 5-8, compared with NOR 0x4CFFC),
               D1 + 37, F0 + 1, F1 + 13, 90/91 + 2 key edge, A0 + 4 AD, A1 + 3 encoder, A8 + 3 endless VR.
   Emulator stub, not the real MCU: answers the requests so the DSP does not start an MCU update. */
typedef struct { int on; uint8_t ver[4]; int log; } submcu;

/* System Mailbox 5 (0x48840000), the host <-> DSP1 rpmsg kick as Linux omap-mailbox sets it
   (dra7 dts mbox_dsp1_ipc3x: tx fifo 5, rx fifo 1): the DSP reads MESSAGE_5. Emulator model:
   16 FIFOs of 4 messages, 4 users; NEWMSG of FIFO m is IRQSTATUS bit 2m. */
/* Six 128 x 32 page-addressed OLEDs on McSPI2 ch0 (DSP traffic, emulator model): CS = GPIO7 bits 12, 13, 22, 23,
   24, 25 (active low), D/C = GPIO7 bit 17 (1 = data); commands 0x00-0x0F / 0x10-0x1F column, 0xB0-0xB3 page. */
static const int oled_cs[6] = { 12, 13, 22, 23, 24, 25 };
typedef struct { uint8_t v[4][128]; int page, col; } oled;

#define MBX_BASE 0x48840000u
typedef struct { uint32_t q[16][4]; int qn[16]; uint32_t en[4]; int event; int log; uint32_t host_seq; } mailbox;

#define REGS_WORDS (1u << 20)        /* sparse fallback store: 4 MiB of words hashed by address */
typedef struct am57 {
    dmtimer t[16];
    mcspi spi[4];
    nor fl;
    gpiobank g[8];
    uart u[10];
    submcu mcu;
    mailbox mb;
    oled ol[6];
    double timer_hz;
    uint32_t *store;                 /* write-back store for unmodelled registers */
    uint32_t *tag;
    uint64_t unk_reads, unk_writes;
    int pagelog;
    uint32_t pages[512]; int npages;
} am57;

static am57 *A(c6x_sys *s)
{
    if (!s->am57) {
        am57 *a = calloc(1, sizeof *a);
        a->timer_hz = 20000000.0;    /* SYS_CLK1 20 MHz (assumed) */
        a->store = calloc(REGS_WORDS, 4);
        a->tag = calloc(REGS_WORDS, 4);
        a->pagelog = getenv("C6X_AM57LOG") != NULL;
        a->u[3].event = 44;          /* UART4: CPU int 11 <- event 44 (INTMUX as SYS/BIOS sets it; sub-MCU profile intNum 11) */
        { const char *e = getenv("C6X_G11MBXEV"); a->mb.event = e ? atoi(e) : 57;   /* EVTMASK1 bit 25 unmasked by the IPC (event combiner) */ a->mb.log = getenv("C6X_MBXLOG") != NULL; }
        a->mcu.on = 1; a->mcu.log = getenv("C6X_MCULOG") != NULL;
        if (getenv("C6X_UARTLOG")) for (int i = 0; i < 10; i++) a->u[i].log = 1;
        { const char *e = getenv("C6X_MCSPILOG"); if (e) for (int i = 0; i < 4; i++) a->spi[i].log = atoi(e) > 1 ? 2 : 1; }
        {   /* C6X_G11IN="BANK.PIN=V,..." (GPIO1..8): input levels; default 1 (pulled up) */
            const char *e = getenv("C6X_G11IN");
            while (e && *e) {
                char *end; int b = (int)strtol(e, &end, 10), p = 0, v = 1;
                if (*end == '.') p = (int)strtol(end + 1, &end, 10);
                if (*end == '=') v = (int)strtol(end + 1, &end, 10);
                if (b >= 1 && b <= 8 && p >= 0 && p < 32) { if (v) a->g[b - 1].in_set |= 1u << p; else a->g[b - 1].in_clr |= 1u << p; }
                e = *end ? end + 1 : end;
            }
        }
        s->am57 = a;
    }
    return s->am57;
}

static void page_seen(c6x_sys *s, am57 *a, uint32_t r, int w, uint32_t v)
{
    if (!a->pagelog) return;
    uint32_t pg = r & ~0xFFFu;
    for (int i = 0; i < a->npages; i++) if (a->pages[i] == pg) return;
    if (a->npages < 512) a->pages[a->npages++] = pg;
    fprintf(stderr, "AM57 page %08X first %s %08X = %08X pc=%08X\n", pg, w ? "write" : "read", r, v, s->cpu.cr[CR_PCE1]);
}

static int timer_of(uint32_t a)
{
    for (int i = 0; i < 16; i++) if (a >= timer_dev[i].base && a < timer_dev[i].base + 0x100) return i;
    return -1;
}

static uint32_t now_count(c6x_sys *s, dmtimer *t)
{
    if (!(t->tclr & 1)) return t->val0;
    uint64_t now = cpu_now(&s->cpu);
    double ticks = (double)(now - t->ref) * A(s)->timer_hz / (double)s->cpu_hz;
    return t->val0 + (uint32_t)(uint64_t)ticks;
}

/* NOR on McSPI1 ch0, chip select GPIO7_10 (active low, seen in the firmware's SPI traffic); returns the byte shifted back */
static uint8_t nor_byte(c6x_sys *s, nor *f, uint8_t b)
{
    uint32_t sz = s->flash_size ? s->flash_size : 0;
    if (f->n == 0) { f->cmd = b; f->addr = 0; f->nb = 0; f->n = 1; if (b == 0x06) f->wel = 1; if (b == 0x04) f->wel = 0; return 0xFF; }
    f->n++;
    switch (f->cmd) {
    case 0x9F: { static const uint8_t id[3] = { 0xEF, 0x40, 0x18 }; return f->n - 2 < 3 ? id[f->n - 2] : 0; }   /* W25Q128 (assumed) */
    case 0x05: return f->wel ? 2 : 0;
    case 0xAB: return f->n >= 5 ? 0x17 : 0xFF;
    case 0x03: case 0x0B: case 0x02:
        if (f->nb < 3) { f->addr = (f->addr << 8) | b; f->nb++; return 0xFF; }
        if (f->cmd == 0x0B && f->nb == 3) { f->nb++; return 0xFF; }     /* dummy byte */
        if (f->cmd == 0x02) {
            if (f->wel && sz) s->flash[f->addr % sz] &= b;
            f->addr = (f->addr & ~0xFFu) | ((f->addr + 1) & 0xFF);
            return 0xFF;
        }
        { uint8_t v = sz ? s->flash[f->addr % sz] : 0xFF; f->addr++; return v; }
    case 0x20: case 0x52: case 0xD8:
        if (f->nb < 3) { f->addr = (f->addr << 8) | b; f->nb++; }
        return 0xFF;
    default: return 0xFF;
    }
}

static void nor_end(c6x_sys *s, nor *f)
{
    uint32_t sz = s->flash_size;
    if (f->n && f->wel && sz && f->nb == 3) {
        uint32_t len = f->cmd == 0x20 ? 4096 : f->cmd == 0x52 ? 32768 : f->cmd == 0xD8 ? 65536 : 0;
        if (len) { memset(s->flash + (f->addr & ~(len - 1)) % sz, 0xFF, len); f->wel = 0; }
    }
    if (f->cmd == 0x02 && f->n > 4) f->wel = 0;
    f->n = 0;
}

static void uart_irq(c6x_sys *s, uart *u)
{
    if (u->event && (((u->ier & 1) && u->rn) || (u->ier & 2))) sys_raise_event(s, u->event);
}

static void uart_rx_push(c6x_sys *s, uart *u, const uint8_t *b, int n)
{
    for (int i = 0; i < n && u->rn < 256; i++) { u->rx[(u->rh + u->rn) & 255] = b[i]; u->rn++; }
    uart_irq(s, u);
}

static void mcu_byte(c6x_sys *s, am57 *a, uint8_t b)
{
    submcu *m = &a->mcu;
    uart *u = &a->u[3];
    uint8_t r[40]; int n = 0;
    if (!m->on || b < 0x80) return;
    if (m->log) fprintf(stderr, "SUBMCU cmd %02X\n", b);
    switch (b) {
    case 0xC8:                                         /* version: both halves = the version stored in NOR */
        if (!m->ver[0]) {
            if (s->flash_size > 0x4D000) memcpy(m->ver, s->flash + 0x4CFFC, 4);
            if (m->ver[0] & 0x80) memcpy(m->ver, "1.00", 4);
        }
        r[n++] = 0xC9; r[n++] = 0; memcpy(r + n, m->ver, 4); n += 4; memcpy(r + n, m->ver, 4); n += 4; break;
    case 0xD0: r[n++] = 0xD1; memset(r + n, 0, 37); n += 37; break;
    case 0xF2: r[n++] = 0xF0; r[n++] = 0; break;
    case 0xF3: {                                       /* all AD values: data[0] = count, entry i at data[1+4i] = {-, ch, lo7, hi5} (12-bit) */
        /* C6X_G11AD="v0,v1,v2" (0..4095): the analog knobs; default 3276 (80 %).
           A zero master knob gives g_fMasterProcess_Coe = 0, a silent output. */
        int v[3] = { 3276, 3276, 3276 };
        const char *e = getenv("C6X_G11AD");
        for (int k = 0; e && *e && k < 3; k++) { v[k] = (int)strtol(e, (char **)&e, 0) & 0xFFF; if (*e == ',') e++; }
        r[n++] = 0xF1; memset(r + n, 0, 13);
        r[n] = 3;
        for (int k = 0; k < 3; k++) {
            r[n + 2 + 4 * k] = (uint8_t)k;             /* SubMcu_AnalyzeAllADValue reads ch, lo, hi at data[2..4 + 4i] */
            r[n + 3 + 4 * k] = (uint8_t)(v[k] & 0x7F);
            r[n + 4 + 4 * k] = (uint8_t)(v[k] >> 7);
        }
        n += 13; break;
    }
    default: return;
    }
    uart_rx_push(s, u, r, n);
}

static int uart_of(uint32_t a) { for (int i = 0; i < 10; i++) if (a >= uart_base[i] && a < uart_base[i] + 0x100) return i; return -1; }

static int spi_of(uint32_t a) { for (int i = 0; i < 4; i++) if (a >= spi_base[i] && a < spi_base[i] + 0x200) return i; return -1; }
static int gpio_of(uint32_t a) { for (int i = 0; i < 8; i++) if (a >= gpio_base[i] && a < gpio_base[i] + 0x200) return i; return -1; }

static uint32_t *slot(am57 *a, uint32_t addr)
{
    uint32_t h = (addr >> 2) & (REGS_WORDS - 1);
    a->tag[h] = addr;
    return &a->store[h];
}

/* ---- Mailbox 5 + host rpmsg stub (TI IPC MessageQ over TransportRpmsg, endpoint 0x3D "rpmsg-proto") ---- */
static uint32_t mbx_raw(am57 *a) { uint32_t r = 0; for (int m = 0; m < 16; m++) if (a->mb.qn[m]) r |= 1u << (2 * m); return r; }

static void mbx_irq(c6x_sys *s, am57 *a)
{
    uint32_t raw = mbx_raw(a);
    for (int u = 0; u < 4; u++) if ((raw & a->mb.en[u]) && a->mb.event) { sys_raise_event(s, a->mb.event); return; }
}

/* vring v of the first vdev in the resource table at 0x90000000; da as the DSP sees it */
static int vring_geom(c6x_sys *s, int v, uint32_t *da, uint32_t *nr, uint32_t *used)
{
    if (mem_rd(&s->mem, 0x90000000, 4) != 1) return -1;
    uint32_t num = mem_rd(&s->mem, 0x90000004, 4);
    for (uint32_t k = 0; k < num && k < 64; k++) {
        uint32_t o = 0x90000000 + mem_rd(&s->mem, 0x90000010 + 4 * k, 4);
        if (mem_rd(&s->mem, o, 4) != 3) continue;
        uint32_t vr = o + 28 + 20 * v, pa = mem_rd(&s->mem, vr, 4), al = mem_rd(&s->mem, vr + 4, 4);
        *da = pa - 0x99000000u + 0xA0000000u; *nr = mem_rd(&s->mem, vr + 8, 4);
        if (!al) al = 4096;
        *used = (*da + 16 * *nr + 2 * (3 + *nr) + al - 1) & ~(al - 1);
        return 0;
    }
    return -1;
}

/* DSP -> host: take every new used buffer of vring 0, log MIDI bodies, give the buffer back */
static void host_rx(c6x_sys *s, am57 *a)
{
    static uint16_t last;
    uint32_t da, nr, used;
    if (vring_geom(s, 0, &da, &nr, &used)) return;
    uint16_t idx = (uint16_t)mem_rd(&s->mem, used + 2, 2);
    uint32_t avail = da + 16 * nr;
    while (last != idx) {
        uint32_t e = used + 4 + 8 * (last % nr), id = mem_rd(&s->mem, e, 4), len = mem_rd(&s->mem, e + 4, 4);
        uint32_t b = mem_rd(&s->mem, da + 16 * (id % nr), 4) - 0x99000000u + 0xA0000000u;
        uint32_t src = mem_rd(&s->mem, b, 4), dst = mem_rd(&s->mem, b + 4, 4);
        if (a->mb.log) {
            fprintf(stderr, "g11 host rx %.1f ms: rpmsg %X -> %X len %u", cpu_now(&s->cpu) / (s->cpu_hz / 1000.0), src, dst, len);
            if (dst != 0x35 && len >= 16 + 40 && mem_rd(&s->mem, b + 16 + 32, 4) == 1) {
                uint32_t n = mem_rd(&s->mem, b + 16 + 36, 4);
                fprintf(stderr, " MIDI");
                for (uint32_t i = 0; i < n && i < 64; i++) fprintf(stderr, " %02X", mem_rd(&s->mem, b + 16 + 40 + i, 1));
            }
            fprintf(stderr, "\n");
        }
        uint16_t ai = (uint16_t)mem_rd(&s->mem, avail + 2, 2);
        mem_wr(&s->mem, avail + 4 + 2 * (ai % nr), 2, id);
        mem_wr(&s->mem, avail + 2, 2, (uint16_t)(ai + 1));
        last++;
    }
}

/* host -> DSP: one MessageQ message to the DSP's IPC MIDI queue, body {1, n, MIDI bytes} (IpcMidi_ReceiveCallback) */
void am57_host_midi(c6x_sys *s, const uint8_t *m, int n)
{
    am57 *a = A(s);
    uint32_t da, nr, used;
    if (vring_geom(s, 1, &da, &nr, &used) || n > 400) { fprintf(stderr, "g11 host: no vring 1\n"); return; }
    unsigned dproc = 4, dport = 0x80, hproc = 0;   /* G11 queue 0x00040080 (run-time MessageQ object) */   /* C6X_G11MQ=dstProc:dstPort:hostProc */
    { const char *e = getenv("C6X_G11MQ"); if (e) sscanf(e, "%x:%x:%x", &dproc, &dport, &hproc); }
    uint32_t i = a->mb.host_seq % nr, b = 0xA0028000u + 512 * i, avail = da + 16 * nr, sz = 40 + n;
    for (uint32_t k = 0; k < 512; k += 4) mem_wr(&s->mem, b + k, 4, 0);
    mem_wr(&s->mem, b + 0, 4, 0x400); mem_wr(&s->mem, b + 4, 4, 0x3D);         /* rpmsg src, dst */
    mem_wr(&s->mem, b + 12, 2, sz);
    uint32_t q = b + 16;
    mem_wr(&s->mem, q + 8, 4, sz); mem_wr(&s->mem, q + 12, 2, 0x2000);
    mem_wr(&s->mem, q + 16, 2, dport); mem_wr(&s->mem, q + 18, 2, dproc);
    mem_wr(&s->mem, q + 20, 2, 0x80); mem_wr(&s->mem, q + 22, 2, hproc);
    mem_wr(&s->mem, q + 24, 2, hproc); mem_wr(&s->mem, q + 28, 2, a->mb.host_seq);
    mem_wr(&s->mem, q + 32, 4, 1); mem_wr(&s->mem, q + 36, 4, n);
    for (int k = 0; k < n; k++) mem_wr(&s->mem, q + 40 + k, 1, m[k]);
    mem_wr(&s->mem, da + 16 * i, 4, b - 0xA0000000u + 0x99000000u);
    mem_wr(&s->mem, da + 16 * i + 4, 4, 0);
    mem_wr(&s->mem, da + 16 * i + 8, 4, 16 + sz);
    mem_wr(&s->mem, da + 16 * i + 12, 4, 0);
    uint16_t ai = (uint16_t)mem_rd(&s->mem, avail + 2, 2);
    mem_wr(&s->mem, avail + 4 + 2 * (ai % nr), 2, i);
    mem_wr(&s->mem, avail + 2, 2, (uint16_t)(ai + 1));
    a->mb.host_seq++;
    if (a->mb.qn[5] < 4) a->mb.q[5][a->mb.qn[5]++] = 1;                     /* kick: vring 1 id */
    fprintf(stderr, "g11 host tx %.1f ms: MIDI", cpu_now(&s->cpu) / (s->cpu_hz / 1000.0));
    for (int k = 0; k < n; k++) fprintf(stderr, " %02X", m[k]);
    fprintf(stderr, "\n");
    mbx_irq(s, a);
}

static int mbx_read(c6x_sys *s, am57 *a, uint32_t o, uint32_t *v)
{
    (void)s;
    if (o >= 0x40 && o < 0x80) { int m = (o - 0x40) / 4; *v = 0; if (a->mb.qn[m]) { *v = a->mb.q[m][0]; memmove(a->mb.q[m], a->mb.q[m] + 1, 12); a->mb.qn[m]--; } return 1; }
    if (o >= 0x80 && o < 0xC0) { *v = a->mb.qn[(o - 0x80) / 4] >= 4; return 1; }
    if (o >= 0xC0 && o < 0x100) { *v = a->mb.qn[(o - 0xC0) / 4]; return 1; }
    if (o >= 0x100 && o < 0x140) {
        int u = (o - 0x100) / 16, k = (o - 0x100) % 16;
        *v = k == 0 ? mbx_raw(a) : k == 4 ? mbx_raw(a) & a->mb.en[u] : a->mb.en[u];
        return 1;
    }
    return 0;
}

static int mbx_write(c6x_sys *s, am57 *a, uint32_t o, uint32_t val)
{
    if (o >= 0x40 && o < 0x80) {
        int m = (o - 0x40) / 4;
        if (a->mb.log) fprintf(stderr, "g11 mbx: DSP writes fifo %d = %08X\n", m, val);
        host_rx(s, a);                       /* the host consumes it at once */
        return 1;
    }
    if (o >= 0x100 && o < 0x140) {
        int u = (o - 0x100) / 16, k = (o - 0x100) % 16;
        if (k == 8) a->mb.en[u] |= val;
        else if (k == 12) a->mb.en[u] &= ~val;
        if (k == 4 || k == 8) mbx_irq(s, a); /* NEWMSG stays while a FIFO holds messages */
        return 1;
    }
    return 0;
}

uint32_t am57_read(c6x_sys *s, uint32_t addr)
{
    am57 *a = A(s);
    uint32_t r = addr & ~3u;
    if (r >= MBX_BASE && r < MBX_BASE + 0x200) { uint32_t v; if (mbx_read(s, a, r - MBX_BASE, &v)) return v; }
    int ti = timer_of(r);
    if (ti >= 0) {
        dmtimer *t = &a->t[ti];
        switch (r - timer_dev[ti].base) {
        case 0x00: return 0x4FFF1301;               /* TIDR */
        case 0x10: return t->cfg & ~1u;             /* TIOCP_CFG: soft reset completes at once */
        case 0x24: return t->irqraw;
        case 0x28: return t->irqraw & t->irqen;
        case 0x2C: case 0x30: return t->irqen;
        case 0x38: return t->tclr;
        case 0x3C: return now_count(s, t);
        case 0x40: return t->tldr;
        case 0x48: return 0;                        /* TWPS: no write pending */
        case 0x4C: return t->tmar;
        default: return *slot(a, r);
        }
    }
    int si = spi_of(r);
    if (si >= 0) {
        mcspi *p = &a->spi[si];
        uint32_t o = r - spi_base[si];
        if (o == 0x114) return 1;                              /* SYSSTATUS: RESETDONE */
        if (o == 0x110) return p->sysconfig & ~2u;
        if (o == 0x118) return p->irqstat | 0x1111;            /* TXn_EMPTY: always room */
        if (o == 0x11C) return p->irqen;
        if (o == 0x128) return p->modulctrl;
        if (o >= 0x12C && o < 0x17C) {
            int ch = (o - 0x12C) / 0x14, k = (o - 0x12C) % 0x14;
            if (k == 0x00) return p->conf[ch];
            if (k == 0x04) return 0x7 | (1u << 5);             /* CHxSTAT: RXS, TXS, EOT, TXFFE */
            if (k == 0x08) return p->ctrl[ch];
            if (k == 0x10) { uint32_t v = p->rx[ch]; return v; }
            return 0;
        }
        return *slot(a, r);
    }
    int ui = uart_of(r);
    if (ui >= 0) {
        uart *u = &a->u[ui];
        uint32_t o = r - uart_base[ui];
        switch (o) {
        case 0x00: if ((u->lcr & 0x80) || !u->rn) return 0; { uint8_t b = u->rx[u->rh]; u->rh = (u->rh + 1) & 255; u->rn--; return b; }
        case 0x04: return u->ier;
        case 0x08: return u->rn && (u->ier & 1) ? 0x04 : (u->ier & 2) ? 0x02 : 0x01;   /* IIR: RX data, THR empty, none */
        case 0x0C: return u->lcr;
        case 0x10: return u->mcr;
        case 0x14: return 0x60 | (u->rn ? 1 : 0);       /* LSR: THRE, TEMT, DR */
        case 0x1C: return u->spr;
        case 0x20: return u->mdr1;
        case 0x40: return u->scr;
        case 0x44: return 0;                            /* SSR: TX FIFO not full */
        case 0x54: return u->sysc & ~2u;
        case 0x58: return 1;                            /* SYSS: RESETDONE */
        case 0x64: return u->rn;                        /* RXFIFO_LVL */
        default: return *slot(a, r);
        }
    }
    int gi = gpio_of(r);
    if (gi >= 0) {
        gpiobank *g = &a->g[gi];
        uint32_t o = r - gpio_base[gi];
        if (o == 0x114) return 1;                              /* SYSSTATUS */
        if (o == 0x134) return g->oe;
        if (o == 0x138) { uint32_t in = (0xFFFFFFFFu & ~g->in_clr) | g->in_set; return (g->out & ~g->oe) | (in & g->oe); }
        if (o == 0x13C) return g->out;
        if (o == 0x024) return g->irqstat;                      /* IRQSTATUS_RAW_0 */
        if (o == 0x02C) return g->irqstat & g->irqen;          /* IRQSTATUS_0 */
        if (o == 0x034 || o == 0x03C) return g->irqen;         /* IRQSTATUS_SET_0 / CLR_0 */
        return *slot(a, r);
    }
    a->unk_reads++;
    uint32_t h = (r >> 2) & (REGS_WORDS - 1);
    page_seen(s, a, r, 0, a->tag[h] == r ? a->store[h] : 0);
    return a->tag[h] == r ? a->store[h] : 0;
}

void am57_write(c6x_sys *s, uint32_t addr, uint32_t val)
{
    am57 *a = A(s);
    uint32_t r = addr & ~3u;
    if (r >= MBX_BASE && r < MBX_BASE + 0x200 && mbx_write(s, a, r - MBX_BASE, val)) return;
    int ti = timer_of(r);
    if (ti >= 0) {
        dmtimer *t = &a->t[ti];
        switch (r - timer_dev[ti].base) {
        case 0x10: t->cfg = val; if (val & 1) { uint32_t c = t->cfg; memset(t, 0, sizeof *t); t->cfg = c & ~1u; } return;
        case 0x24: t->irqraw |= val & 7; return;
        case 0x28: t->irqraw &= ~val; return;
        case 0x2C: t->irqen |= val & 7; return;
        case 0x30: t->irqen &= ~val; return;
        case 0x38: {
            uint32_t c = now_count(s, t);
            t->val0 = c; t->ref = cpu_now(&s->cpu); t->tclr = val;
            return;
        }
        case 0x3C: t->val0 = val; t->ref = cpu_now(&s->cpu); return;
        case 0x40: t->tldr = val; return;
        case 0x44: t->val0 = t->tldr; t->ref = cpu_now(&s->cpu); return;   /* TTGR */
        case 0x4C: t->tmar = val; return;
        default: *slot(a, r) = val; return;
        }
    }
    int si = spi_of(r);
    if (si >= 0) {
        mcspi *p = &a->spi[si];
        uint32_t o = r - spi_base[si];
        if (o == 0x110) { p->sysconfig = val; return; }
        if (o == 0x118) { p->irqstat &= ~val; return; }
        if (o == 0x11C) { p->irqen = val; return; }
        if (o == 0x128) { p->modulctrl = val; return; }
        if (o >= 0x12C && o < 0x17C) {
            int ch = (o - 0x12C) / 0x14, k = (o - 0x12C) % 0x14;
            if (k == 0x00) {
                p->conf[ch] = val;
                p->cs_on[ch] = (val >> 20) & 1;                /* FORCE: manual CS asserted */
                if (p->log) fprintf(stderr, "MCSPI%d ch%d CONF %08X\n", si + 1, ch, val);
            } else if (k == 0x08) {                            /* CHxCTRL: CS follows EN when FORCE is not used */
                p->ctrl[ch] = val;
                if (p->log > 1) fprintf(stderr, "MCSPI%d ch%d CTRL %08X\n", si + 1, ch, val);
            }
            else if (k == 0x0C && si == 1 && ch == 0) {        /* McSPI2: the six OLEDs */
                uint32_t g7 = a->g[6].out; int dc = (g7 >> 17) & 1;
                for (int d = 0; d < 6; d++) {
                    if ((g7 >> oled_cs[d]) & 1) continue;
                    oled *o = &a->ol[d]; uint8_t b = (uint8_t)val;
                    if (dc) { if (o->col < 128) o->v[o->page & 3][o->col] = b; o->col++; }
                    else if (b < 0x10) o->col = (o->col & 0xF0) | b;
                    else if (b < 0x20) o->col = (o->col & 0x0F) | ((b & 0xF) << 4);
                    else if ((b & 0xF8) == 0xB0) o->page = b & 7;
                }
                p->rx[ch] = 0;
                if (p->log) fprintf(stderr, "MCSPI%d ch%d TX %02X RX 00\n", si + 1, ch, val & 0xFF);
            }
            else if (k == 0x0C) {                              /* TX: one word out, one word in */
                uint32_t wl = ((p->conf[ch] >> 7) & 31) + 1, rv = 0;
                if (si == 0 && ch == 0) {
                    for (int sh = (int)wl - 8; sh >= 0; sh -= 8) rv = (rv << 8) | nor_byte(s, &a->fl, (uint8_t)(val >> sh));
                } else rv = 0;
                p->rx[ch] = rv;
                if (p->log) fprintf(stderr, "MCSPI%d ch%d TX %0*X RX %0*X\n", si + 1, ch, (int)(wl + 3) / 4, val, (int)(wl + 3) / 4, rv);
            }
            return;
        }
        *slot(a, r) = val;
        return;
    }
    int ui = uart_of(r);
    if (ui >= 0) {
        uart *u = &a->u[ui];
        uint32_t o = r - uart_base[ui];
        switch (o) {
        case 0x00:
            if (u->lcr & 0x80) { *slot(a, r) = val; return; }   /* DLL */
            if (u->log) { fprintf(stderr, "%sUART%d TX", u->col ? "" : "", ui + 1); fprintf(stderr, " %02X\n", val & 0xFF); }
            if (ui == 3) mcu_byte(s, a, (uint8_t)val);
            return;
        case 0x04: if (!(u->lcr & 0x80)) { u->ier = val; uart_irq(s, u); } else *slot(a, r) = val; return;
        case 0x0C: u->lcr = val; return;
        case 0x10: u->mcr = val; return;
        case 0x1C: u->spr = val; return;
        case 0x20: u->mdr1 = val; return;
        case 0x40: u->scr = val; return;
        case 0x54: u->sysc = val; if (val & 2) { u->lcr = u->ier = u->mcr = 0; u->rn = 0; } return;
        default: *slot(a, r) = val; return;
        }
    }
    int gi = gpio_of(r);
    if (gi >= 0) {
        gpiobank *g = &a->g[gi];
        uint32_t o = r - gpio_base[gi];
        if (a->spi[0].log > 1 && (o == 0x13C || o == 0x190 || o == 0x194)) fprintf(stderr, "GPIO%d %s %08X\n", gi + 1, o == 0x190 ? "CLR" : o == 0x194 ? "SET" : "OUT", val);
        uint32_t before = g->out;
        if (o == 0x134) g->oe = val;
        else if (o == 0x13C) g->out = val;
        else if (o == 0x190) g->out &= ~val;
        else if (o == 0x194) g->out |= val;
        if (gi == 6 && !(before & (1u << 10)) && (g->out & (1u << 10))) nor_end(s, &a->fl);   /* NOR CS = GPIO7_10, active low */
        else if (o == 0x034) g->irqen |= val;
        else if (o == 0x03C) g->irqen &= ~val;
        else if (o == 0x02C) g->irqstat &= ~val;
        else *slot(a, r) = val;
        return;
    }
    a->unk_writes++;
    page_seen(s, a, r, 1, val);
    *slot(a, r) = val;
}

/* raise timer overflow events; called from sys_run */
void am57_tick(c6x_sys *s)
{
    am57 *a = A(s);
    uint64_t now = cpu_now(&s->cpu);
    {   /* C6X_G11HOST=1: the host stub boots the DSP as the A15 side would (emulator sequence, not a capture):
           SysEx 04 (update done) at 0.5 s, then enter PC async 52, DisableAudio 56, exit PC async 53 (unmute) */
        static int on = -1, step;
        static const struct { double ms; uint8_t fn; } seq[] = { { 500, 0x04 }, { 5400, 0x52 }, { 5600, 0x56 }, { 6000, 0x53 } };
        if (on < 0) on = getenv("C6X_G11HOST") != NULL;
        if (on && step < 4 && now >= (uint64_t)(seq[step].ms * (s->cpu_hz / 1000.0))) {
            uint8_t m[6] = { 0xF0, 0x52, 0x00, 0x6E, seq[step].fn, 0xF7 };
            am57_host_midi(s, m, 6); step++;
        }
    }
    for (int i = 0; i < 16; i++) {
        dmtimer *t = &a->t[i];
        if (!(t->tclr & 1)) continue;
        double per = (double)s->cpu_hz / a->timer_hz;
        for (int guard = 0; guard < 8; guard++) {
            uint64_t left = 0x100000000ull - t->val0;            /* ticks to overflow */
            uint64_t at = t->ref + (uint64_t)((double)left * per);
            if (now < at) break;
            t->irqraw |= 2;                                      /* OVF_IT_FLAG */
            if (t->irqen & 2) sys_raise_event(s, timer_dev[i].event);
            if (t->tclr & 2) { t->val0 = t->tldr; t->ref = at; }
            else { t->tclr &= ~1u; t->val0 = 0; break; }
        }
    }
}

/* McSPI channel in DMA mode: bit 0 = DMAW (TX requests), bit 1 = DMAR (RX requests); 0 when disabled */
int am57_spi_dma(c6x_sys *s, int inst, int ch, uint32_t *tx, uint32_t *rx)
{
    am57 *a = A(s);
    mcspi *p = &a->spi[inst];
    if (!(p->ctrl[ch] & 1)) return 0;
    int m = ((p->conf[ch] >> 14) & 1) | (((p->conf[ch] >> 15) & 1) << 1);
    *tx = spi_base[inst] + 0x138 + 0x14 * ch;
    *rx = spi_base[inst] + 0x13C + 0x14 * ch;
    return m;
}

uint64_t am57_next_event(c6x_sys *s)
{
    am57 *a = A(s);
    uint64_t best = ~0ull;
    for (int i = 0; i < 16; i++) {
        dmtimer *t = &a->t[i];
        if (!(t->tclr & 1)) continue;
        uint64_t at = t->ref + (uint64_t)((double)(0x100000000ull - t->val0) * (double)s->cpu_hz / a->timer_hz);
        if (at < best) best = at;
    }
    return best;
}

void am57_report(c6x_sys *s, FILE *f)
{
    am57 *a = A(s);
    fprintf(f, "AM57: unmodelled reads %llu writes %llu\n", (unsigned long long)a->unk_reads, (unsigned long long)a->unk_writes);
    for (int i = 0; i < 16; i++)
        if (a->t[i].tclr || a->t[i].irqen)
            fprintf(f, "  TIMER%d %08X tclr=%08X tldr=%08X irqen=%X event %d\n", i + 1, timer_dev[i].base,
                    a->t[i].tclr, a->t[i].tldr, a->t[i].irqen, timer_dev[i].event);
}

/* the six OLEDs side by side in CS order, 8 px apart */
int am57_screen(c6x_sys *s, uint8_t *pix, int maxpix, int *w, int *h)
{
    am57 *a = A(s); int W = 6 * 128 + 5 * 8, H = 32;
    if (W * H > maxpix) return -1;
    memset(pix, 0, (size_t)(W * H));
    for (int d = 0; d < 6; d++) for (int y = 0; y < H; y++) for (int x = 0; x < 128; x++)
        pix[y * W + d * 136 + x] = (a->ol[d].v[y >> 3][x] >> (y & 7)) & 1;
    *w = W; *h = H; return 0;
}
