// Incluido depois de Hospital::Pedido. Somente pedidos do jogo alimentam
// o historico. A copia de aquecimento passa diretamente para g_rtGet.
namespace Aprender {
struct Historico {
    Serie lista;
    uint64_t miss,hit;
    int64_t desde,ultimo;
    bool conferido;
};
static thread_local Historico anterior{};
// Filtro de oportunidade. A ordem pode mudar entre sessoes. O pedido de
// aquecimento sempre conserva a tabela e a assinatura de hit da sessao viva.
static uint64_t conjunto(const Tabela& t){
    if(!t.itens || t.n<=0 || t.n>1536) return 0;
    uint64_t soma=0;
    for(int j=0;j<t.n;j++){
        auto sh=(const uint8_t*)t.itens[j];
        if(!sh || sh[0x24]!=8) return 0;
        uint64_t id;
        memcpy(&id,sh+16,8);
        soma+=id;
    }
    return soma;
}
static void observarTroca(const Pedido& p,const Serie& atual){
    const auto& de=anterior.lista;
    if(!anterior.miss || de.n>atual.n || !compativel(de)) return;
    unsigned i=0;
    if(de.n==atual.n){
        while(i<de.n && iguais(de.v+i,atual.v+i,1)) ++i;
        if(i<6 || i==de.n || !iguais(de.v+3,atual.v+i,1) ||
           !iguais(de.v+i+1,atual.v+i+1,de.n-i-1)) return;
    }else if(atual.n-de.n>8 || !compativel(atual) || !iguais(de.v,atual.v,de.n)) return;
    auto grupos=conjunto(p.tabelas[2]);
    if(!grupos) return;
    unsigned k=numObservadas.fetch_add(1);
    if(k>=_countof(observadas)) return;
    observadas[k].troca={de,i,anterior.miss,p.miss,grupos,(unsigned)p.tabelas[2].n,1,atual};
    observadas[k].pronta.store(true,std::memory_order_release);
}
static void pedido(void* cmd,const void* in,uint32_t flags,bool pronto){
    if(!modo) return;
    if(!in || invalido || !g_mapaOk || (flags!=0 && flags!=1)){anterior={};return;}
    auto& p=*(const Pedido*)in;
    auto& t=p.tabelas[1];
    if(!p.miss || p.atributo!=8 || p.payload!=64 || p.indexado!=1 || p.parcial || p.base ||
       p.raygen!=0xd79201e851cdcdeaull || p.callable!=0x8984b2e35b900075ull ||
       !t.itens || t.n<7 || t.n>(int)maxShaders || (unsigned)t.n!=atual.serie.n){
        if(anterior.miss) anterior={};
        return;
    }
    const auto agora=qpc();
    if(anterior.miss && ms(agora-anterior.ultimo)>250) anterior={};
    if(p.miss!=anterior.miss){
        for(int j=0;j<t.n;j++){
            auto sh=(const uint8_t*)t.itens[j];
            if(!sh || sh[0x24]!=7 || memcmp(sh+16,atual.serie.v[j].b,20)){anterior={};return;}
        }
        observarTroca(p,atual.serie);
        anterior={atual.serie,p.miss,p.hit,agora,agora,false};
        return;
    }
    anterior.ultimo=agora;
    if(modo!=2 || !inicial.numTrocas || escritos.load()>=capacidade ||
       numObservadas.load()>=_countof(observadas)) return;
    if(p.hit!=anterior.hit || !pronto || flags!=1){
        anterior.hit=p.hit; anterior.desde=agora; anterior.conferido=false;
        return;
    }
    if(anterior.conferido || ms(agora-anterior.desde)<750) return;
    anterior.conferido=true;
    for(unsigned i=0;i<inicial.numTrocas;i++){
        const auto& r=inicial.trocas[i];
        const int tipo=r.pos?1:0;
        if(r.origem!=p.miss || r.sessoes<2 || vetoTroca[i] || antecipada[tipo] || r.de.n!=(unsigned)t.n ||
           !iguais(r.de.v,atual.serie.v,r.de.n) || p.tabelas[2].n!=(int)r.quantidade ||
           conjunto(p.tabelas[2])!=r.grupos) continue;
        void* itens[maxShaders];
        for(int j=0;j<t.n;j++){
            auto sh=(const uint8_t*)t.itens[j];
            if(!sh || sh[0x24]!=7 || memcmp(sh+16,r.de.v[j].b,20)) return;
            itens[j]=t.itens[j];
        }
        Pedido copia=p;
        if(r.pos) itens[r.pos]=itens[3];
        else{
            const unsigned n=estenderCopia(atual.serie,r.alvo,itens);
            if(!n) return;
            copia.tabelas[1].n=n;
        }
        if(antecipada[tipo].exchange(true)) return;
        copia.tabelas[1].itens=itens;
        copia.miss=r.destino;
        auto inicio=qpc();
        void* resultado=g_rtGet(cmd,&copia,1);
        auto& avisoTroca=avisos[tipo];
        avisoTroca.n=r.de.n;
        avisoTroca.inicio=inicio;
        avisoTroca.para=r.alvo.n;
        avisoTroca.assinatura=copia.miss;
        avisoTroca.pos=r.pos;
        avisoTroca.grupos=r.quantidade;
        avisoTroca.imediato=resultado!=nullptr;
        avisoTroca.custo=ms(qpc()-inicio);
        avisoTroca.pronto.store(true,std::memory_order_release);
        return;
    }
}
}
