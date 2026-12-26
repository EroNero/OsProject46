#include "buffer.h"
#include "config.h"
#include "consumer.h"
#include "deadlock.h"
#include "logger.h"
#include "producer.h"
#include "stats.h"
#include "types.h"
#include "utils.h"

#include <signal.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

// yapı büyük olduğu için yığına değil buraya koyduk sıfırlanmış geliyor
static Sistem sistem;

static void ctrl_c(int sinyal)
{
    (void)sinyal;
    sistemi_durdur();
}

// configs/deney1.cfg verilince logs/deney1.log üretir
static void log_adi_yap(const char *ayar, char *hedef, size_t boyut)
{
    const char *s1 = strrchr(ayar, '/');
    const char *s2 = strrchr(ayar, '\\');
    const char *ad = (s1 && s2) ? (s1 > s2 ? s1 : s2) : (s1 ? s1 : s2);
    ad = ad ? ad + 1 : ayar;
    const char *nokta = strrchr(ad, '.');
    int uzunluk = nokta ? (int)(nokta - ad) : (int)strlen(ad);
    snprintf(hedef, boyut, "logs/%.*s.log", uzunluk, ad);
}

static void ayarlari_goster(const Sistem *s)
{
    for (int i = 0; i < s->tampon_sayisi; i++)
        log_yaz(LOG_SISTEM, "tampon %s boyut %d", s->tamponlar[i].ad, s->tamponlar[i].boyut);
    for (int i = 0; i < s->ip_sayisi; i++) {
        const IsParcacigi *ip = &s->ipler[i];
        log_yaz(LOG_SISTEM, "%s%s%s%s%s %d ms",
                ip->girdi != YOK ? s->tamponlar[ip->girdi].ad : "",
                ip->girdi != YOK ? ">" : "", ip->ad,
                ip->cikti != YOK ? ">" : "",
                ip->cikti != YOK ? s->tamponlar[ip->cikti].ad : "", ip->sure_ms);
    }
    log_yaz(LOG_SISTEM, "süre %d sn, iç içe kilit %s", s->sure_sn,
            s->ic_ice_kilit ? "açık" : "kapalı");
}

static int calistir(Sistem *s)
{
    pthread_t dedektor;
    int baslayan = 0, sonuc = 0, r;

    double cpu_bas = cpu_ms();
    double bas = simdi_ms();

    r = pthread_create(&dedektor, NULL, dedektor_calis, s);
    if (r != 0) {
        fprintf(stderr, "hata: dedektör başlatılamadı: %s\n", strerror(r));
        return -1;
    }
    for (; baslayan < s->ip_sayisi; baslayan++) {
        IsParcacigi *ip = &s->ipler[baslayan];
        void *(*is)(void *) = ip->tur == IP_URETICI ? uretici_calis : tuketici_calis;
        r = pthread_create(&ip->tid, NULL, is, ip);
        if (r != 0) {
            fprintf(stderr, "hata: %s başlatılamadı: %s\n", ip->ad, strerror(r));
            sonuc = -1;
            break;
        }
    }

    // main burada sadece süreyi bekliyor
    if (sonuc == 0)
        uyku_ms(s->sure_sn * 1000);
    double gecen = simdi_ms() - bas;
    sistemi_durdur();

    // önce dedektör kapansın sonra başlatabildiğimiz herkesi topla
    pthread_join(dedektor, NULL);
    for (int i = 0; i < baslayan; i++)
        pthread_join(s->ipler[i].tid, NULL);
    log_yaz(LOG_SISTEM, "bütün iş parçacıkları kapandı");

    if (sonuc == 0)
        sonuc = ozet_bas(s, gecen, cpu_ms() - cpu_bas);
    return sonuc;
}

int main(int argc, char **argv)
{
    int sessiz = argc > 1 && strcmp(argv[1], "-s") == 0;
    char log_adi[512];
    Sistem *s = &sistem;

#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    if (argc != 2 + sessiz) {
        fprintf(stderr, "kullanım: %s [-s] ayar_dosyası\n"
                        "  -s  terminale sadece önemli olayları bas\n", argv[0]);
        return 2;
    }
    const char *ayar = argv[1 + sessiz];

    if (ayar_oku(ayar, s) != 0)
        return 1;
#ifdef _WIN32
    _mkdir("logs");
#else
    mkdir("logs", 0755);
#endif
    log_adi_yap(ayar, log_adi, sizeof log_adi);
    saat_baslat();
    if (log_baslat(log_adi, sessiz) != 0)
        return 1;
    signal(SIGINT, ctrl_c);

    pthread_mutex_init(&s->durum_kilidi, NULL);
    int hazir = 0, sonuc = 0;
    for (; hazir < s->tampon_sayisi; hazir++)
        if (tampon_baslat(&s->tamponlar[hazir]) != 0) {
            fprintf(stderr, "hata: %s tamponu oluşturulamadı\n", s->tamponlar[hazir].ad);
            sonuc = -1;
            break;
        }

    if (sonuc == 0) {
        ayarlari_goster(s);
        yapisal_dongu_analizi(s);
        sonuc = calistir(s);
        printf("\nayrıntılı log: %s\n", log_adi);
    }

    for (int i = 0; i < hazir; i++)
        tampon_yok_et(&s->tamponlar[i]);
    pthread_mutex_destroy(&s->durum_kilidi);
    log_kapat();
    return sonuc == 0 ? 0 : 1;
}
