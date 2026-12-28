// ---------- marcar travadas pelo controle ----------
// Le o controle pelo XInput, sem interceptar nada: o jogo continua recebendo os botoes. Devolve true uma vez por toque da combinacao.
struct PadEstado { uint32_t pacote; uint16_t botoes; uint8_t resto[10]; }; typedef uint32_t(WINAPI*PadFn)(uint32_t,PadEstado*);
static PadFn padAcha(){
    for(auto n:{L"xinput1_3.dll",L"xinput1_4.dll"}) if(HMODULE m=GetModuleHandleW(n)) if(auto f=(PadFn)GetProcAddress(m,"XInputGetState")) return f;
    HMODULE m=LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32); return m?(PadFn)GetProcAddress(m,"XInputGetState"):nullptr;
}
struct Pad { PadFn f=nullptr; bool ha[4]={}, antes=false, visto=false; int volta=0;
    bool toque(uint16_t combo){ // chamar a cada 10 ms; procurar controle desligado e lento, entao so uma entrada a cada 0,5 s
        if(!f||!combo) return false; const int procura=++volta%50?-1:(volta/50)%4; bool agora=false;
        for(int i=0;i<4;i++){ if(!ha[i]&&i!=procura) continue; PadEstado e={}; ha[i]=f(i,&e)==0; if(ha[i]){ visto=true; if((e.botoes&combo)==combo) agora=true; } }
        const bool r=agora&&!antes; antes=agora; return r; } };
