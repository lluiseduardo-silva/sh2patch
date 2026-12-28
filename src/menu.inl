// Menu avancado (F8). Incluido por sh2patch.cpp.
//
// Desenho: uma janela propria, em camadas, por cima do jogo. Nao intercepta o Present nem usa o D3D12 do jogo (o overlay da
// Steam ja entrou em conflito com um hook de Present nosso). Ela nunca recebe foco: as teclas sao tiradas da fila
// de mensagens da propria janela do jogo. Nada e lido do teclado de outros programas.
//
// Ajustes: os do patch sao variaveis nossas. Os do motor passam pelo console da Unreal (IConsoleManager), na thread do jogo,
// como se fossem digitados nele. Sem nada mudado no menu, nenhuma opcao do motor e tocada.

// ---------- console da Unreal (enderecos validos so para o exe conhecido) ----------
static const uint32_t CON_PTR=0x8062148, CON_VT=0x6843980;          // IConsoleManager::Singleton e a vtable esperada
static uint8_t* g_base; static bool g_exeOk=false; static UINT g_msgCon; static HHOOK g_hkMsg;
struct Cvar { const wchar_t* nome; bool inteiro; void* obj; bool ativo; float base,posto; uint32_t brigas; };
template<class F> static F vfn(void* o,int off){ return *(F*)(*(uint8_t**)o+off); }
static float cvLe(Cvar& c){ return vfn<float(*)(void*)>(c.obj,0x98)(c.obj); }
static uint32_t cvFlags(Cvar& c){ return vfn<uint32_t(*)(void*)>(c.obj,0x18)(c.obj); }
// Usa a mesma prioridade do valor atual: as opcoes do jogo continuam podendo muda-lo depois.
static void cvPoe(Cvar& c,float v){ wchar_t s[32]; if(c.inteiro) swprintf(s,32,L"%d",(int)lroundf(v)); else swprintf(s,32,L"%.5f",v);
    vfn<void(*)(void*,const wchar_t*,uint32_t)>(c.obj,0x80)(c.obj,s,cvFlags(c)&0xFF000000u); }
static bool cvAcha(Cvar& c){ if(c.obj) return true; if(!g_exeOk) return false; void* m=*(void**)(g_base+CON_PTR); if(!m||*(uint8_t**)m!=g_base+CON_VT) return false;
    c.obj=vfn<void*(*)(void*,const wchar_t*,bool)>(m,0xB8)(m,c.nome,false); return c.obj!=nullptr; }

// ---------- linhas do menu ----------
enum Tipo { T_CVAR, T_PATCH, T_REINICIO, T_ACAO };
struct Opcao { const wchar_t* txt; float v; };                       // T_CVAR: multiplica o valor do jogo, ou o substitui se "absoluto"
struct Linha { const char* id; Tipo tipo; const wchar_t *nome,*ajuda; Opcao op[6]; int nop; bool absoluto; Cvar cv[2]; int ncv;
    int (*le)(); void (*poe)(int); int padrao; std::atomic<int> sel; std::atomic<bool> ok; std::atomic<float> valor; };
static const float PADRAO=-12345.f;                                  // opcao "Padrao": devolve o valor que estava antes do menu

static int leHzb(){ return g_liga?1:0; }            static void poeHzb(int v){ g_liga=v!=0; aplicaOclusao(v!=0); }
static int leOcl(){ return g_oclN?(int)*g_oclN:1; } static void poeOcl(int v){ if(v>1) g_oclNovo=v; g_oclLiga=v>1; oclEscreve(v); }
static int leBlas(){ return g_blasLiga?g_blasNovo:0; } static void poeBlas(int v){ if(v>0) g_blasNovo=v; blasAplica(v>0); }
static int leRec(){ return g_recPausa?0:1; }        static void poeRec(int v){ g_recPausa=v==0; }
static int g_regIni=0; static int leReg(){ return g_regIni; }
static void poeReg(int v){ g_regIni=v; wchar_t p[MAX_PATH]; swprintf(p,MAX_PATH,L"%s\\sh2patch.ini",g_dir); for(auto k:{L"Registro",L"DRED"}) WritePrivateProfileStringW(L"SH2Patch",k,v?L"1":L"0",p); }

// Da opcao mais leve (esquerda) para a mais bonita (direita).
static Linha g_li[]={
 {"luz",T_CVAR,L"Luz indireta (Lumen)",L"Precisão da luz refletida pelo ambiente. Baixo pode cintilar em áreas escuras.",{{L"Mínima",2.f},{L"Baixa",1.5f},{L"Padrão",PADRAO}},3,false,{{L"r.Lumen.ScreenProbeGather.DownsampleFactor",true}},1},
 {"reflexos",T_CVAR,L"Reflexos (Lumen)",L"Resolução dos reflexos. Só pesa quando o jogo usa os reflexos do Lumen.",{{L"Mínimos",3.f},{L"Baixos",2.f},{L"Padrão",PADRAO}},3,false,{{L"r.Lumen.Reflections.DownsampleFactor",true}},1},
 {"sombras",T_CVAR,L"Resolução das sombras",L"Tamanho máximo dos mapas de sombra. Baixo deixa as bordas borradas.",{{L"Mínima",0.25f},{L"Baixa",0.5f},{L"Padrão",PADRAO}},3,false,{{L"r.Shadow.MaxResolution",true},{L"r.Shadow.MaxCSMResolution",true}},2},
 {"sombras_pequenas",T_CVAR,L"Sombras de objetos pequenos",L"Deixa de desenhar a sombra do que ocupa pouco espaço na tela.",{{L"Poucas",4.f},{L"Menos",2.f},{L"Padrão",PADRAO}},3,false,{{L"r.Shadow.RadiusThreshold",false}},1},
 {"nevoa",T_CVAR,L"Qualidade da névoa",L"Resolução da névoa volumétrica. A quantidade de névoa não muda.",{{L"Mínima",2.f},{L"Baixa",1.5f},{L"Padrão",PADRAO},{L"Alta",0.75f}},4,false,{{L"r.VolumetricFog.GridPixelSize",true}},1},
 {"vegetacao",T_CVAR,L"Quantidade de vegetação",L"Grama e plantas. A imagem pode travar por um instante ao mudar.",{{L"Mínima",0.25f},{L"Baixa",0.6f},{L"Padrão",PADRAO}},3,false,{{L"foliage.DensityScale",false},{L"grass.densityScale",false}},2},
 {"objetos",T_CVAR,L"Detalhe dos objetos",L"Distância em que os objetos trocam para um modelo mais simples.",{{L"Mínimo",2.5f},{L"Baixo",1.5f},{L"Padrão",PADRAO},{L"Alto",0.66f},{L"Máximo",0.4f}},5,false,{{L"r.StaticMeshLODDistanceScale",false}},1},
 {"nanite",T_CVAR,L"Detalhe da geometria",L"Precisão da geometria Nanite. Só pesa onde o jogo a usa.",{{L"Mínimo",4.f},{L"Baixo",2.f},{L"Padrão",PADRAO},{L"Alto",0.5f}},4,false,{{L"r.Nanite.MaxPixelsPerEdge",false}},1},
 {"distancia",T_CVAR,L"Distância de visão",L"Até onde objetos pequenos são desenhados. Costuma mudar pouco: a névoa já esconde o que está longe.",{{L"Mínima",0.5f},{L"Baixa",0.75f},{L"Padrão",PADRAO},{L"Alta",1.5f}},4,false,{{L"r.ViewDistanceScale",false}},1},
 {"terreno",T_CVAR,L"Detalhe do terreno",L"NÃO MUDA NA HORA: mude, salve no menu e recarregue a partida. O efeito pode ser pequeno.",{{L"Baixo",0.75f},{L"Padrão",PADRAO},{L"Alto",1.5f},{L"Máximo",2.f}},4,false,{{L"r.LandscapeLOD0DistributionScale",false},{L"r.LandscapeLODDistributionScale",false}},2},
 {"reserva",T_CVAR,L"Reserva para texturas de sombra",L"Memória de vídeo que o mod mantém reservada. Diminua se a placa tiver 8 GB ou menos.",{{L"400 MB",400},{L"1024 MB",1024},{L"Padrão",PADRAO}},3,true,{{L"r.RenderTargetPoolMin",true}},1},
 {"oclusao",T_PATCH,L"Oclusão sem espera",L"Evita que o jogo pare para esperar a placa de vídeo. Ligado reduz as travadas.",{{L"Desligada",0},{L"Ligada",1}},2,false,{},0,leHzb,poeHzb},
 {"folga",T_PATCH,L"Folga da oclusão",L"Mais quadros reduzem as travadas, com um pouco mais de atraso nos controles.",{{L"1 (jogo)",1},{L"2 quadros",2},{L"3 quadros",3}},3,false,{},0,leOcl,poeOcl},
 {"geometria_rt",T_PATCH,L"Limite do ray tracing por quadro",L"Só age com o ray tracing ligado. Menor é mais regular; reflexos podem demorar a aparecer.",{{L"50 mil",50000},{L"100 mil",100000},{L"200 mil",200000},{L"Sem limite",0}},4,false,{},0,leBlas,poeBlas},
 {"memoria",T_PATCH,L"Reaproveitar memória de vídeo",L"Reduz as travadas ao andar. Desligue se faltar memória de vídeo.",{{L"Desligado",0},{L"Ligado",1}},2,false,{},0,leRec,poeRec},
 {"registro",T_REINICIO,L"Registro detalhado",L"EXIGE REINICIAR o jogo. Grava medições para diagnóstico, cerca de 150 MB por hora.",{{L"Desligado",0},{L"Ligado",1}},2,false,{},0,leReg,poeReg},
 {"salvar",T_ACAO,L"Salvar para as próximas vezes",L"Sem salvar, tudo volta ao normal quando o jogo fechar.",{},0},
 {"padrao",T_ACAO,L"Voltar tudo ao padrão do mod",L"Desfaz todas as mudanças do menu. Salve depois, se já tinha salvado.",{},0},
};
static const int LN=sizeof g_li/sizeof*g_li;
static int achaOp(const Linha& l,float v){ for(int i=0;i<l.nop;i++) if(l.op[i].v==v) return i; return -1; }
static bool mudada(const Linha& l){ return l.tipo!=T_ACAO&&l.sel!=l.padrao; }

// Aplica uma linha do motor. So na thread do jogo.
static void aplicaCvar(Linha& l,bool vigia){
    int s=l.sel; if(s<0) return; const float alvo=l.op[s].v; bool ok=true;
    for(int i=0;i<l.ncv;i++){ Cvar& c=l.cv[i]; if(!cvAcha(c)){ ok=false; continue; } float agora=cvLe(c);
        if(alvo==PADRAO){ if(c.ativo&&agora==c.posto) cvPoe(c,c.base); if(c.ativo) logf("menu: %ls voltou a %g",c.nome,cvLe(c)); c.ativo=false; continue; }
        if(vigia&&c.ativo&&agora==c.posto) continue;
        if(!c.ativo||agora!=c.posto){ if(c.ativo){ if(c.brigas++<20) logf("menu: o jogo mudou %ls para %g",c.nome,agora); } c.base=agora; }
        float v=l.absoluto?alvo:c.base*alvo; if(c.inteiro&&v<1) v=1;
        cvPoe(c,v); c.posto=cvLe(c); c.ativo=true; if(!vigia||c.brigas<20) logf("menu: %ls %g -> %g%s",c.nome,c.base,c.posto,fabsf(c.posto-v)>0.51f?" (NAO ACEITO)":""); }
    if(l.ncv&&l.cv[0].obj) l.valor=cvLe(l.cv[0]); l.ok=ok; }
static std::atomic<uint32_t> g_pede{0};                               // bit por linha a aplicar; bit 31 = so vigiar
static bool teclaMenu(MSG* m);
static LRESULT CALLBACK hkMsg(int n,WPARAM w,LPARAM lp){
    if(n==HC_ACTION&&w==PM_REMOVE&&teclaMenu((MSG*)lp)) ((MSG*)lp)->message=WM_NULL;
    if(n==HC_ACTION&&w==PM_REMOVE&&g_msgCon&&((MSG*)lp)->message==g_msgCon){ uint32_t p=g_pede.exchange(0);
        for(int i=0;i<LN;i++) if(g_li[i].tipo==T_CVAR){ if(p>>i&1) aplicaCvar(g_li[i],false); else if(p>>31) { if(mudada(g_li[i])) aplicaCvar(g_li[i],true); else if(g_li[i].cv[0].obj) g_li[i].valor=cvLe(g_li[i].cv[0]); } } }
    return CallNextHookEx(nullptr,n,w,lp); }
static void pede(uint32_t bits){ if(!g_hkMsg||!g_msgCon) return; g_pede|=bits; PostMessageW(g_hwnd,g_msgCon,0,0); }
static void escolhe(int i,int s){ Linha& l=g_li[i]; if(l.tipo==T_ACAO||!l.ok||s<0||s>=l.nop) return; l.sel=s;
    if(l.tipo==T_CVAR) pede(1u<<i); else { l.poe((int)l.op[s].v); logf("menu: %s = %d",l.id,(int)l.op[s].v); } }

// ---------- arquivo ----------
// menu.ini so guarda o que difere do padrao. "Provando=1" fica gravado enquanto os ajustes salvos ainda nao se mostraram
// estaveis: se o jogo cair nesse periodo, a abertura seguinte os ignora.
static wchar_t g_menuIni[MAX_PATH]; static const wchar_t* g_aviso=L""; static int64_t g_provaAte=0, g_avisoAte=0;
static void avisa(const wchar_t* s,double seg){ g_aviso=s; g_avisoAte=qpc()+(int64_t)(g_qpf*seg); }
static void prova(bool l){ WritePrivateProfileStringW(L"Menu",L"Provando",l?L"1":nullptr,g_menuIni); }
static void salva(){ bool ok=true; for(auto& l:g_li){ if(l.tipo!=T_CVAR&&l.tipo!=T_PATCH) continue; wchar_t k[32],v[32]; swprintf(k,32,L"%hs",l.id); int s=l.sel; bool m=mudada(l)&&s>=0; if(m) swprintf(v,32,L"%g",l.op[s].v);
        ok&=WritePrivateProfileStringW(L"Ajustes",k,m?v:nullptr,g_menuIni)||(!m&&GetLastError()==ERROR_FILE_NOT_FOUND); }
    logf("menu: ajustes %s",ok?"salvos":"NAO salvos"); avisa(ok?L"Salvo.":L"Não consegui salvar na pasta do jogo.",4); }
static void carrega(){
    if(GetPrivateProfileIntW(L"Menu",L"Provando",0,g_menuIni)){ prova(false); logf("menu: a ultima sessao terminou cedo; ajustes salvos ignorados desta vez"); avisa(L"O jogo fechou de repente na última vez. Os ajustes salvos não foram aplicados agora.",3600); return; }
    int n=0; for(int i=0;i<LN;i++){ Linha& l=g_li[i]; if(l.tipo!=T_CVAR&&l.tipo!=T_PATCH) continue; wchar_t k[32],v[32]; swprintf(k,32,L"%hs",l.id);
        if(!GetPrivateProfileStringW(L"Ajustes",k,L"",v,32,g_menuIni)) continue; int s=achaOp(l,wcstof(v,nullptr)); if(s<0||s==l.padrao) continue; if(!n++){ prova(true); g_provaAte=qpc()+(int64_t)(g_qpf*120); } escolhe(i,s); }
    if(n) logf("menu: %d ajustes salvos aplicados",n); }

// ---------- janela ----------
static HWND g_mw; static std::atomic<bool> g_aberto{false}; static int g_cur=0;
static UINT g_tecla=VK_F8; static wchar_t g_teclaN[32]=L"F8";
enum { WM_ALTERNA=WM_APP+1 };
static bool jogoNaFrente(){ DWORD pid=0; GetWindowThreadProcessId(GetForegroundWindow(),&pid); return pid==GetCurrentProcessId(); }
static void atualiza(){ for(auto& l:g_li) if(l.tipo==T_PATCH) l.sel=achaOp(l,(float)l.le()); } // o F10 tambem muda estes
static void medida(float& fps,float& pior,int& lentos){ // ultimos 5 s
    uint32_t w=g_w.load(std::memory_order_acquire); double agora=ms(qpc()-g_t0)/1000,s=0; int n=0; pior=0; lentos=0; float md=g_ema;
    for(uint32_t k=1;k<=w&&k<RN/2;k++){ Frame& f=g_ring[(w-k)%RN]; if(agora-f.t>5) break; s+=f.dt; n++; if(f.dt>pior) pior=f.dt; if(f.dt>md+5) lentos++; }
    fps=s>0?(float)(n*1000/s):0; }
static void pinta(HDC h,RECT r){
    const int W=r.right,H=r.bottom,u=H/(LN+9); const COLORREF FUNDO=RGB(16,17,20),TXT=RGB(224,224,220),FRACO=RGB(150,152,155),MUD=RGB(236,190,92),SELF=RGB(48,51,58);
    HDC m=CreateCompatibleDC(h); HBITMAP bm=CreateCompatibleBitmap(h,W,H); auto b0=SelectObject(m,bm); HBRUSH f=CreateSolidBrush(FUNDO),fs=CreateSolidBrush(SELF); FillRect(m,&r,f); SetBkMode(m,TRANSPARENT);
    auto fonte=[&](int px,int p){ return CreateFontW(-px,0,0,0,p,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI"); }; HFONT fn=fonte(u*58/100,400),ft=fonte(u*74/100,600),fp=fonte(u*50/100,400); auto f0=SelectObject(m,ft);
    const int mg=u*3/4; int y=u/2; auto txt=[&](const wchar_t* s,int x0,int x1,int y0,int y1,COLORREF c,UINT fl){ RECT q={x0,y0,x1,y1}; SetTextColor(m,c); DrawTextW(m,s,-1,&q,fl|DT_NOPREFIX); };
    const UINT L1=DT_LEFT|DT_VCENTER|DT_SINGLELINE,R1=DT_RIGHT|DT_VCENTER|DT_SINGLELINE;
    txt(L"SH2Patch: ajustes avançados",mg,W-mg,y,y+u,TXT,L1); y+=u*5/4;
    float fps,pior; int lentos; medida(fps,pior,lentos); wchar_t s[200]; swprintf(s,200,L"%.0f FPS   pior quadro %.1f ms   travadas %d   (últimos 5 s)",fps,pior,lentos); SelectObject(m,fp); txt(s,mg,W-mg,y,y+u,FRACO,L1); y+=u*5/4;
    for(int i=0;i<LN;i++){ Linha& l=g_li[i]; if(i&&(l.tipo!=g_li[i-1].tipo)) y+=u/3; if(i==g_cur){ RECT q={mg/2,y,W-mg/2,y+u}; FillRect(m,&q,fs); }
        SelectObject(m,fn); txt(l.nome,mg,W-mg,y,y+u,l.tipo==T_ACAO||l.ok?TXT:FRACO,L1);
        if(l.tipo!=T_ACAO){ int k=l.sel; if(!l.ok) wcscpy_s(s,L"indisponível"); else swprintf(s,200,L"%s %s %s",i==g_cur&&k>0?L"◄":L"  ",k<0?L"personalizado":l.op[k].txt,i==g_cur&&k<l.nop-1?L"►":L"  "); txt(s,W/2,W-mg,y,y+u,!l.ok?FRACO:mudada(l)?MUD:TXT,R1); }
        y+=u; }
    y+=u/3; SelectObject(m,fp); Linha& l=g_li[g_cur]; txt(l.ajuda,mg,W-mg,y,y+u*2,TXT,DT_LEFT|DT_WORDBREAK); y+=u*2;
    if(qpc()<g_avisoAte) txt(g_aviso,mg,W-mg,y,y+u*7/4,MUD,DT_LEFT|DT_WORDBREAK);
    swprintf(s,200,L"↑ ↓ escolher   ← → mudar   Enter confirmar   Del padrão   %s fechar",g_teclaN); txt(s,mg,W-mg,H-u*5/4,H-u/4,FRACO,L1);
    BitBlt(h,0,0,W,H,m,0,0,SRCCOPY); SelectObject(m,f0); SelectObject(m,b0); for(HGDIOBJ o:{(HGDIOBJ)bm,(HGDIOBJ)f,(HGDIOBJ)fs,(HGDIOBJ)fn,(HGDIOBJ)ft,(HGDIOBJ)fp}) DeleteObject(o); DeleteDC(m); }
static void posiciona(){ RECT c; POINT p={0,0}; if(!GetClientRect(g_hwnd,&c)||!ClientToScreen(g_hwnd,&p)) return; int H=c.bottom*86/100,W=H*3/4; if(W>c.right*9/10) W=c.right*9/10;
    SetWindowPos(g_mw,HWND_TOPMOST,p.x+c.bottom*3/100,p.y+(c.bottom-H)/2,W,H,SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW); }
static void fecha(){ g_aberto=false; ShowWindow(g_mw,SW_HIDE); }
static void abre(){ atualiza(); pede(1u<<31); g_aberto=true; posiciona(); InvalidateRect(g_mw,nullptr,FALSE); static bool uma=false; if(!uma){ uma=true; logf("menu: aberto"); } }
static void acao(UINT k){ Linha& l=g_li[g_cur]; int s=l.sel;
    switch(k){ case VK_UP: g_cur=(g_cur+LN-1)%LN; break; case VK_DOWN: g_cur=(g_cur+1)%LN; break;
        case VK_LEFT: escolhe(g_cur,s<0?l.padrao:s-1); break; case VK_RIGHT: escolhe(g_cur,s<0?l.padrao:s+1); break; case VK_DELETE: escolhe(g_cur,l.padrao); break;
        case VK_RETURN: if(l.tipo==T_ACAO){ if(!strcmp(l.id,"salvar")) salva(); else { for(int i=0;i<LN;i++) if(mudada(g_li[i])) escolhe(i,g_li[i].padrao); avisa(L"Tudo no padrão do mod.",4); } } break; }
    InvalidateRect(g_mw,nullptr,FALSE); }
// Roda na thread do jogo, a cada mensagem retirada da fila. Devolve true para esconder a tecla do jogo.
static bool teclaMenu(MSG* m){ static bool presa[256]; if(m->message<WM_KEYFIRST||m->message>WM_SYSKEYUP||m->message==WM_CHAR||m->message==WM_DEADCHAR||!g_mw) return false;
    const UINT k=(UINT)m->wParam&255; const bool desce=m->message==WM_KEYDOWN||m->message==WM_SYSKEYDOWN, rep=(m->lParam>>30)&1;
    if(!desce){ bool p=presa[k]; presa[k]=false; return p; } if(m->message==WM_SYSKEYDOWN) return false; // Alt+tecla e do jogo e do Windows
    if(k==g_tecla||(g_aberto&&k==VK_ESCAPE)){ if(rep) return presa[k]; presa[k]=true; PostMessageW(g_mw,WM_ALTERNA,0,0); return true; }
    if(!g_aberto||!(k==VK_UP||k==VK_DOWN||k==VK_LEFT||k==VK_RIGHT||k==VK_RETURN||k==VK_DELETE)) return false;
    if(rep&&!presa[k]) return false; presa[k]=true; if(!rep||k==VK_UP||k==VK_DOWN) PostMessageW(g_mw,WM_ALTERNA,2,k); return true; }
static LRESULT CALLBACK wpMenu(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){ case WM_PAINT:{ PAINTSTRUCT ps; HDC d=BeginPaint(h,&ps); RECT r; GetClientRect(h,&r); pinta(d,r); EndPaint(h,&ps); return 0; }
        case WM_ERASEBKGND: return 1; case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_ALTERNA: if(w==2) acao((UINT)l); else if(g_aberto) fecha(); else abre(); return 0;
        case WM_TIMER:{ static int t=0; t++; if(g_fim){ fecha(); if(g_hkMsg){ UnhookWindowsHookEx(g_hkMsg); g_hkMsg=nullptr; } if(g_provaAte) prova(false); PostQuitMessage(0); return 0; }
            if(g_provaAte&&qpc()>g_provaAte){ g_provaAte=0; prova(false); }
            if(t%4==0){ bool v=g_aberto; for(auto& x:g_li) v|=x.tipo==T_CVAR&&mudada(x); if(v) pede(1u<<31); }
            if(g_aberto){ if(!jogoNaFrente()) ShowWindow(h,SW_HIDE); else { atualiza(); if(!IsWindowVisible(h)||t%4==0) posiciona(); InvalidateRect(h,nullptr,FALSE); } } return 0; } }
    return DefWindowProcW(h,m,w,l); }
static DWORD WINAPI menuThread(void*){
    typedef DPI_AWARENESS_CONTEXT(WINAPI*Dpi)(DPI_AWARENESS_CONTEXT); if(auto d=(Dpi)GetProcAddress(GetModuleHandleW(L"user32"),"SetThreadDpiAwarenessContext")) d(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    wchar_t p[MAX_PATH]; swprintf(p,MAX_PATH,L"%s\\sh2patch.ini",g_dir); swprintf(g_menuIni,MAX_PATH,L"%s\\menu.ini",g_dir);
    g_tecla=GetPrivateProfileIntW(L"SH2Patch",L"TeclaMenu",VK_F8,p)&255; if(!g_tecla){ logf("menu: desligado (TeclaMenu=0)"); return 0; }
    { UINT sc=MapVirtualKeyW(g_tecla,MAPVK_VK_TO_VSC); if(g_tecla==VK_INSERT||g_tecla==VK_HOME||g_tecla==VK_END||g_tecla==VK_PRIOR||g_tecla==VK_NEXT) sc|=0x100; if(!GetKeyNameTextW(sc<<16,g_teclaN,32)) swprintf(g_teclaN,32,L"tecla %u",g_tecla); }
    // Os ajustes do motor so existem no exe conhecido; no programa de teste as linhas aparecem como indisponiveis.
    if(g_exeOk) g_msgCon=RegisterWindowMessageW(L"SH2PatchConsole");
    g_hkMsg=SetWindowsHookExW(WH_GETMESSAGE,hkMsg,nullptr,g_mainTid); if(!g_hkMsg){ logf("menu: filtro de mensagens falhou (%lu)",GetLastError()); return 0; }
    g_regIni=GetPrivateProfileIntW(L"SH2Patch",L"Registro",1,p)!=0;
    for(auto& l:g_li){ if(l.tipo==T_ACAO) continue; l.ok=l.tipo!=T_CVAR||g_msgCon; if(l.tipo==T_CVAR) l.sel=l.padrao=achaOp(l,PADRAO); }
    for(auto& l:g_li){ if(!strcmp(l.id,"oclusao")) l.ok=g_hzb&&g_hzbNovo>=0; if(!strcmp(l.id,"folga")) l.ok=g_oclN!=nullptr; if(!strcmp(l.id,"geometria_rt")) l.ok=g_blasLim!=nullptr; if(!strcmp(l.id,"memoria")) l.ok=g_recUpload||g_recHeap;
        if(l.le) l.sel=l.padrao=achaOp(l,(float)l.le()); if(l.tipo==T_REINICIO) l.padrao=0; }
    WNDCLASSW c={}; c.lpfnWndProc=wpMenu; c.hInstance=g_self; c.lpszClassName=L"SH2PatchMenu"; RegisterClassW(&c);
    g_mw=CreateWindowExW(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"SH2PatchMenu",L"",WS_POPUP,0,0,8,8,nullptr,nullptr,g_self,nullptr);
    if(!g_mw){ logf("menu: janela falhou (%lu)",GetLastError()); return 0; } SetLayeredWindowAttributes(g_mw,0,232,LWA_ALPHA); SetTimer(g_mw,1,250,nullptr);
    while(!g_lastPresent&&!g_fim) Sleep(100); carrega(); logf("menu: pronto, tecla %ls",g_teclaN);
    MSG m; while(GetMessageW(&m,nullptr,0,0)>0) DispatchMessageW(&m); DestroyWindow(g_mw); return 0; }
