// Apenas dados sinteticos. Nenhuma DLL, processo externo ou executavel do jogo.
static void testarChamadas(){
    using namespace Cobertura;
    auto b=(uint8_t*)VirtualAlloc(nullptr,0x8001000,MEM_RESERVE,PAGE_NOACCESS);
    assert(b);
    auto preencher=[&](uint32_t rva,uint8_t op,uint32_t destino){
        auto c=b+rva;
        assert(VirtualAlloc(c,5,MEM_COMMIT,PAGE_READWRITE));
        *c=op;
        int32_t d=(int32_t)destino-(int32_t)rva-5;
        memcpy(c+1,&d,4);
    };
    auto alvo=[&](uint32_t rva){
        int32_t d;
        memcpy(&d,b+rva+1,4);
        return rva+5+d;
    };
    constexpr uint32_t motorRva=0x476b240,rec=0x4761d91,salto=0x1577cc7,bp=0x7fff000;
    for(int i=0;i<N;i++){
        assert(i==0 || chamadas[i]>chamadas[i-1]);
        assert(origem(chamadas[i]+5)==i && origem(chamadas[i])==-1);
        preencher(chamadas[i],0xe8,i==BP?bp:motorRva);
    }
    assert(origem(rec+5)==-1 && origem(salto+5)==-1);
    preencher(rec,0xe8,motorRva);
    preencher(salto,0xe9,motorRva);
    modo=2; original=(Consultar)(b+motorRva);
    assert(!conferir(b)); // instalacao de Blueprint ausente
    stubBlueprint=b+bp;
    assert(conferir(b));
    for(int opcao:{0,-1,4}) instalarCobertura(b,opcao);
    g_reg=false;
    instalarCobertura(b,1); // sem registro, nao instalar instrumentacao pura
    g_reg=true;
    assert(!perfil && conferir(b));
    b[chamadas[N-1]+1]^=1;
    instalarCobertura(b,1);
    assert(!perfil && alvo(chamadas[0])==motorRva);
    b[chamadas[N-1]+1]^=1;
    instalarCobertura(b,1);
    assert(perfil==1);
    for(int i=0;i<N;i++){
        assert(b[chamadas[i]]==0xe8);
        assert(alvo(chamadas[i])==(i==BP?bp:0x8000000));
        MEMORY_BASIC_INFORMATION info{};
        assert(VirtualQuery(b+chamadas[i],&info,sizeof info) && info.Protect==PAGE_READWRITE);
    }
    assert(b[rec]==0xe8 && alvo(rec)==motorRva);
    assert(b[salto]==0xe9 && alvo(salto)==motorRva);
    assert(VirtualFree(b,0,MEM_RELEASE));
    base=stubBlueprint=nullptr; original=motor;
}

static void testarCSV(){
    using namespace Cobertura;
    gravar(nullptr);
    FILE* f=nullptr;
    assert(!fopen_s(&f,"out\\anexos_024.csv","w+bTD") && f);
    gravar(f);
    long antes=ftell(f);
    gravar(f);
    assert(antes>0 && antes==ftell(f) && usados==0);
    rewind(f);
    char linha[512];
    assert(fgets(linha,sizeof linha,f) && strstr(linha,"tipo,inicio_qpc_ms,ms,rva,modo,caminho,")==linha);
    int eventos=0,resumos=0;
    while(fgets(linha,sizeof linha,f)){
        assert(std::count(linha,linha+strlen(linha),',')==18);
        if(strstr(linha,"evento,")==linha) ++eventos;
        else{ assert(strstr(linha,"resumo,0,")==linha); ++resumos; }
    }
    assert(eventos && resumos);
    // A fila nunca bloqueia esperando disco. O resumo inclui inclusive as
    // chamadas que excederam o espaco dos eventos individuais.
    Evento evento{3,Motor,1,0,0,1};
    evento.inicio=2000000;
    evento.duracao=200;
    evento.itens=77;
    const int capacidade=(int)_countof(filas[0]);
    auto inicial=totais[3][Motor];
    for(int i=0;i<capacidade+3;i++) registrar(evento);
    assert(usados==capacidade && totais[3][Motor].perdidos==inicial.perdidos+3);
    assert(totais[3][Motor].n==inicial.n+capacidade+3);
    assert(totais[3][Motor].itens==inicial.itens+77*(capacidade+3));
    assert(!fseek(f,0,SEEK_END));
    gravar(f);
    assert(!usados && !fseek(f,antes,SEEK_SET));
    assert(fgets(linha,sizeof linha,f) && strstr(linha,"evento,2000.0000,0.2000,")==linha);
    fclose(f);
}

static void testarCobertura(){
    using namespace Cobertura;
    testarChamadas();
    std::vector<No> nos(260);
    for(int i=1;i<200;i++){
        nos[0].filhos.push_back(&nos[i]);
        nos[0].filhos.push_back(&nos[i]);
    }
    nos[1].filhos={&nos[250],&nos[250],&nos[0]}; // duplicata e ciclo
    auto executarCaso=[&](int i,int p,bool limpar,bool rec,Caminho caminho,bool prefixo=false,bool reservar=false){
        Lista a{},b{};
        if(prefixo || reservar){
            for(int k:{2,1,255}){
                void* v=&nos[k];
                unico(&a,&v); unico(&b,&v);
            }
            if(!prefixo) a.n=b.n=0;
        }
        motor(&nos[0],&a,limpar,rec);
        const auto antes=totais[i][caminho].n;
        nativos=0;
        perfil=p;
        if(i==BP) blueprint(&nos[0],&b,limpar,rec);
        else medir(i,p,&nos[0],&b,limpar,rec);
        assert(antes+(g_reg?1:0)==totais[i][caminho].n);
        assert(a.n==b.n && !memcmp(a.dados,b.dados,a.n*sizeof(void*)));
        // Antes de 64 itens ha duas visitas por irmao, alem dos crescimentos.
        if(caminho==Rapido || caminho==Blueprint) assert(falharAlocacao?nativos>=398:nativos<144);
        else assert(nativos>=398);
        free(a.dados); free(b.dados);
    };
    definirThread(GetCurrentThreadId());
    Lista desconhecida{};
    nativa(&nos[0],&desconhecida,true,false); // retorno fora da tabela
    assert(desconhecida.n==199 && !usados);
    free(desconhecida.dados);
    for(int i=0;i<N;i++) executarCaso(i,1,true,false,i==BP?Blueprint:Motor);
    assert(!divergencia);
    // Sem identificacao da GameThread, preservar o motor.
    definirThread(0);
    executarCaso(0,3,true,true,Motor);
    assert(totais[0][Motor].recuos==1);
    definirThread(GetCurrentThreadId());
    for(bool limpar:{false,true}) for(bool rec:{false,true}){
        executarCaso(0,2,limpar,rec,Sombra,true);
        executarCaso(0,2,limpar,rec,Sombra);
        executarCaso(0,3,limpar,rec,Sombra);
        executarCaso(0,3,limpar,rec,Rapido);
        executarCaso(0,3,limpar,rec,Motor,true);
        executarCaso(0,3,limpar,rec,Sombra,false,true);
        executarCaso(0,3,limpar,rec,Rapido,false,true);
    }
    assert(!validadas[0].bloqueada && !totais[0][Sombra].erros);
    // Abaixo do limiar a segunda visita so ocorre no modo 2. Para uma
    // entrada preenchida, o 3 tambem deve evitar refazer o percurso.
    static int varreduras;
    percorrer=[](void* ator,Visita* visita){ ++varreduras; todas(ator,visita); };
    No pequeno;
    for(int i=1;i<=63;i++) pequeno.filhos.push_back(&nos[i]);
    Lista curta{};
    medir(3,3,&pequeno,&curta,true,false);
    assert(curta.n==63 && !varreduras);
    curta.n=0;
    medir(3,2,&pequeno,&curta,true,false);
    assert(curta.n==63 && varreduras==1);
    pequeno.filhos.push_back(&nos[64]);
    curta.n=0;
    medir(3,3,&pequeno,&curta,true,false);
    assert(curta.n==64 && varreduras==2);
    free(curta.dados);
    executarCaso(3,3,true,false,Motor,true);
    assert(varreduras==2);
    executarCaso(3,2,true,false,Sombra,true);
    assert(varreduras==3);
    percorrer=todas;
    // Sem registro o algoritmo continua validando e acelerando, mas a
    // cobertura nao consulta o relogio nem enfileira eventos.
    g_reg=false;
    const int filaAntes=usados;
    const auto tAntes=qpc();
    executarCaso(4,1,true,false,Motor);
    executarCaso(4,2,true,false,Sombra);
    executarCaso(4,3,true,false,Sombra);
    executarCaso(4,3,true,false,Rapido);
    assert(qpc()==tAntes+passo && usados==filaAntes);
    g_reg=true;
    // Outro CALL precisa de validacao propria. Falha de alocacao nao
    // autoriza o indice e, no caminho rapido, restaura a busca linear.
    falharAlocacao=true;
    executarCaso(1,3,true,true,Sombra);
    falharAlocacao=false;
    executarCaso(1,3,true,true,Sombra);
    falharAlocacao=true;
    executarCaso(1,3,true,true,Rapido);
    assert(totais[1][Rapido].recuos==1 && totais[1][Sombra].recuos==1);
    falharAlocacao=false;
    executarCaso(1,3,true,true,Sombra);
    for(int i=0;i<63;i++) executarCaso(1,3,true,true,Rapido);
    // A revalidacao detecta uma ordem divergente, preserva a saida nativa
    // e bloqueia o chamador para ambas as flags.
    percorrer=invertida;
    passo=1;
    int antes=usados;
    executarCaso(1,3,true,true,Sombra);
    executarCaso(2,2,false,false,Sombra,true);
    assert(totais[1][Sombra].erros==1 && totais[2][Sombra].erros==1);
    percorrer=todas;
    executarCaso(1,3,true,true,Motor);
    executarCaso(1,3,false,false,Motor);
    executarCaso(0,3,true,true,Rapido);
    assert(usados==antes+2 && !divergencia); // eventos curtos so se divergirem
    passo=250;
    testarCSV();
    perfil=0;
    puts("OK: 35 CALLs, modos 1/2/3, sombra, isolamento por flags e entrada, alocacao, revalidacao, CSV");
}
