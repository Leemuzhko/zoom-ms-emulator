/* AM5708 peripherals for the C66x DSP1 (board g11) */
#ifndef C6X_AM57_H
#define C6X_AM57_H
#include <stdint.h>
#include <stdio.h>
struct c6x_sys;
uint32_t am57_read(struct c6x_sys *s, uint32_t addr);
void am57_write(struct c6x_sys *s, uint32_t addr, uint32_t val);
void am57_tick(struct c6x_sys *s);
uint64_t am57_next_event(struct c6x_sys *s);
int am57_spi_dma(struct c6x_sys *s, int inst, int ch, uint32_t *tx, uint32_t *rx);
void am57_host_midi(struct c6x_sys *s, const uint8_t *m, int n);
int am57_screen(struct c6x_sys *s, uint8_t *pix, int maxpix, int *w, int *h);
void am57_report(struct c6x_sys *s, FILE *f);
#endif
