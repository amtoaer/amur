#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dcomp.h>
#include <cstdio>
#include <cstring>
#include <vector>
#define CHECK(expr)                                                            \
  do {                                                                         \
    HRESULT result = (expr);                                                   \
    if (FAILED(result)) {                                                      \
      printf("FAIL %s %#lx\n", #expr, result);                                 \
      return 1;                                                                \
    }                                                                          \
  } while (0)
int main(int argc, char **argv) {
  setbuf(stdout, nullptr);
  HWND hwnd = CreateWindowExW(0x082800a8, L"STATIC", L"Gogh-DComp-Test",
                              WS_POPUP, 45, 70, 320, 240, nullptr, nullptr,
                              GetModuleHandle(nullptr), nullptr);
  if (!hwnd) {
    printf("CreateWindow error %lu\n", GetLastError());
    return 2;
  }
  SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
  ShowWindow(hwnd, SW_SHOWNOACTIVATE);
  ID3D11Device *dev;
  ID3D11DeviceContext *ctx;
  CHECK(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                          nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx));
  IDXGIDevice *d;
  IDXGIAdapter *a;
  IDXGIFactory2 *f;
  CHECK(dev->QueryInterface(IID_PPV_ARGS(&d)));
  CHECK(d->GetAdapter(&a));
  CHECK(a->GetParent(IID_PPV_ARGS(&f)));
  DXGI_SWAP_CHAIN_DESC1 desc = {320,
                                240,
                                DXGI_FORMAT_R8G8B8A8_UNORM,
                                FALSE,
                                {1, 0},
                                DXGI_USAGE_RENDER_TARGET_OUTPUT,
                                2,
                                DXGI_SCALING_STRETCH,
                                DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL,
                                DXGI_ALPHA_MODE_PREMULTIPLIED,
                                0};
  std::vector<UINT> pixels(320 * 240);
  // Run the same binary under two different names. A process other than
  // gogh must retain both GE's default and explicit dummy-swapchain mode.
  if (argc > 1) {
    IDXGISwapChain1 *chain = nullptr;
    IDCompositionDevice *device = nullptr;
    HRESULT result = f->CreateSwapChainForComposition(dev, &desc, nullptr, &chain);
    bool dummy = !strcmp(argv[1], "dummy");
    if (result != (dummy ? S_OK : E_NOTIMPL) || !!chain != dummy)
      return 4;
    if (chain)
      chain->Release();
    if (DCompositionCreateDevice2(nullptr, IID_PPV_ARGS(&device)) != E_NOTIMPL || device)
      return 5;
    printf("unrelated process %s OK\n", argv[1]);
  }
  for (int pass = 0; argc == 1 && pass < 2; pass++) {
    IDXGISwapChain1 *chain;
    IDCompositionDevice *device;
    IDCompositionTarget *target;
    IDCompositionVisual *visual;
    CHECK(f->CreateSwapChainForComposition(dev, &desc, nullptr, &chain));
    if (chain->Present(0, DXGI_PRESENT_TEST) != DXGI_STATUS_OCCLUDED)
      return 6;
    CHECK(DCompositionCreateDevice2(nullptr, IID_PPV_ARGS(&device)));
    CHECK(device->CreateTargetForHwnd(hwnd, TRUE, &target));
    IDCompositionDevice *other;
    IDCompositionVisual *foreign;
    CHECK(DCompositionCreateDevice2(nullptr, IID_PPV_ARGS(&other)));
    CHECK(other->CreateVisual(&foreign));
    other->Release();
    if (target->SetRoot(foreign) != E_INVALIDARG)
      return 7;
    foreign->Release();
    CHECK(device->CreateVisual(&visual));
    CHECK(visual->SetContent(chain));
    CHECK(visual->SetContent(nullptr));
    CHECK(visual->SetContent(chain));
    CHECK(target->SetRoot(visual));
    CHECK(target->SetRoot(visual));
    CHECK(target->SetRoot(nullptr));
    CHECK(target->SetRoot(visual));
    CHECK(device->Commit());
    printf("pass %d committed\n", pass);
    for (int i = 0; i < 72; i++) {
      MSG msg;
      while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
      }
      ID3D11Texture2D *tex;
      CHECK(chain->GetBuffer(0, IID_PPV_ARGS(&tex)));
      for (int y = 60; y < 180; y++)
        for (int x = 80; x < 240; x++)
          pixels[y * 320 + x] = pass ? 0xff00ff00 : 0xff0000ff;
      ctx->UpdateSubresource(tex, 0, nullptr, pixels.data(), 320 * 4, 0);
      tex->Release();
      HRESULT hr = chain->Present(0, 0);
      if (hr != S_OK) {
        printf("Present #%d %#lx\n", i, hr);
        return 3;
      }
      Sleep(20);
    }
    visual->Release();
    target->Release();
    device->Release();
    chain->Release();
    printf("pass %d presented 72 frames and released\n", pass);
  }
  f->Release();
  a->Release();
  d->Release();
  ctx->Release();
  dev->Release();
  DestroyWindow(hwnd);
  return 0;
}
