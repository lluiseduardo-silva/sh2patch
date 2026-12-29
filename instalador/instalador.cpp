// Instalador do SH2Patch: um unico exe, com a DLL e os ajustes embutidos.
// Sem argumentos abre a janela. Para automatizar: /instalar ou /desinstalar, com /jogo PASTA, /config PASTA e /registro.
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <bcrypt.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <vector>
namespace fs=std::filesystem; using std::string; using std::wstring; using std::vector;

static const wchar_t* EXE=L"SHProto-Win64-Shipping.exe";
static const char* HASH="C21AE87CDD186CA22760AD7AA66973EAAC2A4D9A4E437A3B42DAAAB08EB729BC"; // Steam, build 17080069
static const char *INI_A="; >>> SH2Patch", *INI_Z="; <<< SH2Patch";
struct Erro{ wstring m; };
[[noreturn]] static void falha(const wstring& m){ throw Erro{m}; }

static string ler(const fs::path& p){ std::ifstream f(p,std::ios::binary); if(!f) falha(L"Não consegui ler:\n"+p.wstring()); return string(std::istreambuf_iterator<char>(f),{}); }
// Grava ao lado e troca no fim, para nunca deixar um arquivo pela metade.
static void gravar(const fs::path& p,const string& s){
    fs::path t=p; t+=L".sh2tmp"; { std::ofstream f(t,std::ios::binary); f.write(s.data(),(std::streamsize)s.size()); f.close(); if(!f){ DeleteFileW(t.c_str()); falha(L"Sem permissão ou espaço para gravar:\n"+p.wstring()); } }
    if(!MoveFileExW(t.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){ DeleteFileW(t.c_str()); falha(L"Não consegui substituir (arquivo somente leitura ou em uso):\n"+p.wstring()); } }
static string recurso(int id){ HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA); if(!r) falha(L"Instalador incompleto."); HGLOBAL g=LoadResource(nullptr,r); return string((const char*)LockResource(g),SizeofResource(nullptr,r)); }
static string sha256(const fs::path& p){
    std::ifstream f(p,std::ios::binary); if(!f) falha(L"Não consegui ler:\n"+p.wstring());
    BCRYPT_ALG_HANDLE a; BCRYPT_HASH_HANDLE h; if(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,nullptr,0)||BCryptCreateHash(a,&h,nullptr,0,nullptr,0,0)) falha(L"Falha ao conferir a versão do jogo.");
    vector<char> b(1<<20); while(f.read(b.data(),b.size()),f.gcount()>0) BCryptHashData(h,(PUCHAR)b.data(),(ULONG)f.gcount(),0);
    UCHAR d[32]; BCryptFinishHash(h,d,32,0); BCryptDestroyHash(h); BCryptCloseAlgorithmProvider(a,0); char x[65]; for(int i=0;i<32;i++) sprintf(x+2*i,"%02X",d[i]); return x; }
static bool jogoAberto(){ HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0); PROCESSENTRY32W e={sizeof e}; bool r=false; if(s!=INVALID_HANDLE_VALUE){ for(BOOL k=Process32FirstW(s,&e);k;k=Process32NextW(s,&e)) r|=!_wcsicmp(e.szExeFile,EXE); CloseHandle(s); } return r; }

// ---------- achar o jogo ----------
static fs::path bin(const fs::path& j){ return j/L"SHProto"/L"Binaries"/L"Win64"; }
static bool temJogo(const fs::path& j){ std::error_code e; return !j.empty()&&fs::exists(bin(j)/EXE,e); }
static wstring reg(HKEY k,const wchar_t* s,const wchar_t* v){ wchar_t b[MAX_PATH]; DWORD n=sizeof b; return RegGetValueW(k,s,v,RRF_RT_REG_SZ,nullptr,b,&n)?L"":wstring(b); }
static wstring largo(const string& s){ int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0); wstring w(n,0); MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),w.data(),n); return w; }
static string estreito(const wstring& s){ int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0,0,0); string r(n,0); WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),r.data(),n,0,0); return r; }
static fs::path acharJogo(){
    vector<fs::path> steam={reg(HKEY_CURRENT_USER,L"Software\\Valve\\Steam",L"SteamPath"),reg(HKEY_LOCAL_MACHINE,L"SOFTWARE\\WOW6432Node\\Valve\\Steam",L"InstallPath")};
    for(auto& s:steam){ if(s.empty()) continue; vector<fs::path> bibl={s}; std::error_code e;
        if(fs::exists(s/L"steamapps"/L"libraryfolders.vdf",e)){ string t=ler(s/L"steamapps"/L"libraryfolders.vdf"); std::regex x("\"path\"\\s+\"([^\"]+)\""); for(std::sregex_iterator i(t.begin(),t.end(),x),z;i!=z;++i) bibl.push_back(largo(std::regex_replace((*i)[1].str(),std::regex("\\\\\\\\"),"\\"))); }
        for(auto& b:bibl){ fs::path m=b/L"steamapps"/L"appmanifest_2124490.acf"; wstring dir=L"SILENT HILL 2"; if(fs::exists(m,e)){ string t=ler(m); std::smatch q; if(std::regex_search(t,q,std::regex("\"installdir\"\\s+\"([^\"]+)\""))) dir=largo(q[1].str()); }
            fs::path j=b/L"steamapps"/L"common"/dir; if(temJogo(j)) return j.make_preferred(); } }
    return {}; }
static fs::path escolherPasta(HWND w){ fs::path r; IFileOpenDialog* d=nullptr; if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_ALL,IID_PPV_ARGS(&d)))) return r;
    DWORD o; d->GetOptions(&o); d->SetOptions(o|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM); d->SetTitle(L"Escolha a pasta do SILENT HILL 2");
    if(SUCCEEDED(d->Show(w))){ IShellItem* i=nullptr; if(SUCCEEDED(d->GetResult(&i))){ PWSTR p=nullptr; if(SUCCEEDED(i->GetDisplayName(SIGDN_FILESYSPATH,&p))){ r=p; CoTaskMemFree(p); } i->Release(); } }
    d->Release(); if(r.empty()) return r; for(fs::path p=r;;p=p.parent_path()){ if(temJogo(p)) return p; if(p==p.parent_path()) break; }
    falha(L"Essa pasta não tem o SILENT HILL 2:\n"+r.wstring()); }
static fs::path pastaConfig(){ PWSTR p=nullptr; if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&p))) falha(L"Não achei a pasta de configurações do Windows."); fs::path r=fs::path(p)/L"SilentHill2"/L"Saved"/L"Config"/L"Windows"; CoTaskMemFree(p); return r; }

// ---------- Engine.ini ----------
// O jogo apaga os comentarios. Remover somente os pares chave/valor do patch
// em SystemSettings, descontando os que ja estavam no arquivo original.
static string apara(string s){ size_t a=s.find_first_not_of(" \t\r\n"),b=s.find_last_not_of(" \t\r\n"); return a==string::npos?"":s.substr(a,b-a+1); }
static vector<string> linhas(const string& t){ vector<string> v; size_t i=0; while(i<=t.size()){ size_t f=t.find('\n',i); string l=t.substr(i,f==string::npos?string::npos:f-i); if(!l.empty()&&l.back()=='\r') l.pop_back(); v.push_back(l); if(f==string::npos) break; i=f+1; } return v; }
static string chave(const string& l){
    string k=apara(l.substr(0,l.find('=')));
    for(char& c:k) if(c>='A'&&c<='Z') c+='a'-'A';
    return k;
}
static string ajuste(const string& l){ return chave(l)+"="+apara(l.substr(l.find('=')+1)); }
static bool utf16(const string& s){ return s.size()>=2&&(BYTE)s[0]==0xFF&&(BYTE)s[1]==0xFE; }
static string decod(const string& s){ return utf16(s)?estreito(wstring((const wchar_t*)(s.data()+2),(s.size()-2)/2)):s; }
static string cod(const string& s,bool u16){ if(!u16) return s; wstring w=largo(s); return string("\xFF\xFE",2)+string((const char*)w.data(),w.size()*2); }
static void ajustarEngine(const fs::path& dir,bool instalar){
    fs::path ini=dir/L"Engine.ini", ini0=dir/L"Engine.ini.antes-do-sh2patch"; std::error_code e; const bool tinha=fs::exists(ini,e);
    if(!tinha&&!instalar) return;
    string bruto=tinha?ler(ini):"", velho=decod(bruto); fs::create_directories(dir,e);
    if(instalar&&!fs::exists(ini0,e)){
        // Um Engine.ini criado pelo patch nao pode virar o original na reinstalacao.
        if(!tinha) gravar(ini0,"");
        else if(!CopyFileW(ini.c_str(),ini0.c_str(),TRUE)) falha(L"Não consegui guardar a cópia do Engine.ini. Nada foi alterado nele.");
    }
    string original=fs::exists(ini0,e)?decod(ler(ini0)):"";
    const string bom="\xEF\xBB\xBF";
    const bool comBom=velho.compare(0,3,bom)==0;
    if(comBom) velho.erase(0,3);
    if(original.compare(0,3,bom)==0) original.erase(0,3);
    std::multiset<string> orig;
    size_t secoes=0;
    bool sistema=false;
    for(auto& l:linhas(original)){
        string t=apara(l);
        if(!t.empty()&&t[0]=='['){ sistema=chave(t)=="[systemsettings]"; secoes+=sistema; }
        else if(sistema&&t.find('=')!=string::npos) orig.insert(ajuste(t));
    }
    vector<string> nossas;
    std::set<string> padroes, personalizadas;
    for(int id:{102,103,105}) for(auto& l:linhas(recurso(id))){
        string t=apara(l);
        if(t.empty()||t[0]==';'||t[0]=='['||t.find('=')==string::npos) continue;
        nossas.push_back(t);
        padroes.insert(ajuste(t));
    }
    vector<string> r;
    sistema=false;
    for(auto& l:linhas(velho)){
        string t=apara(l);
        if(t==INI_A||t==INI_Z) continue;
        if(!t.empty()&&t[0]=='[') sistema=chave(t)=="[systemsettings]";
        else if(sistema&&t.find('=')!=string::npos){
            auto par=ajuste(t);
            auto it=orig.find(par);
            if(it!=orig.end()) orig.erase(it);
            else if(padroes.count(par)) continue;
            personalizadas.insert(chave(t));
        }
        r.push_back(l);
    }
    // Tira as secoes [SystemSettings] vazias que passam do numero que o usuario ja tinha, da ultima para a primeira.
    size_t sobra=0; for(auto& l:r) sobra+=chave(l)=="[systemsettings]"; sobra-=sobra<secoes?sobra:secoes;
    for(size_t i=r.size();i-->0&&sobra;){ if(chave(r[i])!="[systemsettings]") continue; size_t j=i+1; while(j<r.size()&&apara(r[j]).empty()) j++; if(j==r.size()||apara(r[j])[0]=='['){ r.erase(r.begin()+i,r.begin()+j); sobra--; } }
    while(!r.empty()&&apara(r.back()).empty()) r.pop_back();
    string novo; for(auto& l:r) novo+=l+"\r\n";
    if(instalar){
        string bloco;
        for(auto& l:nossas) if(!personalizadas.count(chave(l))) bloco+=l+"\r\n";
        if(!bloco.empty()){
            if(!novo.empty()) novo+="\r\n";
            novo+=string(INI_A)+"\r\n[SystemSettings]\r\n"+bloco+INI_Z+"\r\n";
        }
    }
    if(novo!=velho) gravar(ini,cod((comBom?bom:"")+novo,utf16(bruto))); }

#include "mapa.inl"
// ---------- acoes ----------
static string iniPatch(bool registro){ return string("[SH2Patch]\r\n")
    +"; Reaproveita blocos de memoria em vez de criar e destruir durante a travessia\r\nReciclarUpload=1\r\nReciclarHeaps=1\r\n"
    +"; Oclusao: 0 = consultas de hardware. O modo 2 (HZB), usado pelo jogo, para a thread de renderizacao\r\nOclusaoHZB=0\r\n"
    +"; Quadros de folga das consultas de oclusao (1 = jogo original, espera a placa a cada quadro)\r\nOclusaoQuadros=2\r\n"
    +"; Triangulos de geometria de ray tracing montados por quadro (0 = sem limite, como no jogo)\r\nLimiteBLAS=100000\r\n"
    +"; Compila na abertura os shaders de ray tracing da lista do jogo (0 = nao, 1 = se a opcao Raytracing estiver ligada, 2 = sempre)\r\nAquecerRT=1\r\n; Texturas de cubo (2 = fila nativa experimental, 1 = uma espera por textura, 0 = como no jogo)\r\nJuntarCubo=2\r\n"
    +"; Acelera a busca de objetos ligados entre si (2 = ligado, 0 = como no jogo)\r\nIndiceAnexos=2\r\n"
    +"; Prepara combinacoes conhecidas de shaders de ray tracing (2 = ligado com AquecerRT ativo, 0 = desligado)\r\nAquecerHospital=2\r\n"
    +"; Confere e amplia o indice para outras chamadas do jogo (3 = ligado com IndiceAnexos=2, 0 = desligado)\r\nCoberturaAnexos=3\r\n"
    +"; Aprende sequencias locais de ray tracing (2 = aprender e antecipar, 1 = so aprender, 0 = desligado)\r\nAdaptarRT=2\r\n"
    +"; Registro detalhado de cada quadro (cerca de 150 MB por hora de jogo) e diagnostico de travamento da placa de video\r\nRegistro="+(registro?"1":"0")+"\r\nDRED="+(registro?"1":"0")+"\r\nAmostragemUs=0\r\nAlternarSeg=0\r\n"
    +"; Tecla do menu avancado, em codigo do Windows (119 = F8, 45 = Insert, 0 = sem menu)\r\nTeclaMenu=119\r\n"; }
static void conferirFechado(){ if(jogoAberto()) falha(L"O jogo está aberto. Feche o SILENT HILL 2 e tente de novo."); }
static void instalar(const fs::path& jogo,const fs::path& conf,bool registro){
    conferirFechado(); fs::path b=bin(jogo),dll=b/L"version.dll",pasta=b/L"sh2patch",marca=pasta/L"instalado.txt"; std::error_code e;
    if(sha256(b/EXE)!=HASH) falha(L"Esta versão do jogo não é a testada (Steam, build 17080069). Nada foi alterado.");
    const bool tinhaDll=fs::exists(dll,e), nossa=fs::exists(marca,e);
    if(tinhaDll&&!nossa) falha(L"Já existe outra version.dll na pasta do jogo, provavelmente de outro mod. Remova esse mod antes. Nada foi alterado.");
    const auto cfg=pasta/L"sh2patch.ini";
    const bool tinhaCfg=fs::exists(cfg,e);
    string antiga=tinhaDll?ler(dll):"", cfgAntiga=tinhaCfg?ler(cfg):"", marcaAntiga=nossa?ler(marca):"";
    fs::create_directories(pasta,e); if(!fs::is_directory(pasta,e)) falha(L"Sem permissão para gravar na pasta do jogo:\n"+b.wstring());
    bool gravouDll=false,gravouMarca=false;
    gravar(cfg,iniPatch(registro));
    try{
        gravar(dll,recurso(101)); gravouDll=true;
        gravar(marca,"SH2Patch 0.2.4-alpha\r\n"); gravouMarca=true;
        ajustarEngine(conf,true); ajustarMapa(conf,true);
    }catch(...){
        if(gravouDll){ if(tinhaDll) gravar(dll,antiga); else DeleteFileW(dll.c_str()); }
        if(gravouMarca){ if(nossa) gravar(marca,marcaAntiga); else DeleteFileW(marca.c_str()); }
        if(tinhaCfg) gravar(cfg,cfgAntiga); else DeleteFileW(cfg.c_str());
        throw;
    }
}
static void desinstalar(const fs::path& jogo,const fs::path& conf){
    conferirFechado(); fs::path b=bin(jogo),pasta=b/L"sh2patch",marca=pasta/L"instalado.txt"; std::error_code e;
    if(!fs::exists(marca,e)) falha(L"O SH2Patch não está instalado nesta pasta. Nada foi alterado.");
    ajustarEngine(conf,false); ajustarMapa(conf,false);
    if(fs::exists(b/L"version.dll",e)&&!DeleteFileW((b/L"version.dll").c_str())) falha(L"Não consegui remover a version.dll da pasta do jogo.");
    DeleteFileW((pasta/L"sh2patch.ini").c_str()); DeleteFileW((pasta/L"menu.ini").c_str()); DeleteFileW(marca.c_str()); RemoveDirectoryW(pasta.c_str()); } // so apaga a pasta se nao houver registros

// ---------- janela ----------
static int dialogo(HWND w,const wchar_t* icone,const wstring& t,const wstring& c,const vector<TASKDIALOG_BUTTON>& b={},const wchar_t* caixa=nullptr,BOOL* marcada=nullptr,const wchar_t* rodape=nullptr){
    TASKDIALOGCONFIG d={sizeof d}; d.hwndParent=w; d.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|(b.empty()?0:TDF_USE_COMMAND_LINKS); d.pszWindowTitle=L"SH2Patch 0.2.4-alpha"; d.pszMainIcon=icone; d.pszMainInstruction=t.c_str(); d.pszContent=c.c_str();
    d.pButtons=b.data(); d.cButtons=(UINT)b.size(); d.dwCommonButtons=TDCBF_CLOSE_BUTTON; d.pszVerificationText=caixa; d.pszFooter=rodape; int r=0; if(FAILED(TaskDialogIndirect(&d,&r,nullptr,marcada))) return 0; return r; }
static int janela(fs::path jogo,const fs::path& conf){
    for(;;){ std::error_code e; bool ha=!jogo.empty(), inst=ha&&fs::exists(bin(jogo)/L"sh2patch"/L"instalado.txt",e); BOOL regs=FALSE;
        vector<TASKDIALOG_BUTTON> b; if(ha) b.push_back({101,inst?L"Atualizar ou reparar\nReinstala os arquivos e os ajustes do patch.":L"Instalar\nColoca o patch na pasta do jogo. O programa do jogo não é modificado."});
        if(inst) b.push_back({102,L"Desinstalar\nRemove o patch e desfaz os ajustes."}); b.push_back({103,ha?L"Escolher outra pasta":L"Escolher a pasta do jogo"});
        int r=dialogo(nullptr,nullptr,ha?L"Patch de desempenho para SILENT HILL 2":L"Não encontrei o SILENT HILL 2",ha?L"Jogo encontrado em:\n"+jogo.wstring():L"Indique a pasta em que ele está instalado.",b,ha?L"Gravar registros detalhados para diagnóstico (cerca de 150 MB por hora)":nullptr,&regs,L"Projeto de fã, sem vínculo com a Konami ou a Bloober Team.");
        try{ if(r==103){ fs::path p=escolherPasta(nullptr); if(!p.empty()) jogo=p; continue; }
            if(r==101){ instalar(jogo,conf,regs!=0); dialogo(nullptr,TD_INFORMATION_ICON,L"Patch instalado",L"Nas opções do jogo, deixe o VSync desligado. Se o monitor tiver FreeSync ou G-Sync, deixe-o ligado.\n\nA primeira abertura pode demorar mais, porque o jogo prepara os shaders antes de começar.\n\nPara remover, abra este instalador de novo."); return 0; }
            if(r==102){ desinstalar(jogo,conf); dialogo(nullptr,TD_INFORMATION_ICON,L"Patch removido",L"Os ajustes foram desfeitos. Registros antigos, se houver, continuam na pasta sh2patch, dentro da pasta do jogo."); return 0; }
            return 0;
        }catch(const Erro& x){ dialogo(nullptr,TD_ERROR_ICON,L"Não foi possível continuar",x.m); }catch(const std::exception& x){ dialogo(nullptr,TD_ERROR_ICON,L"Erro inesperado",largo(x.what())); } } }

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 3; int n; PWSTR* a=CommandLineToArgvW(GetCommandLineW(),&n); fs::path jogo,conf; int acao=0; bool regs=false;
    for(int i=1;i<n;i++){ wstring x=a[i]; if(x==L"/instalar") acao=1; else if(x==L"/desinstalar") acao=2; else if(x==L"/registro") regs=true; else if(x==L"/jogo"&&i+1<n) jogo=a[++i]; else if(x==L"/config"&&i+1<n) conf=a[++i]; else return 2; }
    try{ if(conf.empty()) conf=pastaConfig(); if(jogo.empty()) jogo=acharJogo(); if(!acao) return janela(temJogo(jogo)?jogo:fs::path(),conf);
        if(!temJogo(jogo)) falha(L"Jogo não encontrado."); if(acao==1) instalar(jogo,conf,regs); else desinstalar(jogo,conf); return 0;
    }catch(const Erro& x){ if(!acao){ dialogo(nullptr,TD_ERROR_ICON,L"Não foi possível continuar",x.m); return 1; } AttachConsole(ATTACH_PARENT_PROCESS); string s="\n"+estreito(x.m)+"\n"; DWORD k; WriteFile(GetStdHandle(STD_ERROR_HANDLE),s.data(),(DWORD)s.size(),&k,nullptr); return 1; }
    catch(const std::exception&){ return 3; } }
