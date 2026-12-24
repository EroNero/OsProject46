#ifndef STATS_H
#define STATS_H

#include "types.h"

// bütün iş parçacıkları bittikten sonra çağrılmalı
// veri kaybı ya da ihlal varsa -1 döner
int ozet_bas(const Sistem *s, double gecen_ms, double harcanan_cpu_ms);

#endif
