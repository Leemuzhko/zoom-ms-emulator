/* c6xrun: run a TI-compiled ELF program (a test stand .out) with the cache timing model and
   measure it: cycles per call of a function (per audio block) and a per-function profile.

   usage: c6xrun prog.out [options]
     --cache off|fw|zc      memory timing (default zc): off = every access 1 cycle;
                            fw = Zoom OS boot config (L2 64K cache, L1P 32K, L1D 16K, MAR192);
                            zc = a custom firmware cache setup (L2 128K cache, L1P/L1D 32K, MAR192)
     --mar N=0|1            override one MAR bit (e.g. --mar 192=0: SDRAM uncached)
     --l1p-ext mar|always   code in MAR=0 memory: mar = no L1P (each new line is an uncached read);
                            always = L1P still caches it, lines filled from SDRAM (default: matches the CCS
                            C6745 simulator on PCM70 OPEN GATE, same worst block within 2.3%)
     --mhz F                CPU clock for the SDRAM penalties (default 408), --emif F (default 150)
     --cachepen A:B:C:D     stall overrides: L1D miss from L2 SRAM : L1D miss L2 hit : L2 fill : uncached
     --call SYM             measure every call of SYM (entry until return to B3 or A3), incl. stalls
     --skip N               leave the first N calls out of the statistics (they are still listed)
     --budget N             cycles per call allowed (prints how many calls exceed it)
     --worst N              list the N slowest calls (default 10)
     --csv FILE             every call: index,cycles,stall
     --prof N               the N functions with the most cycles (stall included)
     --load FILE@ADDR       copy a file into memory before the run (hex address)
     --dump ADDR:LEN:FILE   save memory after the run
     --max CYCLES           stop after this many cycles (default 2e10)
     --sym NAME[:N]         print N (default 1) words at the symbol after the run (the stand's own counters)
     --json                 one JSON line with the results on stdout
   Exit: 0 = reached C$$EXIT/exit/abort, 2 = did not, 1 = usage / load error.
   Cycles here are emulator cycles: an estimate of the pedal, not a hardware measurement. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../cpu.h"
#include "../elf.h"
#include "../ais.h"
#include "../cache.h"

typedef struct { uint64_t cyc, stall; } call_rec;

static elf_sym *fsyms;
static int nfs;
static uint64_t *fcyc, *fhits;

static int cmp_sym(const void *a, const void *b)
{
    uint32_t x = ((const elf_sym *)a)->value, y = ((const elf_sym *)b)->value;
    return x < y ? -1 : x > y;
}

static int find_fn(uint32_t pc)
{
    int lo = 0, hi = nfs - 1, r = -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (fsyms[mid].value <= pc) { r = mid; lo = mid + 1; } else hi = mid - 1;
    }
    if (r >= 0 && fsyms[r].size && pc >= fsyms[r].value + fsyms[r].size) return nfs;   /* past the end: no symbol */
    if (r >= 0 && r + 1 == nfs && !fsyms[r].size) return nfs;
    return r;
}

static uint64_t *g_sortkey;

/* --call: breakpoints on the entry and, inside a call, on both return registers (B3 for B/CALL,
   A3 for CALLP); the first one reached ends the call. Recursion is not tracked. */
static size_t cap = 1024, ncall;
static call_rec *calls;
static uint32_t g_centry;
static int g_nstop, in_call;
static uint64_t t0, s0;

static void on_bp(c6x_cpu *c, uint32_t addr)
{
    for (int i = 0; i < g_nstop; i++) if (c->bp[i] == addr) { c->bp_hit = 1; return; }
    uint64_t now = c->cycle + c->stall_total;
    if (!in_call && addr == g_centry) {
        in_call = 1; t0 = now; s0 = c->stall_total;
        c->nbp = g_nstop + 1;
        c->bp[c->nbp++] = c->r[1][3] & ~3u;
        c->bp[c->nbp++] = c->r[0][3] & ~3u;
    } else if (in_call && addr != g_centry) {
        in_call = 0;
        if (ncall == cap) { cap *= 2; calls = realloc(calls, cap * sizeof *calls); }
        calls[ncall].cyc = now - t0;
        calls[ncall].stall = c->stall_total - s0;
        ncall++;
        c->nbp = g_nstop + 1;
    }
}
static int cmp_idx(const void *a, const void *b)
{
    uint64_t x = g_sortkey[*(const int *)a], y = g_sortkey[*(const int *)b];
    return x < y ? 1 : x > y ? -1 : 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: c6xrun prog.out [--cache off|fw|zc] [--mar N=0|1] [--mhz F] [--emif F] [--cachepen A:B:C:D]\n"
                        "       [--call SYM] [--skip N] [--budget N] [--worst N] [--csv F] [--prof N]\n"
                        "       [--load FILE@ADDR] [--dump ADDR:LEN:FILE] [--max CYCLES] [--json]\n");
        return 1;
    }
    const char *cmode = "zc", *callsym = NULL, *csv = NULL;
    double mhz = 408, emif = 150;
    int pen[4] = { -1, -1, -1, -1 }, worst = 10, prof = 0, json = 0;
    long skip = 0;
    int l1pext = 1;
    uint64_t budget = 0, maxc = 20000000000ULL;
    struct { int n; uint32_t v; } mars[16]; int nmar = 0;
    struct { const char *f; uint32_t a; } loads[16]; int nload = 0;
    struct { uint32_t a, n; const char *f; } dumps[16]; int ndump = 0;
    const char *peeks[32]; int npeek = 0;
    for (int a = 2; a < argc; a++) {
        const char *s = argv[a], *v = a + 1 < argc ? argv[a + 1] : NULL;
        if (!strcmp(s, "--json")) { json = 1; continue; }
        if (!v) { fprintf(stderr, "%s needs a value\n", s); return 1; }
        a++;
        if (!strcmp(s, "--cache")) cmode = v;
        else if (!strcmp(s, "--mhz")) mhz = atof(v);
        else if (!strcmp(s, "--emif")) emif = atof(v);
        else if (!strcmp(s, "--call")) callsym = v;
        else if (!strcmp(s, "--skip")) skip = atol(v);
        else if (!strcmp(s, "--budget")) budget = strtoull(v, NULL, 0);
        else if (!strcmp(s, "--worst")) worst = atoi(v);
        else if (!strcmp(s, "--csv")) csv = v;
        else if (!strcmp(s, "--prof")) prof = atoi(v);
        else if (!strcmp(s, "--max")) maxc = (uint64_t)atof(v);
        else if (!strcmp(s, "--l1p-ext")) l1pext = !strcmp(v, "always");
        else if (!strcmp(s, "--sym") && npeek < 32) peeks[npeek++] = v;
        else if (!strcmp(s, "--cachepen")) {
            if (sscanf(v, "%d:%d:%d:%d", &pen[0], &pen[1], &pen[2], &pen[3]) != 4) { fprintf(stderr, "--cachepen needs A:B:C:D\n"); return 1; }
        } else if (!strcmp(s, "--mar") && nmar < 16) {
            const char *eq = strchr(v, '=');
            mars[nmar].n = atoi(v); mars[nmar].v = eq ? (uint32_t)atoi(eq + 1) : 1; nmar++;
        } else if (!strcmp(s, "--load") && nload < 16) {
            const char *at = strrchr(v, '@');
            if (!at) { fprintf(stderr, "--load FILE@ADDR\n"); return 1; }
            char *f = malloc((size_t)(at - v) + 1); memcpy(f, v, (size_t)(at - v)); f[at - v] = 0;
            loads[nload].f = f; loads[nload].a = (uint32_t)strtoul(at + 1, NULL, 16); nload++;
        } else if (!strcmp(s, "--dump") && ndump < 16) {
            char *p1, *p2;
            dumps[ndump].a = (uint32_t)strtoul(v, &p1, 16);
            if (*p1 != ':') { fprintf(stderr, "--dump ADDR:LEN:FILE\n"); return 1; }
            dumps[ndump].n = (uint32_t)strtoul(p1 + 1, &p2, 0);
            if (*p2 != ':') { fprintf(stderr, "--dump ADDR:LEN:FILE\n"); return 1; }
            dumps[ndump].f = p2 + 1; ndump++;
        } else { fprintf(stderr, "unknown option %s\n", s); return 1; }
    }

    c6x_mem m;
    mem_init(&m);
    mem_add_ram(&m, "L2", 0x11800000, 256 * 1024, 0x00800000);
    mem_add_ram(&m, "L1P", 0x11E00000, 32 * 1024, 0x00E00000);
    mem_add_ram(&m, "L1D", 0x11F00000, 32 * 1024, 0x00F00000);
    mem_add_ram(&m, "SDRAM", 0xC0000000, 64 * 1024 * 1024, 0);
    uint32_t len;
    uint8_t *img = read_file(argv[1], &len);
    if (!img) { perror(argv[1]); return 1; }
    elf_info ei;
    if (elf_load(&m, img, len, &ei)) { fprintf(stderr, "bad ELF\n"); return 1; }
    for (int i = 0; i < nload; i++) {
        uint32_t n; uint8_t *d = read_file(loads[i].f, &n);
        if (!d || mem_load(&m, loads[i].a, d, n)) { fprintf(stderr, "cannot load %s at %08X\n", loads[i].f, loads[i].a); return 1; }
        fprintf(stderr, "loaded %s: %u bytes at %08X\n", loads[i].f, n, loads[i].a);
    }

    static c6x_cpu c;
    cpu_init(&c, &m);
    cpu_reset(&c, ei.entry);
    static c6x_cache kc;
    cache_init(&kc, mhz, emif);
    if (!strcmp(cmode, "fw")) cache_set_firmware_defaults(&kc);
    else if (!strcmp(cmode, "zc")) {
        cache_cfg_write(&kc, 0x01840000u, 3);                  /* L2CFG: 128 KB cache */
        cache_cfg_write(&kc, 0x01840020u, 4);                  /* L1PCFG: 32 KB */
        cache_cfg_write(&kc, 0x01840040u, 4);                  /* L1DCFG: 32 KB */
        cache_cfg_write(&kc, 0x01848000u + 4u * 192u, 1);      /* MAR192: SDRAM cacheable */
    } else if (strcmp(cmode, "off")) { fprintf(stderr, "--cache off|fw|zc\n"); return 1; }
    for (int i = 0; i < nmar; i++) cache_cfg_write(&kc, 0x01848000u + 4u * (uint32_t)mars[i].n, mars[i].v);
    kc.l1p_ext_always = (uint8_t)l1pext;
    if (pen[0] >= 0) kc.p_l1d_l2sram = pen[0];
    if (pen[1] >= 0) kc.p_l1d_l2c = pen[1];
    if (pen[2] >= 0) kc.p_l2_fill = pen[2];
    if (pen[3] >= 0) kc.p_uncached = pen[3];
    if (strcmp(cmode, "off")) c.cache = &kc;

    const char *stops[] = { "C$$EXIT", "abort", "exit", "_abort_msg" };
    for (unsigned i = 0; i < sizeof stops / sizeof stops[0]; i++) {
        uint32_t a;
        if (!elf_sym_addr(&ei, stops[i], &a)) c.bp[c.nbp++] = a;
    }

    uint32_t centry = 0;
    if (callsym && elf_sym_addr(&ei, callsym, &centry)) { fprintf(stderr, "no symbol %s\n", callsym); return 1; }

    if (prof) {          /* code symbols: sorted, without $-labels and data-looking names */
        fsyms = malloc(sizeof(elf_sym) * (size_t)(ei.nsyms + 1));
        for (int i = 0; i < ei.nsyms; i++)
            if (ei.syms[i].name[0] && ei.syms[i].name[0] != '$' && ei.syms[i].value) fsyms[nfs++] = ei.syms[i];
        qsort(fsyms, (size_t)nfs, sizeof(elf_sym), cmp_sym);
        fcyc = calloc((size_t)nfs + 1, 8); fhits = calloc((size_t)nfs + 1, 8);
        strcpy(fsyms[nfs].name, "(code without a symbol: loaded module)");
    }

    calls = malloc(cap * sizeof *calls);
    uint64_t last_wall = 0;
    int last_fn = -1;
    g_centry = centry; g_nstop = c.nbp;
    if (centry) { c.bp[c.nbp++] = centry; c.on_bp = on_bp; }
    while (!c.halted && !c.bp_hit && c.cycle < maxc) {
        if (cpu_step(&c) < 0) break;
        if (prof) {
            uint64_t w = c.cycle + c.stall_total;
            int f = find_fn(c.cr[CR_PCE1]);
            if (f != last_fn) { if (f >= 0) fhits[f]++; last_fn = f; }
            if (f >= 0) fcyc[f] += w - last_wall;
            last_wall = w;
        }
    }
    int done = c.bp_hit;
    uint64_t wall = c.cycle + c.stall_total;
    fprintf(stderr, "decoded packets: %llu (%llu after a write to their code block) of %llu issued, table %u packets = %u MB\n", (unsigned long long)c.dc_miss, (unsigned long long)c.dc_stale, (unsigned long long)c.packets,
            c.dc_mask + 1, (unsigned)((c.dc_mask + 1ull) * sizeof(c6x_packet) >> 20));
    fprintf(stderr, "cycles=%llu (exec %llu + stall %llu) insns=%llu pc=%08X %s%s\n",
            (unsigned long long)wall, (unsigned long long)c.cycle, (unsigned long long)c.stall_total,
            (unsigned long long)c.insns, c.pc, done ? "[exit]" : "[NO EXIT]", c.err[0] ? c.err : "");
    if (c.cache) cache_report(&kc, stderr);

    uint64_t mn = 0, mx = 0, sum = 0, over = 0; size_t imx = 0, nst = 0;
    if (callsym) {
        for (size_t i = (size_t)skip; i < ncall; i++) {
            uint64_t v = calls[i].cyc;
            if (!nst || v < mn) mn = v;
            if (!nst || v > mx) { mx = v; imx = i; }
            sum += v; nst++;
            if (budget && v > budget) over++;
        }
        printf("%s: calls=%zu", callsym, ncall);
        if (ncall) printf(" first=%llu", (unsigned long long)calls[0].cyc);
        if (nst) printf(" | from call %ld: min=%llu avg=%.0f max=%llu (call %zu)", skip,
                        (unsigned long long)mn, (double)sum / (double)nst, (unsigned long long)mx, imx);
        if (budget) printf(" | over %llu: %llu", (unsigned long long)budget, (unsigned long long)over);
        printf("\n");
        if (worst > 0 && ncall) {
            int *ix = malloc(ncall * sizeof(int));
            uint64_t *key = malloc(ncall * 8);
            for (size_t i = 0; i < ncall; i++) { ix[i] = (int)i; key[i] = calls[i].cyc; }
            g_sortkey = key; qsort(ix, ncall, sizeof(int), cmp_idx);
            printf("slowest calls (index cycles stall):\n");
            for (int i = 0; i < worst && (size_t)i < ncall; i++)
                printf("  %6d %8llu %8llu\n", ix[i], (unsigned long long)calls[ix[i]].cyc, (unsigned long long)calls[ix[i]].stall);
        }
        if (csv) {
            FILE *f = fopen(csv, "w");
            if (f) { fprintf(f, "index,cycles,stall\n");
                     for (size_t i = 0; i < ncall; i++) fprintf(f, "%zu,%llu,%llu\n", i, (unsigned long long)calls[i].cyc, (unsigned long long)calls[i].stall);
                     fclose(f); }
        }
    }
    if (prof && nfs) {
        int *ix = malloc(((size_t)nfs + 1) * sizeof(int));
        for (int i = 0; i <= nfs; i++) ix[i] = i;
        g_sortkey = fcyc; qsort(ix, (size_t)nfs + 1, sizeof(int), cmp_idx);
        printf("profile (cycles incl. stall, %% of run, entries):\n");
        for (int i = 0; i < prof && i <= nfs && fcyc[ix[i]]; i++)
            printf("  %12llu %5.1f%% %9llu  %s\n", (unsigned long long)fcyc[ix[i]], 100.0 * (double)fcyc[ix[i]] / (double)(wall ? wall : 1),
                   (unsigned long long)fhits[ix[i]], fsyms[ix[i]].name);
    }
    for (int i = 0; i < ndump; i++) {
        uint8_t *buf = malloc(dumps[i].n);
        FILE *f = fopen(dumps[i].f, "wb");
        if (!f || mem_read_block(&m, dumps[i].a, buf, dumps[i].n)) { fprintf(stderr, "cannot dump %08X\n", dumps[i].a); continue; }
        fwrite(buf, 1, dumps[i].n, f); fclose(f);
    }
    for (int i = 0; i < npeek; i++) {
        char nm[64]; int n = 1; uint32_t a;
        snprintf(nm, sizeof nm, "%s", peeks[i]);
        char *cl = strchr(nm, ':'); if (cl) { *cl = 0; n = atoi(cl + 1); }
        if (elf_sym_addr(&ei, nm, &a)) { printf("%s: no symbol\n", nm); continue; }
        printf("%s =", nm);
        for (int k = 0; k < n; k++) printf(" %u", mem_rd(&m, a + 4u * (uint32_t)k, 4));
        printf("\n");
    }
    if (json) {
        printf("{\"exit\":%s,\"cycles\":%llu,\"stall\":%llu,\"cache\":\"%s\",\"mhz\":%g", done ? "true" : "false",
               (unsigned long long)wall, (unsigned long long)c.stall_total, cmode, mhz);
        if (callsym)
            printf(",\"call\":\"%s\",\"calls\":%zu,\"first\":%llu,\"min\":%llu,\"avg\":%.1f,\"max\":%llu,\"max_at\":%zu,\"over\":%llu",
                   callsym, ncall, (unsigned long long)(ncall ? calls[0].cyc : 0), (unsigned long long)mn,
                   nst ? (double)sum / (double)nst : 0.0, (unsigned long long)mx, imx, (unsigned long long)over);
        printf("}\n");
    }
    return done ? 0 : 2;
}
