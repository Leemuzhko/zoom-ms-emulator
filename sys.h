/* Zoom MS pedal system model: C6745 DSP + peripherals. */
#ifndef C6X_SYS_H
#define C6X_SYS_H
#include <stdint.h>
#include <stdio.h>
#include "cpu.h"
#include "cache.h"
#include "usb.h"
#include "mem.h"
#include "ais.h"
#include "elf.h"

#define MMIO_BASE 0x01800000u
#define MMIO_SIZE 0x00800000u

struct c6x_sys;
uint32_t sys_readback32(struct c6x_sys *s, uint32_t addr);

typedef struct {
    uint32_t addr;
    uint32_t reads, writes;
    uint32_t last;
} mmio_stat;

typedef struct c6x_sys {
    c6x_cpu cpu;
    c6x_mem mem;
    uint32_t *mmio;           /* backing store for 0x01800000..0x01FFFFFF */
    mmio_stat stats[4096];
    int nstats;
    int log_mmio;
    uint32_t watch_lo, watch_hi;   /* log reads in [lo, hi) with PC */
    FILE *logf;
    FILE *lcdf;               /* -lcdlog: each LCD page select (page 0 = frame start) */
    FILE *bootlogf;           /* -bootlog: bootmini checkpoints and FWIMG copy map */
    FILE *adcf;               /* -adclog: SPI1 SPIDAT1/0 writes (ADC poll) */
    FILE *evf;                /* -evlog: DSP/BIOS event posts (diagnostics) */
    uint32_t lcd_frame_data;  /* data bytes since the last page-0 select */
    FILE *ledf;               /* -led: LED (GPIO 0) changes with time and PC */
    FILE *gpiolf;             /* -gpiolog: all GPIO pin changes with time and PC */
    FILE *dmalf;              /* -dma: EDMA transfers */
    FILE *spilf;              /* -spi: SPI0 words with clock/CS */
    FILE *usbphy_logf;        /* -usbphy: USB PHY prerequisite writes */
    int usbphy_strict;        /* -usbphystrict: optional TI Example 31-1 checks */
    int usbphy_kick0, usbphy_kick1;  /* unlock sequence seen */
    int usbphy_psc_on;        /* PSC1 MDCTL[1] NEXT=ON seen */
    int usbphy_cfgchip2;      /* CFGCHIP2 write seen */
    uint64_t psc1_transition_until; /* PSC1 transition in progress until this cycle */
    uint32_t usbphy_last_cfgchip2_rd, usbphy_last_mdstat1_rd, usbphy_last_ptstat_rd;
    int usbphy_have_cfgchip2_rd, usbphy_have_mdstat1_rd, usbphy_have_ptstat_rd;
    double spi_lcd_max, spi_flash_max;  /* -spilimit, MHz; 0 = no check */
    int spi_limit_warned;
    int hwclose;                 /* -hwclose: hardware-close start model */
    int muxstrict;               /* -muxstrict: honor PINMUX7 CS ownership */
    int muxhalt;                 /* -muxhalt: stop CPU on a blocked LCD write */
    uint32_t mux_lcd_drop, mux_flash_drop;  /* blocked SPI0 words by wrong mux */
    double hw_lcd_max_mhz;       /* fatal LCD SCK threshold in -hwclose, default 25 */
    int hw_lcd_failed;           /* fatal unsafe SPI format for LCD/start */
    int hw_residual;             /* EDMA/McASP/USB left active after boot ROM */
    int hw_pending_irq;          /* pending maskable IRQ left by boot ROM */
    int hw_irq_seen;             /* firmware used ICR/CSR to clear pending IRQ */
    int hw_edma_seen, hw_mcasp_seen, hw_usb_seen;  /* quiesce write-tracking */
    int hw_spifmt0_written, hw_spifmt1_written;    /* write-tracking after JumpClose */
    uint64_t hw_residual_cycles; /* extra LCD cycles caused by residue */
    double hw_rom_repaint_ms;    /* -romrepaint MS, 0 = no synthetic repaint */
    uint64_t hw_next_repaint;    /* next synthetic boot-logo repaint */
    uint32_t hw_repaints;
    int boot_cp;              /* last full-frame checkpoint value */
    uint32_t boot_cp_pages;   /* uniform pages in the current frame */
    uint8_t boot_cp_row[128]; /* current page bytes */
    int boot_cp_pc;           /* PC of the page command that closed a checkpoint */
    uint32_t boot_copy_first, boot_copy_last, boot_copy_bytes;

    /* DSP interrupt controller */
    uint32_t evtflag[4];      /* 128 events */
    uint32_t evtmask[4];
    uint32_t intmux[3];

    /* timers (TIMER64P0/1) */
    struct {
        uint64_t start_cycle;
        uint32_t tim12, tim34, prd12, prd34, tcr, tgcr;
        int running12, running34;
        uint64_t last_update;
        uint64_t next_irq12, next_irq34;
    } tmr[2];
    uint32_t cpu_hz;
    uint32_t timer_hz;
    uint32_t emifb[16];       /* EMIFB SDRAM controller 0xB0000000.. (SDCR 08, SDRCR 0C, SDTIMR 10, SDTIMR2 14) */
    void (*on_clock)(struct c6x_sys *, uint64_t now, double ratio);  /* core clock changed: rescale later events */
    int clock_changes;
    uint32_t clk_log_hz, clk_log_emif;   /* last clock reported on stderr */        /* run-time core clock changes (PLL bypass / relock) */
    uint64_t wall_cyc;        /* cycle of the last clock change ... */
    double wall_s;            /* ... and the wall time then, seconds */
    double emif_force;        /* -emif: SDRAM clock in MHz instead of the computed one (0 = computed) */

    /* GPIO inputs (banks of 32 bits) */
    uint32_t gpio_in[5];
    uint32_t gpio_out[5];

    /* LCD (ST7565 over SPI0) */
    uint8_t lcd_vram[8][132];
    /* boards with several displays on SPI0 (G3n / B3n: three 128 x 32), one GPIO CS each.
       lcd_vram / page / column hold the selected unit; the others are parked here. */
    int lcd_nunits, lcd_unit_pages, lcd_unit_cs[4], lcd_cur;
    uint8_t lcd_uvram[4][8][132], lcd_ust[4][3];
    char board[16];
    int spi0_slow;
    /* MS+ (board msp): flash and a 160 x 128 display on SPI1 */
    int msp;
    int g3n_spi0;             /* SPI0 flash rules of G3n (SPIPC / GPIO 84 CS, SPIEN, CER read-only) */
    int spi1_lcd;             /* display on SPI1, CS 91, C/D 92 (MS+, G1 FOUR) */
    int a3;
    uint32_t i2c_log_n;       /* I2C STARTs seen (the I2C model completes every transfer at once, no device) */
    uint32_t a3_knob[8];      /* A3 knob values by mux code, 0..255 */
    uint32_t spi1_dat1;
    int msp_flash_word;
    int fl_fast_dummy;
    int spi_dma_pending;
    uint64_t asp1_last;
    int g3_uart;              /* G3 UART2 panel bridge model */
    uint8_t u2_q[256]; int u2_head, u2_n; uint64_t u2_last; uint32_t g3_adc[3];       /* McASP1 slot clock */
    int spi1_dma_writing, spi0_dma_writing;      /* bit 0 SPI0, bit 1 SPI1 DMA request to serve */
    uint8_t flash_jedec[3];
    uint8_t msp_vram[16][160];
    int msp_ext, msp_cmd, msp_argn, msp_write;
    int msp_c0, msp_c1, msp_p0, msp_p1, msp_col, msp_page;            /* SPI0 word time factor (board), 0 = 1 */
    uint8_t lcd_page, lcd_col_hi, lcd_col_lo, lcd_contrast_pending, lcd_contrast;
    uint32_t lcd_cmds, lcd_data;
    int lcd_dc_pin;           /* GPIO pin number used for D/C (-1 unknown) */
    uint8_t spi_last[64];
    int spi_nlast;
    int lcd_cs_pin;           /* GPIO pin used as LCD chip select (active low) */
    /* Value boxes declared by the installed ZDL's effectTypeImageInfo.
       The firmware draws these on the Play screen; the in-place overlay keeps
       the OS UI metadata from the stock effect, so c6xboot renders them here. */
    int ui_box_n;
    uint8_t ui_box_kid[3];
    uint16_t ui_box_x[3], ui_box_y[3];

    /* SPI0 receive side */
    uint32_t spibuf;
    int spi_rx_valid;
    /* a word written while the previous one still shifts is queued (TX buffer); SPIBUF then
       gives the earlier word's RX first. q[0] is the oldest unread word. */
    uint32_t spiq_rx[2];
    uint64_t spiq_done[2];
    int spiq_n;
    uint64_t spi_start, spi_done;   /* CPU cycles: word in flight starts / is shifted out */
    uint64_t spi_busy;              /* total SPI0 shift time, CPU cycles */

    /* serial NOR flash MX25L3233F on SPI0 */
    uint8_t *flash;
    uint32_t flash_size;
    int fl_active;            /* inside a CS transaction */
    int fl_n;                 /* bytes received in this transaction */
    uint8_t fl_cmd;
    uint32_t fl_addr;
    uint8_t fl_status;        /* bit0 WIP, bit1 WEL */
    uint64_t fl_busy_until;   /* CPU cycle when the running program / erase ends (WIP) */
    uint64_t fl_busy;         /* total program / erase time, CPU cycles */
    int fl_instant;           /* -flashfast: program and erase take no time */
    uint32_t fl_reads, fl_writes, fl_erases;
    FILE *flashlogf;          /* -flashlog: flash program/erase transactions */
    uint32_t fl_log_addr;     /* address assembled from the 3 address bytes */
    uint8_t fl_log_cmd;       /* command byte at the start of the transaction */
    uint32_t flash_fault;     /* optional -flashfault mask: 1 WP, 2 WIP, 4 RX, 8 LONG, 16 MUX */
    uint64_t flash_fault_events; /* fault actions applied / blocked words */
    uint8_t fl_log_have;      /* address has been fully received */

    /* EDMA3 channel controller (single shared view of all regions) */
    struct {
        uint32_t er, eer, ier, ipr, ser, emr;
        uint32_t transfers, events, errors;
    } edma;

    /* McASP0 */
    struct {
        int xrun, rrun;              /* frame sync running */
        int xdata, rdata;            /* XBUF empty / RBUF full */
        uint32_t xbuf, rbuf;
        uint64_t next_slot;          /* cycle of next slot boundary */
        double cyc_per_slot, frac;
        uint32_t slot;               /* slot counter */
        uint32_t underruns, overruns;
        int16_t *out; uint32_t nout, capout; /* captured output samples (interleaved L/R, 16-bit) */
        const int16_t *in; uint32_t nin, inpos; /* input samples (interleaved) */
        double gen_freq, gen_amp;    /* sine generator when no input file */
        uint64_t gen_n;
        /* receive: one word per active RX serializer per slot, lowest serializer first
           (the 70CDR has two ADCs: AXR4 and AXR5; the 50G/60B only AXR5) */
        uint32_t rq[16]; int rq_ser[16], rq_n, rq_pos;
        double gen2_freq, gen2_amp;  /* -sine2: the second input (AXR4 on the 70CDR) */
        uint64_t gen2_n;
    } asp;

    /* SPI1: 8-bit battery ADC (ADC081S-style framing), CS on GPIO 42 */
    uint8_t adc_value;
    int spi1_idx, spi1_rx_valid;
    uint32_t spi1_buf;
    uint32_t adc_reads;
    uint64_t spi1_start, spi1_done;  /* CPU cycles: SPI1 word in flight / shifted out */
    int spi1_timing;                 /* 1 = model SPI1 word time (default), 0 = instant */

    /* GPIO edge interrupts */
    uint32_t gpio_ris[5], gpio_fal[5], gpio_intstat[5];
    /* scheduled input changes */
    struct { uint64_t at; int pin; int val; } inq[4096];
    int ninq;

    uint64_t idle_cycles;         /* cycles spent in IDLE (fast-forwarded) */
    uint64_t event_posts, event_stall;   /* EVENT_POST count + modelled UI/MMIO cost */
    int event_cost_model;        /* -eventcost N: add N cycles per EVENT_POST */
    uint32_t event_cost_cycles;
    uint64_t edma_active_cycles;  /* cycles with an EDMA transfer pending */
    uint64_t contention_stall;    /* extra L2/SDRAM stall under EDMA contention */
    uint32_t unknown_events[128];
    uint64_t next_event;
    c6x_cache cache;              /* timing model; attached to cpu.cache unless -nocache */
    c6x_usb usb;                  /* USB0 + scripted host (-usb) */
    ais_info boot_info_flash;     /* info from the -bootflash AIS parse */
    void *am57;            /* AM5708 peripheral state (board g11) */
    elf_info elf;          /* symbols of an ELF image (board g11) */
} c6x_sys;

extern uint32_t g_sys_sdram_mb;
extern int g_sys_c66;
/* board description (-board): ms (MS-50G / 60B / 70CDR, default), a3, g3n (G3n / G3Xn / B3n) */
int sys_board_sdram_mb(const char *name);     /* SDRAM before sys_create; 0 = unknown board */
int sys_set_board(c6x_sys *s, const char *name);
/* the visible screen as 1-bit pixels (1 = dark), all displays side by side; returns 0 */
int sys_screen(c6x_sys *s, uint8_t *pix, int maxpix, int *w, int *h);
c6x_sys *sys_create(void);
int sys_load_ais(c6x_sys *s, const char *path);
int sys_load_ais_from_flash(c6x_sys *s, uint32_t off, uint32_t maxlen, uint32_t *len_out);
void sys_set_jump_stack(c6x_sys *s, uint32_t b15);   /* -stack: B15 after JumpClose */
void sys_set_jump_cache(c6x_sys *s, int invalidate); /* -cachejump: invalidate caches after JumpClose */
void sys_bootlog_write(c6x_sys *s, uint32_t addr, int size, uint32_t val);
void sys_set_hwclose(c6x_sys *s, int enable, double rom_repaint_ms);
void sys_hwclose_jump_reset(c6x_sys *s);
int sys_load_flash_parts(c6x_sys *s, const char *dir);
/* clocks from PLL0 + CFGCHIP3, SDRAM timings from EMIFB; updates the cache model */
void sys_clock_rates(c6x_sys *s, double *vco, double *core, double *emif);
void sys_update_clocks(c6x_sys *s);
double sys_wall(c6x_sys *s);        /* emulated seconds, across clock changes */
int sys_sdram_check(c6x_sys *s, FILE *f);   /* prints clocks and timings, returns warnings */
void sys_sdram_fill_garbage(c6x_sys *s, uint32_t pattern); /* optional: nonzero RAM before AIS load */
void sys_raise_event(c6x_sys *s, int e);
uint64_t sys_run(c6x_sys *s, uint64_t cycles);
void sys_report_mmio(c6x_sys *s, FILE *f);
void sys_lcd_dump_pgm(c6x_sys *s, const char *path);
int sys_lcd_dump_png(c6x_sys *s, const char *path, int scale);
int sys_write_wav(c6x_sys *s, const char *path);
void sys_gpio_input(c6x_sys *s, int pin, int val);
void sys_schedule_input(c6x_sys *s, uint64_t at, int pin, int val);

#endif
