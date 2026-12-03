/* Animal Well: does the upstream vkd3d run its D3D12 use on this GPU?
   1) D3D12CreateDevice  2) the game's root signature (taken from a shader's RTS0)  3) a shader-visible
   CBV/SRV/UAV heap and a sampler heap  4) one graphics PSO per pixel shader of the game (+ its only VS).
   usage: awvkd3d "Animal Well.exe"   (reads the exe, writes nothing) */
#define COBJMACROS
#define INITGUID
#include <vkd3d_utils.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const unsigned char *p; size_t n; int prog; } Blob;

static unsigned rd32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }

static const unsigned char *chunk(const Blob *b, const char *tag)
{
    unsigned n = rd32(b->p + 28);
    for (unsigned i = 0; i < n; i++) {
        const unsigned char *c = b->p + rd32(b->p + 32 + 4 * i);
        if (!memcmp(c, tag, 4)) return c + 8;
    }
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s exe\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *d = malloc(sz);
    if (fread(d, 1, sz, f) != (size_t)sz) return 2;
    fclose(f);

    Blob sh[64]; int nsh = 0, vs = -1;
    for (long i = 0; i + 32 < sz && nsh < 64; i++) {
        if (memcmp(d + i, "DXBC", 4)) continue;
        unsigned total = rd32(d + i + 24), nc = rd32(d + i + 28);
        if (total < 32 || total > 4000000 || nc == 0 || nc > 32 || i + total > sz) continue;
        Blob b = { d + i, total, -1 };
        const unsigned char *shex = chunk(&b, "SHEX");
        if (!shex) continue;
        b.prog = rd32(shex) >> 16;
        if (b.prog == 1) vs = nsh;
        sh[nsh++] = b; i += total - 1;
    }
    printf("[aw] %d shaders, VS = #%d\n", nsh, vs);
    if (vs < 0) return 2;

    ID3D12Device *dev = NULL;
    HRESULT hr = D3D12CreateDevice(NULL, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&dev);
    printf("[aw] 1 D3D12CreateDevice: hr=%#x %s\n", (unsigned)hr, SUCCEEDED(hr) ? "OK" : "FALHOU");
    if (FAILED(hr)) return 1;

    ID3D12RootSignature *rs = NULL;
    hr = ID3D12Device_CreateRootSignature(dev, 0, sh[vs].p, sh[vs].n, &IID_ID3D12RootSignature, (void **)&rs);
    printf("[aw] 2 CreateRootSignature (RTS0 do jogo): hr=%#x %s\n", (unsigned)hr, SUCCEEDED(hr) ? "OK" : "FALHOU");
    if (FAILED(hr)) return 1;

    D3D12_DESCRIPTOR_HEAP_DESC hd = { D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 4096, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 };
    ID3D12DescriptorHeap *heap = NULL, *sheap = NULL;
    hr = ID3D12Device_CreateDescriptorHeap(dev, &hd, &IID_ID3D12DescriptorHeap, (void **)&heap);
    printf("[aw] 3a heap CBV/SRV/UAV visivel (4096): hr=%#x %s\n", (unsigned)hr, SUCCEEDED(hr) ? "OK" : "FALHOU");
    hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER; hd.NumDescriptors = 64;
    hr = ID3D12Device_CreateDescriptorHeap(dev, &hd, &IID_ID3D12DescriptorHeap, (void **)&sheap);
    printf("[aw] 3b heap de samplers visivel (64): hr=%#x %s\n", (unsigned)hr, SUCCEEDED(hr) ? "OK" : "FALHOU");

    D3D12_INPUT_ELEMENT_DESC il[2] = {
        { "POSITION_UV", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    };
    int ok = 0, bad = 0;
    for (int i = 0; i < nsh; i++) {
        if (i == vs) continue;
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p;
        memset(&p, 0, sizeof p);
        p.pRootSignature = rs;
        p.VS.pShaderBytecode = sh[vs].p; p.VS.BytecodeLength = sh[vs].n;
        p.PS.pShaderBytecode = sh[i].p;  p.PS.BytecodeLength = sh[i].n;
        p.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        p.SampleMask = 0xffffffff;
        p.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        p.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        p.RasterizerState.DepthClipEnable = TRUE;
        p.InputLayout.pInputElementDescs = il; p.InputLayout.NumElements = 2;
        p.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        p.NumRenderTargets = 1;
        p.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
        p.SampleDesc.Count = 1;
        ID3D12PipelineState *pso = NULL;
        hr = ID3D12Device_CreateGraphicsPipelineState(dev, &p, &IID_ID3D12PipelineState, (void **)&pso);
        if (SUCCEEDED(hr)) { ok++; ID3D12PipelineState_Release(pso); }
        else { bad++; printf("[aw]   PS #%d (%zu bytes): hr=%#x\n", i, sh[i].n, (unsigned)hr); }
    }
    printf("[aw] 4 PSOs: %d OK, %d falharam (de %d)\n", ok, bad, nsh - 1);
    printf("[aw] fim\n");
    return bad ? 1 : 0;
}
