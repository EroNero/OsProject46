#include "utils.h"
#include "compat.h"

#include <stdatomic.h>

#define UYKU_DILIMI_MS 100

static atomic_int calisiyor = 1;

int calisiyor_mu(void)
{
    return atomic_load(&calisiyor);
}

// sinyal içinden de çağrılıyor o yüzden atomik yazmaktan başka iş yapmıyor
void sistemi_durdur(void)
{
    atomic_store(&calisiyor, 0);
}

#ifdef _WIN32

static LARGE_INTEGER qpc_frekans;
static LARGE_INTEGER qpc_baslangic;

void saat_baslat(void)
{
    QueryPerformanceFrequency(&qpc_frekans);
    QueryPerformanceCounter(&qpc_baslangic);
}

double simdi_ms(void)
{
    LARGE_INTEGER simdi;
    QueryPerformanceCounter(&simdi);
    return (double)(simdi.QuadPart - qpc_baslangic.QuadPart) * 1000.0 /
           (double)qpc_frekans.QuadPart;
}

double cpu_ms(void)
{
    FILETIME olusturma, cikis, cekirdek, kullanici;
    if (!GetProcessTimes(GetCurrentProcess(), &olusturma, &cikis, &cekirdek, &kullanici))
        return 0.0;
    ULARGE_INTEGER k, u;
    k.LowPart = cekirdek.dwLowDateTime;
    k.HighPart = cekirdek.dwHighDateTime;
    u.LowPart = kullanici.dwLowDateTime;
    u.HighPart = kullanici.dwHighDateTime;
    return (double)(k.QuadPart + u.QuadPart) / 10000.0;
}

// sleep saniyeyle çalışıyor bize ms lazım o yüzden parça parça uyuyoruz
void uyku_ms(int ms)
{
    while (ms > 0 && calisiyor_mu()) {
        int dilim = ms < UYKU_DILIMI_MS ? ms : UYKU_DILIMI_MS;
        Sleep((DWORD)dilim);
        ms -= dilim;
    }
}

void ileri_zaman(struct timespec *ts, int ms)
{
    LARGE_INTEGER simdi, frekans;
    QueryPerformanceFrequency(&frekans);
    QueryPerformanceCounter(&simdi);

    long long sn = simdi.QuadPart / frekans.QuadPart;
    long long kalan_tick = simdi.QuadPart % frekans.QuadPart;
    long long toplam_ns = sn * 1000000000LL +
                          (kalan_tick * 1000000000LL) / frekans.QuadPart +
                          (long long)ms * 1000000LL;
    ts->tv_sec = (time_t)(toplam_ns / 1000000000LL);
    ts->tv_nsec = (long)(toplam_ns % 1000000000LL);
}

#else

static struct timespec baslangic;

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

#endif
