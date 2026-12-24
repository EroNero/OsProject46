#ifndef DEADLOCK_H
#define DEADLOCK_H

#include "types.h"

// program çalışmadan önce tampon bağlantılarında döngü var mı diye bakar
void yapisal_dongu_analizi(const Sistem *s);

// arka planda sürekli kilitlenme arayan iş parçacığı arg Sistem işaretçisi
void *dedektor_calis(void *arg);

#endif
