// Aplicativo D3D12 minimo que imita o jogo (janela "UnrealWindow", proxy de version.dll) para testar os hooks.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#pragma comment(lib,"version.lib")
#pragma comment(lib,"d3dcompiler.lib")
static LRESULT CALLBACK wp(HWND h,UINT m,WPARAM w,LPARAM l){return DefWindowProcW(h,m,w,l);}
int main(){
  DWORD z; DWORD vs=GetFileVersionInfoSizeW(L"C:\\Windows\\System32\\kernel32.dll",&z); printf("version proxy: %lu\n",vs);
  SetThreadDescription(GetCurrentThread(),L"GameThread"); for(auto n:{L"RenderThread 1",L"RHIThread",L"FAsyncLoadingThread"}) SetThreadDescription(CreateThread(0,0,[](void*)->DWORD{ volatile double x=1; for(;;){ for(int i=0;i<200000;i++) x=x*1.0000001; Sleep(4);} },0,0,0),n);
  WNDCLASSW c={}; c.lpfnWndProc=wp; c.hInstance=GetModuleHandle(0); c.lpszClassName=L"UnrealWindow"; RegisterClassW(&c);
  ID3D12Device5*d; if(FAILED(D3D12CreateDevice(0,D3D_FEATURE_LEVEL_12_1,IID_PPV_ARGS(&d)))) return 2;
  ID3D12CommandQueue*q; D3D12_COMMAND_QUEUE_DESC qd={}; d->CreateCommandQueue(&qd,IID_PPV_ARGS(&q));
  HWND w=CreateWindowW(L"UnrealWindow",L"sh2patch test",WS_POPUP|WS_VISIBLE,20,20,160,90,0,0,c.hInstance,0);
  IDXGIFactory4*f; CreateDXGIFactory1(IID_PPV_ARGS(&f)); DXGI_SWAP_CHAIN_DESC1 s={}; s.Width=160;s.Height=90;s.Format=DXGI_FORMAT_R8G8B8A8_UNORM;s.SampleDesc.Count=1;s.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;s.BufferCount=2;s.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
  IDXGISwapChain1*sc; if(FAILED(f->CreateSwapChainForHwnd(q,w,&s,0,0,&sc))) return 3;
  IDXGISwapChain3*s3; sc->QueryInterface(IID_PPV_ARGS(&s3)); ID3D12CommandAllocator*al; ID3D12GraphicsCommandList4*cl; d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&al)); d->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,al,0,IID_PPV_ARGS(&cl)); cl->Close();
  D3D12_ROOT_SIGNATURE_DESC rd={}; ID3DBlob*rb; D3D12SerializeRootSignature(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&rb,0); ID3D12RootSignature*rs; d->CreateRootSignature(0,rb->GetBufferPointer(),rb->GetBufferSize(),IID_PPV_ARGS(&rs));
  ID3D12Fence*fe; d->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fe)); ULONGLONG t0=GetTickCount64(); int i=0;
  D3D12_HEAP_PROPERTIES hp={D3D12_HEAP_TYPE_DEFAULT}; D3D12_RESOURCE_DESC r={}; r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=1<<20;r.Height=1;r.DepthOrArraySize=1;r.MipLevels=1;r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;r.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  ID3D12Resource*b[3]; for(int k=0;k<3;k++) d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,k==1?D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE:D3D12_RESOURCE_STATE_COMMON,0,IID_PPV_ARGS(&b[k]));
  int bad=0,ups=0; D3D12_HEAP_PROPERTIES hu={D3D12_HEAP_TYPE_UPLOAD},hr0={D3D12_HEAP_TYPE_READBACK}; D3D12_RESOURCE_DESC ru=r; ru.Flags=D3D12_RESOURCE_FLAG_NONE; ru.Width=8<<20; D3D12_RESOURCE_DESC rr=ru; rr.Width=4096; ID3D12Resource*rb2; d->CreateCommittedResource(&hr0,D3D12_HEAP_FLAG_NONE,&rr,D3D12_RESOURCE_STATE_COPY_DEST,0,IID_PPV_ARGS(&rb2)); ID3D12Resource*live[3]={}; int pso=0,blas=0,alloc=0,slow=0;
  while(GetTickCount64()-t0<6000){ MSG m; while(PeekMessageW(&m,0,0,0,PM_REMOVE)) DispatchMessageW(&m); i++;
    al->Reset(); cl->Reset(al,0);
    // Ciclo de upload + heap como o da engine: grava padrao, copia pela GPU, confere, solta apos o fence.
    ID3D12Resource*u=0; ID3D12Heap*hh=0; ID3D12Resource*pl=0; { d->CreateCommittedResource(&hu,D3D12_HEAP_FLAG_NONE,&ru,D3D12_RESOURCE_STATE_GENERIC_READ,0,IID_PPV_ARGS(&u)); for(auto l:live) if(l==u) bad+=1000;
      unsigned*m2; u->Map(0,0,(void**)&m2); for(int k=0;k<1024;k++) m2[k]=i*7919u+k; ups++;
      D3D12_HEAP_DESC hd={}; hd.SizeInBytes=64<<20; hd.Properties=hp; hd.Flags=D3D12_HEAP_FLAG_ALLOW_ONLY_BUFFERS|D3D12_HEAP_FLAG_CREATE_NOT_ZEROED; d->CreateHeap(&hd,IID_PPV_ARGS(&hh)); d->CreatePlacedResource(hh,0,&ru,D3D12_RESOURCE_STATE_COPY_DEST,0,IID_PPV_ARGS(&pl));
      cl->CopyBufferRegion(pl,0,u,0,4096); D3D12_RESOURCE_BARRIER br={}; br.Transition={pl,0,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_COPY_SOURCE}; cl->ResourceBarrier(1,&br); cl->CopyBufferRegion(rb2,0,pl,0,4096); }
    if(i%100==50){ char src[200]; sprintf(src,"RWByteAddressBuffer b;[numthreads(1,1,1)]void main(){float x=%d;[loop]for(int i=0;i<9;i++)x=sin(x);if(x>5)GroupMemoryBarrier();}",i); ID3DBlob*o=0; D3DCompile(src,strlen(src),0,0,0,"main","cs_5_1",0,0,&o,0); if(o){ D3D12_COMPUTE_PIPELINE_STATE_DESC cd={}; cd.pRootSignature=rs; cd.CS={o->GetBufferPointer(),o->GetBufferSize()}; ID3D12PipelineState*ps=0; if(SUCCEEDED(d->CreateComputePipelineState(&cd,IID_PPV_ARGS(&ps)))) pso++; }}
    if(i%100==60){ ID3D12Resource*x; if(SUCCEEDED(d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_COMMON,0,IID_PPV_ARGS(&x)))){alloc++;x->Release();} }
    if(i%100==70){ D3D12_RAYTRACING_GEOMETRY_DESC g={}; g.Type=D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES; g.Triangles.VertexFormat=DXGI_FORMAT_R32G32B32_FLOAT; g.Triangles.VertexCount=300; g.Triangles.VertexBuffer={b[0]->GetGPUVirtualAddress(),12};
      D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC bd={}; bd.Inputs.Type=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL; bd.Inputs.NumDescs=1; bd.Inputs.pGeometryDescs=&g; bd.DestAccelerationStructureData=b[1]->GetGPUVirtualAddress(); bd.ScratchAccelerationStructureData=b[2]->GetGPUVirtualAddress(); cl->BuildRaytracingAccelerationStructure(&bd,0,0); blas++; }
    if(i%100==80){ slow++; ULONGLONG a=GetTickCount64(); while(GetTickCount64()-a<60); }
    cl->Close(); ID3D12CommandList*x=cl; q->ExecuteCommandLists(1,&x); sc->Present(0,0); s3->GetCurrentBackBufferIndex(); s3->GetCurrentBackBufferIndex(); q->Signal(fe,i); while(fe->GetCompletedValue()<(UINT64)i) SwitchToThread(); { unsigned*q2; D3D12_RANGE rg={0,4096}; rb2->Map(0,&rg,(void**)&q2); for(int k=0;k<1024;k++) if(q2[k]!=i*7919u+k){bad++;break;} rb2->Unmap(0,0); } pl->Release(); if(i%3==0){ ID3D12Pageable*pg=hh; d->Evict(1,&pg); } hh->Release(); if(live[i%3]) live[i%3]->Release(); live[i%3]=u; Sleep(1); }
  if(getenv("SH2_REMOVE")){ d->RemoveDevice(); Sleep(1500); }
  // Encerramento como no jogo: janela destruida e modulos descarregados enquanto a coleta ainda pode estar lendo pilhas.
  { HANDLE h=CreateThread(0,0,[](void*)->DWORD{ return 0; },0,0,0); CloseHandle(h);
    auto churn=[](DWORD msd){ ULONGLONG a=GetTickCount64(); int n=0; while(GetTickCount64()-a<msd){ HMODULE m=LoadLibraryW(L"dbghelp.dll"); auto f=(DWORD(WINAPI*)())GetProcAddress(m,"SymGetOptions"); for(int j=0;j<2000;j++) f(); FreeLibrary(m); n++; } return n; };
    int a=churn(4000); s3->GetCurrentBackBufferIndex(); DestroyWindow(w); int b=churn(1500); printf("modulos descarregados: %d com janela, %d depois\n",a,b); }
  printf("frames=%d pso=%d alloc=%d blas=%d slow=%d removed=0x%lx uploads=%d erros=%d\n",i,pso,alloc,blas,slow,d->GetDeviceRemovedReason(),ups,bad); return 0; }
