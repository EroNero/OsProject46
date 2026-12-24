#ifndef BUFFER_H
#define BUFFER_H

#include "types.h"

int  tampon_baslat(Tampon *t);
void tampon_yok_et(Tampon *t);

int tampon_dolu_mu(const Tampon *t);
int tampon_bos_mu(const Tampon *t);

// kilit zaten elimizdeyken kullanılan hali yer ve veri kontrolü çağırana ait
void tampon_koy(Tampon *t, IsParcacigi *ip, int deger);
int  tampon_al(Tampon *t, IsParcacigi *ip);

// kilitleme ve bekleme dahil tam işlem vazgeçilirse -1 döner
int tampon_ekle(Sistem *s, IsParcacigi *ip, int no, int deger);
int tampon_cikar(Sistem *s, IsParcacigi *ip, int no, int *deger);

#endif
