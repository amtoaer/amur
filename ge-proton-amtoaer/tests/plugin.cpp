#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <cstdio>
#include <vector>
static IDXGISwapChain *chain;
static ID3D11Device *dev;
struct UnityD3D11 {
  ID3D11Device *(*device)();
  void *other[4];
  IDXGISwapChain *(*swapchain)();
};
static UnityD3D11 d3d11{[]() { return dev; }, {}, []() { return chain; }};
static UnityD3D11 *lookup(GUID) { return &d3d11; }
struct Unity {
  decltype(&lookup) get;
};
#define CHECK(expr)                                                            \
  do {                                                                         \
    HRESULT hr = (expr);                                                       \
    if (FAILED(hr)) {                                                          \
      printf("FAIL %s %#lx\n", #expr, hr);                                     \
      return 1;                                                                \
    }                                                                          \
  } while (0)
int main(int argc, char **argv) {
  if (argc >= 3 && !freopen(argv[2], "w", stdout))
    return 8;
  setbuf(stdout, nullptr);
  const int count = argc >= 4 ? atoi(argv[3]) : 85;
  if (argc < 2)
    return 2;
  HMODULE mod = LoadLibraryA(argv[1]);
  if (!mod) {
    printf("LoadLibrary %lu\n", GetLastError());
    return 3;
  }
#define LOAD(name, type)                                                       \
  auto name = reinterpret_cast<type>(GetProcAddress(mod, #name));              \
  if (!name)                                                                   \
  return 4
  using Render = void (*)(int);
  LOAD(UnityPluginLoad, void (*)(Unity *));
  LOAD(UnityPluginUnload, void (*)());
  LOAD(DC_Start, bool (*)());
  LOAD(DC_Stop, void (*)());
  LOAD(DC_SyncWindow, void (*)());
  LOAD(DC_GetLastStep, int (*)());
  LOAD(DC_GetLastResult, HRESULT (*)());
  LOAD(DC_GetSourceFormat, int (*)());
  LOAD(DC_GetRenderEventFunc, Render (*)());
  LOAD(DC_HasPresented, bool (*)());
  WNDCLASSW wc = {};
  wc.lpfnWndProc = DefWindowProcW;
  wc.hInstance = GetModuleHandle(nullptr);
  wc.lpszClassName = L"UnityWndClass";
  RegisterClassW(&wc);
  HWND hwnd = CreateWindowExW(WS_EX_LAYERED, L"UnityWndClass",
                              L"Simulated Unity main", WS_POPUP, 35, 60, 320,
                              240, nullptr, nullptr, wc.hInstance, nullptr);
  SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
  ShowWindow(hwnd, SW_SHOW);
  DXGI_SWAP_CHAIN_DESC desc = {};
  desc.BufferDesc = {320, 240, {0, 1}, DXGI_FORMAT_R8G8B8A8_UNORM};
  desc.SampleDesc.Count = 1;
  desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  desc.BufferCount = 2;
  desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  desc.Windowed = TRUE;
  desc.OutputWindow = hwnd;
  ID3D11DeviceContext *ctx;
  CHECK(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE,
                                      nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
                                      &desc, &chain, &dev, nullptr, &ctx));
  Unity u = {lookup};
  UnityPluginLoad(&u);
  auto render = DC_GetRenderEventFunc();
  std::vector<UINT> pixels(320 * 240);
  for (int pass = 0; pass < 2; pass++) {
    if (!DC_Start()) {
      printf("start failed\n");
      return 5;
    }
    printf("pass %d plugin started\n", pass);
    for (int i = 0; i < count; i++) {
      if (i == count / 2)
        SetWindowPos(hwnd, nullptr, 100, 120, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
      MSG m;
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
      }
      for (int y = 60; y < 180; y++)
        for (int x = 80; x < 240; x++)
          pixels[y * 320 + x] = pass ? 0xff00ff00 : 0xff0000ff;
      ID3D11Texture2D *tex;
      CHECK(chain->GetBuffer(0, IID_PPV_ARGS(&tex)));
      ctx->UpdateSubresource(tex, 0, nullptr, pixels.data(), 320 * 4, 0);
      tex->Release();
      render(0);
      DC_SyncWindow();
      if (i % 300 == 0 || i == count - 1 || FAILED(DC_GetLastResult()))
        printf("frame %d step=%d hr=%#lx sourceFormat=%d presented=%d\n", i,
               DC_GetLastStep(), DC_GetLastResult(), DC_GetSourceFormat(),
               DC_HasPresented());
      if (FAILED(DC_GetLastResult()) || (i > 5 && !DC_HasPresented()))
        return 6;
      CHECK(chain->Present(0, 0));
      Sleep(20);
    }
    DC_Stop();
    render(1);
  }
  UnityPluginUnload();
  chain->Release();
  ctx->Release();
  dev->Release();
  DestroyWindow(hwnd);
  return 0;
}
