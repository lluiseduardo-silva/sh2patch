// SH2Patch: instrumentacao para SILENT HILL 2 (UE 5.1.1). Nao altera dados do jogo:
// mede cada quadro e atribui as travadas a pipelines, builds de BLAS, alocacoes ou CPU.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <atomic>
#include <mutex>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cmath>
#include <initializer_list>
#include <intrin.h>
extern "C" { extern const size_t vt_Index,vt_GfxPSO,vt_CsPSO,vt_Committed,vt_Heap,vt_Placed,vt_StreamPSO,vt_StateObj,vt_AddState,vt_BuildAS,vt_Exec,vt_MakeRes,vt_Evict,vt_EnqRes; }

static HMODULE g_self; static wchar_t g_dir[MAX_PATH];
static double g_qpf; static int64_t g_t0;
static int64_t qpc(){ LARGE_INTEGER l; QueryPerformanceCounter(&l); return l.QuadPart; }
static double ms(int64_t d){ return d*1000.0/g_qpf; }

// ---------- log ----------
static CRITICAL_SECTION g_lcs; static FILE* g_log; static bool g_reg=true; // Registro=0: so o sh2patch.log, sem CSV por quadro
static void logf(const char* f,...){
    char b[1024]; va_list a; va_start(a,f); vsnprintf(b,sizeof b,f,a); va_end(a);
    EnterCriticalSection(&g_lcs);
    if(g_log){ fprintf(g_log,"[%10.3f] %s\n",ms(qpc()-g_t0)/1000,b); fflush(g_log); }
    LeaveCriticalSection(&g_lcs);
}

// ---------- contadores do quadro ----------
enum { C_PSO, C_PSO_BLOCK, C_RTPSO, C_ALLOC, C_HEAP, C_PLACED, C_N };
struct Acc { std::atomic<int64_t> t{0}; std::atomic<uint32_t> n{0}; std::atomic<int64_t> mx{0}; };
static Acc g_acc[C_N];
static std::atomic<uint32_t> g_blas{0}, g_blasUpd{0}, g_tlas{0}; static std::atomic<uint64_t> g_prims{0}, g_maxPrims{0};
static std::atomic<uint32_t> g_marker{0}, g_reuse{0};
// Tipo de oclusao (r.HZBOcclusion, RVA valida so para o exe conhecido). Em 2 (HZB), a thread de renderizacao
// para no meio do quadro ate a RHI esvaziar a fila (UE-347709). F10 alterna entre o valor do jogo e o nosso.
static volatile LONG* g_hzb; static int g_hzbNovo=-1, g_hzbJogo=-1, g_altSeg=0; static std::atomic<int> g_ajuste{0}; static std::atomic<bool> g_liga{true}; static std::mutex g_hzbM;
static void aplicaOclusao(bool liga){ std::lock_guard<std::mutex> lk(g_hzbM); if(!g_hzb||g_hzbNovo<0) return; LONG v=*g_hzb; if(v<0||v>2) return;
    if((v!=g_hzbNovo||g_hzbJogo<0)&&v!=g_hzbJogo){ g_hzbJogo=v; logf("oclusao: o jogo pediu r.HZBOcclusion=%ld, ajuste %s",v,liga?"LIGADO":"DESLIGADO"); } LONG q=liga?g_hzbNovo:g_hzbJogo; if(v!=q) InterlockedExchange(g_hzb,q); g_ajuste=liga?1:0; }
// Quadros de folga das consultas de oclusao. O motor guarda resultados de ate 4 quadros, mas neste exe a conta e
// min(4, GNumAlternateFrameRenderingGroups), que vale 1 com uma placa so: a renderizacao espera a GPU acabar o quadro
// anterior. Os 5 pontos que fazem essa conta passam a ler um numero nosso, guardado no enchimento (int3) depois da
// primeira funcao. So na memoria, e so se todos os bytes forem os esperados.
static const uint32_t OCL_G=0x7E27E10, OCL_CAVE=0x3838814; static volatile LONG* g_oclN; static int g_oclNovo=0; static std::atomic<bool> g_oclLiga{true};
static void oclEscreve(LONG n){ if(!g_oclN||*g_oclN==n) return; DWORD o; if(!VirtualProtect((void*)g_oclN,4,PAGE_EXECUTE_READWRITE,&o)) return; InterlockedExchange(g_oclN,n); VirtualProtect((void*)g_oclN,4,o,&o); }
static bool oclInstala(uint8_t* b){
    static const struct { uint32_t rva; uint8_t n; uint8_t op[4]; } S[]={ // cmp [G],reg  e  cmovl reg,[G]
        {0x382D217,3,{0x44,0x39,0x3D}},{0x382D222,4,{0x44,0x0F,0x4C,0x3D}},{0x3837B2D,2,{0x39,0x0D}},{0x3837B33,3,{0x0F,0x4C,0x0D}},
        {0x3838805,2,{0x39,0x05}},{0x383880B,3,{0x0F,0x4C,0x05}},{0x384A50B,3,{0x44,0x39,0x35}},{0x384A51E,4,{0x44,0x0F,0x4C,0x35}},
        {0x384A594,3,{0x44,0x39,0x35}},{0x384A59B,4,{0x44,0x0F,0x4C,0x35}} };
    for(auto& x:S){ int32_t d; memcpy(&d,b+x.rva+x.n,4); if(memcmp(b+x.rva,x.op,x.n)||x.rva+x.n+4+d!=OCL_G) { logf("oclusao: codigo diferente em %X, folga nao aplicada",x.rva); return false; } }
    for(int i=-1;i<12;i++) if(b[OCL_CAVE+i]!=0xCC){ logf("oclusao: enchimento ocupado, folga nao aplicada"); return false; }
    if(*(int32_t*)(b+OCL_G)!=1){ logf("oclusao: grupos de quadros alternados=%d, folga nao aplicada",*(int32_t*)(b+OCL_G)); return false; }
    g_oclN=(volatile LONG*)(b+OCL_CAVE); oclEscreve(1); if(*g_oclN!=1){ g_oclN=nullptr; logf("oclusao: memoria protegida, folga nao aplicada"); return false; }
    for(auto& x:S){ DWORD o; uint8_t* q=b+x.rva+x.n; int32_t d=(int32_t)OCL_CAVE-(int32_t)(x.rva+x.n+4);
        if(!VirtualProtect(q,4,PAGE_EXECUTE_READWRITE,&o)){ logf("oclusao: falha ao trocar %X (os demais leem o mesmo valor do jogo)",x.rva); g_oclN=nullptr; return false; }
        memcpy(q,&d,4); VirtualProtect(q,4,o,&o); }
    FlushInstructionCache(GetCurrentProcess(),b+0x382D000,0x1E000); return true;
}
// Limite de triangulos de geometria de ray tracing (BLAS) construidos por quadro: r.RayTracing.Geometry.
// MaxBuiltPrimitivesPerFrame, -1 no jogo (constroi tudo de uma vez). O motor le o valor a cada quadro.
static volatile LONG* g_blasLim; static int g_blasNovo=0, g_blasJogo=-1; static std::atomic<bool> g_blasLiga{true};
// Com o limite, o motor guarda os pedidos em uma fila, e a placa travava (887A0006) ao carregar outra area com ela cheia.
// Por isso o limite so vale com o jogo correndo normalmente: blasThread o solta nos carregamentos, e o motor volta a montar na hora.
static std::atomic<bool> g_blasSolto{true}; static std::atomic<uint32_t> g_blasTot{0};
static void blasEscreve(){ if(!g_blasLim) return; LONG q=g_blasLiga&&!g_blasSolto?g_blasNovo:g_blasJogo; if(*g_blasLim!=q) InterlockedExchange(g_blasLim,q); }
static void blasAplica(bool l){ g_blasLiga=l; blasEscreve(); }
// O que o F10 (e AlternarSeg) alterna: o ajuste mais novo em teste. Devolve o novo estado.
static bool alterna(){ bool l;
    if(g_blasLim){ l=!g_blasLiga; blasAplica(l); logf("alterna: limite de geometria de ray tracing %s (%ld)",l?"LIGADO":"DESLIGADO",*g_blasLim); }
    else if(g_oclN){ l=!g_oclLiga; g_oclLiga=l; oclEscreve(l?g_oclNovo:1); logf("alterna: folga da oclusao %s (%ld)",l?"LIGADA":"DESLIGADA",*g_oclN); }
    else { l=!g_liga; g_liga=l; aplicaOclusao(l); logf("alterna: r.HZBOcclusion %s (%ld)",l?"LIGADO":"DESLIGADO",g_hzb?*g_hzb:-1); }
    return l; }
static void add(int c,int64_t d){ g_acc[c].t+=d; g_acc[c].n++; int64_t m=g_acc[c].mx.load(); while(d>m&&!g_acc[c].mx.compare_exchange_weak(m,d)); }

// A thread que chama e do caminho do quadro (jogo, render, RHI)?
static DWORD g_mainTid; static HWND g_hwnd; static std::atomic<bool> g_fim{false};
static bool frameThread(){
    static thread_local int k=-1;
    if(k<0){ k=0; if(GetCurrentThreadId()==g_mainTid) k=1; else { PWSTR s=nullptr;
        if(SUCCEEDED(GetThreadDescription(GetCurrentThread(),&s))&&s){ if(wcsstr(s,L"RHIThread")||wcsstr(s,L"RenderThread")) k=1; LocalFree(s);} } }
    return k==1;
}

struct Frame { double t; float dt; uint32_t n[C_N]; float tot[C_N], mx[C_N]; uint32_t blas,upd,tlas; uint64_t prims,maxPrims; uint32_t reuse,marker,ajuste,ocl; int32_t blim;
    int64_t end,firstExec; uint64_t fence; float cpu[12]; uint32_t nexec; float execMs; uint64_t ioBytes; uint32_t ioOps,faults; uint32_t telaN,telaV; double telaT; int32_t telaM; };
static const int TN=12; static HANDLE g_th[TN]; static char g_thn[TN][48]; static std::atomic<int> g_tn{0}; static uint64_t g_cyc[TN]; static double g_tscMs;
static std::atomic<int64_t> g_firstExec{0}; static std::atomic<uint32_t> g_nexec{0}; static std::atomic<int64_t> g_execT{0};
static ID3D12CommandQueue* g_q; static ID3D12Fence* g_fence; static std::atomic<uint64_t> g_fv{0};
static const uint32_t GN=1<<12; static std::atomic<int64_t> g_gdone[GN]; static std::atomic<uint64_t> g_gseen{0}; static HANDLE g_gev;
static const uint32_t RN=1<<14; static Frame g_ring[RN]; static std::atomic<uint32_t> g_w{0}; static uint32_t g_r=0;
static std::atomic<int64_t> g_lastPresent{0}; static std::atomic<uint32_t> g_frameNo{0};
static std::atomic<uint32_t> g_cuboTex{0}, g_cuboPed{0}; // cubo.inl
static void cuboGravaTempos();
static float g_ema=16.f; static std::atomic<float> g_thr{40.f};

// Pedidos na fila do motor (FRayTracingGeometryManager): total do vetor menos as posicoes livres. Leitura sem trava, so para decidir.
static volatile LONG* g_blasFila; static int blasPend(){ LONG n=g_blasFila[0]-g_blasFila[11]; return n>0&&n<1000000?(int)n:0; }
// Solta o limite quando o jogo fica 150 ms sem apresentar quadro (carregamento) ou a fila passa de 200 pedidos. Nos registros, andando
// pela cidade a fila simulada chegou a 173; nos carregamentos, de 257 a 454, ate 13 s depois da parada. Volta depois de 15 s calmos.
// Muita geometria montada em 100 ms so adia essa volta: na 0.2.1 ela tambem soltava o limite, e andando pela rua isso acontecia bem no
// quadro da rajada, que entao era montada de uma vez (travada nova 16 s depois da primeira cena, em 6 de 12 voltas).
// Na rua a fila tambem passou de 200 (ate 248), com 3 a 17 ms sem quadro; nos carregamentos, com 22 a 37 ms. Por isso a fila acima de
// 200 so solta o limite com mais de 20 ms sem quadro, ou acima de 350 em qualquer caso.
static DWORD WINAPI blasThread(void*){
    const int FILA=200, CHEIA=350; const double PARADA=150, LENTO=20, CALMA=15000; int64_t agito=qpc(), jan=agito; uint32_t t0=g_blasTot; int pico=0;
    for(;;){ Sleep(5); if(g_fim) return 0; int64_t now=qpc(), lp=g_lastPresent; int n=blasPend(); double par=lp&&now>lp?ms(now-lp):0; if(n>pico) pico=n;
        uint32_t t=g_blasTot, d=t-t0; if(ms(now-jan)>=100){ jan=now; t0=t; }
        bool a=!lp||par>PARADA||n>CHEIA||(n>FILA&&par>LENTO); if(a||d>(uint32_t)FILA) agito=now;
        if(a&&!g_blasSolto){ g_blasSolto=true; blasEscreve(); logf("ray tracing: limite solto (fila %d, pico %d, %.0f ms sem quadro)",n,pico,par); pico=0; }
        else if(g_blasSolto&&ms(now-agito)>CALMA){ g_blasSolto=false; blasEscreve(); logf("ray tracing: limite aplicado (fila %d)",n); pico=0; }
    }
}

// Ultimo quadro que de fato chegou ao monitor (numero do Present, contagem de atualizacoes da tela e instante), lido sem interceptar o Present.
static void onFrame(IDXGISwapChain3* sc){
    int64_t now=qpc(), last=g_lastPresent.exchange(now); if(!last) return;
    uint32_t w=g_w.load(std::memory_order_relaxed); Frame& f=g_ring[w%RN];
    f.t=ms(now-g_t0)/1000; f.dt=(float)ms(now-last);
    for(int i=0;i<C_N;i++){ f.n[i]=g_acc[i].n.exchange(0); f.tot[i]=(float)ms(g_acc[i].t.exchange(0)); f.mx[i]=(float)ms(g_acc[i].mx.exchange(0)); }
    f.blas=g_blas.exchange(0); f.upd=g_blasUpd.exchange(0); f.tlas=g_tlas.exchange(0); f.prims=g_prims.exchange(0); f.maxPrims=g_maxPrims.exchange(0); f.reuse=g_reuse.exchange(0); f.marker=g_marker.exchange(0); f.ajuste=g_hzb?(uint32_t)*g_hzb:9; f.ocl=g_oclN?(uint32_t)*g_oclN:1; f.blim=g_blasLim?(int32_t)*g_blasLim:-1;
    f.end=now; f.firstExec=g_firstExec.exchange(0); f.nexec=g_nexec.exchange(0); f.execMs=(float)ms(g_execT.exchange(0));
    int tn=g_tn; for(int i=0;i<TN;i++){ ULONG64 c=0; f.cpu[i]=0; if(i<tn&&QueryThreadCycleTime(g_th[i],&c)){ if(g_cyc[i]) f.cpu[i]=(float)((c-g_cyc[i])/g_tscMs); g_cyc[i]=c; } }
    static uint64_t lb=0,lo=0; static DWORD lf=0; IO_COUNTERS io; if(GetProcessIoCounters(GetCurrentProcess(),&io)){ f.ioBytes=io.ReadTransferCount-lb; f.ioOps=(uint32_t)(io.ReadOperationCount-lo); lb=io.ReadTransferCount; lo=io.ReadOperationCount; }
    PROCESS_MEMORY_COUNTERS pm; if(K32GetProcessMemoryInfo(GetCurrentProcess(),&pm,sizeof pm)){ f.faults=pm.PageFaultCount-lf; lf=pm.PageFaultCount; }
    f.telaN=f.telaV=0; f.telaT=0; { DXGI_FRAME_STATISTICS fs={}; if(sc&&SUCCEEDED(sc->GetFrameStatistics(&fs))&&fs.SyncQPCTime.QuadPart){ f.telaN=fs.PresentCount; f.telaV=fs.PresentRefreshCount; f.telaT=ms(fs.SyncQPCTime.QuadPart-g_t0); } }
    // Modo de exibicao: 0 = composto pelo Windows, 1 = overlay de hardware, 2 = direto, 3 = falha de composicao, -1 = nao informado.
    { static IDXGISwapChain3* dono=nullptr; static IDXGISwapChainMedia* md=nullptr; if(sc&&sc!=dono){ if(md) md->Release(); md=nullptr; dono=sc; HRESULT h=sc->QueryInterface(IID_PPV_ARGS(&md)); logf("modo de exibicao: consulta %s (0x%08lX)",SUCCEEDED(h)?"disponivel":"indisponivel",h); }
      DXGI_FRAME_STATISTICS_MEDIA m={}; f.telaM=md&&SUCCEEDED(md->GetFrameStatisticsMedia(&m))?(int32_t)m.CompositionMode:-1; }
    f.fence=0; if(g_q&&g_fence){ uint64_t v=++g_fv; g_gdone[v%GN]=0; if(SUCCEEDED(g_q->Signal(g_fence,v))) f.fence=v; }
    if(f.dt<100) g_ema+=0.05f*(f.dt-g_ema);
    float th=g_ema*1.8f; if(th<g_ema+4) th=g_ema+4; g_thr=th;
    g_w.store(w+1,std::memory_order_release); g_frameNo++;
}

// ---------- identidade de cada alocacao ----------
struct Al { double t; float ms; uint8_t kind,heap; uint32_t hflags,rflags,state; uint8_t dim; uint32_t fmt; uint64_t w; uint32_t h,d,mips; DWORD tid; uint32_t bt[14]; };
static const uint32_t AN=1<<14; static Al g_al[AN]; static std::atomic<uint32_t> g_aw{0}; static std::atomic<uint32_t> g_aok[AN];
static void noteAlloc(int kind,int64_t d,D3D12_HEAP_TYPE ht,UINT hf,const D3D12_RESOURCE_DESC*x,uint64_t size,UINT st){
    uint32_t i=g_aw++; Al& a=g_al[i%AN]; a.t=ms(qpc()-g_t0)/1000; a.ms=(float)ms(d); a.kind=(uint8_t)kind; a.heap=(uint8_t)ht; a.hflags=hf; a.state=st;
    if(x){ a.rflags=x->Flags; a.dim=(uint8_t)x->Dimension; a.fmt=x->Format; a.w=x->Width; a.h=x->Height; a.d=x->DepthOrArraySize; a.mips=x->MipLevels; }
    else { a.rflags=a.fmt=a.h=a.d=a.mips=0; a.dim=0; a.w=size; }
    a.tid=GetCurrentThreadId(); void* b[14]={}; RtlCaptureStackBackTrace(2,14,b,nullptr); uintptr_t m=(uintptr_t)GetModuleHandleW(nullptr);
    for(int k=0;k<14;k++){ uintptr_t v=(uintptr_t)b[k]; a.bt[k]=v>m&&v-m<0x9000000?(uint32_t)(v-m):0; }
    g_aok[i%AN].store(i+1,std::memory_order_release);
}
// ---------- reciclagem ----------
// O jogo cria e destroi os mesmos blocos de memoria durante a travessia, e cada criacao custa 0,6 a 3 ms no quadro.
// Guardamos uma referencia nossa; quando so ela resta, a engine ja descartou o bloco (depois do fence da GPU) e ele volta ao uso.
// So entram buffers de UPLOAD (estado fixo, sem conteudo inicial esperado) e heaps criados com CREATE_NOT_ZEROED.
static int g_recUpload=0, g_recHeap=0; static std::atomic<bool> g_recPausa{false}; static uint64_t g_capUpload, g_capHeap; // limites de memoria OCIOSA guardada
struct Pool { SRWLOCK l=SRWLOCK_INIT; struct E{ IUnknown* o; uint64_t size,align; UINT flags,rflags; int type; bool ev; } e[512]; int n=0; uint64_t held=0; std::atomic<uint32_t> hit{0},miss{0}; };
static Pool g_pu,g_ph;
// A engine tira da placa (Evict) o que passa muito tempo sem uso. Um bloco nosso pode ser solto nesse estado; quem o recebe de volta
// supoe que ele esta residente, e a GPU travaria ao usa-lo. Por isso anotamos o Evict e chamamos MakeResident antes de devolver.
static HRESULT(STDMETHODCALLTYPE*o_Mk)(ID3D12Device*,UINT,ID3D12Pageable*const*); static std::atomic<uint32_t> g_evBloco{0}, g_evReuso{0};
static void poolMark(UINT n,ID3D12Pageable*const* o,bool ev){ if(!o) return;
    for(Pool* p:{&g_pu,&g_ph}){ AcquireSRWLockExclusive(&p->l);
        for(UINT k=0;k<n;k++) for(int i=0;i<p->n;i++) if((void*)p->e[i].o==(void*)o[k]){ p->e[i].ev=ev; if(ev) g_evBloco++; break; }
        ReleaseSRWLockExclusive(&p->l); } }
static ID3D12Device* g_dev;
static HRESULT poolTake(Pool& p,uint64_t size,uint64_t al,UINT fl,UINT rf,int ty,REFIID r,void** v){
    HRESULT hr=E_FAIL; ID3D12Pageable* volta=nullptr; AcquireSRWLockExclusive(&p.l);
    for(int i=0;i<p.n;i++){ auto& e=p.e[i]; if(e.size!=size||e.align!=al||e.flags!=fl||e.rflags!=rf||e.type!=ty) continue;
        if(e.o->AddRef()==2) hr=e.o->QueryInterface(r,v); e.o->Release(); if(SUCCEEDED(hr)){ if(e.ev){ e.ev=false; volta=(ID3D12Pageable*)e.o; } break; } }
    ReleaseSRWLockExclusive(&p.l);
    if(volta){ g_evReuso++; HRESULT m=o_Mk&&g_dev?o_Mk(g_dev,1,&volta):E_FAIL; if(FAILED(m)){ ((IUnknown*)*v)->Release(); *v=nullptr; hr=m; } }
    if(SUCCEEDED(hr)) p.hit++; else p.miss++; return hr;
}
static void poolKeep(Pool& p,void* o,uint64_t size,uint64_t al,UINT fl,UINT rf,int ty){
    AcquireSRWLockExclusive(&p.l);
    if(p.n<512){ auto u=(IUnknown*)o; u->AddRef(); p.e[p.n++]={u,size,al,fl,rf,ty,false}; p.held+=size; }
    ReleaseSRWLockExclusive(&p.l);
}
// Devolve ao sistema o que estiver ocioso acima do limite. No maximo 4 por chamada, fora da trava, para nao gerar travada.
static uint64_t poolTrim(Pool& p,uint64_t cap){
    IUnknown* rel[4]; int nr=0; uint64_t idle=0; AcquireSRWLockExclusive(&p.l);
    for(int i=p.n-1;i>=0;i--){ auto& e=p.e[i]; bool id=e.o->AddRef()==2; e.o->Release(); if(!id) continue;
        if(idle+e.size>cap&&nr<4){ rel[nr++]=e.o; p.held-=e.size; p.e[i]=p.e[--p.n]; } else idle+=e.size; }
    ReleaseSRWLockExclusive(&p.l); for(int i=0;i<nr;i++) rel[i]->Release(); return idle;
}
// ---------- hooks por slot de vtable ----------
struct Hook { void** slot; void* orig; };
static bool patch(void** slot,void* det,void** orig,const char* n){
    if(*slot==det) return true;
    DWORD o; if(!VirtualProtect(slot,8,PAGE_READWRITE,&o)){ logf("hook %s falhou (%lu)",n,GetLastError()); return false; }
    *orig=*slot; MemoryBarrier(); InterlockedExchangePointer(slot,det); VirtualProtect(slot,8,o,&o);
    HMODULE m=nullptr; char mn[MAX_PATH]="?"; GetModuleHandleExA(6,(LPCSTR)*orig,&m); if(m) GetModuleFileNameA(m,mn,MAX_PATH);
    logf("hook %s ok, original em %s",n,mn); return true;
}
static thread_local int t_in=0; struct In{ bool top; In(){top=t_in++==0;} ~In(){t_in--;} };
#define TIMED(cat,call) In g; int64_t a=qpc(); HRESULT hr=call; if(g.top) add(cat,qpc()-a); return hr;

// Present nao e interceptado: o overlay da Steam tambem o altera e os dois entram em recursao infinita.
// O quadro e marcado em GetCurrentBackBufferIndex, chamado em volta de cada Present, quando o contador de Presents avanca.
static UINT(STDMETHODCALLTYPE*o_Idx)(IDXGISwapChain3*);
static std::atomic<UINT> g_pc{0}; static std::atomic<uint32_t> g_skipped{0};
static UINT STDMETHODCALLTYPE h_Idx(IDXGISwapChain3*s){
    UINT r=o_Idx(s), c=0, l=g_pc;
    if(SUCCEEDED(s->GetLastPresentCount(&c))&&c!=l&&g_pc.compare_exchange_strong(l,c)){ if(l&&c>l+1) g_skipped+=c-l-1; onFrame(s); }
    return r;
}
static HRESULT STDMETHODCALLTYPE h_Mk(ID3D12Device*d,UINT n,ID3D12Pageable*const*o){ HRESULT hr=o_Mk(d,n,o); if(SUCCEEDED(hr)) poolMark(n,o,false); return hr; }
static HRESULT(STDMETHODCALLTYPE*o_Ev)(ID3D12Device*,UINT,ID3D12Pageable*const*);
static HRESULT STDMETHODCALLTYPE h_Ev(ID3D12Device*d,UINT n,ID3D12Pageable*const*o){ HRESULT hr=o_Ev(d,n,o); if(SUCCEEDED(hr)) poolMark(n,o,true); return hr; }
static HRESULT(STDMETHODCALLTYPE*o_Eq)(ID3D12Device3*,D3D12_RESIDENCY_FLAGS,UINT,ID3D12Pageable*const*,ID3D12Fence*,UINT64);
static HRESULT STDMETHODCALLTYPE h_Eq(ID3D12Device3*d,D3D12_RESIDENCY_FLAGS f,UINT n,ID3D12Pageable*const*o,ID3D12Fence*x,UINT64 v){ HRESULT hr=o_Eq(d,f,n,o,x,v); if(SUCCEEDED(hr)) poolMark(n,o,false); return hr; }
static int psoCat(){ return frameThread()?C_PSO_BLOCK:C_PSO; }
static HRESULT(STDMETHODCALLTYPE*o_Gfx)(ID3D12Device*,const D3D12_GRAPHICS_PIPELINE_STATE_DESC*,REFIID,void**);
static HRESULT STDMETHODCALLTYPE h_Gfx(ID3D12Device*d,const D3D12_GRAPHICS_PIPELINE_STATE_DESC*p,REFIID r,void**v){ TIMED(psoCat(),o_Gfx(d,p,r,v)) }
static HRESULT(STDMETHODCALLTYPE*o_Cs)(ID3D12Device*,const D3D12_COMPUTE_PIPELINE_STATE_DESC*,REFIID,void**);
static HRESULT STDMETHODCALLTYPE h_Cs(ID3D12Device*d,const D3D12_COMPUTE_PIPELINE_STATE_DESC*p,REFIID r,void**v){ TIMED(psoCat(),o_Cs(d,p,r,v)) }
static HRESULT(STDMETHODCALLTYPE*o_St)(ID3D12Device2*,const D3D12_PIPELINE_STATE_STREAM_DESC*,REFIID,void**);
static HRESULT STDMETHODCALLTYPE h_St(ID3D12Device2*d,const D3D12_PIPELINE_STATE_STREAM_DESC*p,REFIID r,void**v){ TIMED(psoCat(),o_St(d,p,r,v)) }
static HRESULT(STDMETHODCALLTYPE*o_So)(ID3D12Device5*,const D3D12_STATE_OBJECT_DESC*,REFIID,void**);
static HRESULT STDMETHODCALLTYPE h_So(ID3D12Device5*d,const D3D12_STATE_OBJECT_DESC*p,REFIID r,void**v){ TIMED(C_RTPSO,o_So(d,p,r,v)) }
static HRESULT(STDMETHODCALLTYPE*o_As)(ID3D12Device7*,const D3D12_STATE_OBJECT_DESC*,ID3D12StateObject*,REFIID,void**);
static HRESULT STDMETHODCALLTYPE h_As(ID3D12Device7*d,const D3D12_STATE_OBJECT_DESC*p,ID3D12StateObject*g0,REFIID r,void**v){ TIMED(C_RTPSO,o_As(d,p,g0,r,v)) }
static HRESULT(STDMETHODCALLTYPE*o_Cm)(ID3D12Device*,const D3D12_HEAP_PROPERTIES*,D3D12_HEAP_FLAGS,const D3D12_RESOURCE_DESC*,D3D12_RESOURCE_STATES,const D3D12_CLEAR_VALUE*,REFIID,void**);
static HRESULT STDMETHODCALLTYPE h_Cm(ID3D12Device*d,const D3D12_HEAP_PROPERTIES*h,D3D12_HEAP_FLAGS f,const D3D12_RESOURCE_DESC*x,D3D12_RESOURCE_STATES s,const D3D12_CLEAR_VALUE*c,REFIID r,void**v){ In g; int64_t a=qpc();
    bool rec=g_recUpload&&!g_recPausa&&g.top&&v&&h->Type==D3D12_HEAP_TYPE_UPLOAD&&x->Dimension==D3D12_RESOURCE_DIMENSION_BUFFER&&x->Width>=(1u<<20)&&s==D3D12_RESOURCE_STATE_GENERIC_READ&&!c;
    if(rec&&SUCCEEDED(poolTake(g_pu,x->Width,x->Alignment,f,x->Flags,h->Type,r,v))){ g_reuse++; return S_OK; }
    HRESULT hr=o_Cm(d,h,f,x,s,c,r,v); if(rec&&SUCCEEDED(hr)&&*v) poolKeep(g_pu,*v,x->Width,x->Alignment,f,x->Flags,h->Type); a=qpc()-a; if(g.top){ add(C_ALLOC,a); noteAlloc(0,a,h->Type,f,x,0,s);} return hr; }
static HRESULT(STDMETHODCALLTYPE*o_Hp)(ID3D12Device*,const D3D12_HEAP_DESC*,REFIID,void**);
static HRESULT STDMETHODCALLTYPE h_Hp(ID3D12Device*d,const D3D12_HEAP_DESC*p,REFIID r,void**v){ In g; int64_t a=qpc();
    bool rec=g_recHeap&&!g_recPausa&&g.top&&v&&p->Properties.Type==D3D12_HEAP_TYPE_DEFAULT&&(p->Flags&D3D12_HEAP_FLAG_CREATE_NOT_ZEROED)&&p->SizeInBytes<=(128ull<<20);
    if(rec&&SUCCEEDED(poolTake(g_ph,p->SizeInBytes,p->Alignment,p->Flags,0,p->Properties.Type,r,v))){
        // A engine pode ter despejado o heap antes de descarta-lo; garante que esta residente.
        ID3D12Pageable* pg=nullptr; if(SUCCEEDED(((IUnknown*)*v)->QueryInterface(IID_PPV_ARGS(&pg)))){ d->MakeResident(1,&pg); pg->Release(); } g_reuse++; return S_OK; }
    HRESULT hr=o_Hp(d,p,r,v); if(rec&&SUCCEEDED(hr)&&*v) poolKeep(g_ph,*v,p->SizeInBytes,p->Alignment,p->Flags,0,p->Properties.Type); a=qpc()-a; if(g.top){ add(C_HEAP,a); noteAlloc(1,a,p->Properties.Type,p->Flags,nullptr,p->SizeInBytes,0);} return hr; }
static HRESULT(STDMETHODCALLTYPE*o_Pl)(ID3D12Device*,ID3D12Heap*,UINT64,const D3D12_RESOURCE_DESC*,D3D12_RESOURCE_STATES,const D3D12_CLEAR_VALUE*,REFIID,void**);
static HRESULT STDMETHODCALLTYPE h_Pl(ID3D12Device*d,ID3D12Heap*h,UINT64 o,const D3D12_RESOURCE_DESC*x,D3D12_RESOURCE_STATES s,const D3D12_CLEAR_VALUE*c,REFIID r,void**v){ TIMED(C_PLACED,o_Pl(d,h,o,x,s,c,r,v)) }

static void(STDMETHODCALLTYPE*o_Ex)(ID3D12CommandQueue*,UINT,ID3D12CommandList*const*);
static void STDMETHODCALLTYPE h_Ex(ID3D12CommandQueue*q,UINT n,ID3D12CommandList*const*l){
    int64_t a=qpc(); if(!g_q&&q->GetDesc().Type==D3D12_COMMAND_LIST_TYPE_DIRECT){ static std::atomic<int> once{0}; if(!once++){ q->AddRef(); g_q=q; } }
    int64_t z=0; if(q==g_q) g_firstExec.compare_exchange_strong(z,a); o_Ex(q,n,l); g_nexec++; g_execT+=qpc()-a; }
static DWORD WINAPI gpuThread(void*){ SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_TIME_CRITICAL); uint64_t n=1; for(;;){ if(FAILED(g_fence->SetEventOnCompletion(n,g_gev))) return 0; WaitForSingleObject(g_gev,3000); if(g_fence->GetCompletedValue()<n) continue; g_gdone[n%GN]=qpc(); g_gseen=n; n++; } }
typedef void(STDMETHODCALLTYPE*BuildFn)(ID3D12GraphicsCommandList4*,const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC*,UINT,const D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_DESC*);
static void countBuild(const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC*d){
    auto& in=d->Inputs;
    if(in.Type==D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL){ g_tlas++; return; }
    uint64_t p=0; for(UINT i=0;i<in.NumDescs;i++){ auto g=in.DescsLayout==D3D12_ELEMENTS_LAYOUT_ARRAY?&in.pGeometryDescs[i]:in.ppGeometryDescs[i];
        if(g->Type==D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES) p+=(g->Triangles.IndexCount?g->Triangles.IndexCount:g->Triangles.VertexCount)/3; else p+=g->AABBs.AABBCount; }
    if(in.Flags&D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE){ g_blasUpd++; return; }
    g_blas++; g_blasTot++; g_prims+=p; uint64_t m=g_maxPrims; while(p>m&&!g_maxPrims.compare_exchange_weak(m,p));
}
// Ate 4 vtables distintas de command list; cada uma tem o seu original.
static BuildFn o_Bd[4];
template<int N> static void STDMETHODCALLTYPE h_Bd(ID3D12GraphicsCommandList4*c,const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC*d,UINT n,const D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_DESC*p){ In g; if(g.top&&d) countBuild(d); o_Bd[N](c,d,n,p); }
static void* const k_Bd[4]={(void*)h_Bd<0>,(void*)h_Bd<1>,(void*)h_Bd<2>,(void*)h_Bd<3>};

static void hookLists(ID3D12Device* dev){
    int used=0; void** seen[4]={};
    for(auto ty:{D3D12_COMMAND_LIST_TYPE_DIRECT,D3D12_COMMAND_LIST_TYPE_COMPUTE}) for(int closed=0;closed<2;closed++){
        ID3D12CommandAllocator* al=nullptr; ID3D12GraphicsCommandList4* cl=nullptr;
        if(SUCCEEDED(dev->CreateCommandAllocator(ty,IID_PPV_ARGS(&al)))&&SUCCEEDED(dev->CreateCommandList(0,ty,al,nullptr,IID_PPV_ARGS(&cl)))){
            if(closed) cl->Close();
            void** vt=*(void***)cl; bool dup=false; for(int i=0;i<used;i++) dup|=seen[i]==vt;
            if(!dup&&used<4){ seen[used]=vt; if(patch(vt+vt_BuildAS,k_Bd[used],(void**)&o_Bd[used],"BuildAS")) used++; }
            if(!closed) cl->Close();
        }
        if(cl) cl->Release(); if(al) al->Release();
    }
}
static bool hookAll(){
    // Mesmo adaptador => o runtime devolve o device que o jogo ja criou.
    ID3D12Device* dev=nullptr; HRESULT hr=D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev));
    if(FAILED(hr)){ logf("D3D12CreateDevice 0x%08lX",hr); return false; }
    ID3D12Device7* d7=nullptr; dev->QueryInterface(IID_PPV_ARGS(&d7)); void** v=d7?*(void***)d7:*(void***)dev;
    D3D12_COMMAND_QUEUE_DESC qd={}; ID3D12CommandQueue* q=nullptr; IDXGIFactory2* fa=nullptr; IDXGISwapChain1* sc=nullptr; IDXGISwapChain3* s3=nullptr;
    HWND w=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,8,8,nullptr,nullptr,g_self,nullptr);
    if(SUCCEEDED(dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)))&&SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&fa)))){
        DXGI_SWAP_CHAIN_DESC1 sd={}; sd.Width=sd.Height=8; sd.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd.SampleDesc.Count=1; sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.BufferCount=2; sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        hr=fa->CreateSwapChainForHwnd(q,w,&sd,nullptr,nullptr,&sc);
        if(SUCCEEDED(hr)&&SUCCEEDED(sc->QueryInterface(IID_PPV_ARGS(&s3)))) patch(*(void***)s3+vt_Index,(void*)h_Idx,(void**)&o_Idx,"GetCurrentBackBufferIndex");
        else logf("swapchain de sondagem 0x%08lX",hr);
    }
    patch(v+vt_GfxPSO,(void*)h_Gfx,(void**)&o_Gfx,"GraphicsPSO"); patch(v+vt_CsPSO,(void*)h_Cs,(void**)&o_Cs,"ComputePSO");
    patch(v+vt_Committed,(void*)h_Cm,(void**)&o_Cm,"Committed"); patch(v+vt_Heap,(void*)h_Hp,(void**)&o_Hp,"Heap"); patch(v+vt_MakeRes,(void*)h_Mk,(void**)&o_Mk,"MakeResident"); patch(v+vt_Evict,(void*)h_Ev,(void**)&o_Ev,"Evict"); patch(v+vt_Placed,(void*)h_Pl,(void**)&o_Pl,"Placed");
    if(d7){ patch(v+vt_EnqRes,(void*)h_Eq,(void**)&o_Eq,"EnqueueMakeResident"); patch(v+vt_StreamPSO,(void*)h_St,(void**)&o_St,"StreamPSO"); patch(v+vt_StateObj,(void*)h_So,(void**)&o_So,"StateObject"); patch(v+vt_AddState,(void*)h_As,(void**)&o_As,"AddToStateObject"); hookLists(dev); }
    if(q){ dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&g_fence)); g_gev=CreateEventW(nullptr,FALSE,FALSE,nullptr); patch(*(void***)q+vt_Exec,(void*)h_Ex,(void**)&o_Ex,"ExecuteCommandLists"); CreateThread(nullptr,0,gpuThread,nullptr,0,nullptr); }
    if(s3)s3->Release(); if(sc)sc->Release(); if(fa)fa->Release(); if(q)q->Release(); if(d7)d7->Release(); g_dev=dev; if(w)DestroyWindow(w);
    return true;
}

// ---------- amostrador continuo ----------
// Suspende, copia registradores e pilha, retoma; o desenrolar e feito depois, sobre a copia.
static uint8_t *g_text; static size_t g_textN;
struct Samp { int64_t t; uint32_t frame; uint16_t thr,n; uint64_t cyc; uint64_t pc[40]; };
static const uint32_t SN=1<<14; static Samp g_s[SN]; static std::atomic<uint32_t> g_sw{0}; static uint32_t g_sr=0; static std::atomic<uint32_t> g_slost{0};
static int g_periodUs=1000; alignas(16) static uint8_t g_stk[49152]; static const int SAMPLED=4;
static void findThreads(){
    typedef LONG(NTAPI*Next)(HANDLE,HANDLE,ACCESS_MASK,ULONG,ULONG,PHANDLE); auto nx=(Next)GetProcAddress(GetModuleHandleA("ntdll"),"NtGetNextThread"); if(!nx) return;
    HANDLE cand[TN]={}; char nm[TN][48]={}; HANDLE t=nullptr,prev=nullptr; const ACCESS_MASK am=THREAD_SUSPEND_RESUME|THREAD_GET_CONTEXT|THREAD_QUERY_INFORMATION;
    // Vagas 0..3 sao amostradas (jogo, render, RHI, carregamento); as demais so tem o tempo de CPU medido.
    while(nx(GetCurrentProcess(),prev,am,0,0,&t)>=0){ int k=-1; char a[48]="GameThread"; PWSTR d=nullptr;
        if(GetThreadId(t)==g_mainTid) k=0;
        else if(SUCCEEDED(GetThreadDescription(t,&d))&&d){ if(wcsstr(d,L"RenderThread"))k=1; else if(wcsstr(d,L"RHIThread"))k=2; else if(wcsstr(d,L"AsyncLoadingThread"))k=3;
            else if(wcsstr(d,L"Foreground Worker")||wcsstr(d,L"RHISubmission")||wcsstr(d,L"RHIInterrupt")||wcsstr(d,L"PoolThread")||wcsstr(d,L"IoDispatcher")||wcsstr(d,L"IoService")) for(int i=SAMPLED;i<TN;i++) if(!cand[i]){k=i;break;}
            snprintf(a,48,"%ls",d); }
        if(d) LocalFree(d); if(prev){ bool keep=false; for(auto h:cand) keep|=h==prev; if(!keep) CloseHandle(prev); }
        if(k>=0&&!cand[k]){ cand[k]=t; strcpy(nm[k],a); } prev=t; }
    if(prev){ bool keep=false; for(auto h:cand) keep|=h==prev; if(!keep) CloseHandle(prev); }
    if(!(cand[0]&&cand[1]&&cand[2])){ for(auto h:cand) if(h) CloseHandle(h); return; }
    for(int i=0;i<TN;i++){ g_th[i]=cand[i]; for(char*c=nm[i];*c;c++) if(*c==','||*c==' ') *c='_'; strcpy(g_thn[i],nm[i][0]?nm[i]:"-"); if(cand[i]) logf("thread %d: %s tid=%lu",i,g_thn[i],GetThreadId(cand[i])); }
    g_tn=TN;
}
static void sampleOne(int k){
    HANDLE h=g_th[k]; if(!h||SuspendThread(h)==(DWORD)-1) return;
    // Entre Suspend e Resume: nada de heap, log ou travas.
    CONTEXT c; c.ContextFlags=CONTEXT_CONTROL|CONTEXT_INTEGER; size_t n=0; ULONG64 cy=0; BOOL ok=GetThreadContext(h,&c);
    if(ok){ MEMORY_BASIC_INFORMATION mb; if(VirtualQuery((void*)c.Rsp,&mb,sizeof mb)&&mb.State==MEM_COMMIT&&!(mb.Protect&(PAGE_GUARD|PAGE_NOACCESS))){
        n=(uintptr_t)mb.BaseAddress+mb.RegionSize-c.Rsp; if(n>sizeof g_stk) n=sizeof g_stk; n&=~(size_t)7; memcpy(g_stk,(void*)c.Rsp,n); } }
    ResumeThread(h); if(!ok||!n) return; QueryThreadCycleTime(h,&cy);
    uint32_t w=g_sw.load(); Samp& s=g_s[w%SN]; s.t=qpc(); s.frame=g_frameNo; s.thr=(uint16_t)k; s.cyc=cy; s.n=0;
    const uint64_t lo=c.Rsp, hi=lo+n, off=(uint64_t)g_stk-lo; const uint64_t clo=(uint64_t)g_stk, chi=clo+n;
    DWORD64* regs=&c.Rax; auto fix=[&]{ for(int i=0;i<16;i++) if(regs[i]>=lo&&regs[i]<hi) regs[i]+=off; }; fix();
    while(s.n<40&&c.Rip){ s.pc[s.n++]=c.Rip; DWORD64 b=0; if(c.Rsp<clo||c.Rsp+8>chi) break;
        // O jogo pode descarregar um modulo a qualquer momento (ao fechar, por exemplo), entao a busca tambem fica protegida.
        PRUNTIME_FUNCTION f=nullptr; bool bad=false; __try{ f=RtlLookupFunctionEntry(c.Rip,&b,nullptr); }__except(1){ bad=true; } if(bad) break;
        if(!f){ if(s.n>1) break; c.Rip=*(uint64_t*)c.Rsp; c.Rsp+=8; continue; }
        __try{ void* hd; DWORD64 ef; RtlVirtualUnwind(UNW_FLAG_NHANDLER,b,c.Rip,f,&c,&hd,&ef,nullptr); }__except(1){ bad=true; } if(bad) break; fix(); }
    g_sw.store(w+1,std::memory_order_release);
}
static DWORD WINAPI samplerThread(void*){
    HANDLE tm=CreateWaitableTimerExW(nullptr,nullptr,2/*HIGH_RESOLUTION*/,TIMER_ALL_ACCESS); int64_t nextFind=0;
    for(;;){ LARGE_INTEGER d; d.QuadPart=-10ll*g_periodUs; if(g_periodUs<=0) Sleep(100); else if(tm){ SetWaitableTimer(tm,&d,0,nullptr,nullptr,FALSE); WaitForSingleObject(tm,20);} else Sleep(1);
        // Janela fechada: o jogo esta encerrando. Para de suspender threads.
        if(!IsWindow(g_hwnd)){ g_fim=true; logf("janela fechada, coleta encerrada"); return 0; }
        int64_t now=qpc(); if(!g_lastPresent) continue;
        if(!g_tn){ if(now>nextFind){ findThreads(); nextFind=now+(int64_t)(g_qpf*2);} continue; }
        if(g_periodUs>0&&ms(now-g_lastPresent)<3000) for(int k=0;k<SAMPLED;k++) sampleOne(k); }
}

#include "menu.inl"

// ---------- teclas ----------
// Olha as teclas a cada 10 ms (a 200 ms, toques curtos se perdiam). Um toque e o som inteiro, sem repetir.
#include "controle.inl"
static int g_marcaPad;
static DWORD WINAPI keyThread(void*){
    bool f9=true, f10=true, padOk=false; int64_t ult=0; Pad pad;
    for(;;){ Sleep(10); if(g_fim) return 0;
        DWORD pid=0; GetWindowThreadProcessId(GetForegroundWindow(),&pid); bool meu=pid==GetCurrentProcessId();
        bool a=meu&&(GetAsyncKeyState(VK_F9)&0x8000), b=meu&&(GetAsyncKeyState(VK_F10)&0x8000);
        if(a&&!f9){ g_marker=1; logf("marcador F9"); MessageBeep(MB_OK); } f9=a;
        if(g_marcaPad&&!pad.f&&g_lastPresent){ pad.f=padAcha(); if(!pad.f){ g_marcaPad=0; logf("controle: XInput nao encontrado"); } }
        const bool toque=pad.toque((uint16_t)g_marcaPad); if(pad.visto&&!padOk){ padOk=true; logf("controle encontrado, combinacao %X",g_marcaPad); }
        if(toque&&meu){ g_marker=1; logf("marcador controle"); MessageBeep(MB_OK); }
        if(b&&!f10&&(g_blasLim||g_oclN||(g_hzb&&g_hzbNovo>=0))&&(!ult||ms(qpc()-ult)>300)){ bool l=alterna();
            // Ligado: tres notas subindo. Desligado: uma nota grave e longa.
            if(l){ Beep(660,110); Beep(990,110); Beep(1480,220); } else Beep(220,700);
            ult=qpc(); b=true; }
        f10=b; }
}

// ---------- gravacao ----------
// ---------- DRED: o que a GPU executava quando travou ----------
static void dredLiga(){ ID3D12DeviceRemovedExtendedDataSettings1* s=nullptr; HRESULT hr=D3D12GetDebugInterface(IID_PPV_ARGS(&s));
    if(SUCCEEDED(hr)){ s->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON); s->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON); s->SetBreadcrumbContextEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON); s->Release(); }
    logf("DRED %s (0x%08lX)",SUCCEEDED(hr)?"ligado":"indisponivel",hr); }
static void dredGrava(){ ID3D12DeviceRemovedExtendedData1* d=nullptr; if(FAILED(g_dev->QueryInterface(IID_PPV_ARGS(&d)))){ logf("DRED: sem dados"); return; }
    D3D12_DRED_PAGE_FAULT_OUTPUT1 pf={}; HRESULT hr=d->GetPageFaultAllocationOutput1(&pf); logf("DRED pagina: hr=0x%08lX endereco=0x%llx",hr,SUCCEEDED(hr)?pf.PageFaultVA:0ull);
    if(SUCCEEDED(hr)) for(int k=0;k<2;k++){ int n=0; for(auto a=k?pf.pHeadRecentFreedAllocationNode:pf.pHeadExistingAllocationNode;a&&n<24;a=a->pNext,n++) logf("DRED   %s tipo=%d nome=%ls%hs",k?"liberado":"existente",a->AllocationType,a->ObjectNameW?a->ObjectNameW:L"",a->ObjectNameA?a->ObjectNameA:""); }
    D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT1 bc={}; hr=d->GetAutoBreadcrumbsOutput1(&bc); logf("DRED operacoes: hr=0x%08lX",hr); int n=0;
    if(SUCCEEDED(hr)) for(auto a=bc.pHeadAutoBreadcrumbNode;a&&n<60;a=a->pNext){ UINT f=a->pLastBreadcrumbValue?*a->pLastBreadcrumbValue:0; if(!a->BreadcrumbCount||f>=a->BreadcrumbCount) continue; n++;
        char t[700]; int l=0; t[0]=0; UINT i0=f>6?f-6:0; for(UINT i=i0;i<f+5&&i<a->BreadcrumbCount&&l<600;i++) l+=sprintf(t+l,"%s%d",i==f?" >":" ",(int)a->pCommandHistory[i]);
        logf("DRED   fila=%ls%hs lista=%ls%hs feitas %u de %u, ops%s",a->pCommandQueueDebugNameW?a->pCommandQueueDebugNameW:L"",a->pCommandQueueDebugNameA?a->pCommandQueueDebugNameA:"",a->pCommandListDebugNameW?a->pCommandListDebugNameW:L"",a->pCommandListDebugNameA?a->pCommandListDebugNameA:"",f,a->BreadcrumbCount,t);
        int c=0; for(UINT i=0;i<a->BreadcrumbContextsCount&&c<8;i++){ auto& x=a->pBreadcrumbContexts[i]; if(x.BreadcrumbIndex+3>=f&&x.BreadcrumbIndex<=f+1){ c++; logf("DRED     contexto %u: %.200ls",x.BreadcrumbIndex,x.pContextString); } } }
    logf("DRED fim (%d listas incompletas)",n); d->Release(); }
#ifdef SH2_024
namespace Anexos { static void gravar(FILE*); }
namespace Hospital { namespace Aprender { static void gravar(FILE*); } }
static int medirConsultas=0, adaptarRT=0;
#endif
static DWORD WINAPI writerThread(void*){
    wchar_t p[MAX_PATH]; SYSTEMTIME st; GetLocalTime(&st); wchar_t tag[32]; swprintf(tag,32,L"%04d%02d%02d-%02d%02d%02d",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond);
    swprintf(p,MAX_PATH,L"%s\\frames-%s.csv",g_dir,tag); FILE* f=_wfopen(g_reg?p:L"NUL",L"w"); swprintf(p,MAX_PATH,L"%s\\samples-%s.bin",g_dir,tag); FILE* s=_wfopen(g_reg?p:L"NUL",L"wb");
    swprintf(p,MAX_PATH,L"%s\\allocs-%s.csv",g_dir,tag); FILE* al=_wfopen(g_reg?p:L"NUL",L"w"); if(!f||!s||!al) return 0; uint32_t ar=0;
    fputs("t,ms,tipo,heap,hflags,rflags,estado,dim,fmt,w,h,d,mips,thread,pilha\n",al);
    fputs("t,dt,pso_n,pso_ms,pso_max,psoblk_n,psoblk_ms,psoblk_max,rtpso_n,rtpso_ms,rtpso_max,alloc_n,alloc_ms,alloc_max,heap_n,heap_ms,heap_max,placed_n,placed_ms,placed_max,blas_n,blas_prims,blas_maxprims,blas_upd,tlas,reuse_n,gpu_ms,gpu_atraso,exec_n,exec_ms,disco_kb,disco_n,faltas,vram_mb,cpu_jogo,cpu_render,cpu_rhi,cpu_carga,c4,c5,c6,c7,c8,c9,c10,c11,oclusao,ocl_quadros,blas_limite,tela_n,tela_v,tela_ms,tela_modo,marker\n",f);
    setvbuf(s,nullptr,_IOFBF,1<<20); { double hdr[2]={(double)g_t0,g_qpf}; fwrite("SH2S0001",1,8,s); fwrite(hdr,8,2,s); }
    IDXGIAdapter3* ad=nullptr; { IDXGIFactory4* fa=nullptr; if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&fa)))){ fa->EnumAdapterByLuid(g_dev->GetAdapterLuid(),IID_PPV_ARGS(&ad)); fa->Release(); } }
    uint32_t vram=0; int64_t gprev=0; bool mods=false; uint64_t iu=0, ih=0; bool dead=false; uint32_t sk=0, tick=0, lh=0;
#ifdef SH2_024
    FILE *consultas=nullptr,*transicoes=nullptr;
    if(g_reg && medirConsultas){
        swprintf(p,MAX_PATH,L"%s\\consultas-%s.csv",g_dir,tag);
        consultas=_wfopen(p,L"w");
    }
    if(g_reg && adaptarRT){
        swprintf(p,MAX_PATH,L"%s\\transicoes-%s.csv",g_dir,tag);
        transicoes=_wfopen(p,L"w");
        if(transicoes) fputs("qpc_ms,origem,destino,fixo,adaptado,ids\n",transicoes);
    }
    if(consultas || transicoes) logf("RT024: arquivos de diagnostico %ls",tag);
#endif
    for(;;){ const bool fim=g_fim; if(!fim) Sleep(200);
#ifdef SH2_024
        if(medirConsultas) Anexos::gravar(consultas);
        if(adaptarRT) Hospital::Aprender::gravar(transicoes);
        if(fim){
            if(consultas) fclose(consultas);
            if(transicoes) fclose(transicoes);
        }
#endif
        cuboGravaTempos();
        if(g_recUpload) iu=poolTrim(g_pu,g_recPausa?0:g_capUpload); if(g_recHeap) ih=poolTrim(g_ph,g_recPausa?0:g_capHeap);
        if(tick%50==0) if(uint32_t k=g_slost.exchange(0)) logf("aviso: %u amostras perdidas",k);
        { static uint32_t ct=0; const uint32_t k=g_cuboTex; if(k!=ct&&tick%50==0){ logf("texturas de cubo: %u criadas, %u pedacos",k,g_cuboPed.load()); ct=k; } }
        if(++tick%50==0&&(g_recUpload||g_recHeap)&&g_pu.hit+g_ph.hit!=lh){ lh=g_pu.hit+g_ph.hit; logf("reciclagem: upload %u reusos/%u criacoes (%llu MB, %llu ociosos), heaps %u/%u (%llu MB, %llu ociosos)",g_pu.hit.load(),g_pu.miss.load(),g_pu.held>>20,iu>>20,g_ph.hit.load(),g_ph.miss.load(),g_ph.held>>20,ih>>20); logf("residencia: %u retirados, %u reusados depois",g_evBloco.load(),g_evReuso.load()); }
        HRESULT why=dead?S_OK:g_dev->GetDeviceRemovedReason(); if(FAILED(why)){ dead=true; logf("CRASH-GPU DeviceRemovedReason=0x%08lX",why); logf("residencia: %u blocos nossos retirados da placa, %u reusados depois disso",g_evBloco.load(),g_evReuso.load()); __try{ dredGrava(); }__except(1){ logf("DRED: falha ao ler"); } }
        if(uint32_t k=g_skipped.exchange(0)){ sk+=k; logf("aviso: %u Presents sem marcacao (total %u)",k,sk); }
        if(g_altSeg>0&&tick%(g_altSeg*5)==0) alterna();
        aplicaOclusao(g_liga);
        uint32_t w=g_w.load(std::memory_order_acquire); if(w-g_r>RN) g_r=w-RN;
        { DXGI_QUERY_VIDEO_MEMORY_INFO vi; if(ad&&SUCCEEDED(ad->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&vi))) vram=(uint32_t)(vi.CurrentUsage>>20); }
        if(g_reg&&!mods&&g_tn){ mods=true; HMODULE hm[400]; DWORD nb=0; swprintf(p,MAX_PATH,L"%s\\modules-%s.csv",g_dir,tag); FILE* mf=_wfopen(p,L"w");
            if(mf&&K32EnumProcessModules(GetCurrentProcess(),hm,sizeof hm,&nb)) for(DWORD i=0;i<nb/sizeof(HMODULE)&&i<400;i++){ MODULEINFO mi; char mn[MAX_PATH]; if(K32GetModuleInformation(GetCurrentProcess(),hm[i],&mi,sizeof mi)&&GetModuleFileNameA(hm[i],mn,MAX_PATH)) fprintf(mf,"%llx,%lx,%s\n",(uint64_t)mi.lpBaseOfDll,mi.SizeOfImage,mn); }
            if(mf) fclose(mf); }
        for(;g_r!=w;g_r++){ Frame& x=g_ring[g_r%RN];
            // Espera a GPU terminar o quadro (ate 1 s) para gravar o tempo dela junto.
            if(x.fence&&g_gseen<x.fence&&ms(qpc()-x.end)<1000) break;
            int64_t gd=x.fence&&g_gseen>=x.fence&&g_fv-x.fence<GN?g_gdone[x.fence%GN].load():0; float gms=0,glt=0;
            if(gd){ glt=(float)ms(gd-x.end); int64_t st=x.firstExec>gprev?x.firstExec:gprev; if(st) gms=(float)ms(gd-st); gprev=gd; } fprintf(f,"%.4f,%.3f",x.t,x.dt); for(int i=0;i<C_N;i++) fprintf(f,",%u,%.3f,%.3f",x.n[i],x.tot[i],x.mx[i]);
            fprintf(f,",%u,%llu,%llu,%u,%u,%u,%.3f,%.3f,%u,%.3f,%llu,%u,%u,%u",x.blas,x.prims,x.maxPrims,x.upd,x.tlas,x.reuse,gms,glt,x.nexec,x.execMs,x.ioBytes>>10,x.ioOps,x.faults,vram);
            for(int i=0;i<TN;i++) fprintf(f,",%.3f",x.cpu[i]); fprintf(f,",%u,%u,%d,%u,%u,%.3f,%d,%u\n",x.ajuste,x.ocl,x.blim,x.telaN,x.telaV,x.telaT,x.telaM,x.marker); }
        uint32_t q=g_sw.load(std::memory_order_acquire); if(q-g_sr>SN-64){ g_slost+=q-g_sr-(SN-64); g_sr=q-(SN-64); }
        for(;g_sr!=q;g_sr++){ Samp& x=g_s[g_sr%SN]; fwrite(&x,1,offsetof(Samp,pc),s); fwrite(x.pc,8,x.n,s); }
        for(uint32_t e=g_aw.load();ar!=e;ar++){ if(e-ar>AN) ar=e-AN; if(g_aok[ar%AN].load(std::memory_order_acquire)!=ar+1) break; Al& a=g_al[ar%AN];
            fprintf(al,"%.4f,%.3f,%s,%u,%x,%x,%x,%u,%u,%llu,%u,%u,%u,%lu,",a.t,a.ms,a.kind?"heap":"committed",a.heap,a.hflags,a.rflags,a.state,a.dim,a.fmt,a.w,a.h,a.d,a.mips,a.tid);
            for(int i=0;i<14;i++) fprintf(al,"%s%x",i?" ":"",a.bt[i]); fputc('\n',al); }
        fflush(f); fflush(s); fflush(al); if(fim) return 0;
    }
}

// ---------- excecoes fatais ----------
static std::atomic<int> g_ex{0};
static DWORD g_samplerTid;
static LONG CALLBACK veh(EXCEPTION_POINTERS* e){
    if(GetCurrentThreadId()==g_samplerTid) return EXCEPTION_CONTINUE_SEARCH;
    DWORD c=e->ExceptionRecord->ExceptionCode;
    if((c==EXCEPTION_ACCESS_VIOLATION||c==EXCEPTION_ILLEGAL_INSTRUCTION||c==EXCEPTION_STACK_OVERFLOW||c==0xC0000374||c==0x00004000)&&g_ex++<20&&c!=EXCEPTION_STACK_OVERFLOW){
        HMODULE m=nullptr; char n[MAX_PATH]="?"; GetModuleHandleExA(6,(LPCSTR)e->ExceptionRecord->ExceptionAddress,&m); if(m) GetModuleFileNameA(m,n,MAX_PATH);
        auto r=e->ExceptionRecord; logf("EXCECAO 0x%08lX em %s+0x%llX acesso=%llu endereco=0x%llX thread=%lu",c,n,(uint64_t)r->ExceptionAddress-(uint64_t)m,r->NumberParameters>0?r->ExceptionInformation[0]:0,r->NumberParameters>1?r->ExceptionInformation[1]:0,GetCurrentThreadId());
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

struct FindWin{ HWND h; };
static BOOL CALLBACK ew(HWND h,LPARAM l){ DWORD p; GetWindowThreadProcessId(h,&p); wchar_t c[64]; if(p==GetCurrentProcessId()&&IsWindowVisible(h)&&GetClassNameW(h,c,64)&&!wcscmp(c,L"UnrealWindow")){ ((FindWin*)l)->h=h; return FALSE;} return TRUE; }
#include "mapa.inl"
static void* registrarPedidoRT(void* cmd,const void* in,uint32_t flags){
    void* pronto=g_rtGet(cmd,in,flags);
#ifdef SH2_024
    Hospital::Aprender::pedido(cmd,in,flags,pronto!=nullptr);
#endif
    Hospital::antecipar(cmd,in,flags,pronto!=nullptr);
    return pronto;
}
static void instalarRegistroRT(uint8_t* b){
    if(!g_rtGet || !g_mapaOk) return;
    bool acompanhar=Hospital::duasOrdens;
#ifdef SH2_024
    acompanhar=acompanhar || (Hospital::ativo && Hospital::Aprender::modo);
#endif
    if(!acompanhar) return;
    auto c=b+0x378C709; int32_t d;
    memcpy(&d,c+1,4);
    const uint8_t antes[]={0x48,0x8d,0x55,0x20,0x45,0x8b,0xc6,0xe8};
    if(memcmp(c-7,antes,sizeof antes) || c+5+d!=b+MAPA_RT) {logf("RT: chamada de cena divergente");return;}
    auto s=(uint8_t*)mapaStub(b+0x8000000,(void*)registrarPedidoRT);
    if(!s) return;
    int64_t dif=s-(c+5);
    DWORD antigo;
    if(dif!=(int32_t)dif || !VirtualProtect(c+1,4,PAGE_EXECUTE_READWRITE,&antigo)) return;
    d=(int32_t)dif;
    memcpy(c+1,&d,4);
    VirtualProtect(c+1,4,antigo,&antigo);
    FlushInstructionCache(GetCurrentProcess(),c,5);
    logf("RT: acompanhamento de pedidos ativo");
}
#include "cubo.inl"
#include "anexos.inl"
static DWORD WINAPI initThread(void*){
    LARGE_INTEGER q; QueryPerformanceFrequency(&q); g_qpf=(double)q.QuadPart; g_t0=qpc(); { uint64_t c0=__rdtsc(); int64_t q0=qpc(); Sleep(50); g_tscMs=(double)(__rdtsc()-c0)/ms(qpc()-q0); }
    GetModuleFileNameW(g_self,g_dir,MAX_PATH); *wcsrchr(g_dir,L'\\')=0; wcscat_s(g_dir,L"\\sh2patch"); CreateDirectoryW(g_dir,nullptr);
    wchar_t p[MAX_PATH]; swprintf(p,MAX_PATH,L"%s\\sh2patch.log",g_dir); { wchar_t q[MAX_PATH]; swprintf(q,MAX_PATH,L"%s\\sh2patch-anterior.log",g_dir); MoveFileExW(p,q,MOVEFILE_REPLACE_EXISTING); } g_log=_wfopen(p,L"w");
    auto b=(uint8_t*)GetModuleHandleW(nullptr); auto nt=(IMAGE_NT_HEADERS*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew); auto sec=IMAGE_FIRST_SECTION(nt); g_text=b+sec->VirtualAddress; g_textN=sec->Misc.VirtualSize;
    const char* versao="0.2.4-alpha";
    logf("SH2Patch %s iniciado, exe timestamp=%lu %s",versao,nt->FileHeader.TimeDateStamp,nt->FileHeader.TimeDateStamp==1737472969?"(versao conhecida)":"(VERSAO DESCONHECIDA)");
    swprintf(p,MAX_PATH,L"%s\\sh2patch.ini",g_dir); g_recUpload=GetPrivateProfileIntW(L"SH2Patch",L"ReciclarUpload",0,p); g_recHeap=GetPrivateProfileIntW(L"SH2Patch",L"ReciclarHeaps",0,p);
    g_capUpload=(uint64_t)GetPrivateProfileIntW(L"SH2Patch",L"OciosoUploadMB",512,p)<<20; g_capHeap=(uint64_t)GetPrivateProfileIntW(L"SH2Patch",L"OciosoHeapsMB",512,p)<<20;
    g_periodUs=GetPrivateProfileIntW(L"SH2Patch",L"AmostragemUs",1000,p); g_reg=GetPrivateProfileIntW(L"SH2Patch",L"Registro",1,p)!=0; if(!g_reg) g_periodUs=0;
    if(g_reg) logf("relogio: inicio_qpc_ms=%.4f",ms(g_t0)); // frames.csv: inicio_qpc_ms + t*1000
    if(nt->FileHeader.TimeDateStamp==1737472969){ g_hzb=(volatile LONG*)(b+0x8220704); g_hzbNovo=(int)GetPrivateProfileIntW(L"SH2Patch",L"OclusaoHZB",-1,p); g_altSeg=GetPrivateProfileIntW(L"SH2Patch",L"AlternarSeg",0,p);
        g_oclNovo=(int)GetPrivateProfileIntW(L"SH2Patch",L"OclusaoQuadros",0,p); if(g_oclNovo>=2&&g_oclNovo<=3&&g_hzbNovo==0&&oclInstala(b)){ oclEscreve(g_oclNovo); logf("oclusao: %ld quadros de folga",*g_oclN); }
        g_blasNovo=(int)GetPrivateProfileIntW(L"SH2Patch",L"LimiteBLAS",0,p); if(g_blasNovo>0){ g_blasLim=(volatile LONG*)(b+0x7E28824); g_blasJogo=*g_blasLim; if(g_blasJogo!=-1){ logf("ray tracing: limite inesperado %d, nao aplicado",g_blasJogo); g_blasLim=nullptr; } else { blasAplica(true); g_blasFila=(volatile LONG*)(b+0x82633F0+0x30); logf("ray tracing: no maximo %d triangulos de geometria por quadro, fora dos carregamentos",g_blasNovo); } } }
#ifdef SH2_024
    if(nt->FileHeader.TimeDateStamp==1737472969){
        medirConsultas=(int)GetPrivateProfileIntW(L"SH2Patch",L"CoberturaAnexos",0,p);
        adaptarRT=(int)GetPrivateProfileIntW(L"SH2Patch",L"AdaptarRT",0,p);
        Hospital::Aprender::iniciar(adaptarRT,g_dir);
    }
#endif
    if(nt->FileHeader.TimeDateStamp==1737472969) { mapaInstala(b,(int)GetPrivateProfileIntW(L"SH2Patch",L"AquecerRT",1,p)); cuboInstala(b,(int)GetPrivateProfileIntW(L"SH2Patch",L"JuntarCubo",1,p)); }
    if(nt->FileHeader.TimeDateStamp==1737472969) Hospital::instalar(b,GetPrivateProfileIntW(L"SH2Patch",L"AquecerHospital",0,p));
    if(nt->FileHeader.TimeDateStamp==1737472969) instalarRegistroRT(b);
    if(nt->FileHeader.TimeDateStamp==1737472969) Anexos::instalar(b,GetPrivateProfileIntW(L"SH2Patch",L"IndiceAnexos",0,p));
#ifdef SH2_024
    if(adaptarRT && (!Hospital::ativo || !Hospital::Aprender::modo)){
        logf("RT024: aprendizado indisponivel, verifique o perfil, AquecerRT e AquecerHospital");
        adaptarRT=0;
    }
    if(medirConsultas) Anexos::instalarCobertura(b,medirConsultas);
#endif
    logf("ReciclarUpload=%d ReciclarHeaps=%d, amostragem=%d us%s",g_recUpload,g_recHeap,g_periodUs,g_periodUs>0?"":" (modo leve)"); if(!g_reg) logf("registro por quadro desligado");
    if(GetPrivateProfileIntW(L"SH2Patch",L"DRED",0,p)) dredLiga();
    AddVectoredExceptionHandler(0,veh);
    FindWin fw={}; for(int i=0;i<1200&&!fw.h;i++){ Sleep(100); EnumWindows(ew,(LPARAM)&fw);} 
    if(!fw.h||!GetModuleHandleW(L"D3D12Core.dll")){ logf("sem janela ou sem D3D12; instrumentacao desligada"); return 0; }
    g_hwnd=fw.h; g_mainTid=GetWindowThreadProcessId(fw.h,nullptr); logf("janela do jogo encontrada");
#ifdef SH2_024
    if(medirConsultas) Anexos::definirThread(g_mainTid);
#endif
    if(!hookAll()) return 0;
    g_base=b; g_exeOk=nt->FileHeader.TimeDateStamp==1737472969; CreateThread(nullptr,0,menuThread,nullptr,0,nullptr); g_marcaPad=(int)GetPrivateProfileIntW(L"SH2Patch",L"MarcaControle",0xC0,p)&0xFFFF; if(g_reg) CreateThread(nullptr,0,keyThread,nullptr,0,nullptr); /* F9 e F10 so servem para medir */ CreateThread(nullptr,0,writerThread,nullptr,0,nullptr); if(g_blasLim) CreateThread(nullptr,0,blasThread,nullptr,0,nullptr); HANDLE s=CreateThread(nullptr,0,samplerThread,nullptr,0,&g_samplerTid); if(s) SetThreadPriority(s,THREAD_PRIORITY_HIGHEST);
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD r,void*){
    if(r==DLL_PROCESS_ATTACH){ g_self=h; DisableThreadLibraryCalls(h); wchar_t n[MAX_PATH]; GetModuleFileNameW(nullptr,n,MAX_PATH);
        if(wcsstr(n,L"SHProto-Win64-Shipping.exe")||wcsstr(n,L"sh2patch_test.exe")){ InitializeCriticalSection(&g_lcs); CreateThread(nullptr,0,initThread,nullptr,0,nullptr);} }
    return TRUE;
}
