// Simula o controle na entrada 2: test\controle.cmd
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <initializer_list>
#include "../src/controle.inl"
static uint16_t g_b; static bool g_on; static int g_n; static uint32_t WINAPI falso(uint32_t i,PadEstado* e){ g_n++; if(i!=2||!g_on) return 1167; e->botoes=g_b; return 0; }
static int g_ruim; static void ver(const char* s,bool ok){ printf("%s %s\n",ok?"ok    ":"FALHOU",s); g_ruim+=!ok; }
int main(){ Pad p; p.f=falso; auto roda=[&](int n){ int k=0; while(n--) k+=p.toque(0xC0); return k; };
    ver("sem controle nao marca",roda(300)==0&&!p.visto); g_n=0; roda(500); ver("sem controle, poucas consultas",g_n==10);
    g_on=true; roda(300); ver("acha o controle ligado depois",p.visto); g_b=0x40; ver("so L3 nao marca",roda(50)==0); g_b=0xC0; ver("L3+R3 marca uma vez, mesmo segurando",roda(200)==1);
    g_b=0; roda(5); g_b=0x10C0; ver("outro toque marca de novo, com botao a mais",roda(5)==1); g_on=false; roda(300); g_on=true; g_b=0; roda(300); g_b=0xC0; ver("volta a marcar depois de desconectar",roda(5)==1);
    Pad q; ver("sem XInput nao marca",!q.toque(0xC0)); ver("XInput do Windows encontrado",padAcha()!=nullptr); puts(g_ruim?"FALHOU":"TUDO OK"); return g_ruim; }
