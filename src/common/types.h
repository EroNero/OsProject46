#ifndef TYPES_H
#define TYPES_H

#include <pthread.h>
#include <stdatomic.h>

#define MAKS_TAMPON 16
#define MAKS_IP     64
#define AD_UZUNLUK  16
#define YOK         (-1)

// tamponda duran tek bir veri
// giris_ms ile ne kadar kuyrukta beklediğini ölçüyoruz
typedef struct {
    int    deger;
    double giris_ms;
} Oge;

typedef enum {
    IP_URETICI,     // P1>A
    IP_TUKETICI,    // A>C1
    IP_AKTARICI     // B>C3>A yani hem tüketiyor hem üretiyor
} IpTuru;

// iş parçacığı şu an ne yapıyor
// kilitlenme tespiti tamamen bu bilgiye bakıyor
typedef enum {
    DURUM_CALISIYOR,
    DURUM_KILIT_BEKLIYOR,
    DURUM_YER_BEKLIYOR,     // tampon dolu
    DURUM_VERI_BEKLIYOR     // tampon boş
} Durum;

typedef struct {
    char ad[AD_UZUNLUK];
    int  boyut;
    Oge *ogeler;            // dairesel dizi
    int  bas, son;
    atomic_int adet;        // dedektör kilitsiz okuduğu için atomik

    pthread_mutex_t kilit;
    pthread_cond_t  yer_var;
    pthread_cond_t  veri_var;

    // bunlar tamponun kendi kilidiyle korunuyor
    long      eklenen, cikarilan;
    long long eklenen_toplam, cikarilan_toplam;
    double    kalis_ms;     // öğelerin tamponda geçirdiği toplam süre
    int       icerideki;    // kritik bölgede kaç kişi var hep 1 olmalı
    long      ihlal;        // 1 den farklı çıkarsa burası artar

    // bunlar durum_kilidi ile korunuyor
    int  sahip;             // kilidi tutan iş parçacığı yoksa YOK
    int  kilit_bekleyen;
    int  en_cok_bekleyen;
    long cekisme;           // kilit doluyken gelen istek sayısı
} Tampon;

typedef struct {
    char      ad[AD_UZUNLUK];
    IpTuru    tur;
    int       no;           // dizideki yeri
    int       girdi;        // okuduğu tampon yoksa YOK
    int       cikti;        // yazdığı tampon yoksa YOK
    int       sure_ms;
    pthread_t tid;
    void     *sistem;       // Sistem yapısına geri bağlantı

    // bunlar durum_kilidi ile korunuyor
    Durum  durum;
    int    beklenen;        // hangi tamponu bekliyor
    double bekleme_basi;
    int    uyarildi;        // uzun bekleme uyarısı bir kere basılsın diye
    int    kurban_sayisi;

    // dedektör burayı 1 yaparsa iş parçacığı kilitlerini bırakıp baştan başlar
    atomic_int kurban;

    // istatistikler sadece sahibi yazıyor main de join den sonra okuyor
    long   uretilen, tuketilen, geri_alma;
    int    elde_kalan;
    long   bekleme_sayisi;
    double kilit_bekleme_ms, tampon_bekleme_ms, en_uzun_ms;
} IsParcacigi;

typedef struct {
    Tampon      tamponlar[MAKS_TAMPON];
    int         tampon_sayisi;
    IsParcacigi ipler[MAKS_IP];
    int         ip_sayisi;
    int         sure_sn;
    int         ic_ice_kilit;       // d:1 ise aktarıcılar iki kilidi birden tutar

    pthread_mutex_t durum_kilidi;   // durum ve sahip bilgilerini korur

    // sadece dedektör yazıyor
    long   kilitlenme_sayisi;
    double tespit_toplam_ms, tespit_en_uzun_ms;
    long   uzun_bloke_sayisi;
} Sistem;

#endif
