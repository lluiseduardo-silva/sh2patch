// ---------- texturas de cubo ----------
// Ao criar uma textura de cubo (6 faces, varios niveis), o jogo trava e destrava cada pedaco pelas versoes genericas, e cada uma despacha
// os comandos e espera a RHIThread. No modo 1 a primeira espera ja deixa a RHIThread parada, e nada novo entra na fila ate o fim da copia, entao
// daqui em diante a trava vai direto a funcao do D3D12. RVAs so do build 17080069.
static const uint32_t CUBO_TRAVA=0x506925F, CUBO_SOLTA=0x506944B, CUBO_GT=0x3FC0010, CUBO_GS=0x3FC1130, CUBO_DT=0x32B9750, CUBO_DS=0x32B9F30;
typedef void*(*CuboGT)(void*,void*,void*,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t*,uint8_t); typedef void(*CuboGS)(void*,void*,void*,uint32_t,uint32_t,uint32_t,uint8_t);
typedef void*(*CuboDT)(void*,void*,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t*,uint8_t); typedef void(*CuboDS)(void*,void*,uint32_t,uint32_t,uint32_t,uint8_t);
static CuboGT o_cuboT; static CuboGS o_cuboS; static CuboDT g_cuboDT; static CuboDS g_cuboDS;
static thread_local void* t_cubo; static thread_local uint32_t t_cuboPos;

// JuntarCubo=2 (experimental). Somente no preenchimento inicial de um cubo
// novo, cada face e uma fatia do array. Os wrappers de array da render usam
// as mesmas rotinas D3D12 de trava e soltura (32B4720 e 32BD0C0) com a
// lista imediata. O motor guarda o upload no comando
// da copia e o executa em ordem. Nao tocar no contexto D3D12 da RHI em paralelo.
using CuboAT = void*(*)(void*,void*,void*,uint32_t,uint32_t,uint32_t,uint32_t*,uint8_t);
using CuboAS = void(*)(void*,void*,void*,uint32_t,uint32_t,uint8_t);
static constexpr uint32_t CUBO_AT=0x32B4B10, CUBO_AS=0x32BD530, CUBO_CMD=0x825DBF8;
static uint8_t* g_cuboBase;
static CuboAT g_cuboAT; static CuboAS g_cuboAS;
static thread_local bool t_cuboFila;
static std::atomic<bool> g_cuboFalha{false};
static bool cuboPodeEnfileirar(void* rhi,void* cmd,void* tex){
    if(!g_cuboBase||!tex||cmd!=g_cuboBase+CUBO_CMD||g_cuboFalha.load()||
       g_tn.load()<3||GetCurrentThreadId()!=GetThreadId(g_th[1])) return false;
    void** v=*(void***)rhi;
    if(v[0x540/8]!=(void*)g_cuboAT||v[0x548/8]!=(void*)g_cuboAS) return false;
    // Mesmo teste da soltura da textura no motor. Restringir ao primeiro
    // adaptador, sem replicar comando para outras GPUs.
    return g_cuboBase[0x825E1F1]!=0 && *(uint32_t*)((uint8_t*)tex+0x130)==1;
}
static uint8_t* cuboCauda(void* cmd){ return *(uint8_t**)((uint8_t*)cmd+8); }
static bool cuboConfereCopia(uint8_t* antes,void* cmd,void* tex,uint32_t indice){
    // A cauda aponta para o campo Next do ultimo comando ainda na lista
    // da thread de render. Apenas observar, sem reter ou modificar o comando.
    uint8_t* fim=cuboCauda(cmd);
    return fim && fim!=antes && *(void**)(fim-8)==g_cuboBase+0x6912C90 &&
           *(void**)(fim+8)==tex && *(uint32_t*)(fim+16)==indice;
}

// So com Registro=1. Mede a chamada inteira da primeira trava, inclusive o trabalho
// dentro dela. O fim e a volta da ultima soltura na CPU, nao a conclusao na GPU.
struct TempoCubo { int64_t inicio,retorno,fim; DWORD tid; uint32_t pedacos,fila; };
static thread_local TempoCubo t_tempoCubo;
static thread_local uint32_t t_mipsCubo;
// Cada produtor reserva uma vaga livre ou descarta a medicao, sem esperar pelo gravador.
// Os dados nao atomicos so sao acessados pelo dono da vaga (produtor ou gravador).
enum : unsigned { CUBO_LIVRE, CUBO_ESCREVENDO, CUBO_PRONTO };
struct VagaCubo { std::atomic<unsigned> estado{CUBO_LIVRE}; TempoCubo dados; };
static constexpr unsigned VAGAS_CUBO=256;
static VagaCubo g_temposCubo[VAGAS_CUBO];
static std::atomic<unsigned> g_proxCubo{0}, g_cubosPerdidos{0}, g_cubosIncompletos{0};
static void cuboMedeSoltura(uint32_t face){
    auto& t=t_tempoCubo;
    if(!t.inicio) return;
    // Seis faces em ordem, todas com os mesmos niveis. Assim o ultimo cubo
    // tambem e entregue ao gravador sem precisar esperar a proxima textura.
    if(face==0) ++t_mipsCubo;
    ++t.pedacos;
    if(face!=5||t.pedacos!=6*t_mipsCubo) return;
    if(!g_reg){ t.inicio=0; return; }
    t.fim=qpc();
    auto& v=g_temposCubo[g_proxCubo.fetch_add(1,std::memory_order_relaxed)%VAGAS_CUBO];
    unsigned livre=CUBO_LIVRE;
    if(v.estado.compare_exchange_strong(livre,CUBO_ESCREVENDO,std::memory_order_acquire,std::memory_order_relaxed)){
        v.dados=t;
        v.estado.store(CUBO_PRONTO,std::memory_order_release);
    } else ++g_cubosPerdidos;
    t.inicio=0;
}
static void cuboGravaTempos(){
    static bool avisou=false;
    if(!avisou&&g_cuboFalha.load()){ avisou=true; logf("aviso: copia de cubo nao confirmada, fila experimental desativada"); }
    if(!g_reg) return;
    for(auto& v:g_temposCubo){
        if(v.estado.load(std::memory_order_acquire)!=CUBO_PRONTO) continue;
        const TempoCubo t=v.dados;
        v.estado.store(CUBO_LIVRE,std::memory_order_release);
        logf("cubo: tid=%lu inicio_qpc_ms=%.4f retorno_qpc_ms=%.4f fim_qpc_ms=%.4f pedacos=%u trava_ms=%.4f total_ms=%.4f fila=%u",
             t.tid,ms(t.inicio),ms(t.retorno),ms(t.fim),t.pedacos,ms(t.retorno-t.inicio),ms(t.fim-t.inicio),t.fila);
    }
    if(unsigned n=g_cubosPerdidos.exchange(0)) logf("aviso: %u medicoes de cubo perdidas (fila cheia)",n);
    if(unsigned n=g_cubosIncompletos.exchange(0)) logf("aviso: %u medicoes de cubo incompletas",n);
}
static bool cuboD3D12(void* rhi){ void** v=*(void***)rhi; return v[0x288/8]==(void*)g_cuboDT&&v[0x290/8]==(void*)g_cuboDS&&v[0x5D8/8]==(void*)o_cuboT&&v[0x5E0/8]==(void*)o_cuboS; }
// O jogo percorre faces e niveis em ordem crescente: posicao menor ou igual a anterior e outra textura no mesmo endereco, com nova espera.
static void* h_cuboT(void* rhi,void* cmd,void* tex,uint32_t face,uint32_t arr,uint32_t mip,uint32_t modo,uint32_t* passo,uint8_t cauda){
    const uint32_t pos=1+face*64+mip;
    bool segue=t_cubo==tex&&pos>t_cuboPos&&cuboD3D12(rhi);
    const bool escrita=modo==1&&arr==0&&face<6&&mip<16&&!cauda&&passo;
    if(segue&&t_cuboFila){
        if(escrita&&cmd==g_cuboBase+CUBO_CMD&&!g_cuboFalha.load()){
            t_cuboPos=pos; g_cuboPed++;
            return g_cuboAT(rhi,cmd,tex,face,mip,modo,passo,cauda);
        }
        segue=false; // Voltar pela trava generica para drenar a fila anterior.
    }
    t_cubo=tex; t_cuboPos=pos; g_cuboPed++;
    if(segue) return g_cuboDT(rhi,tex,face,arr,mip,modo,passo,cauda);
    g_cuboTex++;
    t_cuboFila=g_cuboBase&&escrita&&!face&&!mip&&cuboD3D12(rhi)&&cuboPodeEnfileirar(rhi,cmd,tex);
    if(!g_reg&&!t_cuboFila) return o_cuboT(rhi,cmd,tex,face,arr,mip,modo,passo,cauda);
    if(t_tempoCubo.inicio) ++g_cubosIncompletos;
    t_mipsCubo=0;
    const int64_t inicio=qpc();
    void* p=t_cuboFila ? g_cuboAT(rhi,cmd,tex,face,mip,modo,passo,cauda)
                        : o_cuboT(rhi,cmd,tex,face,arr,mip,modo,passo,cauda);
    const int64_t retorno=qpc();
    t_tempoCubo={inicio,retorno,0,GetCurrentThreadId(),0,0};
    return p;
}
static void h_cuboS(void* rhi,void* cmd,void* tex,uint32_t face,uint32_t arr,uint32_t mip,uint8_t cauda){
    if(t_cuboFila&&t_cubo==tex){
        auto* antes=cuboCauda(cmd);
        g_cuboAS(rhi,cmd,tex,face,mip,cauda);
        if(cuboConfereCopia(antes,cmd,tex,t_tempoCubo.pedacos)) ++t_tempoCubo.fila;
        else g_cuboFalha=true;
        cuboMedeSoltura(face);
    } else if(t_cubo==tex&&cuboD3D12(rhi)){
        g_cuboDS(rhi,tex,face,arr,mip,cauda);
        if(g_reg) cuboMedeSoltura(face);
    } else { t_cubo=nullptr; o_cuboS(rhi,cmd,tex,face,arr,mip,cauda); }
}
static void cuboInstala(uint8_t* b,int liga){
    if(liga<=0) return; static const uint8_t ct[]={0xFF,0x90,0xD8,5,0,0}, cs[]={0xFF,0x90,0xE0,5,0,0};
    static const uint8_t gt[]={0x48,0x89,0x5C,0x24,8,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xEC,0x40}, gs[]={0x48,0x89,0x5C,0x24,8,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xEC,0x30};
    if(memcmp(b+CUBO_TRAVA,ct,6)||memcmp(b+CUBO_SOLTA,cs,6)||memcmp(b+CUBO_GT,gt,sizeof gt)||memcmp(b+CUBO_GS,gs,sizeof gs)){ logf("texturas de cubo: codigo inesperado, nada alterado"); return; }
    o_cuboT=(CuboGT)(b+CUBO_GT); o_cuboS=(CuboGS)(b+CUBO_GS); g_cuboDT=(CuboDT)(b+CUBO_DT); g_cuboDS=(CuboDS)(b+CUBO_DS);
    if(liga==2){
        // Conferir os dois wrappers, o caminho que enfileira e o chamador
        // que entrega a lista imediata. Se divergirem, manter o modo 1.
        static const uint8_t at[]={0x48,0x83,0xEC,0x38,0x48,0x8B,0x44,0x24,0x70,0x49,0x8B,0xC8,0x44,0x8B,0x44,0x24,0x60,
            0x48,0x89,0x44,0x24,0x28,0x8B,0x44,0x24,0x68,0x89,0x44,0x24,0x20,0xE8,0xED,0xFB,0xFF,0xFF,0x48,0x83,0xC4,0x38,0xC3};
        static const uint8_t as[]={0x49,0x8B,0xC8,0x44,0x8B,0x44,0x24,0x28,0xE9,0x83,0xFB,0xFF,0xFF};
        static const uint8_t fila[]={0x48,0x85,0xED,0x0F,0x84,0xF7,0,0,0,0x38,0x15,0x61,0x0E,0xFA,4,0x0F,0x84,0xEB,0,0,0};
        static const uint8_t copia[]={0x48,0x8B,0x4D,8,0x48,0x89,1,0x48,0x8D,0x48,8,0x48,0x89,0x4D,8,0x48,0x89,0x11,
            0x48,0x8D,0x0D,0x99,0x58,0x65,3,0x48,0x89,8,0x48,0x8D,0x48,0x58,0x4C,0x89,0x78,0x10,0x89,0x58,0x18};
        static const uint8_t cmdT[]={0x48,0x8D,0x15,0x9D,0x49,0x1F,3},cmdS[]={0x48,0x8D,0x15,0xB4,0x47,0x1F,3};
        if(!memcmp(b+CUBO_AT,at,sizeof at)&&!memcmp(b+CUBO_AS,as,sizeof as)&&
           !memcmp(b+0x32BD381,fila,sizeof fila)&&!memcmp(b+0x32BD3DE,copia,sizeof copia)&&
           !memcmp(b+0x5069254,cmdT,sizeof cmdT)&&!memcmp(b+0x506943D,cmdS,sizeof cmdS)){
            g_cuboBase=b; g_cuboAT=(CuboAT)(b+CUBO_AT); g_cuboAS=(CuboAS)(b+CUBO_AS);
        } else logf("texturas de cubo: fila nao reconhecida, usando modo 1");
    }
    struct { uint32_t rva; void* alvo; } S[2]={{CUBO_SOLTA,(void*)h_cuboS},{CUBO_TRAVA,(void*)h_cuboT}}; uint8_t* s[2]; int64_t d[2];
    for(int i=0;i<2;i++){ s[i]=(uint8_t*)mapaStub(b+0x8000000,S[i].alvo); d[i]=s[i]?s[i]-(b+S[i].rva+5):0; if(!s[i]||d[i]!=(int32_t)d[i]){ logf("texturas de cubo: sem memoria perto do jogo"); return; } }
    // Destrava primeiro: sozinha, ela so segue para a versao original.
    for(int i=0;i<2;i++){ uint8_t* c=b+S[i].rva; uint8_t n[6]={0xE8,0,0,0,0,0x90}; int32_t r=(int32_t)d[i]; memcpy(n+1,&r,4); DWORD o; if(!VirtualProtect(c,6,PAGE_EXECUTE_READWRITE,&o)){ logf("texturas de cubo: falha ao desviar"); return; }
        memcpy(c,n,6); VirtualProtect(c,6,o,&o); FlushInstructionCache(GetCurrentProcess(),c,6); }
    logf(g_cuboBase?"texturas de cubo: fila nativa experimental":"texturas de cubo: uma espera por textura");
}
