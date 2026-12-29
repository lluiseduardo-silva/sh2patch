// Incluido dentro de Anexos, apenas em SH2_024. A opcao e independente do
// indice de Blueprint. Nao alterar a recursao nem o salto terminal do motor.
namespace Cobertura {
// tools/mapear_anexos.py, Steam 17080069. RVAs do CALL, nao do retorno.
static constexpr uint32_t chamadas[]={
    0x0d4888a,0x1492873,0x1640dcb,0x1add5c1,0x1adddfa,0x1e46abf,0x1e48410,
    0x1e4ada7,0x29f98e1,0x29f9949,0x2a21f68,0x2a2262b,0x2a2d996,0x2a2ec1e,
    0x2a522ba,0x2a80da2,0x2ae7963,0x2b0a413,0x2b13ec2,0x2b17700,0x2b1997b,
    0x2b3370f,0x2b3cb4a,0x2b44452,0x2b65dd3,0x2ba1e42,0x2ba22be,0x2bb50c4,
    0x2bba1da,0x477ee0a,0x48c21b9,0x4c38220,0x51f89a3,0x520695c,0x5206992
};
static constexpr int N=(int)_countof(chamadas), BP=29;
static_assert(N==35 && chamadas[BP]==0x477ee0a);
static std::atomic<int> perfil{0};
static std::atomic<DWORD> threadJogo{0};
static uint8_t *base, *stubBlueprint;

enum Caminho { Blueprint, Motor, Sombra, Rapido, Total };
static const char* const nomes[Total]={"blueprint","motor","sombra","indice"};
struct Evento {
    int i;
    Caminho caminho;
    int limpar, recursiva, entrada, jogo;
    int itens=0;
    bool erro=false, recuo=false;
    int64_t inicio=0, duracao=0, sombra=0;
};
struct Resumo {
    int64_t n, itens, grandes, erros, recuos, perdidos, duracao, sombra, maior;
    int maxItens;
};
static Resumo totais[N][Total];
static SRWLOCK trava=SRWLOCK_INIT;
static Evento filas[2][2048];
static int fila, usados;

// A thread do jogo nunca grava em disco. A trava cobre apenas a atualizacao
// em memoria e a troca de filas pelo unico consumidor (writerThread).
static void registrar(const Evento& e){
    const bool destaque=e.erro || ms(e.duracao)>=0.2;
    AcquireSRWLockExclusive(&trava);
    auto& r=totais[e.i][e.caminho];
    ++r.n; r.itens+=e.itens; r.grandes+=e.itens>=64;
    r.erros+=e.erro; r.recuos+=e.recuo;
    r.duracao+=e.duracao; r.sombra+=e.sombra;
    if(e.duracao>r.maior) r.maior=e.duracao;
    if(e.itens>r.maxItens) r.maxItens=e.itens;
    if(destaque){
        if(usados<(int)_countof(filas[0])) filas[fila][usados++]=e;
        else ++r.perdidos;
    }
    ReleaseSRWLockExclusive(&trava);
}

// Somente a GameThread consulta esta tabela. Nao se guardam ponteiros de
// atores. Cada combinacao precisa de uma sombra bem-sucedida com indice.
struct Validacao { bool bloqueada; unsigned usos[8]; };
static Validacao validadas[N];
// Sem registro, manter apenas as verificacoes necessarias ao indice.
template<bool registro>
static void processar(int i,int opcao,void* ator,Lista* lista,bool limpar,bool rec){
    const bool jogo=GetCurrentThreadId()==threadJogo.load(std::memory_order_relaxed);
    const bool apta=ator && valida(lista);
    Evento e{i,Motor,limpar,rec,apta?lista->n:-1,jogo};
    if constexpr(registro) e.inicio=qpc();
    if(i==BP){
        const bool antes=divergencia.load();
        e.caminho=Blueprint;
        e.recuo=executar(ator,lista,limpar,rec,false);
        e.erro=!antes && divergencia.load();
    }else if(opcao==1 || !jogo || !apta || validadas[i].bloqueada || divergencia.load()){
        e.recuo=opcao!=1;
        original(ator,lista,limpar,rec);
    }else{
        // Aceleracao apenas com entrada vazia. Separar as flags e o caso
        // de vetor pre-alocado. Apos 63 usos exigir nova conferencia.
        auto& v=validadas[i];
        auto& usos=v.usos[4*limpar+2*rec+(lista->capacidade>0)];
        const bool acelerar=opcao==3 && e.entrada==0 && usos;
        const int prefixo=limpar?0:e.entrada;
        if(acelerar) --usos;
        else original(ator,lista,limpar,rec);
        if(!valida(lista) || lista->n<prefixo) e.erro=true;
        else if(lista->n>=131072) e.recuo=true;
        // O modo 2 confere tambem consultas pequenas e com prefixo. No 3,
        // so repetir a visita se a sombra puder habilitar o indice.
        else if(acelerar || opcao==2 || (!e.entrada && lista->n>=64)){
            e.caminho=acelerar?Rapido:Sombra;
            const auto inicioSombra=registro && !acelerar?qpc():0;
            // A sombra compara a ordem e o tamanho pelo prefixo da saida
            // nativa, sem escrever no vetor ou no alocador do jogo.
            {
                Consulta c{lista,rec,!acelerar,prefixo};
                c.visitar(ator);
                e.erro=c.erro || c.n!=lista->n;
                e.recuo=c.indice.desistiu;
                if(!acelerar && opcao==3 && !e.erro && !e.recuo && c.indice.itens)
                    usos=63;
            }
            if(registro && !acelerar) e.sombra=qpc()-inicioSombra;
        }
        if(e.recuo) usos=0;
        if(e.erro){
            e.recuo=true;
            v.bloqueada=true;
            if(acelerar){
                // A entrada era vazia. Descartar a saida parcial e refazer.
                lista->n=0;
                original(ator,lista,limpar,rec);
            }
        }
    }
    if constexpr(registro){
        e.duracao=qpc()-e.inicio;
        e.itens=valida(lista)?lista->n:0;
        registrar(e);
    }
}
static void medir(int i,int opcao,void* ator,Lista* lista,bool limpar,bool rec){
    if(g_reg) return processar<true>(i,opcao,ator,lista,limpar,rec);
    if(i==BP) return consultar(ator,lista,limpar,rec);
    if(opcao==1) return original(ator,lista,limpar,rec);
    processar<false>(i,opcao,ator,lista,limpar,rec);
}

static void blueprint(void* ator,Lista* lista,bool limpar,bool rec){
    int p=perfil.load();
    if(!p || !g_reg) return consultar(ator,lista,limpar,rec);
    medir(BP,p,ator,lista,limpar,rec);
}
static int origem(uintptr_t retorno){
    int a=0,b=N;
    while(a<b){
        int m=(a+b)/2;
        if(chamadas[m]+5<retorno) a=m+1;
        else b=m;
    }
    return a<N && chamadas[a]+5==retorno?a:-1;
}
// O stub comum salta sem empilhar outro retorno. Apenas o indice do CALL
// conhecido segue para a medicao. Um retorno desconhecido delega ao jogo.
__declspec(noinline) static void nativa(void* ator,Lista* lista,bool limpar,bool rec){
    int p=perfil.load();
    int i=p?origem((uintptr_t)_ReturnAddress()-(uintptr_t)base):-1;
    if(i<0 || i==BP) return original(ator,lista,limpar,rec);
    medir(i,p,ator,lista,limpar,rec);
}
static bool conferir(uint8_t* b){
    if(!b || !stubBlueprint || modo!=2 || original!=(Consultar)(b+0x476b240)) return false;
    for(int i=0;i<N;i++){
        auto c=b+chamadas[i];
        int32_t d;
        memcpy(&d,c+1,4);
        auto alvo=i==BP?stubBlueprint:b+0x476b240;
        if(*c!=0xe8 || alvo-(c+5)!=d) return false;
    }
    return true;
}
static bool instalarChamadas(uint8_t* b){
    if(!conferir(b)) return false;
    auto s=(uint8_t*)mapaStub(b+0x8000000,(void*)nativa);
    if(!s) return false;
    DWORD anteriores[N]{};
    int32_t deltas[N]{};
    // Obter todas as permissoes antes de escrever. Restaurar em ordem
    // inversa porque chamadas proximas podem compartilhar a mesma pagina.
    int n=0;
    for(;n<N;n++){
        if(n==BP) continue;
        auto c=b+chamadas[n];
        auto d=s-(c+5);
        if(d!=(int32_t)d || !VirtualProtect(c+1,4,PAGE_EXECUTE_READWRITE,&anteriores[n])) break;
        deltas[n]=(int32_t)d;
    }
    bool ok=n==N && conferir(b);
    if(ok){
        base=b;
        for(int i=0;i<N;i++) if(i!=BP) memcpy(b+chamadas[i]+1,&deltas[i],4);
    }
    while(n--){
        if(n==BP) continue;
        auto c=b+chamadas[n];
        DWORD anterior;
        if(!VirtualProtect(c+1,4,anteriores[n],&anterior)) ok=false;
        if(!FlushInstructionCache(GetCurrentProcess(),c,5)) ok=false;
    }
    return ok;
}
}

static void definirThread(DWORD tid){ Cobertura::threadJogo=tid; }
static void instalarCobertura(uint8_t* b,int opcao){
    if(opcao<1 || opcao>3 || Cobertura::perfil.load()) return;
    if(opcao==1 && !g_reg) return; // Somente medicao, sem consumidor.
    if(!Cobertura::instalarChamadas(b)){
        logf("anexos: cobertura indisponivel"); return;
    }
    Cobertura::perfil=opcao;
    logf("anexos: cobertura modo=%d chamadas=%d",opcao,Cobertura::N);
}

static void gravar(FILE* f){
    using namespace Cobertura;
    if(!f || !g_reg) return;
    static bool cabecalho=false;
    static int64_t escritos[N][Total]{};
    bool escreveu=!cabecalho;
    if(!cabecalho){
        fputs("tipo,inicio_qpc_ms,ms,rva,modo,caminho,limpar,recursiva,entrada,itens,chamadas,sombra_ms,divergencias,recuos,grandes,max_itens,max_ms,perdidos,jogo\n",f);
        cabecalho=true;
    }
    const int p=perfil.load();
    if(!p){
        if(escreveu) fflush(f);
        return;
    }
    Resumo copia[N][Total];
    AcquireSRWLockExclusive(&trava);
    const auto eventos=filas[fila];
    const int n=usados;
    fila^=1; usados=0;
    memcpy(copia,totais,sizeof totais);
    ReleaseSRWLockExclusive(&trava);
    for(int i=0;i<n;i++){
        const auto& e=eventos[i];
        fprintf(f,"evento,%.4f,%.4f,0x%x,%d,%s,%d,%d,%d,%d,1,%.4f,%d,%d,%d,%d,%.4f,0,%d\n",
                ms(e.inicio),ms(e.duracao),chamadas[e.i],p,nomes[e.caminho],e.limpar,e.recursiva,
                e.entrada,e.itens,ms(e.sombra),e.erro,e.recuo,e.itens>=64,e.itens,ms(e.duracao),e.jogo);
    }
    for(int i=0;i<N;i++) for(int j=0;j<Total;j++){
        auto& r=copia[i][j];
        if(escritos[i][j]==r.n) continue;
        escritos[i][j]=r.n;
        escreveu=true;
        fprintf(f,"resumo,0,%.4f,0x%x,%d,%s,-1,-1,-1,%lld,%lld,%.4f,%lld,%lld,%lld,%d,%.4f,%lld,-1\n",
                ms(r.duracao),chamadas[i],p,nomes[j],r.itens,r.n,ms(r.sombra),r.erros,r.recuos,
                r.grandes,r.maxItens,ms(r.maior),r.perdidos);
    }
    if(escreveu || n) fflush(f);
}
