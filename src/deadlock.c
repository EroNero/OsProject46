#include "deadlock.h"
#include "logger.h"
#include "utils.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define TARAMA_ARALIGI_MS 100
#define UZUN_BLOKE_MS     1000
#define CEKISME_ESIGI     2     // aynı kilidi bu kadar kişi bekliyorsa logla
#define TAM_RAPOR_SINIRI  3     // terminale ilk 3 kilitlenme ayrıntılı basılsın
#define METIN             900

// tarama sırasında topladığımız bilgiler
// kilidi bıraktıktan sonra basıyoruz ki log yazarken kimseyi bekletmeyelim
typedef struct {
    int  var;
    int  cozuldu;               // kurban bulunabildi mi
    char kurbanlar[METIN];
    char dongu[METIN];
    char bloke[METIN];
    char cekisme[METIN];
    double en_yeni_bekleme;     // kilitlenmeyi tamamlayan son beklemenin süresi
} Rapor;

static void metne_ekle(char *hedef, const char *bicim, ...)
{
    size_t n = strlen(hedef);
    va_list arg;
    va_start(arg, bicim);
    vsnprintf(hedef + n, METIN - n, bicim, arg);
    va_end(arg);
}

// bekleme grafiği i kimi bekliyor
// kilit bekleyen kilidin sahibini bekler
// yer bekleyen o tamponu boşaltabilecek herkesi bekler
// veri bekleyen o tampona yazabilecek herkesi bekler
static int bekliyor_mu(const Sistem *s, int i, int j)
{
    const IsParcacigi *ip = &s->ipler[i];
    if (ip->durum == DURUM_CALISIYOR)
        return 0;

    const Tampon *t = &s->tamponlar[ip->beklenen];
    int adet = atomic_load(&t->adet);

    if (ip->durum == DURUM_KILIT_BEKLIYOR)
        return t->sahip == j;
    if (ip->durum == DURUM_YER_BEKLIYOR)
        return adet < t->boyut ? t->sahip == j : s->ipler[j].girdi == ip->beklenen;
    return adet > 0 ? t->sahip == j : s->ipler[j].cikti == ip->beklenen;
}

// graf indirgeme ilerleyebilen herkesi tek tek eliyoruz
// beklediği kişilerden biri bile ilerleyebiliyorsa o da ilerleyebilir
// sonunda elenemeyenler gerçekten kilitlenmiş demektir
static int kilitlenenleri_bul(const Sistem *s, int kilitli[])
{
    int kalan = s->ip_sayisi, degisti = 1;
    for (int i = 0; i < s->ip_sayisi; i++)
        kilitli[i] = 1;

    while (degisti) {
        degisti = 0;
        for (int i = 0; i < s->ip_sayisi; i++) {
            if (!kilitli[i])
                continue;
            int beklenen_var = 0, ilerler = 0;
            for (int j = 0; j < s->ip_sayisi && !ilerler; j++) {
                if (bekliyor_mu(s, i, j)) {
                    beklenen_var = 1;
                    ilerler = !kilitli[j];
                }
            }
            // kimseyi beklemiyorsa zaten çalışıyor ya da kilit şu an boşta
            if (ilerler || !beklenen_var) {
                kilitli[i] = 0;
                kalan--;
                degisti = 1;
            }
        }
    }
    return kalan;
}

static int kilit_tutuyor_mu(const Sistem *s, int i)
{
    for (int t = 0; t < s->tampon_sayisi; t++)
        if (s->tamponlar[t].sahip == i)
            return 1;
    return 0;
}

// kilitli kümedeki herkes yine kümeden birini bekliyor
// o yüzden okları takip edince illa daha önce geçtiğimiz birine denk geliyoruz
static int dongu_bul(const Sistem *s, const int kilitli[], int dongu[])
{
    int sira[MAKS_IP], uzunluk = 0, simdiki = 0;
    for (int i = 0; i < s->ip_sayisi; i++)
        sira[i] = YOK;

    // kilit tutan birinden başlarsak kilit döngüsünü bulma ihtimali artıyor
    while (!kilitli[simdiki])
        simdiki++;
    for (int i = 0; i < s->ip_sayisi; i++)
        if (kilitli[i] && kilit_tutuyor_mu(s, i)) {
            simdiki = i;
            break;
        }

    while (sira[simdiki] == YOK) {
        int sonraki = YOK;
        sira[simdiki] = uzunluk;
        dongu[uzunluk++] = simdiki;
        for (int j = 0; j < s->ip_sayisi; j++) {
            if (!kilitli[j] || !bekliyor_mu(s, simdiki, j))
                continue;
            if (sonraki == YOK || (!kilit_tutuyor_mu(s, sonraki) && kilit_tutuyor_mu(s, j)))
                sonraki = j;
        }
        simdiki = sonraki;
    }

    // döngüye girene kadar geçtiğimiz kuyruk kısmını at
    int bas = sira[simdiki];
    memmove(dongu, dongu + bas, (size_t)(uzunluk - bas) * sizeof *dongu);
    return uzunluk - bas;
}

static const char *neyi_bekliyor(const IsParcacigi *ip)
{
    switch (ip->durum) {
    case DURUM_KILIT_BEKLIYOR: return "kilidi";
    case DURUM_YER_BEKLIYOR:   return "tamponunda yer";
    case DURUM_VERI_BEKLIYOR:  return "tamponunda veri";
    default:                   return "";
    }
}

// koşul bekleyen biri uyanırken tamponun kilidini geri almak zorunda
// o kilit başka bir kilitlenmiş kişideyse kurban olduğunu hiç göremez
static int cevap_verebilir_mi(const Sistem *s, const int kilitli[], int i)
{
    const IsParcacigi *ip = &s->ipler[i];
    int sahip = s->tamponlar[ip->beklenen].sahip;
    return ip->durum == DURUM_KILIT_BEKLIYOR || sahip == YOK || !kilitli[sahip];
}

// sadece kilit tutan biri kurban olabilir yoksa bırakacak bir şeyi yok
// hep aynı kişi ezilmesin diye en az kurban olmuş olanı seçiyoruz
static int kurban_sec(const Sistem *s, const int kilitli[])
{
    int secilen = YOK;
    for (int i = 0; i < s->ip_sayisi; i++) {
        if (!kilitli[i] || !kilit_tutuyor_mu(s, i))
            continue;
        if (secilen == YOK || s->ipler[i].kurban_sayisi < s->ipler[secilen].kurban_sayisi)
            secilen = i;
    }
    return secilen;
}

// kurban uyanamıyorsa onu engelleyen kilit sahibi de kurban oluyor
// böylece zincirin sonunda mutlaka cevap verebilecek birine ulaşıyoruz
static int kurbanlari_isaretle(Sistem *s, const int kilitli[], char *adlar)
{
    int i = kurban_sec(s, kilitli);
    if (i == YOK)
        return 0;

    for (int adim = 0; adim < s->ip_sayisi; adim++) {
        IsParcacigi *ip = &s->ipler[i];
        ip->kurban_sayisi++;
        atomic_store(&ip->kurban, 1);
        metne_ekle(adlar, "%s%s", adim ? ", " : "", ip->ad);
        if (cevap_verebilir_mi(s, kilitli, i))
            break;
        i = s->tamponlar[ip->beklenen].sahip;
    }
    return 1;
}

// önceki kurban isteği görebilecek durumda ama daha görmediyse biraz bekleyelim
// yoksa aynı kilitlenmeyi iki kere sayarız
static int kurban_bekleniyor_mu(const Sistem *s, const int kilitli[])
{
    for (int i = 0; i < s->ip_sayisi; i++)
        if (kilitli[i] && atomic_load(&s->ipler[i].kurban) && cevap_verebilir_mi(s, kilitli, i))
            return 1;
    return 0;
}

static void raporu_doldur(Sistem *s, const int kilitli[], Rapor *r)
{
    int dongu[MAKS_IP];
    int n = dongu_bul(s, kilitli, dongu);
    double simdi = simdi_ms();

    for (int k = 0; k < n; k++) {
        const IsParcacigi *ip = &s->ipler[dongu[k]];
        metne_ekle(r->dongu, "%s -(%s %s)-> ", ip->ad, s->tamponlar[ip->beklenen].ad,
                   neyi_bekliyor(ip));
    }
    metne_ekle(r->dongu, "%s", s->ipler[dongu[0]].ad);

    r->en_yeni_bekleme = -1;
    for (int i = 0; i < s->ip_sayisi; i++) {
        const IsParcacigi *ip = &s->ipler[i];
        if (!kilitli[i])
            continue;
        double gecen = simdi - ip->bekleme_basi;
        metne_ekle(r->bloke, "%s%s(%s %s, %.0f ms", r->bloke[0] ? " " : "", ip->ad,
                   s->tamponlar[ip->beklenen].ad, neyi_bekliyor(ip), gecen);
        for (int t = 0; t < s->tampon_sayisi; t++)
            if (s->tamponlar[t].sahip == i)
                metne_ekle(r->bloke, ", %s kilidini tutuyor", s->tamponlar[t].ad);
        metne_ekle(r->bloke, ")");
    }
    // döngüyü en son kapatan bekleme kilitlenmenin başladığı andır
    for (int k = 0; k < n; k++) {
        double gecen = simdi - s->ipler[dongu[k]].bekleme_basi;
        if (r->en_yeni_bekleme < 0 || gecen < r->en_yeni_bekleme)
            r->en_yeni_bekleme = gecen;
    }

    for (int t = 0; t < s->tampon_sayisi; t++)
        metne_ekle(r->cekisme, "%s%s kilidi: %d bekleyen", t ? ", " : "",
                   s->tamponlar[t].ad, s->tamponlar[t].kilit_bekleyen);
}

static void raporu_bas(Sistem *s, const Rapor *r)
{
    long no = ++s->kilitlenme_sayisi;
    s->tespit_toplam_ms += r->en_yeni_bekleme;
    if (r->en_yeni_bekleme > s->tespit_en_uzun_ms)
        s->tespit_en_uzun_ms = r->en_yeni_bekleme;

    // çok kilitlenme olunca terminal dolmasın ayrıntılar hep dosyada var
    void (*yaz)(LogTuru, const char *, ...) = no <= TAM_RAPOR_SINIRI ? log_yaz : log_dosyaya;

    log_yaz(LOG_KILITLENME, "KİLİTLENME #%ld döngüsel bekleme: %s", no, r->dongu);
    yaz(LOG_KILITLENME, "  bloke iş parçacıkları: %s", r->bloke);
    yaz(LOG_KILITLENME, "  kaynak çekişmesi: %s", r->cekisme);
    if (r->cozuldu)
        yaz(LOG_KILITLENME, "  çözüm: kurban %s, tuttuğu kilitler geri alınacak", r->kurbanlar);
    else
        yaz(LOG_KILITLENME, "  çözüm yok: kimse kilit tutmuyor, tampon boyutları veya bağlantılar hatalı");
}

// uzun süredir bekleyenleri ve kalabalık kilitleri loglar
static void bloke_ve_cekisme_tara(Sistem *s)
{
    int uzun[MAKS_IP], uzun_sayi = 0;
    int bekleyen[MAKS_TAMPON];
    double gecen[MAKS_IP], simdi = simdi_ms();

    pthread_mutex_lock(&s->durum_kilidi);
    for (int i = 0; i < s->ip_sayisi; i++) {
        IsParcacigi *ip = &s->ipler[i];
        if (ip->durum == DURUM_CALISIYOR || ip->uyarildi ||
            simdi - ip->bekleme_basi < UZUN_BLOKE_MS)
            continue;
        ip->uyarildi = 1;
        gecen[uzun_sayi] = simdi - ip->bekleme_basi;
        uzun[uzun_sayi++] = i;
    }
    for (int t = 0; t < s->tampon_sayisi; t++)
        bekleyen[t] = s->tamponlar[t].kilit_bekleyen;
    pthread_mutex_unlock(&s->durum_kilidi);

    s->uzun_bloke_sayisi += uzun_sayi;
    for (int k = 0; k < uzun_sayi; k++)
        log_dosyaya(LOG_BLOKE, "%s %.0f ms süredir bloke", s->ipler[uzun[k]].ad, gecen[k]);
    for (int t = 0; t < s->tampon_sayisi; t++)
        if (bekleyen[t] >= CEKISME_ESIGI)
            log_yaz(LOG_CEKISME, "%s kilidini aynı anda %d iş parçacığı bekliyor",
                    s->tamponlar[t].ad, bekleyen[t]);
}

void *dedektor_calis(void *arg)
{
    Sistem *s = arg;
    int kilitli[MAKS_IP];
    int cozumsuz = 0;   // kurtarılamayan kilitlenmeyi her turda tekrar saymamak için

    while (calisiyor_mu()) {
        Rapor r = {0};

        uyku_ms(TARAMA_ARALIGI_MS);
        bloke_ve_cekisme_tara(s);

        // tablo bu kilit altındayken değişemez yani herkesin aynı andaki halini görüyoruz
        pthread_mutex_lock(&s->durum_kilidi);
        if (kilitlenenleri_bul(s, kilitli) == 0) {
            cozumsuz = 0;
        } else if (calisiyor_mu() && !cozumsuz && !kurban_bekleniyor_mu(s, kilitli)) {
            r.var = 1;
            raporu_doldur(s, kilitli, &r);
            r.cozuldu = kurbanlari_isaretle(s, kilitli, r.kurbanlar);
            cozumsuz = !r.cozuldu;
        }
        pthread_mutex_unlock(&s->durum_kilidi);

        if (r.var)
            raporu_bas(s, &r);
    }
    return NULL;
}

void yapisal_dongu_analizi(const Sistem *s)
{
    int ulasir[MAKS_TAMPON][MAKS_TAMPON] = {{0}};
    int n = s->tampon_sayisi, bulundu = 0;

    for (int i = 0; i < s->ip_sayisi; i++)
        if (s->ipler[i].tur == IP_AKTARICI)
            ulasir[s->ipler[i].girdi][s->ipler[i].cikti] = 1;

    // warshall bir tampondan yola çıkıp kendine dönebiliyorsak döngü vardır
    for (int k = 0; k < n; k++)
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                ulasir[i][j] |= ulasir[i][k] && ulasir[k][j];

    for (int i = 0; i < n; i++)
        if (ulasir[i][i]) {
            log_yaz(LOG_SISTEM, "yapısal analiz: %s tamponu bir bağımlılık döngüsünün içinde",
                    s->tamponlar[i].ad);
            bulundu = 1;
        }
    if (!bulundu)
        log_yaz(LOG_SISTEM, "yapısal analiz: tamponlar arasında döngü yok");
    else if (s->ic_ice_kilit)
        log_yaz(LOG_SISTEM, "yapısal analiz: iç içe kilit açık, kilitlenme riski yüksek");
}
