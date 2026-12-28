// ---------- mapa de shaders ----------
// Mesmo formato do arquivo em que o jogo guarda as combinacoes de shaders encontradas em uso (ver tools/mapa.py).
struct Pso{ string corpo,shaders,fim; }; using Mapa=std::map<uint32_t,Pso>; static const char *TOC_A="2RATSCOT", *TOC_Z="KRAM-FOE";
template<class T> static T num(const string& d,size_t o){ T v; if(o>d.size()||d.size()-o<sizeof v) throw std::out_of_range("mapa"); memcpy(&v,d.data()+o,sizeof v); return v; }
template<class T> static void poe(string& s,T v){ s.append((const char*)&v,sizeof v); }
static bool lerMapa(const string& d,Mapa& m,string& guid){ try{
    if(d.size()<57||d.compare(0,8,"HCACEPIP")||num<uint32_t>(d,8)!=25||num<uint32_t>(d,12)!=0||d[16]!=49) return false; guid=d.substr(17,16);
    const uint64_t t=num<uint64_t>(d,33); if(t<49||t>d.size()||d.compare(t,8,TOC_A)||d.compare(d.size()-8,8,TOC_Z)||d.at(t+8)!=1) return false;
    size_t o=t+25; uint32_t n=num<uint32_t>(d,o+4); o+=8;
    while(n--){ uint32_t k=num<uint32_t>(d,o),ns=num<uint32_t>(d,o+72); uint64_t p=num<uint64_t>(d,o+4),q=num<uint64_t>(d,o+12); if(p<49||p>t||q>t-p||ns>16||num<uint32_t>(d,o+68)!=k) return false;
        o+=76; if(d.size()-o<20*ns+18) return false; m[k]={d.substr(p,q),d.substr(o,20*ns),d.substr(o+20*ns,18)}; o+=20*ns+18; }
    return o==d.size()-8; }catch(const std::out_of_range&){ return false; } }
static string montarMapa(const Mapa& m,const string& guid){
    string c,i; for(auto& [k,p]:m){ poe(i,k); poe<uint64_t>(i,49+c.size()); poe<uint64_t>(i,p.corpo.size()); i.append(16,0); poe<int64_t>(i,-1); poe<int64_t>(i,-1); poe<int64_t>(i,0); poe<int64_t>(i,0); poe(i,k); poe(i,(uint32_t)p.shaders.size()/20); i+=p.shaders+p.fim; c+=p.corpo; }
    string r="HCACEPIP"; poe<uint32_t>(r,25); poe<uint32_t>(r,0); r+=(char)49; r+=guid; poe<uint64_t>(r,49+c.size()); poe<int64_t>(r,time(nullptr)); r+=c+TOC_A+'\1'+guid; poe<uint32_t>(r,0); poe<uint32_t>(r,(uint32_t)m.size()); return r+i+TOC_Z; }
// Junta o nosso mapa ao do usuario, ou tira dele o que e nosso. O mapa e opcional: um arquivo que nao reconhecemos fica como esta.
static void ajustarMapa(const fs::path& conf,bool instalar){
    fs::path f=conf.parent_path().parent_path()/L"SHProto_PCD3D_SM6.upipelinecache"; std::error_code e; Mapa nosso,m; string g,gu; if(!lerMapa(recurso(104),nosso,g)) return;
    try{ const bool tinha=fs::exists(f,e); if(tinha){ if(!lerMapa(ler(f),m,gu)) return; g=gu; } else if(!instalar) return;
        const size_t antes=m.size(); string agora; poe<int64_t>(agora,time(nullptr)); // com data antiga, o jogo poderia descartar as entradas
        for(auto& [k,p]:nosso){ if(!instalar) m.erase(k); else if(!m.count(k)){ p.fim.replace(10,8,agora); m[k]=p; } }
        if(m.size()==antes) return; if(m.empty()) DeleteFileW(f.c_str()); else gravar(f,montarMapa(m,g));
    }catch(const Erro&){} }

