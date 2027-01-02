// Checks the DLLs in s4/ the way Settlers IV and its HD patch use them. tests/s4.sh runs this in
// CrossOver as S4_Main.exe. Usage: S4_Main.exe <layer|nx|surface> <result file> [plugin]
#include <windows.h>
#include <ddraw.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <d2d1.h>
#include <stdio.h>
#include <string.h>
#include <vector>

static FILE *out;
static int failures;
#define SAY(...) do { fprintf(out, __VA_ARGS__); fputc('\n', out); fflush(out); } while (0)
static void expect(bool good, const char *what) { SAY("%s %s", good ? "ok" : "FAIL", what); if (!good) failures++; }
// Stop at the first failed call: nothing after it can work.
static void must(HRESULT hr, const char *what)
{
    if (SUCCEEDED(hr)) return;
    SAY("FAIL %s: error %08lx", what, hr);
    ExitProcess(1);
}

static ID3D11Device *device;
static ID3D11DeviceContext *context;
static ID3D11VertexShader *vs;
static ID3D11PixelShader *ps;
static ID3D11SamplerState *sampler;
static ID3D11BlendState *blend;

static void start_d3d(void)
{
    static const char shader[] =
        "struct V { float4 p : SV_Position; float2 t : T; };"
        "V vs(uint i : SV_VertexID) { V o; o.t = float2(i == 1 ? 2 : 0, i == 2 ? 2 : 0);"
        "  o.p = float4(o.t.x * 2 - 1, 1 - o.t.y * 2, 0, 1); return o; }"
        "Texture2D tex; SamplerState smp; float4 ps(V i) : SV_Target { return tex.Sample(smp, i.t); }";
    D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    ID3DBlob *v, *p;
    must(D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT, &level, 1,
            D3D11_SDK_VERSION, &device, NULL, &context), "D3D11CreateDevice");
    must(D3DCompile(shader, strlen(shader), NULL, NULL, NULL, "vs", "vs_4_0", 0, 0, &v, NULL), "vertex shader");
    must(D3DCompile(shader, strlen(shader), NULL, NULL, NULL, "ps", "ps_4_0", 0, 0, &p, NULL), "pixel shader");
    must(device->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), NULL, &vs), "CreateVertexShader");
    must(device->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), NULL, &ps), "CreatePixelShader");

    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    must(device->CreateSamplerState(&sd, &sampler), "CreateSamplerState");

    D3D11_BLEND_DESC bd = {};
    bd.RenderTarget[0] = {TRUE, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD,
            D3D11_BLEND_ONE, D3D11_BLEND_ZERO, D3D11_BLEND_OP_ADD, 15};
    must(device->CreateBlendState(&bd, &blend), "CreateBlendState");
}

static ID3D11Texture2D *texture(UINT w, UINT h, DXGI_FORMAT format, UINT bind, D3D11_USAGE usage, UINT cpu)
{
    D3D11_TEXTURE2D_DESC desc = {w, h, 1, 1, format, {1, 0}, usage, bind, cpu, 0};
    ID3D11Texture2D *t;
    must(device->CreateTexture2D(&desc, NULL, &t), "CreateTexture2D");
    return t;
}

static ID3D11ShaderResourceView *view(ID3D11Texture2D *t)
{
    ID3D11ShaderResourceView *v;
    must(device->CreateShaderResourceView(t, NULL, &v), "CreateShaderResourceView");
    return v;
}

static ID3D11RenderTargetView *target(ID3D11Texture2D *t)
{
    ID3D11RenderTargetView *v;
    must(device->CreateRenderTargetView(t, NULL, &v), "CreateRenderTargetView");
    return v;
}

// Draws a texture over the whole target.
static void draw(ID3D11ShaderResourceView *from, ID3D11RenderTargetView *to, UINT w, UINT h, ID3D11BlendState *with)
{
    ID3D11ShaderResourceView *none = NULL;
    D3D11_VIEWPORT vp = {0, 0, (float)w, (float)h, 0, 1};
    context->PSSetShaderResources(0, 1, &none);
    context->OMSetRenderTargets(1, &to, NULL);
    context->OMSetBlendState(with, NULL, ~0u);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(vs, NULL, 0);
    context->PSSetShader(ps, NULL, 0);
    context->PSSetSamplers(0, 1, &sampler);
    context->PSSetShaderResources(0, 1, &from);
    context->RSSetViewports(1, &vp);
    context->Draw(3, 0);
    context->PSSetShaderResources(0, 1, &none);
}

// The HD patch draws text and highlights with Direct2D into a texture and lays that over the picture.
static void test_layer(void)
{
    const UINT W = 640, H = 480;
    const D2D1_COLOR_F clear = {0, 0, 0, 0}, red = {1, 0, 0, 1};
    const D2D1_RECT_F square = {10, 10, 50, 50};
    start_d3d();
    ID3D11Texture2D *picture = texture(W, H, DXGI_FORMAT_B8G8R8A8_UNORM, D3D11_BIND_RENDER_TARGET, D3D11_USAGE_DEFAULT, 0);
    ID3D11Texture2D *layer = texture(W, H, DXGI_FORMAT_B8G8R8A8_UNORM,
            D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_DEFAULT, 0);
    ID3D11Texture2D *copy = texture(W, H, DXGI_FORMAT_B8G8R8A8_UNORM, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ);

    IDXGISurface *surface = NULL;
    must(layer->QueryInterface(__uuidof(IDXGISurface), (void **)&surface), "a texture as IDXGISurface");
    ID2D1Factory *factory;
    must(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), NULL, (void **)&factory), "Direct2D");
    D2D1_RENDER_TARGET_PROPERTIES props = {D2D1_RENDER_TARGET_TYPE_DEFAULT,
            {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED}, 96, 96,
            D2D1_RENDER_TARGET_USAGE_NONE, D2D1_FEATURE_LEVEL_DEFAULT};
    ID2D1RenderTarget *d2d;
    must(factory->CreateDxgiSurfaceRenderTarget(surface, &props, &d2d), "Direct2D on a texture");
    ID2D1SolidColorBrush *brush;
    must(d2d->CreateSolidColorBrush(&red, NULL, &brush), "CreateSolidColorBrush");

    // This one is never cleared, like the layer that made the picture of Settlers IV black.
    D2D1_SIZE_F size = {(float)W, (float)H};
    ID2D1BitmapRenderTarget *untouched;
    ID2D1Bitmap *bitmap;
    must(d2d->CreateCompatibleRenderTarget(&size, NULL, NULL, D2D1_COMPATIBLE_RENDER_TARGET_OPTIONS_NONE, &untouched),
            "CreateCompatibleRenderTarget");
    must(untouched->GetBitmap(&bitmap), "GetBitmap");

    ID3D11RenderTargetView *rtv = target(picture);
    ID3D11ShaderResourceView *srv = view(layer);
    for (int i = 0; i < 3; i++)
    {
        const float green[4] = {0, 1, 0, 1};
        context->ClearRenderTargetView(rtv, green);
        d2d->BeginDraw();
        d2d->Clear(&clear);
        d2d->DrawBitmap(bitmap, NULL, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, NULL);
        d2d->FillRectangle(&square, brush);
        must(d2d->EndDraw(), "EndDraw");
        draw(srv, rtv, W, H, blend);
        context->CopyResource(copy, picture);
        D3D11_MAPPED_SUBRESOURCE m;
        must(context->Map(copy, 0, D3D11_MAP_READ, 0, &m), "Map");
        auto pixel = [&](int x, int y) { return ((DWORD *)((char *)m.pData + y * m.RowPitch))[x] & 0xffffff; };
        DWORD in = pixel(30, 30), outside = pixel(300, 300);
        context->Unmap(copy, 0);
        SAY("frame %d: layer %06lx, picture behind it %06lx", i, in, outside);
        expect(in == 0xff0000, "what is drawn on the layer is visible");
        expect(outside == 0x00ff00, "the picture behind an empty layer is visible");
    }
    D3D11_BLEND_DESC bd;
    blend->GetDesc(&bd);
    expect(bd.RenderTarget[0].DestBlend == D3D11_BLEND_INV_SRC_ALPHA && bd.RenderTarget[0].SrcBlendAlpha == D3D11_BLEND_ONE,
            "a blend state reports its factors correctly");
}

// Settlers IV's picture travels to the graphics card and back for every frame.
static void test_nx(bool plugin)
{
    const UINT W = 1920, H = 1080;
    if (plugin) expect(LoadLibraryA("S4KeepNX.asi") != NULL, "S4KeepNX.asi loads");
    // Without the plugin, this makes Wine turn all data memory of the process executable.
    expect(LoadLibraryA("old.dll") != NULL, "a DLL without the NX mark loads");
    start_d3d();
    ID3D11Texture2D *in = texture(W, H, DXGI_FORMAT_B5G6R5_UNORM, D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
    ID3D11Texture2D *to = texture(W, H, DXGI_FORMAT_B5G6R5_UNORM, D3D11_BIND_RENDER_TARGET, D3D11_USAGE_DEFAULT, 0);
    ID3D11Texture2D *back = texture(W, H, DXGI_FORMAT_B5G6R5_UNORM, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ);
    ID3D11ShaderResourceView *srv = view(in);
    ID3D11RenderTargetView *rtv = target(to);
    std::vector<WORD> picture(W * H);
    for (UINT i = 0; i < W * H; i++) picture[i] = (WORD)(i * 7 | 1);
    const std::vector<WORD> original = picture;

    LARGE_INTEGER freq, a, b;
    QueryPerformanceFrequency(&freq);
    double worst = 0, sum = 0;
    DWORD begin = GetTickCount();
    int n = 0;
    for (; n < 100 && GetTickCount() - begin < 15000; n++)
    {
        D3D11_MAPPED_SUBRESOURCE m;
        QueryPerformanceCounter(&a);
        must(context->Map(in, 0, D3D11_MAP_WRITE_DISCARD, 0, &m), "Map for writing");
        for (UINT y = 0; y < H; y++) memcpy((char *)m.pData + y * m.RowPitch, &picture[y * W], W * 2);
        context->Unmap(in, 0);
        draw(srv, rtv, W, H, NULL);
        context->CopyResource(back, to);
        must(context->Map(back, 0, D3D11_MAP_READ, 0, &m), "Map for reading");
        for (UINT y = 0; y < H; y++) memcpy(&picture[y * W], (char *)m.pData + y * m.RowPitch, W * 2);
        context->Unmap(back, 0);
        QueryPerformanceCounter(&b);
        double ms = (b.QuadPart - a.QuadPart) * 1000.0 / freq.QuadPart;
        if (!n) continue; // the first round compiles shaders
        sum += ms;
        if (ms > worst) worst = ms;
    }
    SAY("%d rounds, mean %.1f ms, worst %.1f ms", n, n > 1 ? sum / (n - 1) : 0.0, worst);
    expect(picture == original, "the picture comes back unchanged");
    expect(n == 100 && worst < 500, "no long stalls");
}

static void pump(DWORD ms)
{
    DWORD begin = GetTickCount();
    MSG msg;
    do {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        Sleep(10);
    } while (GetTickCount() - begin < ms);
}

// Menu (DirectDraw), map (Direct3D 11) and menu again, in the same window. Which surface macOS
// shows cannot be asked from here: the marks in the error output let tests/s4.sh find it in Wine's trace.
static void test_surface(void)
{
    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA;
    wc.lpszClassName = "s4";
    RegisterClassA(&wc);
    HWND window = CreateWindowExA(WS_EX_NOACTIVATE, "s4", "", WS_POPUP, 50, 50, 200, 150, NULL, NULL, NULL, NULL);
    ShowWindow(window, SW_SHOWNOACTIVATE);
    pump(100);

    IDirectDraw7 *ddraw;
    IDirectDrawSurface7 *screen, *menu;
    IDirectDrawClipper *clipper;
    must(DirectDrawCreateEx(NULL, (void **)&ddraw, IID_IDirectDraw7, NULL), "DirectDrawCreateEx");
    must(ddraw->SetCooperativeLevel(window, DDSCL_NORMAL), "SetCooperativeLevel");
    DDSURFACEDESC2 desc = {sizeof(desc)};
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    must(ddraw->CreateSurface(&desc, &screen, NULL), "primary surface");
    must(ddraw->CreateClipper(0, &clipper, NULL), "CreateClipper");
    clipper->SetHWnd(0, window);
    screen->SetClipper(clipper);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.dwWidth = 200;
    desc.dwHeight = 150;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY;
    must(ddraw->CreateSurface(&desc, &menu, NULL), "menu surface");

    auto show_menu = [&](DWORD color) {
        DDBLTFX fx = {sizeof(fx)};
        fx.dwFillColor = color;
        RECT from = {0, 0, 200, 150}, to = {50, 50, 250, 200};
        must(menu->Blt(NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx), "fill the menu");
        must(screen->Blt(&to, menu, &from, DDBLT_WAIT, NULL), "show the menu");
        DDSURFACEDESC2 lock = {sizeof(lock)};
        RECT one = {150, 150, 151, 151};
        must(screen->Lock(&one, &lock, DDLOCK_WAIT | DDLOCK_READONLY, NULL), "read the screen");
        DWORD pixel = *(DWORD *)lock.lpSurface & 0xffffff;
        screen->Unlock(&one);
        expect(pixel == color, "the menu has the right colour");
    };
    auto mark = [](const char *text, int i) { fprintf(stderr, "##### %s %d\n", text, i); fflush(stderr); };

    show_menu(0x00ff00);
    start_d3d();
    IDXGIDevice *dxgi;
    IDXGIAdapter *adapter;
    IDXGIFactory *factory;
    must(device->QueryInterface(__uuidof(IDXGIDevice), (void **)&dxgi), "IDXGIDevice");
    must(dxgi->GetAdapter(&adapter), "GetAdapter");
    must(adapter->GetParent(__uuidof(IDXGIFactory), (void **)&factory), "IDXGIFactory");
    for (int i = 0; i < 3; i++)
    {
        DXGI_SWAP_CHAIN_DESC sc = {};
        sc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        sc.SampleDesc.Count = 1;
        sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sc.BufferCount = 2;
        sc.OutputWindow = window;
        sc.Windowed = TRUE;
        IDXGISwapChain *swapchain;
        must(factory->CreateSwapChain(device, &sc, &swapchain), "CreateSwapChain");
        for (int k = 0; k < 8; k++) { must(swapchain->Present(0, 0), "Present"); pump(20); }
        swapchain->Release();
        context->Flush();
        pump(200);
        mark("map closed", i);
        show_menu(0x0000f0 + i);
        pump(200);
        mark("menu shown", i);
    }
}

int main(int argc, char **argv)
{
    if (argc < 3 || !(out = fopen(argv[2], "w"))) return 2;
    CoInitialize(NULL);
    if (!strcmp(argv[1], "layer")) test_layer();
    else if (!strcmp(argv[1], "nx")) test_nx(argc > 3);
    else if (!strcmp(argv[1], "surface")) test_surface();
    else return 2;
    SAY("end");
    ExitProcess(failures != 0);
}
