#ifndef CONFIG_H
#define CONFIG_H

#include "types.h"

// dosyayı okuyup sistemi doldurur hata varsa mesaj basıp -1 döner
int ayar_oku(const char *yol, Sistem *s);

#endif
