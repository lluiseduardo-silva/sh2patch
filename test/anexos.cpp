#include <windows.h>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <random>
#ifdef SH2_TESTE_ANEXOS
#include <intrin.h>
static bool falharAlocacao=false;
static long long passo=250;
static long long qpc(){static long long t=1000000; return t+=passo;}
static double ms(long long t){return t/1000.;}
// O teste usa paginas de dados sinteticas, sem executar os CALLs.
static void* mapaStub(void* p,void*){return p;}
#else
static long long qpc(){return 0;}
static double ms(long long){return 0;}
static void* mapaStub(void*,void*){return nullptr;}
#endif
static void logf(const char*,...){}
static bool g_reg=true;
#include "../src/anexos.inl"
using namespace Anexos;
struct No { std::vector<void*> filhos; };
static int nativos=0;
static int unico(Lista* l,void** no){
    ++nativos;
    for(int i=0;i<l->n;++i) if(l->dados[i]==*no) return i;
    if(l->n==l->capacidade){
        l->capacidade=2*l->capacidade+11;
        l->dados=(void**)realloc(l->dados,sizeof(void*)*l->capacidade);
        assert(l->dados);
    }
    l->dados[l->n]=*no;
    return l->n++;
}
static void motor(void* ator,Lista* l,bool limpar,bool rec){
    if(limpar) l->n=0;
    for(auto filho:((No*)ator)->filhos){
        int antes=l->n;
        if(unico(l,&filho)==antes && rec) motor(filho,l,false,true);
    }
}
static void todas(void* ator,Visita* v){
    for(auto filho:((No*)ator)->filhos) if(!v->receber(v->contexto,&filho)) break;
}
static void invertida(void* ator,Visita* v){
    auto& filhos=((No*)ator)->filhos;
    for(auto i=filhos.rbegin();i!=filhos.rend();++i) if(!v->receber(v->contexto,&*i)) break;
}
#ifdef SH2_TESTE_ANEXOS
#include "anexos_024.inl"
#endif
static void testar_recuo(){
    // Um vetor grande deve voltar à inserção nativa até o fim da consulta.
    std::vector<No> nos(131073);
    Lista l{};
    l.n=l.capacidade=131072;
    l.dados=(void**)malloc(l.n*sizeof(void*));
    assert(l.dados);
    for(int i=0;i<l.n;++i) l.dados[i]=&nos[i];
    nos[0].filhos={&nos[10],&nos.back(),&nos.back()};
    modo=2; nativos=0;
    consultar(&nos[0],&l,false,false);
    assert(nativos==3 && !divergencia && l.n==131073 && l.dados[131072]==&nos.back());
    free(l.dados); l={};

    // Uma ordem diferente durante a conferência preserva o resultado do motor.
    modo=1; percorrer=invertida;
    consultar(&nos[0],&l,true,false);
    assert(divergencia && l.n==2 && l.dados[0]==&nos[10] && l.dados[1]==&nos.back());
    modo=2; nativos=0;
    consultar(&nos[0],&l,true,false);
    assert(nativos==3 && l.n==2 && l.dados[0]==&nos[10] && l.dados[1]==&nos.back());
    free(l.dados);
}
int main(){
    percorrer=todas; inserir=unico; original=motor;
    std::mt19937 g(4311);
    for(int n:{1,2,63,64,65,127,128,129,1000,13000}){
        std::vector<No> nos(n);
        for(auto& no:nos){
            nos[0].filhos.push_back(&no);
            if(n<=1000) for(int i=0;i<6;++i) no.filhos.push_back(&nos[g()%n]);
        }
        for(bool limpar:{true,false}) for(bool rec:{true,false}){
            Lista referencia{},teste{};
            for(int i=0;i<n/7;++i){
                void* p=&nos[g()%n]; unico(&referencia,&p); unico(&teste,&p);
            }
            int prefixo=referencia.n;
            motor(&nos[0],&referencia,limpar,rec);
            for(int m:{1,2}){
                modo=m; nativos=0;
                consultar(&nos[0],&teste,limpar,rec);
                assert(!divergencia && referencia.n==teste.n);
                assert(!memcmp(referencia.dados,teste.dados,teste.n*sizeof(void*)));
                if(m==2 && n>1000) assert(nativos<100);
                free(teste.dados); teste={};
                if(!limpar) for(int i=0;i<prefixo;++i) unico(&teste,&referencia.dados[i]);
            }
            free(referencia.dados); free(teste.dados);
        }
    }
#ifdef SH2_TESTE_ANEXOS
    testarCobertura();
#endif
    testar_recuo();
    puts("OK: ordem, prefixos, ciclos, repeticoes, recursao, crescimento e recuo");
}
