#ifndef SYNC_H
#define SYNC_H

#include "types.h"

// hepsi başarılıysa 0 döner
// program kapanıyorsa ya da kurban seçildiysek -1 döner

int  kilit_al(Sistem *s, IsParcacigi *ip, int no);
void kilit_birak(Sistem *s, IsParcacigi *ip, int no);

// tampon kilidi elimizdeyken çağrılır dönünce kilit hala bizdedir
int yer_bekle(Sistem *s, IsParcacigi *ip, int no);
int veri_bekle(Sistem *s, IsParcacigi *ip, int no);

#endif
