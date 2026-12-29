// Incluido em Hospital. O pedido original continua com o motor, inclusive a
// montagem das assinaturas. Somente IDs da biblioteca podem ser reutilizados.
namespace Aprender {
constexpr unsigned maxShaders=32, maxRegras=64, capacidade=1024;
struct Chave { uint8_t b[20]; };
struct Serie { unsigned n; Chave v[maxShaders]; };
struct Regra { unsigned prefixo, sessoes; Serie destino; };
struct Troca {
    Serie de;
    unsigned pos;
    uint64_t origem,destino,grupos;
    unsigned quantidade,sessoes;
    Serie alvo;
};
constexpr unsigned maxTrocas=16;
struct Perfil {
    unsigned formato, build, n;
    Regra regras[maxRegras];
    unsigned numTrocas;
    Troca trocas[maxTrocas];
};
constexpr unsigned formato=0x240004, build=17080069;
static_assert(sizeof(Chave)==20 && sizeof(Regra)==652);
static int modo=0;
static wchar_t caminho[MAX_PATH]{};
// O render le o retrato da abertura. So a thread de gravacao altera o proximo.
static Perfil inicial{formato,build}, proximo;
static bool registrada[maxRegras]{};
static std::atomic<bool> bloqueada[maxRegras]{};
static std::atomic<bool> vetoTroca[maxTrocas]{}, antecipada[2]{};
static bool registradaTroca[maxTrocas]{};
static struct {
    unsigned n,para,pos,grupos;
    int64_t inicio;
    uint64_t assinatura;
    int imediato;
    double custo;
    std::atomic<bool> pronto{false};
} avisos[2];
static std::atomic<void*> biblioteca[64]{};
static bool iguais(const Chave* a,const Chave* b,unsigned n){
    return !memcmp(a,b,sizeof(Chave)*n);
}
static bool compativel(const Serie& s){
    if(s.n<6 || s.n>maxShaders) return false;
    for(unsigned i=0;i<4;i++) if(memcmp(s.v[i].b,&ordem[i],20)) return false;
    for(unsigned i=0;i<s.n;i++)
        for(unsigned j=0;j<i;j++) if(iguais(s.v+i,s.v+j,1)) return false;
    return true;
}
static bool alvoValido(const Troca& t){
    if(!compativel(t.de)) return false;
    if(!t.pos) return compativel(t.alvo) && t.alvo.n>t.de.n && t.alvo.n-t.de.n<=8 &&
                         iguais(t.alvo.v,t.de.v,t.de.n);
    if(t.pos<6 || t.pos>=t.de.n || t.alvo.n!=t.de.n) return false;
    for(unsigned j=0;j<t.alvo.n;j++)
        if(!iguais(t.alvo.v+j,t.de.v+(j==t.pos?3:j),1)) return false;
    return true;
}
static bool valido(const Perfil& p){
    if(p.formato!=formato || p.build!=build || p.n>maxRegras || p.numTrocas>maxTrocas) return false;
    for(unsigned i=0;i<p.numTrocas;i++){
        const auto& t=p.trocas[i];
        if(!alvoValido(t) || !t.origem ||
           !t.destino || t.destino==t.origem || !t.grupos || !t.quantidade ||
           t.quantidade>1536 || t.sessoes>255) return false;
        for(unsigned j=0;j<i;j++) if(t.origem==p.trocas[j].origem &&
            t.grupos==p.trocas[j].grupos && t.quantidade==p.trocas[j].quantidade) return false;
    }
    for(unsigned i=0;i<p.n;i++){
        auto& r=p.regras[i];
        if(!compativel(r.destino) || r.prefixo<6 || r.prefixo>=r.destino.n ||
           r.destino.n-r.prefixo>8 || r.sessoes>255) return false;
        for(unsigned j=0;j<i;j++) if(p.regras[j].prefixo==r.prefixo &&
            iguais(p.regras[j].destino.v,r.destino.v,r.prefixo)) return false;
    }
    return true;
}
static void iniciar(int opcao,const wchar_t* pasta){
    if(opcao!=1 && opcao!=2) return;
    if(!pasta || !*pasta ||
       swprintf(caminho,MAX_PATH-6,L"%s\\rt-024-17080069-v4.bin",pasta)<=0) return;
    FILE* f=nullptr;
    const auto erro=_wfopen_s(&f,caminho,L"rb");
    if(erro && erro!=ENOENT){logf("RT024: erro de leitura, perfil preservado");return;}
    if(f){
        const auto bytes=fread(&proximo,1,sizeof proximo,f);
        const bool ok=bytes==sizeof proximo && fgetc(f)==EOF && !ferror(f) && valido(proximo);
        fclose(f);
        if(!ok){logf("RT024: perfil invalido, mantendo 0.2.3"); return;}
        inicial=proximo;
    }
    proximo=inicial;
    modo=opcao;
    logf("RT024: modo=%d transicoes=%u trocas=%u",modo,inicial.n,inicial.numTrocas);
}
static void salvar(){
    wchar_t tmp[MAX_PATH];
    if(swprintf(tmp,MAX_PATH,L"%s.tmp",caminho)<=0) return;
    FILE* f=nullptr;
    if(_wfopen_s(&f,tmp,L"wb")){logf("RT024: erro ao gravar perfil temporario"); return;}
    bool ok=fwrite(&proximo,sizeof proximo,1,f)==1;
    if(fclose(f) || !ok || !MoveFileExW(tmp,caminho,MOVEFILE_REPLACE_EXISTING))
        logf("RT024: erro ao atualizar perfil");
}
static void indexar(void* shader,const uint8_t* id){
    if(!modo || !shader || !id || ((uint8_t*)shader)[0x24]!=7 ||
       memcmp((uint8_t*)shader+0x10,id,20)) return;
    for(auto& slot:biblioteca){
        void* vazio=nullptr;
        if(slot.compare_exchange_strong(vazio,shader) || vazio==shader) return;
    }
}
static void* buscar(const Chave& id){
    for(auto& slot:biblioteca){
        auto p=(uint8_t*)slot.load(std::memory_order_acquire);
        if(p && p[0x24]==7 && !memcmp(p+0x10,id.b,20)) return p;
    }
    return nullptr;
}
// Uma transicao por partida contribui no maximo um voto. Destinos
// conflitantes desabilitam o prefixo em vez de adivinhar uma ordem.
static bool aprender(const Serie& de,const Serie& para,bool estavel){
    if(!compativel(de) || para.n<=de.n || !iguais(de.v,para.v,de.n)) return false;
    for(unsigned i=0;i<proximo.n;i++){
        auto& r=proximo.regras[i];
        if(r.prefixo!=de.n || !iguais(r.destino.v,de.v,de.n)) continue;
        if(r.sessoes==0) return false;
        if(r.destino.n!=para.n || !iguais(r.destino.v,para.v,para.n)){
            r.sessoes=0;
            bloqueada[i]=true;
            return true;
        }
        if(!estavel || registrada[i] || r.sessoes==255) return false;
        registrada[i]=true;
        ++r.sessoes;
        return true;
    }
    if(!estavel || proximo.n==maxRegras || para.n-de.n>8 || !compativel(para)) return false;
    registrada[proximo.n]=true;
    proximo.regras[proximo.n++]={de.n,1,para};
    return true;
}
struct Evento {
    int64_t t;
    Serie serie;
    unsigned de,fixo,adaptado,anterior;
    bool aprender;
    std::atomic<bool> pronto{false};
};
// pos=0 indica uma extensao ordenada. Nas demais posicoes o motor voltou
// ao shader padrao do indice 3. A assinatura vem do pedido real da engine.
struct Observada { Troca troca; std::atomic<bool> pronta{false}; };
static Observada observadas[64];
static std::atomic<unsigned> numObservadas{0};
static unsigned lidas=0;
static bool registrarTroca(const Troca& t){
    if(!alvoValido(t)) return false;
    for(unsigned i=0;i<proximo.numTrocas;i++){
        auto& r=proximo.trocas[i];
        if(t.origem!=r.origem || r.grupos!=t.grupos || r.quantidade!=t.quantidade) continue;
        if(!r.sessoes) return false;
        if(r.destino!=t.destino || r.pos!=t.pos || r.de.n!=t.de.n ||
           !iguais(r.de.v,t.de.v,t.de.n) || r.alvo.n!=t.alvo.n || !iguais(r.alvo.v,t.alvo.v,t.alvo.n)){
            r.sessoes=0; vetoTroca[i]=true; return true;
        }
        if(registradaTroca[i]) return false;
        registradaTroca[i]=true;
        if(r.sessoes<255) ++r.sessoes;
        return true;
    }
    if(proximo.numTrocas>=maxTrocas) return false;
    registradaTroca[proximo.numTrocas]=true;
    proximo.trocas[proximo.numTrocas++]=t;
    return true;
}
static Evento fila[capacidade];
static std::atomic<unsigned> escritos{0};
static unsigned lidos=0;
static thread_local struct Estado {
    Serie serie;
    int64_t desde,ultimo;
    unsigned evento;
} atual{};
// Exclusivamente na copia usada para o pedido de fundo. Nunca anexar um
// shader aprendido a lista real, mesmo quando ha duas confirmacoes.
static unsigned estenderCopia(const Serie& s,const Serie& alvo,void** itens){
    if(modo!=2 || !compativel(s)) return 0;
    for(unsigned i=0;i<inicial.n;i++){
        auto& r=inicial.regras[i];
        if(r.sessoes<2 || r.prefixo!=s.n || bloqueada[i] || !iguais(s.v,r.destino.v,s.n)) continue;
        if(alvo.n!=r.destino.n || !iguais(alvo.v,r.destino.v,alvo.n)) return 0;
        for(unsigned j=s.n;j<r.destino.n;j++){
            itens[j]=buscar(r.destino.v[j]);
            if(!itens[j]) return 0;
        }
        return r.destino.n;
    }
    return 0;
}
// A serie e copiada ANTES da expansao. A regra fixa da 0.2.3 tem prioridade.
// O retorno indica exclusivamente a ativacao da regra fixa (fase12).
static bool processar(Lista* l){
    if(!l || !l->dados || l->n<1 || l->n>(int)maxShaders || l->n>l->capacidade){
        atual={}; return false;
    }
    const unsigned n=(unsigned)l->n;
    bool mudou=n!=atual.serie.n;
    for(unsigned i=0;i<n;i++){
        auto sh=(const uint8_t*)l->dados[i];
        if(!sh || sh[0x24]!=7){atual={};return false;}
        if(mudou || memcmp(atual.serie.v[i].b,sh+0x10,20)){
            mudou=true;
            memcpy(atual.serie.v[i].b,sh+0x10,20);
        }
    }
    const unsigned anterior=atual.serie.n;
    atual.serie.n=n;
    const int64_t agora=qpc();
    if(atual.ultimo && ms(agora-atual.ultimo)>250) atual.desde=agora;
    atual.ultimo=agora;
    bool fixo=completar(l);
    if(mudou){
        const unsigned i=escritos.fetch_add(1);
        if(i<capacidade){
            auto& e=fila[i];
            e.t=agora;
            e.serie=atual.serie;
            e.de=anterior;
            e.anterior=atual.evento;
            e.fixo=fixo?l->n:0;
            e.adaptado=0; // Manter compatibilidade com os registros das primeiras compilacoes.
            e.aprender=atual.desde && ms(agora-atual.desde)>=500;
            e.pronto.store(true,std::memory_order_release);
            atual.evento=i+1;
        }
        atual.desde=agora;
    }
    return fixo;
}
static void gravar(FILE* f){
    if(!modo) return;
    for(auto& avisoTroca:avisos) if(avisoTroca.pronto.exchange(false)){
        logf("RT024: troca preparada inicio_qpc_ms=%.4f de=%u para=%u pos=%u miss=%016llx grupos=%u imediato=%d chamada_ms=%.3f",
             ms(avisoTroca.inicio),avisoTroca.n,avisoTroca.para,avisoTroca.pos,avisoTroca.assinatura,
             avisoTroca.grupos,avisoTroca.imediato,avisoTroca.custo);
    }
    bool atualizar=false, mudou=false;
    while(lidos<capacidade && fila[lidos].pronto.load(std::memory_order_acquire)){
        auto& e=fila[lidos];
        if(e.anterior && e.anterior<=lidos)
            atualizar|=aprender(fila[e.anterior-1].serie,e.serie,e.aprender);
        if(f){
            fprintf(f,"%.4f,%u,%u,%u,%u,",ms(e.t),e.de,e.serie.n,e.fixo,e.adaptado);
            for(unsigned j=0;j<e.serie.n;j++){
                if(j) fputc(' ',f);
                for(auto b:e.serie.v[j].b) fprintf(f,"%02x",b);
            }
            fputc('\n',f);
        }
        ++lidos;
        mudou=true;
        logf("RT024: lista %u para %u, fixo=%u adaptado=%u",e.de,e.serie.n,e.fixo,e.adaptado);
    }
    if(f && mudou) fflush(f);
    while(lidas<_countof(observadas) && observadas[lidas].pronta.load(std::memory_order_acquire)){
        const auto& t=observadas[lidas++].troca;
        atualizar|=registrarTroca(t);
        logf("RT024: troca observada n=%u pos=%u grupos=%u",t.de.n,t.pos,t.quantidade);
    }
    if(atualizar) salvar();
    if(lidos==capacidade && escritos.load()>capacidade){logf("RT024: fila cheia"); ++lidos;}
}
}
