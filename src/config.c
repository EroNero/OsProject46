#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SATIR_UZUNLUK 256
#define MAKS_BOYUT    1000000
#define EN_AZ_IP      3

static const char *dosya_adi;

static int hata(int satir, const char *mesaj, const char *deger)
{
    fprintf(stderr, "ayar hatası %s:%d: %s '%s'\n", dosya_adi, satir, mesaj, deger);
    return -1;
}

// yorumları ve bütün boşlukları siler geriye sadece işe yarayan kısım kalır
static void temizle(char *satir)
{
    char *yorum = strstr(satir, "//");
    if (yorum)
        *yorum = '\0';

    char *yaz = satir;
    for (char *oku = satir; *oku; oku++)
        if (!isspace((unsigned char)*oku))
            *yaz++ = *oku;
    *yaz = '\0';
}

static int ad_gecerli(const char *ad)
{
    size_t n = strlen(ad);
    if (n == 0 || n >= AD_UZUNLUK)
        return 0;
    for (size_t i = 0; i < n; i++)
        if (!isalnum((unsigned char)ad[i]) && ad[i] != '_')
            return 0;
    return 1;
}

// atoi hatalı girdiye 0 deyip geçiyor o yüzden strtol
static int sayi_oku(const char *metin, int en_az, int en_cok, int *sonuc)
{
    char *son;
    errno = 0;
    long v = strtol(metin, &son, 10);
    if (son == metin || *son != '\0' || errno || v < en_az || v > en_cok)
        return -1;
    *sonuc = (int)v;
    return 0;
}

static int tampon_bul(const Sistem *s, const char *ad)
{
    for (int i = 0; i < s->tampon_sayisi; i++)
        if (strcmp(s->tamponlar[i].ad, ad) == 0)
            return i;
    return YOK;
}

static int ip_bul(const Sistem *s, const char *ad)
{
    for (int i = 0; i < s->ip_sayisi; i++)
        if (strcmp(s->ipler[i].ad, ad) == 0)
            return i;
    return YOK;
}

// A[22]
static int tampon_satiri(Sistem *s, char *satir, int no)
{
    char *ac = strchr(satir, '[');
    char *kapa = strchr(ac, ']');
    int boyut;

    if (!kapa || kapa[1] != '\0')
        return hata(no, "tampon satırı bozuk", satir);
    *ac = *kapa = '\0';
    if (!ad_gecerli(satir))
        return hata(no, "tampon adı geçersiz", satir);
    if (tampon_bul(s, satir) != YOK)
        return hata(no, "tampon iki kere tanımlanmış", satir);
    if (sayi_oku(ac + 1, 1, MAKS_BOYUT, &boyut) != 0)
        return hata(no, "tampon boyutu geçersiz", ac + 1);
    if (s->tampon_sayisi == MAKS_TAMPON)
        return hata(no, "çok fazla tampon var", satir);

    Tampon *t = &s->tamponlar[s->tampon_sayisi++];
    strcpy(t->ad, satir);
    t->boyut = boyut;
    return 0;
}

// P1>A ya da A>C1 ya da B>C3>A
// ortadaki ad kimse iş parçacığı o sağı solu tampon
static int baglanti_satiri(Sistem *s, char *satir, int no)
{
    char *parca[3];
    int n = 0;

    for (char *p = satir; p; n++) {
        if (n == 3)
            return hata(no, "bağlantı çok uzun", satir);
        parca[n] = p;
        p = strchr(p, '>');
        if (p)
            *p++ = '\0';
    }

    const char *ad;
    int girdi = YOK, cikti = YOK;
    IpTuru tur;

    if (n == 3) {
        girdi = tampon_bul(s, parca[0]);
        cikti = tampon_bul(s, parca[2]);
        ad = parca[1];
        tur = IP_AKTARICI;
        if (girdi == YOK || cikti == YOK)
            return hata(no, "bağlantıda tanımsız tampon var", ad);
    } else if (tampon_bul(s, parca[0]) != YOK) {
        girdi = tampon_bul(s, parca[0]);
        ad = parca[1];
        tur = IP_TUKETICI;
    } else {
        cikti = tampon_bul(s, parca[1]);
        ad = parca[0];
        tur = IP_URETICI;
        if (cikti == YOK)
            return hata(no, "bağlantıda tanımsız tampon var", parca[1]);
    }

    if (!ad_gecerli(ad) || tampon_bul(s, ad) != YOK)
        return hata(no, "iş parçacığı adı geçersiz", ad);
    if (ip_bul(s, ad) != YOK)
        return hata(no, "iş parçacığı iki kere bağlanmış", ad);
    if (s->ip_sayisi == MAKS_IP)
        return hata(no, "çok fazla iş parçacığı var", ad);

    IsParcacigi *ip = &s->ipler[s->ip_sayisi];
    strcpy(ip->ad, ad);
    ip->tur = tur;
    ip->no = s->ip_sayisi++;
    ip->girdi = girdi;
    ip->cikti = cikti;
    ip->sure_ms = YOK;
    ip->sistem = s;
    return 0;
}

// t:20 d:1 ya da P1:2
static int deger_satiri(Sistem *s, char *satir, int no)
{
    char *iki_nokta = strchr(satir, ':');
    *iki_nokta = '\0';
    const char *deger = iki_nokta + 1;

    int i = ip_bul(s, satir);
    if (i != YOK) {
        if (s->ipler[i].sure_ms != YOK)
            return hata(no, "süre iki kere verilmiş", satir);
        if (sayi_oku(deger, 0, INT_MAX, &s->ipler[i].sure_ms) != 0)
            return hata(no, "süre geçersiz", deger);
        return 0;
    }
    if (strcmp(satir, "t") == 0) {
        if (sayi_oku(deger, 1, INT_MAX / 1000, &s->sure_sn) != 0)
            return hata(no, "çalışma süresi geçersiz", deger);
        return 0;
    }
    // bu bizim eklediğimiz ayar yazılmazsa 0 kalıyor
    if (strcmp(satir, "d") == 0) {
        if (sayi_oku(deger, 0, 1, &s->ic_ice_kilit) != 0)
            return hata(no, "d ayarı 0 ya da 1 olmalı", deger);
        return 0;
    }
    return hata(no, "böyle bir iş parçacığı yok", satir);
}

static int son_kontrol(const Sistem *s)
{
    if (s->tampon_sayisi == 0)
        return hata(0, "hiç tampon tanımlanmamış", "");
    if (s->sure_sn == 0)
        return hata(0, "çalışma süresi eksik", "t");
    if (s->ip_sayisi < EN_AZ_IP)
        return hata(0, "en az 3 iş parçacığı olmalı", "");

    for (int i = 0; i < s->ip_sayisi; i++)
        if (s->ipler[i].sure_ms == YOK)
            return hata(0, "iş parçacığının süresi eksik", s->ipler[i].ad);

    // yazanı ya da okuyanı olmayan tampon herkesi sonsuza kadar bekletir
    for (int t = 0; t < s->tampon_sayisi; t++) {
        int yazan = 0, okuyan = 0;
        for (int i = 0; i < s->ip_sayisi; i++) {
            yazan  += s->ipler[i].cikti == t;
            okuyan += s->ipler[i].girdi == t;
        }
        if (!yazan)
            return hata(0, "tamponun üreticisi yok", s->tamponlar[t].ad);
        if (!okuyan)
            return hata(0, "tamponun tüketicisi yok", s->tamponlar[t].ad);
    }
    return 0;
}

int ayar_oku(const char *yol, Sistem *s)
{
    char satir[SATIR_UZUNLUK];
    int sonuc = 0;

    dosya_adi = yol;
    FILE *f = fopen(yol, "r");
    if (!f) {
        fprintf(stderr, "hata: ayar dosyası açılamadı %s: %s\n", yol, strerror(errno));
        return -1;
    }

    // dosyayı üç kere geziyoruz önce tamponlar sonra bağlantılar en son süreler
    // böylece satırların sırası karışık olsa da sorun çıkmıyor
    for (int tur = 0; tur < 3 && sonuc == 0; tur++) {
        rewind(f);
        for (int no = 1; sonuc == 0 && fgets(satir, sizeof satir, f); no++) {
            // satır sığmadıysa kalanını atıyoruz yoksa yeni satır sanılıyor
            if (!strchr(satir, '\n') && !feof(f)) {
                int c;
                while ((c = fgetc(f)) != EOF && c != '\n')
                    ;
            }
            // bazı windows editörleri dosyanın başına bom koyuyor
            if (no == 1 && strncmp(satir, "\xEF\xBB\xBF", 3) == 0)
                memmove(satir, satir + 3, strlen(satir + 3) + 1);

            temizle(satir);
            if (satir[0] == '\0')
                continue;

            int tip = strchr(satir, '[') ? 0 : strchr(satir, '>') ? 1
                    : strchr(satir, ':') ? 2 : YOK;
            if (tip == YOK)
                sonuc = hata(no, "satır anlaşılamadı", satir);
            else if (tip != tur)
                continue;
            else if (tip == 0)
                sonuc = tampon_satiri(s, satir, no);
            else if (tip == 1)
                sonuc = baglanti_satiri(s, satir, no);
            else
                sonuc = deger_satiri(s, satir, no);
        }
    }
    fclose(f);
    return sonuc == 0 ? son_kontrol(s) : -1;
}
