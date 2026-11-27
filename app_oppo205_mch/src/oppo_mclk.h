#ifndef OPPO_MCLK_H
#define OPPO_MCLK_H
/* Start-up survey report (tile 0), at most OPPO_REPORT_LEN - 1 characters; tile 1 adds the I2C pins. The whole USB
 * string must stay under 60 characters (lib_xud's string descriptor buffer is 120 bytes of UTF-16). */
#define OPPO_REPORT_LEN 50
#ifndef __XC__
void oppo_mclk_probe(char *report, unsigned len);
#else
void oppo_mclk_probe(char report[], unsigned len);
#endif
unsigned oppo_mclk_measure_khz(void);
#endif
