#ifndef LOGGER_H
#define LOGGER_H

#include "compat.h"

typedef enum {
    LOG_URETIM,
    LOG_TUKETIM,
    LOG_KILIT,
    LOG_CEKISME,
    LOG_BLOKE,
    LOG_KILITLENME,
    LOG_SISTEM
} LogTuru;

// sessiz 1 ise terminale sadece önemli olaylar basılır dosyaya hepsi yazılır
int  log_baslat(const char *dosya, int sessiz);
void log_yaz(LogTuru tur, const char *bicim, ...) FMT_PRINTF(2, 3);
void log_dosyaya(LogTuru tur, const char *bicim, ...) FMT_PRINTF(2, 3);
void log_kapat(void);

#endif
