#include "logger.h"
#include "utils.h"

#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static FILE *log_dosyasi;
static int   sessiz_mod;
static pthread_mutex_t log_kilidi = PTHREAD_MUTEX_INITIALIZER;

static const char *etiketler[] = {
    "URETIM ", "TUKETIM", "KILIT  ", "CEKISME", "BLOKE  ", "DEADLOCK", "SISTEM "
};

int log_baslat(const char *dosya, int sessiz)
{
    sessiz_mod = sessiz;
    log_dosyasi = fopen(dosya, "w");
    if (!log_dosyasi) {
        fprintf(stderr, "hata: log dosyası açılamadı %s: %s\n", dosya, strerror(errno));
        return -1;
    }
    // her satırda diske gitmesin yoksa ölçümler bozuluyor
    setvbuf(log_dosyasi, NULL, _IOFBF, 1 << 20);
    return 0;
}

// satırı önce kendi belleğimizde hazırlayıp tek seferde yazıyoruz
// saati kilidin içinde okuyoruz ki satırların zamanı hep ileri gitsin
static void satir_yaz(LogTuru tur, int terminale, const char *bicim, va_list arg)
{
    char mesaj[1024];
    vsnprintf(mesaj, sizeof mesaj, bicim, arg);

    pthread_mutex_lock(&log_kilidi);
    double t = simdi_ms();
    if (log_dosyasi)
        fprintf(log_dosyasi, "[%10.3f ms] [%s] %s\n", t, etiketler[tur], mesaj);
    if (terminale)
        printf("[%10.3f ms] [%s] %s\n", t, etiketler[tur], mesaj);
    pthread_mutex_unlock(&log_kilidi);
}

void log_yaz(LogTuru tur, const char *bicim, ...)
{
    va_list arg;
    va_start(arg, bicim);
    satir_yaz(tur, !sessiz_mod || tur >= LOG_BLOKE, bicim, arg);
    va_end(arg);
}

// terminali boğacak ayrıntılar için sadece dosyaya yazar
// sessiz mod kapalıysa terminale de basılır
void log_dosyaya(LogTuru tur, const char *bicim, ...)
{
    va_list arg;
    va_start(arg, bicim);
    satir_yaz(tur, !sessiz_mod, bicim, arg);
    va_end(arg);
}

void log_kapat(void)
{
    if (log_dosyasi) {
        fclose(log_dosyasi);
        log_dosyasi = NULL;
    }
}
