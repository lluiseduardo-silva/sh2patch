// ---------- texturas de cubo ----------
// Ao criar uma textura de cubo (6 faces, varios niveis), o jogo trava e destrava cada pedaco pelas versoes genericas, e cada uma despacha
// os comandos e espera a RHIThread. A primeira espera ja deixa a RHIThread parada, e nada novo entra na fila ate o fim da copia, entao
// daqui em diante a trava vai direto a funcao do D3D12. RVAs so do build 17080069.
static const uint32_t CUBO_TRAVA=0x506925F, CUBO_SOLTA=0x506944B, CUBO_GT=0x3FC0010, CUBO_GS=0x3FC1130, CUBO_DT=0x32B9750, CUBO_DS=0x32B9F30;
typedef void*(*CuboGT)(void*,void*,void*,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t*,uint8_t); typedef void(*CuboGS)(void*,void*,void*,uint32_t,uint32_t,uint32_t,uint8_t);
typedef void*(*CuboDT)(void*,void*,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t*,uint8_t); typedef void(*CuboDS)(void*,void*,uint32_t,uint32_t,uint32_t,uint8_t);
static CuboGT o_cuboT; static CuboGS o_cuboS; static CuboDT g_cuboDT; static CuboDS g_cuboDS;
static thread_local void* t_cubo; static thread_local uint32_t t_cuboPos;
static bool cuboD3D12(void* rhi){ void** v=*(void***)rhi; return v[0x288/8]==(void*)g_cuboDT&&v[0x290/8]==(void*)g_cuboDS&&v[0x5D8/8]==(void*)o_cuboT&&v[0x5E0/8]==(void*)o_cuboS; }
// O jogo percorre faces e niveis em ordem crescente: posicao menor ou igual a anterior e outra textura no mesmo endereco, com nova espera.
static void* h_cuboT(void* rhi,void* cmd,void* tex,uint32_t face,uint32_t arr,uint32_t mip,uint32_t modo,uint32_t* passo,uint8_t cauda){
    const uint32_t pos=1+face*64+mip; const bool segue=t_cubo==tex&&pos>t_cuboPos&&cuboD3D12(rhi); t_cubo=tex; t_cuboPos=pos; g_cuboPed++;
    if(segue) return g_cuboDT(rhi,tex,face,arr,mip,modo,passo,cauda);
    g_cuboTex++; return o_cuboT(rhi,cmd,tex,face,arr,mip,modo,passo,cauda);
}
static void h_cuboS(void* rhi,void* cmd,void* tex,uint32_t face,uint32_t arr,uint32_t mip,uint8_t cauda){
    if(t_cubo==tex&&cuboD3D12(rhi)) g_cuboDS(rhi,tex,face,arr,mip,cauda); else { t_cubo=nullptr; o_cuboS(rhi,cmd,tex,face,arr,mip,cauda); }
}
static void cuboInstala(uint8_t* b,int liga){
    if(liga<=0) return; static const uint8_t ct[]={0xFF,0x90,0xD8,5,0,0}, cs[]={0xFF,0x90,0xE0,5,0,0};
    static const uint8_t gt[]={0x48,0x89,0x5C,0x24,8,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xEC,0x40}, gs[]={0x48,0x89,0x5C,0x24,8,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xEC,0x30};
    if(memcmp(b+CUBO_TRAVA,ct,6)||memcmp(b+CUBO_SOLTA,cs,6)||memcmp(b+CUBO_GT,gt,sizeof gt)||memcmp(b+CUBO_GS,gs,sizeof gs)){ logf("texturas de cubo: codigo inesperado, nada alterado"); return; }
    o_cuboT=(CuboGT)(b+CUBO_GT); o_cuboS=(CuboGS)(b+CUBO_GS); g_cuboDT=(CuboDT)(b+CUBO_DT); g_cuboDS=(CuboDS)(b+CUBO_DS);
    struct { uint32_t rva; void* alvo; } S[2]={{CUBO_SOLTA,(void*)h_cuboS},{CUBO_TRAVA,(void*)h_cuboT}}; uint8_t* s[2]; int64_t d[2];
    for(int i=0;i<2;i++){ s[i]=(uint8_t*)mapaStub(b+0x8000000,S[i].alvo); d[i]=s[i]?s[i]-(b+S[i].rva+5):0; if(!s[i]||d[i]!=(int32_t)d[i]){ logf("texturas de cubo: sem memoria perto do jogo"); return; } }
    // Destrava primeiro: sozinha, ela so segue para a versao original.
    for(int i=0;i<2;i++){ uint8_t* c=b+S[i].rva; uint8_t n[6]={0xE8,0,0,0,0,0x90}; int32_t r=(int32_t)d[i]; memcpy(n+1,&r,4); DWORD o; if(!VirtualProtect(c,6,PAGE_EXECUTE_READWRITE,&o)){ logf("texturas de cubo: falha ao desviar"); return; }
        memcpy(c,n,6); VirtualProtect(c,6,o,&o); FlushInstructionCache(GetCurrentProcess(),c,6); }
    logf("texturas de cubo: uma espera por textura");
}
