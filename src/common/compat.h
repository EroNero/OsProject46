#ifndef COMPAT_H
#define COMPAT_H

// kodun geri kalanı pthread çağırıyor windowsta o çağrılar compat.c dekilere gidiyor
#ifdef _WIN32

// en az windows 7 istiyoruz bazı srw fonksiyonları daha eskisinde yok
#if defined(_WIN32_WINNT) && _WIN32_WINNT < 0x0601
#undef _WIN32_WINNT
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
// windows.h gereksiz bir sürü başlığı da getirmesin
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <errno.h>
#include <time.h>
#include <windows.h>

// eski derleyicilerde bu hata kodları olmayabiliyor
#ifndef ETIMEDOUT
#define ETIMEDOUT 138
#endif
#ifndef EBUSY
#define EBUSY 16
#endif

// log_yaz a yanlış parametre verirsek gcc uyarsın diye msvc bunu bilmiyor
#ifdef __GNUC__
#define FMT_PRINTF(a, b) __attribute__((format(printf, a, b)))
#else
#define FMT_PRINTF(a, b)
#endif

typedef HANDLE pthread_t;

// asıl kilit locked değişkeni srw onu koruyor cv de bekleyenleri uyutuyor
typedef struct {
    SRWLOCK            srw;
    CONDITION_VARIABLE cv;
    int                locked;
} pthread_mutex_t;

// srw ve koşul değişkeninin başlangıç hali zaten sıfır
#define PTHREAD_MUTEX_INITIALIZER {0}

typedef CONDITION_VARIABLE pthread_cond_t;

// sadece projede kullandığımız fonksiyonlar var isimleri ve dönüşleri pthread ile aynı
int pthread_create(pthread_t *tid, const void *attr, void *(*fn)(void *), void *arg);
int pthread_join(pthread_t tid, void **ret);

int pthread_mutex_init(pthread_mutex_t *m, const void *attr);
int pthread_mutex_destroy(pthread_mutex_t *m);
int pthread_mutex_lock(pthread_mutex_t *m);
int pthread_mutex_trylock(pthread_mutex_t *m);
// son süre değil bitiş saati ileri_zaman ile hesaplanıyor
int pthread_mutex_timedlock(pthread_mutex_t *m, const struct timespec *son);
int pthread_mutex_unlock(pthread_mutex_t *m);

int pthread_cond_init(pthread_cond_t *c, const void *attr);
int pthread_cond_destroy(pthread_cond_t *c);
int pthread_cond_signal(pthread_cond_t *c);
int pthread_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *son);

#else

// linuxta gerçek pthread var ek bir şey gerekmiyor
#include <pthread.h>
#define FMT_PRINTF(a, b) __attribute__((format(printf, a, b)))

// macosta bu fonksiyon yok compat.c de kendimiz yazdık
#ifdef __APPLE__
int pthread_mutex_timedlock(pthread_mutex_t *m, const struct timespec *son);
#endif

#endif

#endif
