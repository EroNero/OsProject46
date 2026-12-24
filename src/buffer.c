#include "buffer.h"
#include "logger.h"
#include "sync.h"
#include "utils.h"

#include <stdlib.h>

int tampon_baslat(Tampon *t)
{
    t->ogeler = calloc((size_t)t->boyut, sizeof *t->ogeler);
    if (!t->ogeler)
        return -1;
    t->sahip = YOK;
    if (pthread_mutex_init(&t->kilit, NULL) != 0 ||
        pthread_cond_init(&t->yer_var, NULL) != 0 ||
        pthread_cond_init(&t->veri_var, NULL) != 0)
        return -1;
    return 0;
}

void tampon_yok_et(Tampon *t)
{
    pthread_mutex_destroy(&t->kilit);
    pthread_cond_destroy(&t->yer_var);
    pthread_cond_destroy(&t->veri_var);
    free(t->ogeler);
    t->ogeler = NULL;
}

int tampon_dolu_mu(const Tampon *t)
{
    return atomic_load(&t->adet) == t->boyut;
}

int tampon_bos_mu(const Tampon *t)
{
    return atomic_load(&t->adet) == 0;
}

void tampon_koy(Tampon *t, IsParcacigi *ip, int deger)
{
    t->ogeler[t->son] = (Oge){ deger, simdi_ms() };
    t->son = (t->son + 1) % t->boyut;
    int adet = atomic_fetch_add(&t->adet, 1) + 1;

    t->eklenen++;
    t->eklenen_toplam += deger;
    ip->uretilen++;
    log_yaz(LOG_URETIM, "%s, %s tamponuna %d ekledi [%d/%d]",
            ip->ad, t->ad, deger, adet, t->boyut);
    // veri bekleyen bir kişiyi uyandır
    pthread_cond_signal(&t->veri_var);
}

int tampon_al(Tampon *t, IsParcacigi *ip)
{
    Oge oge = t->ogeler[t->bas];
    t->bas = (t->bas + 1) % t->boyut;
    int adet = atomic_fetch_sub(&t->adet, 1) - 1;

    t->cikarilan++;
    t->cikarilan_toplam += oge.deger;
    t->kalis_ms += simdi_ms() - oge.giris_ms;
    ip->tuketilen++;
    log_yaz(LOG_TUKETIM, "%s, %s tamponundan %d aldı [%d/%d]",
            ip->ad, t->ad, oge.deger, adet, t->boyut);
    // yer bekleyen bir kişiyi uyandır
    pthread_cond_signal(&t->yer_var);
    return oge.deger;
}

int tampon_ekle(Sistem *s, IsParcacigi *ip, int no, int deger)
{
    if (kilit_al(s, ip, no) != 0)
        return -1;
    int sonuc = yer_bekle(s, ip, no);
    if (sonuc == 0)
        tampon_koy(&s->tamponlar[no], ip, deger);
    kilit_birak(s, ip, no);
    return sonuc;
}

int tampon_cikar(Sistem *s, IsParcacigi *ip, int no, int *deger)
{
    if (kilit_al(s, ip, no) != 0)
        return -1;
    int sonuc = veri_bekle(s, ip, no);
    if (sonuc == 0)
        *deger = tampon_al(&s->tamponlar[no], ip);
    kilit_birak(s, ip, no);
    return sonuc;
}
