/* Indices das vtables, obtidos do SDK em vez de numeros fixos. */
#define COBJMACROS
#define CINTERFACE
#include <windows.h>
#include <stddef.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#define I(T,m) (offsetof(T##Vtbl,m)/sizeof(void*))
const size_t vt_Index=I(IDXGISwapChain3,GetCurrentBackBufferIndex);
const size_t vt_GfxPSO=I(ID3D12Device,CreateGraphicsPipelineState), vt_CsPSO=I(ID3D12Device,CreateComputePipelineState);
const size_t vt_Committed=I(ID3D12Device,CreateCommittedResource), vt_Heap=I(ID3D12Device,CreateHeap), vt_Placed=I(ID3D12Device,CreatePlacedResource);
const size_t vt_StreamPSO=I(ID3D12Device2,CreatePipelineState), vt_StateObj=I(ID3D12Device5,CreateStateObject), vt_AddState=I(ID3D12Device7,AddToStateObject);
const size_t vt_BuildAS=I(ID3D12GraphicsCommandList4,BuildRaytracingAccelerationStructure);
const size_t vt_Exec=I(ID3D12CommandQueue,ExecuteCommandLists);
const size_t vt_MakeRes=I(ID3D12Device,MakeResident), vt_Evict=I(ID3D12Device,Evict), vt_EnqRes=I(ID3D12Device3,EnqueueMakeResident);
