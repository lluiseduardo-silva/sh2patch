// Build Steam 17080069. Por padrao, apenas GetAttachedActors chamado por
// Blueprint. O motor percorre os componentes e continua dono do TArray.
namespace Anexos {
struct Lista { void** dados; int n, capacidade; };
static_assert(sizeof(Lista)==16);
struct Visita { bool (*receber)(void*,void**); void* contexto; };
using Percorrer = void(*)(void*,Visita*);
using Inserir = int(*)(Lista*,void**);
using Consultar = void(*)(void*,Lista*,bool,bool);
static Percorrer percorrer;
static Inserir inserir;
static Consultar original;
static int modo;
static std::atomic<bool> divergencia{false};

// O indice vive somente durante uma consulta. Nunca retém objetos entre
// chamadas. Uma falha de alocacao ou limite atingido volta a busca normal.
struct Indice {
    void** itens=nullptr;
    unsigned tamanho=0;
    bool desistiu=false;
    ~Indice(){ if(itens) HeapFree(GetProcessHeap(),0,itens); }
    static void** vaga(void** tabela,unsigned tam,void* valor){
        uintptr_t h=(uintptr_t)valor>>3;
        h=(h^(h>>16))*0x9e3779b97f4a7c15ull;
        unsigned i=(unsigned)(h>>32)&(tam-1);
        while(tabela[i] && tabela[i]!=valor) i=(i+1)&(tam-1);
        return tabela+i;
    }
    bool preparar(void** dados,int n){
        if(desistiu || n<64) return false;
        if((unsigned)n<tamanho/2) return true;
        if(n>=131072) { desistiu=true; return false; }
        unsigned novo=256;
        while(novo<=2u*(unsigned)n) novo*=2;
#if defined(SH2_024) && defined(SH2_TESTE_ANEXOS)
        if(falharAlocacao){ desistiu=true; return false; }
#endif
        auto tab=(void**)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,novo*sizeof(void*));
        if(!tab){ desistiu=true; return false; }
        for(int i=0;i<n;++i) if(dados[i]) *vaga(tab,novo,dados[i])=dados[i];
        if(itens) HeapFree(GetProcessHeap(),0,itens);
        itens=tab; tamanho=novo; return true;
    }
};

struct Consulta {
    Lista* lista;
    bool recursiva, verificar;
    int n;
    Indice indice;
    int visitas=0;
    bool erro=false;
    static bool receber(void* contexto,void** item){
        return ((Consulta*)contexto)->adicionar(*item);
    }
    void visitar(void* ator){
        Visita v{receber,this};
        percorrer(ator,&v);
    }
    bool adicionar(void* ator){
        ++visitas;
        const int antes=n;
        const bool rapido=ator && indice.preparar(lista->dados,n);
        void** slot=rapido?Indice::vaga(indice.itens,indice.tamanho,ator):nullptr;
        if(slot && *slot) return true;
        if(verificar){
            // Saida do motor somente para leitura. O prefixo ja conferido
            // equivale ao vetor parcial que o algoritmo teria produzido.
            if(!rapido) for(int i=0;i<n;++i) if(lista->dados[i]==ator) return true;
            if(n>=lista->n || lista->dados[n]!=ator){ erro=true; return false; }
            ++n;
        }else if(rapido && n<lista->capacidade){
            lista->dados[n++]=ator; lista->n=n;
        }else{
            // Deixar o motor crescer o vetor com o seu proprio alocador.
            int i=inserir(lista,&ator);
            n=lista->n;
            if(i<antes) return true;
        }
        if(slot) *slot=ator;
        if(recursiva && ator) visitar(ator);
        return !erro;
    }
};

static bool valida(const Lista* lista){
    return lista && lista->n>=0 && lista->n<=lista->capacidade &&
           (!lista->capacidade || lista->dados);
}

// Retorna se a consulta precisou recuar ao motor ou a busca linear.
static bool executar(void* ator,Lista* lista,bool limpar,bool recursiva,bool registrar){
    if(!ator || !valida(lista) || divergencia.load()){
        original(ator,lista,limpar,recursiva);
        return true;
    }
    const int inicio=limpar?0:lista->n;
    const bool conferir=modo==1;
    const bool medirTempo=registrar && g_reg;
    const auto t0=medirTempo?qpc():0;
    if(conferir) original(ator,lista,limpar,recursiva);
    else if(limpar) lista->n=0;
    if(lista->n<inicio || lista->n>lista->capacidade || (lista->n && !lista->dados)){
        divergencia=true; logf("anexos: vetor divergente, desligado"); return true;
    }
    const auto t1=medirTempo?qpc():0;
    Consulta c{lista,recursiva,conferir,inicio};
    c.visitar(ator);
    const auto t2=medirTempo?qpc():0;
    if(c.erro || c.n!=lista->n){
        divergencia=true;
        logf("anexos: divergencia, desligado n=%d esperado=%d",c.n,lista->n);
    }else if(medirTempo && (c.visitas>=256 || ms(t2-t0)>=1.0)){
        logf("anexos: modo=%d rec=%d inicio=%d visitas=%d n=%d original_ms=%.4f indice_ms=%.4f",
             modo,(int)recursiva,inicio,c.visitas,c.n,ms(t1-t0),ms(t2-t1));
    }
    return c.erro || c.n!=lista->n || c.indice.desistiu;
}

static void consultar(void* ator,Lista* lista,bool limpar,bool recursiva){
    executar(ator,lista,limpar,recursiva,true);
}

#ifdef SH2_024
#include "medir_anexos.inl"
#endif

static void instalar(uint8_t* b,int opcao){
    if(opcao!=1 && opcao!=2) return;
    // Conferir chamador, par de callback/contexto, teste de duplicata,
    // recursao e insercao de ponteiro em TArray.
    static const uint8_t chamada[]={0xe8,0x31,0xc4,0xfe,0xff};
    static const uint8_t visita[]={0x48,0x8d,5,0xbf,0x6a,0xff,0xff,0x48,0x89,0x5c,0x24,0x28,0x48,0x8b,0xce,0x48,0x89,0x44,0x24,0x30,0xe8,0xdd,0xf0,0xff,0xff};
    static const uint8_t chama[]={0x49,0x8b,0x4c,0x24,8,0x48,0x8d,0x54,0x24,0x30,0x48,0x89,0x44,0x24,0x30,0x49,0x8b,4,0x24,0xff,0xd0};
    static const uint8_t unica[]={0xe8,0xa5,0x3f,0x58,0xfc,0x3b,0xd8,0x7f,0x17,0x80,0x3f,0,0x74,0x12,0x48,0x8b,0x57,8,0x41,0xb1,1,0x45,0x33,0xc0,0x48,0x8b,0xce,0xe8,0xaa,0x94,0,0};
    static const uint8_t grava[]={0x8d,0x4f,1,0x89,0x4b,8,0x3b,0x4b,0x0c,0x76,0x0a,0x8b,0xd7,0x48,0x8b,0xcb,0xe8,0x2f,0xd6,0xe8,0xff,0x48,0x8b,0x13,0x8b,0xc7,0x48,0x8b,0x0e,0x49,0x89,0x0c,0x16};
    auto c=b+0x477EE0A;
    if(memcmp(c,chamada,sizeof chamada) || memcmp(b+0x476B28A,visita,sizeof visita) ||
       memcmp(b+0x476A4B1,chama,sizeof chama) || memcmp(b+0x4761D76,unica,sizeof unica) ||
       memcmp(b+0xCE5D7C,grava,sizeof grava)){
        logf("anexos: versao divergente"); return;
    }
    original=(Consultar)(b+0x476B240);
    percorrer=(Percorrer)(b+0x476A380);
    inserir=(Inserir)(b+0xCE5D20);
    modo=opcao;
#ifdef SH2_024
    auto s=(uint8_t*)mapaStub(b+0x8000000,(void*)Cobertura::blueprint);
#else
    auto s=(uint8_t*)mapaStub(b+0x8000000,(void*)consultar);
#endif
    int64_t distancia=s?s-(c+5):0;
    DWORD antigo;
    if(!s || distancia!=(int32_t)distancia || !VirtualProtect(c+1,4,PAGE_EXECUTE_READWRITE,&antigo)){
        logf("anexos: indisponivel"); return;
    }
    int32_t d=(int32_t)distancia;
    memcpy(c+1,&d,4);
    VirtualProtect(c+1,4,antigo,&antigo);
    FlushInstructionCache(GetCurrentProcess(),c,5);
#ifdef SH2_024
    Cobertura::stubBlueprint=s;
#endif
    logf("anexos: ativo modo=%d",modo);
}
}
