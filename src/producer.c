#include "producer.h"
#include "buffer.h"
#include "types.h"
#include "utils.h"

// her üretici kendi aralığından sayı üretiyor
// P1 1000001 1000002 diye gider böylece logda verinin kimden geldiği belli olur
#define URETICI_ARALIGI 1000000

void *uretici_calis(void *arg)
{
    IsParcacigi *ip = arg;
    Sistem *s = ip->sistem;
    int sayac = 0;

    while (calisiyor_mu()) {
        sayac = sayac % (URETICI_ARALIGI - 1) + 1;
        int deger = (ip->no + 1) * URETICI_ARALIGI + sayac;

        if (tampon_ekle(s, ip, ip->cikti, deger) != 0)
            break;
        uyku_ms(ip->sure_ms);
    }
    return NULL;
}
