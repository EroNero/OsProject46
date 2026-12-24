#include "stats.h"
#include "utils.h"

#include <stdio.h>

static const char *tur_adi[] = { "üretici", "tüketici", "aktarıcı" };

static void ip_tablosu(const Sistem *s, double gecen_ms)
{
    // türkçe harfler iki bayt tuttuğu için başlık hizası elle ayarlı
    printf("\n--- iş parçacıkları ---\n");
    printf("ad    tür         üretim  tüketim  kilit bek.(ms)  tampon bek.(ms)  ort.bek.(ms)  en uzun(ms)  bloke%%\n");
    for (int i = 0; i < s->ip_sayisi; i++) {
        const IsParcacigi *ip = &s->ipler[i];
        double toplam = ip->kilit_bekleme_ms + ip->tampon_bekleme_ms;
        long islem = ip->uretilen > ip->tuketilen ? ip->uretilen : ip->tuketilen;
        printf("%-5s %-*s %7ld  %7ld  %14.1f  %15.1f  %12.3f  %11.1f  %6.1f\n",
               ip->ad, ip->tur == IP_AKTARICI ? 13 : 12,
               tur_adi[ip->tur], ip->uretilen, ip->tuketilen,
               ip->kilit_bekleme_ms, ip->tampon_bekleme_ms,
               islem ? toplam / islem : 0, ip->en_uzun_ms, 100 * toplam / gecen_ms);
    }
}

static void tampon_tablosu(const Sistem *s, double gecen_ms)
{
    printf("\n--- tamponlar ---\n");
    for (int i = 0; i < s->tampon_sayisi; i++) {
        const Tampon *t = &s->tamponlar[i];
        // hala tamponda duranlar kalis_ms içinde yok doluluk için onları da ekliyoruz
        double toplam_kalis = t->kalis_ms;
        for (int k = 0; k < atomic_load(&t->adet); k++)
            toplam_kalis += simdi_ms() - t->ogeler[(t->bas + k) % t->boyut].giris_ms;
        printf("%s[%d]: giren %ld, çıkan %ld, kalan %d, ortalama doluluk %.2f, "
               "öğe başına kalış %.2f ms, kilit çekişmesi %ld, aynı anda en çok %d bekleyen\n",
               t->ad, t->boyut, t->eklenen, t->cikarilan, atomic_load(&t->adet),
               toplam_kalis / gecen_ms, t->cikarilan ? t->kalis_ms / t->cikarilan : 0,
               t->cekisme, t->en_cok_bekleyen);
    }
}

static int tampon_saglam_mi(const Tampon *t)
{
    long long kalan_toplam = 0;
    int adet = atomic_load(&t->adet);
    for (int i = 0; i < adet; i++)
        kalan_toplam += t->ogeler[(t->bas + i) % t->boyut].deger;

    return t->eklenen == t->cikarilan + adet &&
           t->eklenen_toplam == t->cikarilan_toplam + kalan_toplam &&
           t->ihlal == 0;
}

int ozet_bas(const Sistem *s, double gecen_ms, double harcanan_cpu_ms)
{
    long uretilen = 0, biten = 0, elde = 0, geri = 0, kalan = 0;
    long bekleme_sayisi = 0, islem = 0;
    double p_bekleme = 0, c_bekleme = 0;
    long p_islem = 0, c_islem = 0;
    int hata = 0;

    for (int i = 0; i < s->ip_sayisi; i++) {
        const IsParcacigi *ip = &s->ipler[i];
        double bekleme = ip->kilit_bekleme_ms + ip->tampon_bekleme_ms;
        if (ip->tur == IP_URETICI) {
            uretilen += ip->uretilen;
            p_islem += ip->uretilen;
            p_bekleme += bekleme;
        } else {
            c_islem += ip->tuketilen;
            c_bekleme += bekleme;
            if (ip->tur == IP_TUKETICI)
                biten += ip->tuketilen;
        }
        islem += ip->uretilen + ip->tuketilen;
        elde += ip->elde_kalan;
        geri += ip->geri_alma;
        bekleme_sayisi += ip->bekleme_sayisi;
    }
    for (int i = 0; i < s->tampon_sayisi; i++)
        kalan += atomic_load(&s->tamponlar[i].adet);

    double sn = gecen_ms / 1000;
    printf("\n================ ÖZET ================\n");
    printf("çalışma süresi           : %.2f sn\n", sn);
    printf("üretilen / biten öğe     : %ld / %ld\n", uretilen, biten);
    printf("verim (biten öğe)        : %.2f öğe/sn\n", biten / sn);
    printf("tampon işlemi            : %.2f işlem/sn\n", islem / sn);
    printf("ort. üretici beklemesi   : %.3f ms/öğe\n", p_islem ? p_bekleme / p_islem : 0);
    printf("ort. tüketici beklemesi  : %.3f ms/öğe\n", c_islem ? c_bekleme / c_islem : 0);
    printf("toplam bloke süresi      : %.1f ms (%ld bekleme, iş parçacığı başına %%%.1f)\n",
           p_bekleme + c_bekleme, bekleme_sayisi,
           100 * (p_bekleme + c_bekleme) / (gecen_ms * s->ip_sayisi));
    printf("1 sn üstü bloke olma     : %ld kez\n", s->uzun_bloke_sayisi);
    printf("CPU kullanımı            : %%%.2f (tek çekirdeğe göre)\n",
           100 * harcanan_cpu_ms / gecen_ms);
    printf("kilitlenme sayısı        : %ld (%.2f kez/dk), %ld geri alma\n",
           s->kilitlenme_sayisi, s->kilitlenme_sayisi * 60 / sn, geri);
    if (s->kilitlenme_sayisi)
        printf("tespit gecikmesi         : ort. %.1f ms, en uzun %.1f ms\n",
               s->tespit_toplam_ms / s->kilitlenme_sayisi, s->tespit_en_uzun_ms);

    ip_tablosu(s, gecen_ms);
    tampon_tablosu(s, gecen_ms);

    printf("\n--- doğruluk kontrolü ---\n");
    for (int i = 0; i < s->tampon_sayisi; i++) {
        const Tampon *t = &s->tamponlar[i];
        int saglam = tampon_saglam_mi(t);
        printf("%s tamponu: sayı ve toplam eşitliği %s, karşılıklı dışlama ihlali %ld\n",
               t->ad, saglam ? "TAMAM" : "HATALI", t->ihlal);
        hata |= !saglam;
    }
    // üretilen her şey ya bitti ya tamponda ya da kapanırken birinin elindeydi
    int dengeli = uretilen == biten + kalan + elde;
    printf("genel denge: üretilen %ld = biten %ld + tamponda %ld + elde %ld -> %s\n",
           uretilen, biten, kalan, elde, dengeli ? "TAMAM" : "HATALI");
    return hata || !dengeli ? -1 : 0;
}
