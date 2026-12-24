#include "sync.h"
#include "buffer.h"
#include "logger.h"
#include "utils.h"

#include <errno.h>
#include <string.h>

// beklerken arada uyanıp kurban seçildik mi program kapandı mı diye bakıyoruz
#define BEKLEME_DILIMI_MS 20

static int vazgecmeli(IsParcacigi *ip)
{
    return !calisiyor_mu() || atomic_load(&ip->kurban);
}

static void istatistige_ekle(IsParcacigi *ip, double *toplam, double bas)
{
    double gecen = simdi_ms() - bas;
    *toplam += gecen;
    ip->bekleme_sayisi++;
    if (gecen > ip->en_uzun_ms)
        ip->en_uzun_ms = gecen;
}

static void beklemeye_gec(IsParcacigi *ip, Durum durum, int no, double bas)
{
    ip->durum = durum;
    ip->beklenen = no;
    ip->bekleme_basi = bas;
    ip->uyarildi = 0;
}

int kilit_al(Sistem *s, IsParcacigi *ip, int no)
{
    Tampon *t = &s->tamponlar[no];
    int bekledi = 0;

    // önce beklemeden deniyoruz boşsa hiç oyalanmadan alırız
    int r = pthread_mutex_trylock(&t->kilit);
    if (r == EBUSY) {
        double bas = simdi_ms();
        bekledi = 1;

        pthread_mutex_lock(&s->durum_kilidi);
        beklemeye_gec(ip, DURUM_KILIT_BEKLIYOR, no, bas);
        t->cekisme++;
        if (++t->kilit_bekleyen > t->en_cok_bekleyen)
            t->en_cok_bekleyen = t->kilit_bekleyen;
        pthread_mutex_unlock(&s->durum_kilidi);
        log_yaz(LOG_KILIT, "İş parçacığı %s, %s kilidini bekliyor", ip->ad, t->ad);

        do {
            struct timespec son;
            ileri_zaman(&son, BEKLEME_DILIMI_MS);
            r = pthread_mutex_timedlock(&t->kilit, &son);
        } while (r == ETIMEDOUT && !vazgecmeli(ip));
        istatistige_ekle(ip, &ip->kilit_bekleme_ms, bas);
    }

    // sahip bilgisini kilidi aldıktan sonra yazıyoruz
    // yani tabloda sahip görünen gerçekten sahiptir
    pthread_mutex_lock(&s->durum_kilidi);
    ip->durum = DURUM_CALISIYOR;
    if (bekledi)
        t->kilit_bekleyen--;
    if (r == 0)
        t->sahip = ip->no;
    pthread_mutex_unlock(&s->durum_kilidi);

    if (r == ETIMEDOUT) {
        log_yaz(LOG_KILIT, "İş parçacığı %s, %s kilidini beklemekten vazgeçti", ip->ad, t->ad);
        return -1;
    }
    if (r != 0) {
        log_yaz(LOG_SISTEM, "%s kilidi alınamadı: %s", t->ad, strerror(r));
        sistemi_durdur();
        return -1;
    }

    // karşılıklı dışlama testi içeride bizden başkası varsa burada yakalanır
    if (++t->icerideki != 1)
        t->ihlal++;
    log_yaz(LOG_KILIT, "İş parçacığı %s, %s kilidini aldı", ip->ad, t->ad);
    return 0;
}

void kilit_birak(Sistem *s, IsParcacigi *ip, int no)
{
    Tampon *t = &s->tamponlar[no];

    log_yaz(LOG_KILIT, "İş parçacığı %s, %s kilidini bıraktı", ip->ad, t->ad);
    t->icerideki--;

    // önce tablodan siliyoruz sonra gerçekten bırakıyoruz
    pthread_mutex_lock(&s->durum_kilidi);
    t->sahip = YOK;
    pthread_mutex_unlock(&s->durum_kilidi);
    pthread_mutex_unlock(&t->kilit);
}

static int kosul_bekle(Sistem *s, IsParcacigi *ip, int no, Durum durum)
{
    Tampon *t = &s->tamponlar[no];
    int yer_icin = durum == DURUM_YER_BEKLIYOR;
    int (*engel_var)(const Tampon *) = yer_icin ? tampon_dolu_mu : tampon_bos_mu;
    pthread_cond_t *kosul = yer_icin ? &t->yer_var : &t->veri_var;

    if (!engel_var(t))
        return 0;

    double bas = simdi_ms();
    log_yaz(LOG_KILIT, "İş parçacığı %s, %s tamponu %s olduğu için bekliyor (kilit bırakıldı)",
            ip->ad, t->ad, yer_icin ? "dolu" : "boş");
    pthread_mutex_lock(&s->durum_kilidi);
    beklemeye_gec(ip, durum, no, bas);
    t->sahip = YOK;
    pthread_mutex_unlock(&s->durum_kilidi);

    // if değil while çünkü uyandığımızda başkası bizden önce davranmış olabilir
    while (engel_var(t) && !vazgecmeli(ip)) {
        struct timespec son;
        ileri_zaman(&son, BEKLEME_DILIMI_MS);
        t->icerideki--;
        pthread_cond_timedwait(kosul, &t->kilit, &son);
        if (++t->icerideki != 1)
            t->ihlal++;
    }

    pthread_mutex_lock(&s->durum_kilidi);
    ip->durum = DURUM_CALISIYOR;
    t->sahip = ip->no;
    pthread_mutex_unlock(&s->durum_kilidi);

    istatistige_ekle(ip, &ip->tampon_bekleme_ms, bas);
    log_yaz(LOG_KILIT, "İş parçacığı %s uyandı, %s kilidini geri aldı", ip->ad, t->ad);
    return engel_var(t) ? -1 : 0;
}

int yer_bekle(Sistem *s, IsParcacigi *ip, int no)
{
    return kosul_bekle(s, ip, no, DURUM_YER_BEKLIYOR);
}

int veri_bekle(Sistem *s, IsParcacigi *ip, int no)
{
    return kosul_bekle(s, ip, no, DURUM_VERI_BEKLIYOR);
}
