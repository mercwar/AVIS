#define UNICODE
#define _UNICODE
#include <windows.h>
#include <initguid.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <stdlib.h>
#include <string.h>


typedef struct {
    HWND hwnd;
    ID3D11Device* dev;
    ID3D11DeviceContext* ctx;
    IDXGISwapChain* swap;
    ID3D11RenderTargetView* rtv;
    ID3D11VertexShader* vs;
    ID3D11PixelShader* ps;
    ID3D11Buffer* cbuf;
    float width;
    float height;
    DWORD startTick;
} ShaderContext;

typedef struct {
    float iTime;
    float iResX;
    float iResY;
    float pad;
} ShaderParams;

static const char* g_quadVS =
    "float4 main(uint id : SV_VertexID) : SV_Position {"
    "  float2 uv = float2((id << 1) & 2, id & 2);"
    "  return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);"
    "}";

INT_PTR WINAPI Shader_Init(HWND hwnd, int width, int height) {
    if (!hwnd) return 0;
    ShaderContext* sc = (ShaderContext*)calloc(1, sizeof(ShaderContext));
    if (!sc) return 0;
    sc->hwnd = hwnd;
    sc->width = (float)width;
    sc->height = (float)height;
    sc->startTick = GetTickCount();

    DXGI_SWAP_CHAIN_DESC sd;
    memset(&sd, 0, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = (UINT)width;
    sd.BufferDesc.Height = (UINT)height;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;

    D3D_FEATURE_LEVEL fl;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0,
        NULL, 0, D3D11_SDK_VERSION,
        &sd, &sc->swap, &sc->dev, &fl, &sc->ctx);

    if (FAILED(hr)) {
        free(sc);
        return 0;
    }

    ID3D11Texture2D* backBuf = NULL;
    sc->swap->lpVtbl->GetBuffer(sc->swap, 0, &IID_ID3D11Texture2D, (void**)&backBuf);
    if (backBuf) {
        sc->dev->lpVtbl->CreateRenderTargetView(sc->dev, (ID3D11Resource*)backBuf, NULL, &sc->rtv);
        backBuf->lpVtbl->Release(backBuf);
    }

    ID3DBlob* vsBlob = NULL;
    if (SUCCEEDED(D3DCompile(g_quadVS, strlen(g_quadVS), NULL, NULL, NULL, "main", "vs_4_0", 0, 0, &vsBlob, NULL))) {
        sc->dev->lpVtbl->CreateVertexShader(sc->dev,
            vsBlob->lpVtbl->GetBufferPointer(vsBlob),
            vsBlob->lpVtbl->GetBufferSize(vsBlob), NULL, &sc->vs);
        vsBlob->lpVtbl->Release(vsBlob);
    }

    D3D11_BUFFER_DESC bd;
    memset(&bd, 0, sizeof(bd));
    bd.ByteWidth = sizeof(ShaderParams);
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    sc->dev->lpVtbl->CreateBuffer(sc->dev, &bd, NULL, &sc->cbuf);

    return (INT_PTR)sc;
}

int WINAPI Shader_CompileHLSL(INT_PTR handle, const wchar_t* wSource) {
    ShaderContext* sc = (ShaderContext*)handle;
    if (!sc || !wSource) return 0;

    int len = WideCharToMultiByte(CP_UTF8, 0, wSource, -1, NULL, 0, NULL, NULL);
    if (len <= 0) return 0;
    char* src = (char*)malloc((size_t)len);
    if (!src) return 0;
    WideCharToMultiByte(CP_UTF8, 0, wSource, -1, src, len, NULL, NULL);

    ID3DBlob* psBlob = NULL;
    ID3DBlob* errBlob = NULL;
    HRESULT hr = D3DCompile(src, (size_t)(len - 1), NULL, NULL, NULL, "main", "ps_4_0", 0, 0, &psBlob, &errBlob);
    free(src);

    if (FAILED(hr)) {
        if (errBlob) {
            MessageBoxA(sc->hwnd, (const char*)errBlob->lpVtbl->GetBufferPointer(errBlob), "HLSL Compile Error", MB_OK | MB_ICONERROR);
            errBlob->lpVtbl->Release(errBlob);
        }
        return 0;
    }

    if (sc->ps) sc->ps->lpVtbl->Release(sc->ps);
    sc->dev->lpVtbl->CreatePixelShader(sc->dev,
        psBlob->lpVtbl->GetBufferPointer(psBlob),
        psBlob->lpVtbl->GetBufferSize(psBlob), NULL, &sc->ps);
    psBlob->lpVtbl->Release(psBlob);
    return 1;
}

void WINAPI Shader_Render(INT_PTR handle, DWORD tickCount) {
    ShaderContext* sc = (ShaderContext*)handle;
    if (!sc || !sc->rtv || !sc->vs || !sc->ps) return;

    ShaderParams params;
    memset(&params, 0, sizeof(params));
    params.iTime = (float)(tickCount - sc->startTick) * 0.001f;
    params.iResX = sc->width;
    params.iResY = sc->height;
    sc->ctx->lpVtbl->UpdateSubresource(sc->ctx, (ID3D11Resource*)sc->cbuf, 0, NULL, &params, 0, 0);

    D3D11_VIEWPORT vp = { 0.0f, 0.0f, sc->width, sc->height, 0.0f, 1.0f };
    sc->ctx->lpVtbl->RSSetViewports(sc->ctx, 1, &vp);
    sc->ctx->lpVtbl->OMSetRenderTargets(sc->ctx, 1, &sc->rtv, NULL);
    sc->ctx->lpVtbl->IASetPrimitiveTopology(sc->ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    sc->ctx->lpVtbl->IASetInputLayout(sc->ctx, NULL);
    sc->ctx->lpVtbl->VSSetShader(sc->ctx, sc->vs, NULL, 0);
    sc->ctx->lpVtbl->PSSetShader(sc->ctx, sc->ps, NULL, 0);
    sc->ctx->lpVtbl->PSSetConstantBuffers(sc->ctx, 0, 1, &sc->cbuf);
    sc->ctx->lpVtbl->Draw(sc->ctx, 3, 0);
    sc->swap->lpVtbl->Present(sc->swap, 1, 0);
}
