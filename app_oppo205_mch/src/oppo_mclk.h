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
void oppo_mclk_counter_init(void);
unsigned oppo_mclk_counter_ready(void);
void oppo_irq_init(void);
void oppo_mclk_sel_init(void);
int oppo_mclk_select48(int want48);
void oppo_mclk_input(unsigned input);
void oppo_board_source(unsigned src);
void oppo_board_pcm(unsigned pcm);
unsigned oppo_pcm_writes(void);
int oppo_source_known(void);
void oppo_mclk_format(int want48, int dsd);
unsigned oppo_mclk_wait_family(int want48);
void oppo_irq_set(unsigned asserted);
#ifndef __XC__
void oppo_flash_layout(char *s, unsigned len);
#else
void oppo_flash_layout(char s[], unsigned len);
#endif
#ifndef __XC__
void oppo_diag3_report(char *s, unsigned len);
#else
void oppo_diag3_report(char s[], unsigned len);
#endif
#ifndef __XC__
void oppo_force_test(char *report, unsigned len);
#else
void oppo_force_test(char report[], unsigned len);
#endif
unsigned oppo_format_seq(void);
void oppo_format_bump(void);
#endif
