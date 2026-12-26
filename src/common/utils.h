#ifndef UTILS_H
#define UTILS_H

#include "compat.h"
#include <time.h>

// program açık mı bilgisi ctrl c gelince de 0 oluyor
int  calisiyor_mu(void);
void sistemi_durdur(void);

void   saat_baslat(void);
double simdi_ms(void);              // program başından beri geçen süre
double cpu_ms(void);                // sürecin harcadığı işlemci süresi

void uyku_ms(int ms);
void ileri_zaman(struct timespec *ts, int ms);

#endif
