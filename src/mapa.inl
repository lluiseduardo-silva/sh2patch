// ---------- aquecimento dos shaders de ray tracing ----------
// A lista de pipelines que vem com o jogo tem ~1,3 mil shaders de ray tracing, mas a funcao que a compila na abertura
// (Precompile) so trata os tipos 0 (compute) e 1 (graficos) e ignora o tipo 2. Aqui a chamada a ela e desviada: o tipo 2
// vira um pedido de pipeline parcial, em segundo plano, pela funcao da propria engine. RVAs so do build 17080069.
static const uint32_t MAPA_CALL=0x40701FD, MAPA_PRE=0x406B290, MAPA_SHADER=0x4053F80, MAPA_RT=0x3FAD100;
typedef bool(*PreFn)(void*,void*,uint32_t,uint8_t*); typedef void**(*ShaderFn)(void**,uint32_t,const uint8_t*); typedef void*(*RtFn)(void*,const void*,uint32_t);
static PreFn o_pre; static ShaderFn g_shader; static RtFn g_rtGet;
static std::atomic<int> g_mapaPed{0},g_mapaSem{0},g_mapaSinc{0}; static std::atomic<bool> g_mapaOk{false}; static std::atomic<int64_t> g_mapaT{0};
static void* mapaStub(uint8_t*,void*);
#include "hospital.inl"
static bool mapaPede(void* cmd,uint32_t plat,const uint8_t* pso){
    __try{
        void* sh=nullptr; g_shader(&sh,plat,pso+0x1D8); if(!sh){ g_mapaSem++; return false; }
        const uint8_t f=pso[0x1F0]; if(f<6||f>9||*((uint8_t*)sh+0x24)!=f){ g_mapaSem++; return false; } // 6 raygen, 7 miss, 8 hit group, 9 callable
        if(f==7) Hospital::observar(sh,pso+0x1D8,*(const uint32_t*)(pso+0x1EC),pso[0x1F1]!=0);
        alignas(16) uint8_t in[128]={}; *(uint32_t*)in=8; memcpy(in+4,pso+0x1EC,4); in[8]=pso[0x1F1]; in[0x30]=1; // atributos, payload, indexacao, parcial
        void* tab[1]={sh}; const int i=f-6; uint64_t h; memcpy(&h,(uint8_t*)sh+0x10,8);
        *(uint64_t*)(in+0x10+8*i)=(h+0xDA48BFD15CE60C08ull)^0x4F1A08F64CAE0C3Dull; *(void***)(in+0x40+16*i)=tab; *(int*)(in+0x48+16*i)=1;
        // Em segundo plano a engine devolve nulo. Se devolver um objeto, compilou aqui, segurando a abertura: desiste depois de 3.
        if(g_rtGet(cmd,in,1)&&++g_mapaSinc>=3) g_mapaOk=false;
        g_mapaPed++; return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){ g_mapaOk=false; g_mapaSinc=-1; return false; }
}
static bool h_pre(void* self,void* cmd,uint32_t plat,uint8_t* pso){
    if(*(uint32_t*)pso!=2||!g_mapaOk) return o_pre(self,cmd,plat,pso);
    g_mapaT=qpc(); return mapaPede(cmd,plat,pso);
}
// Opcao Raytracing do jogo, como estava ao abrir.
static bool mapaRtLigado(){
    wchar_t p[MAX_PATH]; DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",p,MAX_PATH); if(!n||n>MAX_PATH-80) return false; wcscat_s(p,L"\\SilentHill2\\Saved\\Config\\Windows\\GameUserSettings.ini");
    FILE* f=_wfopen(p,L"rb"); if(!f) return false; static char b[65536]; size_t k=fread(b,1,sizeof b-1,f); fclose(f); b[k]=0; return strstr(b,"Raytracing=On")!=nullptr;
}
static void* mapaStub(uint8_t* perto,void* alvo){
    SYSTEM_INFO si; GetSystemInfo(&si); const uint64_t g=si.dwAllocationGranularity; uint64_t a=((uint64_t)perto+0x8000000)&~(g-1);
    for(int i=0;i<20000;i++,a+=g){ uint8_t* m=(uint8_t*)VirtualAlloc((void*)a,64,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE); if(!m) continue;
        const uint8_t j[6]={0xFF,0x25,0,0,0,0}; memcpy(m,j,6); memcpy(m+6,&alvo,8); DWORD o; if(!VirtualProtect(m,64,PAGE_EXECUTE_READ,&o)) return nullptr; FlushInstructionCache(GetCurrentProcess(),m,64); return m; }
    return nullptr;
}
static void mapaInstala(uint8_t* b,int modo){ // modo: 0 desligado, 1 segue a opcao do jogo, 2 sempre
    if(modo<=0) return; if(modo==1&&!mapaRtLigado()){ logf("shaders de ray tracing: opcao desligada no jogo, nada a aquecer"); return; }
    static const uint8_t pre[]={0x40,0x55,0x53,0x41,0x55,0x41,0x56,0x41,0x57}, rt[]={0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x57}, sh[]={0x40,0x53,0x48,0x83,0xEC,0x20};
    uint8_t* c=b+MAPA_CALL; int32_t d; memcpy(&d,c+1,4);
    if(c[0]!=0xE8||c+5+d!=b+MAPA_PRE||memcmp(b+MAPA_PRE,pre,sizeof pre)||memcmp(b+MAPA_RT,rt,sizeof rt)||memcmp(b+MAPA_SHADER,sh,sizeof sh)){ logf("shaders de ray tracing: codigo inesperado, nada alterado"); return; }
    o_pre=(PreFn)(b+MAPA_PRE); g_shader=(ShaderFn)(b+MAPA_SHADER); g_rtGet=(RtFn)(b+MAPA_RT);
    uint8_t* s=(uint8_t*)mapaStub(b+0x8000000,(void*)h_pre); int64_t dd=s?s-(c+5):0; if(!s||dd!=(int32_t)dd){ logf("shaders de ray tracing: sem memoria perto do jogo"); return; }
    DWORD o; d=(int32_t)dd; if(!VirtualProtect(c+1,4,PAGE_EXECUTE_READWRITE,&o)){ logf("shaders de ray tracing: falha ao desviar"); return; }
    g_mapaOk=true; memcpy(c+1,&d,4); VirtualProtect(c+1,4,o,&o); FlushInstructionCache(GetCurrentProcess(),c,5); logf("shaders de ray tracing: aquecimento ligado");
    CreateThread(nullptr,0,[](void*)->DWORD{ int v=-1; for(int i=0;i<600;i++){ Sleep(1000); int n=g_mapaPed+g_mapaSem; if(g_mapaSinc<0){ logf("shaders de ray tracing: erro ao pedir, desligado"); return 0; }
        if(n&&n==v&&ms(qpc()-g_mapaT)>5000){ logf("shaders de ray tracing: %d pedidos, %d sem shader, %d compilados na hora%s",g_mapaPed.load(),g_mapaSem.load(),g_mapaSinc.load(),g_mapaOk?"":" (interrompido)"); return 0; } v=n; } return 0; },nullptr,0,nullptr);
}
