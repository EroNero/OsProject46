#ifdef _WIN32

#include "compat.h"

#include <process.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct {
    void *(*fn)(void *);
    void *arg;
} ThreadBaslat;

static unsigned __stdcall thread_sarmal(void *p)
{
    ThreadBaslat b = *(ThreadBaslat *)p;
    free(p);
    (void)b.fn(b.arg);
    return 0;
}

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

    uintptr_t h = _beginthreadex(NULL, 0, thread_sarmal, b, 0, NULL);
    if (h == 0) {
        int err = errno ? errno : EAGAIN;
        free(b);
        return err;
    }
    *tid = (HANDLE)h;
    return 0;
}

int pthread_join(pthread_t tid, void **ret)
{
    (void)ret;
    WaitForSingleObject(tid, INFINITE);
    CloseHandle(tid);
    return 0;
}

int pthread_mutex_init(pthread_mutex_t *m, const void *attr)
{
    (void)attr;
    InitializeSRWLock(&m->srw);
    InitializeConditionVariable(&m->cv);
    m->locked = 0;
    return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *m)
{
    (void)m;
    return 0;
}

int pthread_mutex_lock(pthread_mutex_t *m)
{
    AcquireSRWLockExclusive(&m->srw);
    while (m->locked)
        SleepConditionVariableSRW(&m->cv, &m->srw, INFINITE, 0);
    m->locked = 1;
    ReleaseSRWLockExclusive(&m->srw);
    return 0;
}

int pthread_mutex_trylock(pthread_mutex_t *m)
{
    AcquireSRWLockExclusive(&m->srw);
    int r = m->locked ? EBUSY : 0;
    if (!m->locked)
        m->locked = 1;
    ReleaseSRWLockExclusive(&m->srw);
    return r;
}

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

int pthread_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *son)
{
    AcquireSRWLockExclusive(&m->srw);
    m->locked = 0;
    WakeConditionVariable(&m->cv);

    DWORD rem = kalan_ms(son);
    BOOL ok = rem > 0 ? SleepConditionVariableSRW(c, &m->srw, rem, 0) : FALSE;
    int zaman_asimi = !ok && (rem == 0 || GetLastError() == ERROR_TIMEOUT);

    while (m->locked)
        SleepConditionVariableSRW(&m->cv, &m->srw, INFINITE, 0);
    m->locked = 1;
    ReleaseSRWLockExclusive(&m->srw);
    return zaman_asimi ? ETIMEDOUT : 0;
}

#else
typedef int compat_unused_tu;
#endif
