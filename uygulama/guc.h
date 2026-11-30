/*
 * guc.h - 5V hattının izlenmesi ve güç kesintisinin algılanması (tasarim.md §8, ölçüm D6, test T10)
 *
 * ADC2 (PC1, 1/2 gerilim bölücü) sürekli ölçer; analog watchdog eşiğin altına inince kesme gelir.
 * Karar hemen verilmez: 3 ms boyunca düşük kalırsa gerçek kesinti sayılır (geçici düşüşler elenir).
 */
#ifndef GUC_H
#define GUC_H

#include <stdint.h>

#define GUC_NORMAL   0u
#define GUC_SUPHE    1u      /* watchdog alarm verdi, doğrulanıyor */
#define GUC_KESIK    2u      /* 3 ms boyunca düşük kaldı: gerçek kesinti */

void     guc_baslat(void);           /* eşiği ayarlar, ADC2'yi sürekli ölçüme başlatır */
void     guc_awd_isr(void);          /* ADC2 analog watchdog kesmesinden */
void     guc_izle_1ms(void);         /* TIM6 kesmesinden, her 1 ms */

uint8_t  guc_durum(void);            /* GUC_NORMAL / GUC_SUPHE / GUC_KESIK */
uint32_t guc_kesinti_ms(void);       /* kesintinin doğrulandığı an (HAL_GetTick) */
uint32_t guc_gecici_dusus(void);     /* filtrelenen (gerçek kesinti sayılmayan) düşüş sayısı */
uint32_t hat5v_mv(void);             /* 5V hattının son ölçülen değeri, mV */

#endif /* GUC_H */
