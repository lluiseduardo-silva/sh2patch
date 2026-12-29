// Simula os dois pares de callbacks do RHI. Nao inicia o jogo nem instala hooks.
#include <windows.h>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
static bool g_reg=true;
static std::atomic<unsigned> g_cuboTex{}, g_cuboPed{}, g_tn{3};
static HANDLE g_th[3]={nullptr,GetCurrentThread(),nullptr};
static long long qpc(){ static long long n; return ++n; }
static double ms(long long n){ return double(n); }
static void logf(const char*,...){}
static void* mapaStub(void*,void*){ return nullptr; }
#include "../src/cubo.inl"

struct Copia { void* tabela; void* next; void* tex; unsigned indice; };
static Copia copias[60];
static unsigned genericas,diretas,solturas,enviadas;
static unsigned dados[60];
static bool corromper;
static void* trava(void*,void*,void*,unsigned,unsigned,unsigned,unsigned,unsigned*,uint8_t){
    ++genericas; return dados;
}
static void* direta(void*,void*,unsigned,unsigned,unsigned,unsigned,unsigned*,uint8_t){
    ++diretas; return dados;
}
static void soltar(void*,void*,unsigned,unsigned,unsigned,uint8_t){ ++solturas; }
static void* preparar(void*,void*,void*,unsigned face,unsigned mip,unsigned modo,unsigned* stride,uint8_t){
    assert(modo==1 && face*10+mip==enviadas); *stride=4; return &dados[enviadas];
}
static void enviar(void*,void* cmd,void* tex,unsigned face,unsigned mip,uint8_t){
    unsigned i=face*10+mip;
    assert(i==enviadas && dados[i]==i+1);
    auto& c=copias[enviadas++];
    c={g_cuboBase+0x6912C90,nullptr,tex,i+unsigned(corromper)};
    ((void**)cmd)[1]=&c.next;
}
int main(){
    const size_t bytes=0x8260000;
    auto* b=(uint8_t*)VirtualAlloc(nullptr,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    assert(b);
    g_cuboBase=b; b[0x825E1F1]=1;
    void* v[200]={}; void** rhi=v; void* cmd=b+CUBO_CMD;
    unsigned tex[100]={}; tex[0x130/4]=1;
    v[0x540/8]=(void*)(g_cuboAT=preparar); v[0x548/8]=(void*)(g_cuboAS=enviar);
    v[0x288/8]=(void*)(g_cuboDT=direta); v[0x290/8]=(void*)(g_cuboDS=soltar);
    v[0x5D8/8]=(void*)(o_cuboT=trava);
    auto passo=[&](unsigned f,unsigned m){
        unsigned stride=4;
        auto p=(unsigned*)h_cuboT(&rhi,cmd,tex,f,0,m,1,&stride,0);
        assert(stride==4 && p); *p=1+10*f+m;
        h_cuboS(&rhi,cmd,tex,f,0,m,0);
    };
    for(unsigned i=0;i<60;++i) passo(i/10,i%10);
    assert(enviadas==60 && !genericas && !diretas && !solturas && !g_cuboFalha);
    assert(g_temposCubo[0].dados.pedacos==60 && g_temposCubo[0].dados.fila==60);
    // Configuracao distribuida: a confirmacao de cada copia independe do registro.
    const unsigned antes=g_proxCubo.load();
    g_reg=false; enviadas=0;
    for(unsigned i=0;i<60;++i) passo(i/10,i%10);
    assert(enviadas==60 && !genericas && !diretas && !solturas && !g_cuboFalha);
    assert(g_proxCubo.load()==antes && !t_tempoCubo.inicio);
    // Mesmo endereco, textura nova, agora sem o suporte da fila.
    b[0x825E1F1]=0;
    for(unsigned i=0;i<60;++i) passo(i/10,i%10);
    assert(genericas==1 && diretas==59 && solturas==60 && enviadas==60);
    b[0x825E1F1]=1; tex[0x130/4]=3; passo(0,0); assert(genericas==2);
    tex[0x130/4]=1; g_tn=0; passo(0,0); assert(genericas==3);
    g_tn=3; v[0x548/8]=nullptr; passo(0,0); assert(genericas==4);
    v[0x548/8]=(void*)enviar;
    enviadas=0; corromper=true; passo(0,0); assert(g_cuboFalha);
    passo(0,1); assert(genericas==5 && enviadas==1);
    VirtualFree(b,0,MEM_RELEASE);
    puts("OK: 6 faces, 60 copias, modo anterior e retornos de seguranca");
}
