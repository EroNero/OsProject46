#include "consumer.h"
#include "buffer.h"
#include "logger.h"
#include "sync.h"
#include "types.h"
#include "utils.h"

// iki kilit arasında biraz oyalanıyoruz ki zıt yönden gelen araya girebilsin
#define IKI_KILIT_ARASI_MS 1

static void duz_tuketici(Sistem *s, IsParcacigi *ip)
{
    int deger;
    while (calisiyor_mu()) {
        if (tampon_cikar(s, ip, ip->girdi, &deger) != 0)
            break;
        // hesaplama yapıyormuş gibi bekle
        uyku_ms(ip->sure_ms);
    }
}

// güvenli yol aynı anda sadece bir kilit tutuyor
// tut ve bekle koşulu bozulduğu için kilitler arasında döngü oluşamaz
static void guvenli_aktarici(Sistem *s, IsParcacigi *ip)
{
    int deger;
    while (calisiyor_mu()) {
        if (tampon_cikar(s, ip, ip->girdi, &deger) != 0)
            break;
        uyku_ms(ip->sure_ms);
        if (tampon_ekle(s, ip, ip->cikti, deger) != 0) {
            // program kapanırken elimizde veri kaldı sayımda lazım olacak
            ip->elde_kalan = 1;
            break;
        }
    }
}

// bilerek yanlış yazılmış yol önce girdiyi sonra çıktıyı kilitliyor
// A dan B ye giden ile B den A ya giden birbirini bekleyince kilitlenme çıkıyor
// veri iki kilit de alınmadan yerinden oynamıyor o yüzden geri almak kolay
static int ic_ice_aktar(Sistem *s, IsParcacigi *ip)
{
    int sonuc = -1;

    if (kilit_al(s, ip, ip->girdi) != 0)
        return -1;
    if (veri_bekle(s, ip, ip->girdi) == 0) {
        uyku_ms(IKI_KILIT_ARASI_MS);
        if (kilit_al(s, ip, ip->cikti) == 0) {
            if (yer_bekle(s, ip, ip->cikti) == 0) {
                int deger = tampon_al(&s->tamponlar[ip->girdi], ip);
                tampon_koy(&s->tamponlar[ip->cikti], ip, deger);
                sonuc = 0;
            }
            kilit_birak(s, ip, ip->cikti);
        }
    }
    kilit_birak(s, ip, ip->girdi);
    return sonuc;
}

static void ic_ice_aktarici(Sistem *s, IsParcacigi *ip)
{
    while (calisiyor_mu()) {
        if (ic_ice_aktar(s, ip) != 0 && atomic_load(&ip->kurban)) {
            ip->geri_alma++;
            log_dosyaya(LOG_KILITLENME, "%s kurban seçildi, kilitlerini bıraktı, baştan deneyecek",
                        ip->ad);
        }
        atomic_store(&ip->kurban, 0);
        uyku_ms(ip->sure_ms);
    }
}

void *tuketici_calis(void *arg)
{
    IsParcacigi *ip = arg;
    Sistem *s = ip->sistem;

    if (ip->tur == IP_TUKETICI)
        duz_tuketici(s, ip);
    else if (s->ic_ice_kilit)
        ic_ice_aktarici(s, ip);
    else
        guvenli_aktarici(s, ip);
    return NULL;
}
