#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dcomp.h>
#include <cstdio>
#include <cstring>

static HWND window(const wchar_t *name) {
  WNDCLASSW cls{};
  cls.lpfnWndProc = DefWindowProcW;
  cls.hInstance = GetModuleHandleW(nullptr);
  cls.lpszClassName = name;
  if (!RegisterClassW(&cls))
    return nullptr;
  return CreateWindowW(name, name, WS_POPUP, 0, 0, 320, 240, nullptr, nullptr, cls.hInstance, nullptr);
}

int main(int argc, char **argv) {
  if (argc != 2)
    return 1;
  HWND unity = window(L"UnityWndClass");
  HWND helper = window(L"ChambrDesktopCompositionWindow");
  if (!unity || !helper || !GetModuleHandleW(L"winewayland.drv"))
    return 2;
  ShowWindow(unity, SW_SHOW);
  DXGI_SWAP_CHAIN_DESC desc{};
  desc.BufferDesc = {320, 240, {0, 1}, DXGI_FORMAT_R8G8B8A8_UNORM};
  desc.SampleDesc.Count = 1;
  desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  desc.BufferCount = 2;
  desc.OutputWindow = unity;
  desc.Windowed = TRUE;
  desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  ID3D11Device *dev;
  IDXGISwapChain *chain;
  if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
          nullptr, 0, D3D11_SDK_VERSION, &desc, &chain, &dev, nullptr, nullptr)) ||
      chain->Present(1, 0) != S_OK)
    return 3;

  IDCompositionDevice *device = nullptr;
  HRESULT hr = DCompositionCreateDevice2(nullptr, IID_PPV_ARGS(&device));
  if (!strcmp(argv[1], "other")) {
    if (hr != E_NOTIMPL || device)
      return 4;
  } else {
    IDCompositionTarget *target;
    if (FAILED(hr) || FAILED(device->CreateTargetForHwnd(helper, TRUE, &target)))
      return 5;
    bool input = !strcmp(argv[1], "default");
    bool single = input || !strcmp(argv[1], "no-input");
    if (!!GetPropW(helper, L"GE_gogh_previous_proc") != single ||
        !!GetPropW(unity, L"AMUR.gogh.alpha.target") != input)
      return 6;
    target->Release();
    device->Release();
    if (GetPropW(unity, L"AMUR.gogh.alpha.target"))
      return 7;
  }
  chain->Release();
  dev->Release();
  DestroyWindow(helper);
  DestroyWindow(unity);
  printf("%s passed\n", argv[1]);
  return 0;
}
