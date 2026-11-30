/*
 * uygulama.h - Kara kutu uygulaması: örnekleme (kesme) -> ring buffer -> KKFS (ana döngü)
 */
#ifndef UYGULAMA_H
#define UYGULAMA_H

void uygulama_baslat(void);   /* main.c: CubeMX başlatmalarından sonra bir kez */
void uygulama_dongu(void);    /* main.c: while (1) içinde sürekli */

#endif /* UYGULAMA_H */
