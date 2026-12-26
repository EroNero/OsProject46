// windowsta pthread yok o yüzden kullandığımız fonksiyonları burada kendimiz yazdık
// linuxta bu kısım derlenmiyor gerçek pthread kullanılıyor
#ifdef _WIN32

#include "compat.h"

#include <process.h>
#include <stdint.h>
#include <stdlib.h>

// _beginthreadex tek parametre veriyor o yüzden fonksiyonla argümanını birlikte taşıyoruz
typedef struct {
    void *(*fn)(void *);
    void *arg;
} ThreadBaslat;

// windowsun istediği fonksiyon tipi pthreadinkinden farklı araya bu giriyor
static unsigned __stdcall thread_sarmal(void *p)
{
    ThreadBaslat b = *(ThreadBaslat *)p;
    free(p);
    (void)b.fn(b.arg);
    return 0;
}

// bitiş saatine kaç ms kaldığını bulur çünkü windows saat değil süre istiyor
// ileri_zaman ile aynı sayacı okuyor yoksa iki saat birbirini tutmaz
static DWORD kalan_ms(const struct timespec *son)
{
    LARGE_INTEGER simdi, frekans;
    QueryPerformanceFrequency(&frekans);
    QueryPerformanceCounter(&simdi);

    long long sn = simdi.QuadPart / frekans.QuadPart;
    long long kalan_tick = simdi.QuadPart % frekans.QuadPart;
    long long simdi_ns = sn * 1000000000LL + (kalan_tick * 1000000000LL) / frekans.QuadPart;
    long long son_ns = (long long)son->tv_sec * 1000000000LL + (long long)son->tv_nsec;
    long long fark_ns = son_ns - simdi_ns;

    if (fark_ns <= 0)
        return 0;
    // yukarı yuvarlıyoruz yoksa 1 ms den az kalınca 0 çıkar ve erken vazgeçeriz
    return (DWORD)((fark_ns + 999999LL) / 1000000LL);
}

int pthread_create(pthread_t *tid, const void *attr, void *(*fn)(void *), void *arg)
{
    (void)attr;
    ThreadBaslat *b = malloc(sizeof *b);
    if (!b)
        return ENOMEM;
    b->fn = fn;
    b->arg = arg;

    // CreateThread yerine bunu kullanıyoruz c kütüphanesini de iş parçacığına hazırlıyor
    uintptr_t h = _beginthreadex(NULL, 0, thread_sarmal, b, 0, NULL);
    if (h == 0) {
        int err = errno ? errno : EAGAIN;
        free(b);
        return err;
    }
    *tid = (HANDLE)h;
    return 0;
}

// dönüş değerini hiçbir yerde kullanmıyoruz o yüzden ret boş kalıyor
int pthread_join(pthread_t tid, void **ret)
{
    (void)ret;
    WaitForSingleObject(tid, INFINITE);
    CloseHandle(tid);
    return 0;
}

// windowsun srw kilidinde süreli bekleme yok ama bize timedlock lazım
// o yüzden asıl kilit locked değişkeni srw sadece onu koruyor
int pthread_mutex_init(pthread_mutex_t *m, const void *attr)
{
    (void)attr;
    InitializeSRWLock(&m->srw);
    InitializeConditionVariable(&m->cv);
    m->locked = 0;
    return 0;
}

// srw kilidi ve koşul değişkeni windowsta ayrıca silinmiyor
int pthread_mutex_destroy(pthread_mutex_t *m)
{
    (void)m;
    return 0;
}

int pthread_mutex_lock(pthread_mutex_t *m)
{
    AcquireSRWLockExclusive(&m->srw);
    // uyurken srw bırakılıyor uyanınca geri alınıyor
    // while çünkü biz uyanana kadar kilidi başkası kapmış olabilir
    while (m->locked)
        SleepConditionVariableSRW(&m->cv, &m->srw, INFINITE, 0);
    m->locked = 1;
    ReleaseSRWLockExclusive(&m->srw);
    return 0;
}

// kilit doluysa hiç beklemeden EBUSY döner
int pthread_mutex_trylock(pthread_mutex_t *m)
{
    AcquireSRWLockExclusive(&m->srw);
    int r = m->locked ? EBUSY : 0;
    if (!m->locked)
        m->locked = 1;
    ReleaseSRWLockExclusive(&m->srw);
    return r;
}

// kilidi en geç verilen saate kadar bekler alamazsa ETIMEDOUT döner
int pthread_mutex_timedlock(pthread_mutex_t *m, const struct timespec *son)
{
    AcquireSRWLockExclusive(&m->srw);
    while (m->locked) {
        DWORD rem = kalan_ms(son);
        if (rem == 0) {
            ReleaseSRWLockExclusive(&m->srw);
            return ETIMEDOUT;
        }
        if (!SleepConditionVariableSRW(&m->cv, &m->srw, rem, 0) &&
            GetLastError() == ERROR_TIMEOUT) {
            // süre bitti ama kilit tam o anda boşaldıysa yine de alıyoruz
            if (!m->locked)
                break;
            ReleaseSRWLockExclusive(&m->srw);
            return ETIMEDOUT;
        }
    }
    m->locked = 1;
    ReleaseSRWLockExclusive(&m->srw);
    return 0;
}

// kilidi boşa çıkarır ve bekleyenlerden birini uyandırır
int pthread_mutex_unlock(pthread_mutex_t *m)
{
    AcquireSRWLockExclusive(&m->srw);
    m->locked = 0;
    WakeConditionVariable(&m->cv);
    ReleaseSRWLockExclusive(&m->srw);
    return 0;
}

int pthread_cond_init(pthread_cond_t *c, const void *attr)
{
    (void)attr;
    InitializeConditionVariable(c);
    return 0;
}

int pthread_cond_destroy(pthread_cond_t *c)
{
    (void)c;
    return 0;
}

int pthread_cond_signal(pthread_cond_t *c)
{
    WakeConditionVariable(c);
    return 0;
}

// kilidi bırakıp sinyal bekler dönmeden önce kilidi geri alır
int pthread_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *son)
{
    // srw elimizdeyken bırakıyoruz ki uykuya geçene kadar kimse araya giremesin
    // yoksa o arada gelen sinyali kaçırırdık
    AcquireSRWLockExclusive(&m->srw);
    m->locked = 0;
    WakeConditionVariable(&m->cv);

    DWORD rem = kalan_ms(son);
    BOOL ok = rem > 0 ? SleepConditionVariableSRW(c, &m->srw, rem, 0) : FALSE;
    int zaman_asimi = !ok && (rem == 0 || GetLastError() == ERROR_TIMEOUT);

    // süre dolmuş olsa bile kilidi almadan dönmüyoruz gerçek pthread de böyle
    while (m->locked)
        SleepConditionVariableSRW(&m->cv, &m->srw, INFINITE, 0);
    m->locked = 1;
    ReleaseSRWLockExclusive(&m->srw);
    return zaman_asimi ? ETIMEDOUT : 0;
}

#elif defined(__APPLE__)

#include "compat.h"

#include <errno.h>
#include <time.h>

#define DENEME_ARALIGI_NS 100000L   // 0.1 ms

// macosta pthread var ama timedlock yok o yüzden sadece onu yazıyoruz
// kilidi kısa aralıklarla deniyoruz arada uyuduğumuz için işlemciyi boşuna yormuyor
int pthread_mutex_timedlock(pthread_mutex_t *m, const struct timespec *son)
{
    int r;
    while ((r = pthread_mutex_trylock(m)) == EBUSY) {
        // ileri_zaman ile aynı saat olmak zorunda
        struct timespec simdi;
        clock_gettime(CLOCK_REALTIME, &simdi);
        if (simdi.tv_sec > son->tv_sec ||
            (simdi.tv_sec == son->tv_sec && simdi.tv_nsec >= son->tv_nsec))
            return ETIMEDOUT;

        struct timespec ara = { 0, DENEME_ARALIGI_NS };
        nanosleep(&ara, NULL);
    }
    return r;
}

#else
// dosya tamamen boş kalırsa bazı derleyiciler uyarı veriyor
typedef int compat_unused_tu;
#endif
