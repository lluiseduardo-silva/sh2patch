// Experimento para a build 17080069. A lista temporaria de miss da cena
// cresce em etapas no 3o andar. Mantem o prefixo que o jogo produziu.
// Somente o motor calcula as assinaturas e monta as pipelines e bindings.
namespace Hospital {
struct Id { uint64_t a,b; uint32_t c; };
// Identificadores de 20 bytes do cache do proprio jogo, em ordem de uso.
static constexpr Id ordem[]={
    {0x0010ab03e39529aaull,0xedef4a82bc91925full,0xa87cdf86u},
    {0x08775788b8da1c64ull,0xc4f404b262fe22aaull,0x4a62601fu},
    {0xc972ef772f43802full,0x024ab63c0ded94adull,0xce8488e8u},
    {0x120f5b270e7b601full,0x3a829a240e4fe600ull,0x80a70eedu},
    {0x631e4d2a44cd6b99ull,0x6e547cc173e645beull,0xa66a9eb8u},
    {0x86f7ea2795c532d1ull,0x28908be5e446e6bbull,0x610c8290u},
    {0xbdf239d2a0b9d1baull,0x3fdb5a986ace995aull,0x55f292f1u},
    {0x1798fcff9cfc7635ull,0xc7123b95f9082666ull,0xdd09921bu},
    {0xb9c821735039d507ull,0xd54b2638ff4eeeddull,0x852035a5u},
    {0x43f6f43ba7c9f843ull,0x9fa2d639511ede96ull,0xc87acfebu},
    {0x43e748ec68a80e48ull,0x55c50a662ed01470ull,0xdff443e4u},
    {0x3b29f2ebb70463a5ull,0x7be52ff2c801f234ull,0xd62167f5u},
    {0x3760bfb2e9b58a48ull,0x3c622db502e4f635ull,0x04a9a283u},
    {0x0ca6ee3f639275a7ull,0xf6459693001b797dull,0x81b5d165u},
};
constexpr int qtd=(int)_countof(ordem);
struct Lista { void** dados; int n,capacidade; };
static_assert(sizeof(Lista)==16 && offsetof(Id,c)==16);
using Montar=void(*)(Lista*,void*);
using Adicionar=int(*)(Lista*,void**);
static Montar original;
static Adicionar adicionar;
static std::atomic<void*> shaders[qtd]{};
static std::atomic<bool> ativo{false};
static std::atomic<bool> duasOrdens{false};
static thread_local bool fase12;
static std::atomic<bool> invalido{false};
static std::atomic<unsigned> usados{0};
static bool igual(const void* shader,int i){
    auto s=(const uint8_t*)shader;
    return s && s[0x24]==7 && !memcmp(s+0x10,&ordem[i],20);
}
#ifdef SH2_024
static bool completar(Lista*);
#include "aprender_rt.inl"
#endif
// O mapa de aquecimento ja conserva a referencia obtida pela biblioteca
// durante a sessao. Nunca armazenar dados da cena nem gravar o bytecode.
static void observar(void* shader,const uint8_t* id,uint32_t bytes,bool indexado){
    if(!ativo || !indexado || bytes!=64) return;
#ifdef SH2_024
    Aprender::indexar(shader,id);
#endif
    for(int i=6;i<qtd;i++) if(!memcmp(id,&ordem[i],20) && igual(shader,i)){
        shaders[i].store(shader,std::memory_order_release);
        return;
    }
}
static bool completar(Lista* l){
    if(!l || !l->dados || (l->n!=6 && l->n!=11 && l->n!=12) ||
       l->n>l->capacidade || invalido.load()) return false;
    const int antes=l->n;
    for(int i=0;i<antes;i++) if(!igual(l->dados[i],i)) return false;
    void* extras[qtd]{};
    for(int i=antes;i<qtd;i++){
        extras[i]=shaders[i].load(std::memory_order_acquire);
        if(!igual(extras[i],i)) return false;
    }
    for(int i=antes;i<qtd;i++){
        void* p=extras[i];
        if(adicionar(l,&p)!=i || l->n!=i+1 || l->dados[i]!=p){
            l->n=antes;
            invalido=true;
            logf("hospital: insercao divergente, desligado");
            return false;
        }
    }
    return true;
}
static void montar(Lista* l,void* padrao){
    original(l,padrao);
    fase12=false;
    if(!g_mapaOk) return;
    const int n=l?l->n:0;
#ifdef SH2_024
    if(!(Aprender::modo && !invalido ? Aprender::processar(l) : completar(l))) return;
#else
    if(!completar(l)) return;
#endif
    fase12=n==12;
    if(!(usados.fetch_or(1u<<n)&(1u<<n)))
        logf("hospital: miss de %d para %d, prefixo preservado",n,qtd);
}
// As duas ultimas entradas chegam em ordens diferentes. Preservar o pedido
// da cena e preparar o alternativo em uma copia. A lista de hit groups varia
// de ordem entre partidas, portanto so usar os dados da sessao atual.
struct Tabela { void** itens; int n; int reservado; };
struct Pedido {
    uint32_t atributo,payload;
    uint8_t indexado, alinhamento[7];
    uint64_t raygen,miss,hit,callable;
    uint8_t parcial, alinhamento2[7];
    void* base;
    Tabela tabelas[4];
};
static_assert(sizeof(Pedido)==128 && offsetof(Pedido,tabelas)==0x40);
#ifdef SH2_024
#include "trocas_rt.inl"
#endif
static bool alternativo(Pedido& copia,void** itens){
    auto& t=copia.tabelas[1];
    if(copia.atributo!=8 || copia.payload!=64 || copia.indexado!=1 || copia.parcial || copia.base ||
       copia.raygen!=0xd79201e851cdcdeaull || copia.miss!=0xf8b53c5638b16b08ull ||
       copia.callable!=0x8984b2e35b900075ull || t.n!=qtd || !t.itens) return false;
    for(int i=0;i<qtd;i++){
        if(!igual(t.itens[i],i)) return false;
        itens[i]=t.itens[i];
    }
    itens[12]=t.itens[13]; itens[13]=t.itens[12];
    t.itens=itens;
    // Assinatura da mesma lista com as duas ultimas invertidas, conforme
    // registrada pela propria engine. Conferimos os 14 IDs completos acima.
    copia.miss=0x08d3ce93dfddc3a0ull;
    return true;
}
static void antecipar(void* cmd,const void* in,uint32_t flags,bool pronto){
    if(!fase12 || !duasOrdens || !pronto || flags!=1 || !in || !g_mapaOk || invalido) return;
    static thread_local uint64_t hit=0;
    static thread_local int64_t desde=0;
    Pedido copia;
    memcpy(&copia,in,sizeof copia);
    auto agora=qpc();
    if(!desde || hit!=copia.hit){hit=copia.hit;desde=agora;return;}
    if(ms(agora-desde)<300) return;
    void* itens[qtd];
    if(!alternativo(copia,itens) || !duasOrdens.exchange(false)) return;
    auto t=qpc();
    void* r=g_rtGet(cmd,&copia,1);
    logf("hospital: ordem alternativa, grupos=%d imediato=%d chamada_ms=%.3f",
        copia.tabelas[2].n,(int)(r!=nullptr),ms(qpc()-t));
}
static void instalar(uint8_t* b,int modo){
    if((modo!=1 && modo!=2) || !g_mapaOk) return;
    const uint8_t chamada[]={0x48,0x8d,0x4d,0x88,0x4c,0x89,0x6d,0x90,0xe8,0xd8,0xcd,0x8d,0,0x4c,0x8b,0x45,0x88};
    const uint8_t montarLista[]={0x4c,0x8b,0xc2,0x48,0x8b,0xd1,0x48,0x8d,0x0d};
    const uint8_t inserir[]={0x8d,0x4f,1,0x89,0x4b,8,0x3b,0x4b,0x0c,0x76,0x0a,0x8b,0xd7,0x48,0x8b,0xcb,0xe8,0x2f,0xd6,0xe8,0xff,0x48,0x8b,0x13,0x8b,0xc7,0x48,0x8b,0x0e,0x49,0x89,0x0c,0x16};
    auto c=b+0x378C133;
    if(memcmp(c-8,chamada,sizeof chamada)||memcmp(b+0x4068F10,montarLista,sizeof montarLista)||
       memcmp(b+0xCE5D7C,inserir,sizeof inserir)){logf("hospital: build divergente");return;}
    auto s=(uint8_t*)mapaStub(b+0x8000000,(void*)montar);
    if(!s) return;
    int64_t dif=s-(c+5); DWORD antigo;
    if(dif!=(int32_t)dif || !VirtualProtect(c+1,4,PAGE_EXECUTE_READWRITE,&antigo)) return;
    original=(Montar)(b+0x4068F10);
    adicionar=(Adicionar)(b+0xCE5D20);
    duasOrdens=modo==2;
    ativo=true;
    int32_t d=(int32_t)dif;
    memcpy(c+1,&d,4);
    VirtualProtect(c+1,4,antigo,&antigo);
    FlushInstructionCache(GetCurrentProcess(),c,5);
    logf("hospital: preparacao de miss ligada");
}
}
