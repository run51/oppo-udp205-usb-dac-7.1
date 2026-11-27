#ifndef OPPO_MCLK_H
#define OPPO_MCLK_H
#define OPPO_REPORT_LEN 58
#ifndef __XC__
void oppo_mclk_probe(char *report, unsigned len);
#else
void oppo_mclk_probe(char report[], unsigned len);
#endif
int oppo_mclk_select(unsigned mclk);
unsigned oppo_mclk_measure_khz(void);
void oppo_irq_set(unsigned asserted);
#endif
