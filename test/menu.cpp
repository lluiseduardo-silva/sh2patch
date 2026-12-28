// Testa o menu fora do jogo, em uma janela D3D12 "UnrealWindow". Sem argumento, roda atras das outras janelas, sem foco.
// "frente" e "fs" (tela cheia) tomam o foco e gravam menu.bmp: so com ninguem usando o PC.
// Confere que as teclas do menu nao chegam ao jogo com ele aberto, que voltam depois, e que a janela mantem o foco.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <cstdio>
#include <cstring>
static int g_k[256]; static bool g_foco=true;
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM w,LPARAM l){ if(m==WM_KEYDOWN) g_k[w&255]++; if(m==WM_ACTIVATE&&!LOWORD(w)) g_foco=false; return DefWindowProcW(h,m,w,l); }
static HWND g_w; static int g_erros=0;
// As teclas vao so para a fila desta janela: o teste pode rodar com o PC em uso, sem digitar em outros programas.
static bool g_frente=false;
static void tecla(WORD k){ LPARAM sc=(LPARAM)MapVirtualKeyW(k,0)<<16|1; PostMessageW(g_w,WM_KEYDOWN,k,sc); Sleep(20); PostMessageW(g_w,WM_KEYUP,k,sc|0xC0000000); Sleep(60); }
static void ver(const char* n,bool c){ printf("%s %s\n",c?"ok    ":"FALHOU",n); if(!c) g_erros++; }
static void foto(const char* p){ RECT r; GetClientRect(g_w,&r); POINT o={0,0}; ClientToScreen(g_w,&o); HDC s=GetDC(0),m=CreateCompatibleDC(s); int W=r.right,H=r.bottom; BITMAPINFO b={}; b.bmiHeader={sizeof(BITMAPINFOHEADER),W,-H,1,32,BI_RGB}; void* px; HBITMAP bm=CreateDIBSection(s,&b,0,&px,0,0); SelectObject(m,bm); BitBlt(m,0,0,W,H,s,o.x,o.y,SRCCOPY|CAPTUREBLT);
  BITMAPFILEHEADER f={0x4D42,(DWORD)(54+W*H*4),0,0,54}; FILE* a=fopen(p,"wb"); fwrite(&f,14,1,a); fwrite(&b.bmiHeader,40,1,a); fwrite(px,4,(size_t)W*H,a); fclose(a); DeleteDC(m); DeleteObject(bm); ReleaseDC(0,s); }
static HWND menu(){ return FindWindowW(L"SH2PatchMenu",nullptr); }
static bool vis(){ HWND h=menu(); return h&&IsWindowVisible(h); }
static volatile bool g_sai=false;
static DWORD WINAPI roteiro(void*){ Sleep(2500); ver("menu fechado ao abrir",menu()&&!vis());
  tecla(VK_DOWN); ver("sem menu, a seta chega ao jogo",g_k[VK_DOWN]==1); tecla(VK_F8); Sleep(100); ver("F8 abre",vis()||!g_frente); int d=g_k[VK_DOWN],e=g_k[VK_ESCAPE];
  for(int i=0;i<14;i++) tecla(VK_DOWN); tecla(VK_LEFT); Sleep(300); if(g_frente) foto("menu.bmp"); ver("setas nao chegam ao jogo",g_k[VK_DOWN]==d&&!g_k[VK_LEFT]);
  tecla(VK_DOWN); tecla(VK_DOWN); tecla(VK_RETURN); Sleep(200); ver("salvou",GetPrivateProfileIntW(L"Ajustes",L"memoria",9,L".\\sh2patch\\menu.ini")==0);
  tecla(VK_DOWN); tecla(VK_RETURN); tecla(VK_UP); tecla(VK_RETURN); Sleep(200); ver("padrao limpa o arquivo",GetPrivateProfileIntW(L"Ajustes",L"memoria",9,L".\\sh2patch\\menu.ini")==9);
  tecla(VK_ESCAPE); Sleep(300); ver("Esc fecha",!vis()); ver("Esc nao chega ao jogo",g_k[VK_ESCAPE]==e); tecla(VK_DOWN); ver("depois, a seta volta ao jogo",g_k[VK_DOWN]==d+1); tecla(VK_F8); Sleep(100); { int a=g_k[VK_DOWN]; tecla(VK_DOWN); ver("F8 reabre",g_k[VK_DOWN]==a); } tecla(VK_F8); Sleep(100); { int a=g_k[VK_DOWN]; tecla(VK_DOWN); ver("F8 fecha",!vis()&&g_k[VK_DOWN]==a+1); } ver("F8 nunca chega ao jogo",!g_k[VK_F8]); if(g_frente) ver("o jogo nunca perdeu o foco (falha se alguem clicar fora)",g_foco);
  g_sai=true; return 0; }
int main(int c,char** v){ const bool fs=c>1&&!strcmp(v[1],"fs"); g_frente=c>1; SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); DWORD z; char vb[4096]; GetFileVersionInfoA("kernel32.dll",0,sizeof vb,vb); (void)z;
  WNDCLASSW k={}; k.lpfnWndProc=wp; k.hInstance=GetModuleHandle(0); k.lpszClassName=L"UnrealWindow"; RegisterClassW(&k); int W=fs?GetSystemMetrics(0):1280,H=fs?GetSystemMetrics(1):720;
  ID3D12Device5*d; if(FAILED(D3D12CreateDevice(0,D3D_FEATURE_LEVEL_12_1,IID_PPV_ARGS(&d)))) return 2; ID3D12CommandQueue*q; D3D12_COMMAND_QUEUE_DESC qd={}; d->CreateCommandQueue(&qd,IID_PPV_ARGS(&q));
  HWND w=g_w=CreateWindowW(L"UnrealWindow",L"teste do menu SH2Patch",WS_POPUP,fs?0:60,fs?0:60,W,H,0,0,k.hInstance,0); if(g_frente){ ShowWindow(w,SW_SHOW); SetForegroundWindow(w); } else SetWindowPos(w,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
  IDXGIFactory4*f; CreateDXGIFactory1(IID_PPV_ARGS(&f)); DXGI_SWAP_CHAIN_DESC1 s={}; s.Width=W;s.Height=H;s.Format=DXGI_FORMAT_R8G8B8A8_UNORM;s.SampleDesc.Count=1;s.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;s.BufferCount=3;s.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;s.Flags=DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
  IDXGISwapChain1*sc; if(FAILED(f->CreateSwapChainForHwnd(q,w,&s,0,0,&sc))) return 3; IDXGISwapChain3*s3; sc->QueryInterface(IID_PPV_ARGS(&s3)); if(fs){ HRESULT r=sc->SetFullscreenState(TRUE,0); sc->ResizeBuffers(3,W,H,s.Format,s.Flags); printf("tela cheia: 0x%lx\n",r); g_foco=true; }
  ID3D12DescriptorHeap*dh; D3D12_DESCRIPTOR_HEAP_DESC hd={D3D12_DESCRIPTOR_HEAP_TYPE_RTV,1}; d->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&dh)); auto rtv=dh->GetCPUDescriptorHandleForHeapStart();
  ID3D12CommandAllocator*al; ID3D12GraphicsCommandList*cl; d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&al)); d->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,al,0,IID_PPV_ARGS(&cl)); cl->Close(); ID3D12Fence*fe; d->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fe));
  CreateThread(0,0,roteiro,0,0,0); UINT64 i=0; while(!g_sai&&i<6000){ MSG m; while(PeekMessageW(&m,0,0,0,PM_REMOVE)) DispatchMessageW(&m); i++; ID3D12Resource*b; s3->GetBuffer(s3->GetCurrentBackBufferIndex(),IID_PPV_ARGS(&b)); d->CreateRenderTargetView(b,0,rtv); al->Reset(); cl->Reset(al,0);
    D3D12_RESOURCE_BARRIER t={}; t.Transition={b,0,D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_RENDER_TARGET}; cl->ResourceBarrier(1,&t); float cor[4]={0.25f,0.3f,0.32f,1}; cl->ClearRenderTargetView(rtv,cor,0,0); t.Transition={b,0,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PRESENT}; cl->ResourceBarrier(1,&t); cl->Close();
    ID3D12CommandList*x=cl; q->ExecuteCommandLists(1,&x); sc->Present(1,0); s3->GetCurrentBackBufferIndex(); q->Signal(fe,i); while(fe->GetCompletedValue()<i) Sleep(0); b->Release(); }
  if(fs) sc->SetFullscreenState(FALSE,0); DestroyWindow(w); Sleep(600); printf(g_erros?"HA FALHAS\n":"TUDO OK\n"); return g_erros; }
