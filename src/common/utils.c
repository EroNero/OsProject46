#include "utils.h"

#include <stdatomic.h>

#define UYKU_DILIMI_MS 100

static atomic_int calisiyor = 1;
static struct timespec baslangic;

int calisiyor_mu(void)
{
    return atomic_load(&calisiyor);
}

// sinyal içinden de çağrılıyor o yüzden atomik yazmaktan başka iş yapmıyor
void sistemi_durdur(void)
{
    atomic_store(&calisiyor, 0);
}

void saat_baslat(void)
{
    clock_gettime(CLOCK_MONOTONIC, &baslangic);
}

double simdi_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - baslangic.tv_sec) * 1000.0 +
           (t.tv_nsec - baslangic.tv_nsec) / 1e6;
}

double cpu_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

// sleep saniyeyle çalışıyor bize ms lazım o yüzden nanosleep var
// uzun uykuları parça parça uyuyoruz ki program kapanırken beklemeyelim
void uyku_ms(int ms)
{
    while (ms > 0 && calisiyor_mu()) {
        int dilim = ms < UYKU_DILIMI_MS ? ms : UYKU_DILIMI_MS;
        struct timespec ts = { dilim / 1000, (dilim % 1000) * 1000000L };
        nanosleep(&ts, NULL);
        ms -= dilim;
    }
}

// pthread timed fonksiyonları süre değil bitiş saati istiyor
void ileri_zaman(struct timespec *ts, int ms)
{
    clock_gettime(CLOCK_REALTIME, ts);
    ts->tv_sec  += ms / 1000;
    ts->tv_nsec += (ms % 1000) * 1000000L;
    if (ts->tv_nsec >= 1000000000L) {
        ts->tv_sec++;
        ts->tv_nsec -= 1000000000L;
    }
}
