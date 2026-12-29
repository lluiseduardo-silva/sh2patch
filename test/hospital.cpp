#include <windows.h>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
static void logf(const char*,...){}
static std::atomic<bool> g_mapaOk{true};
static int64_t tick=5;
static int64_t qpc(){return tick;}
static double ms(int64_t d){return (double)d;}
static int aquecimentos=0;
static void* g_rtGet(void*,const void*,uint32_t flags){assert(flags==1);++aquecimentos;return nullptr;}
static void* mapaStub(void*,void*){return nullptr;}
#include "../src/hospital.inl"
using namespace Hospital;
struct Shader { unsigned char dados[64]{}; };
static int chamadas=0;
static int inserir(Lista* l,void** item){
    ++chamadas;
    for(int j=0;j<l->n;j++) if(l->dados[j]==*item)return j;
    if(l->n==l->capacidade){
        auto dados=(void**)malloc(sizeof(void*)*(l->n+1));
        assert(dados);
        memcpy(dados,l->dados,sizeof(void*)*l->n);
        free(l->dados);
        l->dados=dados;
        ++l->capacidade;
    }
    l->dados[l->n]=*item;
    return l->n++;
}
static int interromper(Lista* l,void** item){
    return l->n==9?-1:inserir(l,item);
}
#ifdef SH2_024
#include "aprender_rt.inl"
#endif
int main(){
    Shader sh[qtd];
    adicionar=inserir;
    ativo=true;
    for(int i=0;i<qtd;i++){
        auto t=sh[i].dados;
        memcpy(t+0x10,&ordem[i],20);
        t[0x24]=7;
        observar(t,t+0x10,64,true);
    }
    void* originais[qtd];
    for(int i=0;i<qtd;i++)originais[i]=sh[i].dados;
#ifdef SH2_024
    testarAprendizado(sh,originais);
#endif
    Pedido inicial{};
    inicial.atributo=8; inicial.payload=64; inicial.indexado=1;
    inicial.raygen=0xd79201e851cdcdeaull;
    inicial.miss=0xf8b53c5638b16b08ull;
    inicial.callable=0x8984b2e35b900075ull;
    inicial.tabelas[1]={originais,qtd,0};
    Pedido copia=inicial;
    void* outros[qtd];
    assert(alternativo(copia,outros));
    assert(copia.miss==0x08d3ce93dfddc3a0ull);
    assert(outros[12]==originais[13] && outros[13]==originais[12]);
    assert(originais[12]==sh[12].dados && originais[13]==sh[13].dados);
    assert(!memcmp(outros,originais,12*sizeof(void*)));
    assert(!alternativo(copia,outros));
    copia=inicial; copia.base=&sh[0]; assert(!alternativo(copia,outros));
    fase12=true; duasOrdens=true;
    antecipar(nullptr,&inicial,1,true);
    tick+=250;
    antecipar(nullptr,&inicial,1,true);
    assert(!aquecimentos);
    inicial.hit=99;
    tick+=200;
    antecipar(nullptr,&inicial,1,true);
    tick+=310;
    antecipar(nullptr,&inicial,1,false);
    antecipar(nullptr,&inicial,0,true);
    assert(!aquecimentos);
    antecipar(nullptr,&inicial,1,true);
    antecipar(nullptr,&inicial,1,true);
    assert(aquecimentos==1 && inicial.miss==0xf8b53c5638b16b08ull);
    for(int n=0;n<=qtd;n++){
        Lista l{};
        for(int i=0;i<n;i++){void* p=sh[i].dados; inserir(&l,&p);}
        chamadas=0;
        const bool esperado=n==6 || n==11 || n==12;
        assert(completar(&l)==esperado);
        assert(l.n==(esperado?qtd:n));
        assert(chamadas==l.n-n);
        for(int i=0;i<l.n;i++) assert(l.dados[i]==sh[i].dados);
        assert(!completar(&l));
        free(l.dados);
    }
    Lista l{};
    for(int i=0;i<6;i++){void* p=sh[i].dados;inserir(&l,&p);}
    shaders[13]=nullptr;
    observar(&sh[13],sh[13].dados+16,20,true);
    observar(&sh[13],sh[13].dados+16,64,false);
    assert(!completar(&l) && l.n==6);
    observar(&sh[13],sh[13].dados+16,64,true);
    sh[1].dados[35]^=1;
    assert(!completar(&l) && l.n==6);
    sh[1].dados[35]^=1;
    sh[12].dados[36]=8;
    assert(!completar(&l) && l.n==6);
    sh[12].dados[36]=7;
    adicionar=interromper;
    assert(!completar(&l) && l.n==6 && invalido);
    for(int i=0;i<l.n;i++) assert(l.dados[i]==sh[i].dados);
    adicionar=inserir;
    assert(!completar(&l));
    free(l.dados);
    puts("OK: ordem, tamanho, realocacao, ausencia, tipo, payload, identidade e recuo");
}
