#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static int clicks, centerX;
static bool dragging, captureDrag, mouseLeft;
static bool appActive, lostDuringDrag;
static LRESULT CALLBACK mouseProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_ACTIVATEAPP) {
    appActive = wp != 0;
    if (!appActive && dragging)
      lostDuringDrag = true;
  } else if (msg == WM_MOUSELEAVE) {
    mouseLeft = true;
  } else if (msg == WM_LBUTTONDOWN) {
    printf("click %d %d\n", LOWORD(lp), HIWORD(lp));
    if (++clicks == 1) {
      dragging = true;
      if (captureDrag)
        SetCapture(hwnd);
    }
  } else if (msg == WM_MOUSEMOVE && dragging && (wp & MK_LBUTTON)) {
    centerX = std::clamp(int(short(LOWORD(lp))), 48, 272);
  } else if (msg == WM_LBUTTONUP && dragging) {
    dragging = false;
    if (captureDrag)
      ReleaseCapture();
    printf("released %d %d center %d\n", LOWORD(lp), HIWORD(lp), centerX);
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

static void pump() {
  MSG m;
  while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
}

// LayoutSubAvatars reads the decorated client's screen coordinates before
// expanding the window or creating a DComp target. Repeat after refocusing.
static bool checkRoom(HWND hwnd, int pass) {
  const LONG original = GetWindowLongW(hwnd, GWL_STYLE);
  const UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE;
  const bool large = GetSystemMetrics(SM_CXSCREEN) == 3840;
  const int width = large ? 2026 : 560, height = large ? 1268 : 348;
  SetWindowLongW(hwnd, GWL_STYLE, (original & ~WS_POPUP) | WS_OVERLAPPEDWINDOW);
  if (!SetWindowPos(hwnd, nullptr, 0, 0, 480, 320, flags | SWP_FRAMECHANGED))
    return false;
  for (int i = 0; i < 15; ++i) {
    pump();
    Sleep(10);
  }
  RECT window, client;
  if (!GetWindowRect(hwnd, &window) || !GetClientRect(hwnd, &client) ||
      !SetWindowPos(hwnd, nullptr, 0, 0, width + window.right - window.left - client.right,
                    height + window.bottom - window.top - client.bottom, flags))
    return false;
  for (const char *stage : {"resized", "inactive", "refocused"}) {
    bool active = strcmp(stage, "inactive") != 0;
    for (int i = 0, stable = 0; stable < 10; ++i) {
      if (i >= 500)
        return false;
      pump();
      stable = (GetForegroundWindow() == hwnd) == active ? stable + 1 : 0;
      Sleep(10);
    }
    POINT origin{};
    MONITORINFO info{sizeof(info)};
    if (!GetClientRect(hwnd, &client) || !ClientToScreen(hwnd, &origin) ||
        !GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &info))
      return false;
    LONG gap = info.rcWork.bottom - origin.y - client.bottom;
    printf("room %d %s %ldx%ld origin=%ld,%ld gap=%ld\n", pass, stage,
           client.right, client.bottom, origin.x, origin.y, gap);
    if (gap || abs(client.right - width) > 2 || abs(client.bottom - height) > 2 ||
        GetPropW(hwnd, L"AMUR.gogh.alpha.target"))
      return false;
  }
  SetWindowLongW(hwnd, GWL_STYLE, original);
  return SetWindowPos(hwnd, nullptr, 0, 0, 320, 240, flags | SWP_FRAMECHANGED);
}

static IDXGISwapChain *chain;
static ID3D11Device *dev;
static UINT syncInterval;

// Allow the asynchronous mask to arrive and submit at least two copies
// of each frame so damage can settle after the previous frame's bounds.
static bool waitForMask(HWND hwnd, ID3D11DeviceContext *ctx, int w, const std::vector<UINT> &pixels,
                        void (*render)(int), void (*syncWindow)(), HRGN expected) {
  HRGN actual = CreateRectRgn(0, 0, 0, 0);
  bool equal = false;
  for (int i = 0; i < 80 && expected && actual; ++i) {
    pump();
    if (i >= 2 && GetWindowRgn(hwnd, actual) != ERROR && EqualRgn(actual, expected)) {
      equal = true;
      break;
    }
    ID3D11Texture2D *tex = nullptr;
    if (FAILED(chain->GetBuffer(0, IID_PPV_ARGS(&tex))))
      break;
    ctx->UpdateSubresource(tex, 0, nullptr, pixels.data(), w * 4, 0);
    tex->Release();
    render(0);
    syncWindow();
    if (FAILED(chain->Present(syncInterval, 0)))
      break;
    Sleep(20);
  }
  DeleteObject(actual);
  return equal;
}

// Two separate companions, then the second moves diagonally and leaves.
// Exact region equality also checks the transparent gap and the old position.
static bool checkCompanions(HWND hwnd, ID3D11DeviceContext *ctx, int w, int h,
                            std::vector<UINT> &pixels, void (*render)(int), void (*syncWindow)()) {
  if (w < 770 || h < 434)
    return false;
  for (int phase = 0; phase < 3; ++phase) {
    std::fill(pixels.begin(), pixels.end(), 0);
    HRGN expected = CreateRectRgn(0, 0, 0, 0);
    auto sprite = [&](int x, int y) {
      for (int row = y; row < y + 80; ++row)
        std::fill_n(pixels.begin() + row * w + x, 96, 0xff0000ffu);
      HRGN box = CreateRectRgn(x, y, x + 96, y + 80);
      bool ok = box && CombineRgn(expected, expected, box, RGN_OR) != ERROR;
      DeleteObject(box);
      return ok;
    };
    bool ok = expected && sprite(32, 256) &&
              (phase == 2 || (phase == 0 ? sprite(448, 352) : sprite(672, 256))) &&
              waitForMask(hwnd, ctx, w, pixels, render, syncWindow, expected);
    DeleteObject(expected);
    if (!ok) {
      printf("companion mask failed at phase %d\n", phase);
      return false;
    }
  }
  puts("two companion masks OK");
  return true;
}

// Compare the region actually applied to the window with an independent
// CPU scan. Include partial blocks, high RGB with alpha 15, isolated alpha
// 16 pixels and a checkerboard that exceeds the 4096-rectangle limit.
static bool checkMask(HWND hwnd, ID3D11DeviceContext *ctx, int w, int h,
                      std::vector<UINT> &pixels, void (*render)(int),
                      void (*syncWindow)(), bool noisy) {
  std::fill(pixels.begin(), pixels.end(), 0x0fffffffu);
  for (int y = 0; y < h; y += 8) {
    for (int x = 0; x < w; x += 8) {
      const int n = y / 8 + x / 8;
      if (noisy ? n % 2 == 0 : (x / 8 + 7 * y / 8) % 64 == 0)
        pixels[std::min(y + n % 8, h - 1) * w + std::min(x + n / 8 % 8, w - 1)] = 0x10000000;
    }
  }
  pixels.back() = 0x10000000;

  std::vector<RECT> runs;
  int block = 8;
  for (;; block *= 2) {
    runs.clear();
    for (int y = 0; y < h; y += block) {
      for (int x = 0; x < w; x += block) {
        bool hit = false;
        for (int j = y; !hit && j < std::min(y + block, h); ++j)
          for (int i = x; i < std::min(x + block, w); ++i)
            hit |= (pixels[j * w + i] >> 24) >= 16;
        if (!hit)
          continue;
        if (!runs.empty() && runs.back().top == y && runs.back().right == x)
          runs.back().right = std::min(x + block, w);
        else
          runs.push_back({x, y, std::min(x + block, w), std::min(y + block, h)});
      }
    }
    if (runs.size() <= 4096)
      break;
  }
  const DWORD bytes = DWORD(runs.size() * sizeof(RECT));
  std::vector<DWORD> data((sizeof(RGNDATAHEADER) + bytes) / sizeof(DWORD));
  auto region = reinterpret_cast<RGNDATA *>(data.data());
  region->rdh = {sizeof(RGNDATAHEADER), RDH_RECTANGLES, DWORD(runs.size()), bytes, {0, 0, w, h}};
  memcpy(region->Buffer, runs.data(), bytes);
  HRGN expected = ExtCreateRegion(nullptr, DWORD(data.size() * sizeof(DWORD)), region);
  bool equal = waitForMask(hwnd, ctx, w, pixels, render, syncWindow, expected);
  DeleteObject(expected);
  printf("mask %dx%d block=%d rects=%zu %s\n", w, h, block, runs.size(), equal ? "OK" : "FAILED");
  return equal;
}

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
  const bool alpha = argc >= 5 && !strcmp(argv[4], "alpha");
  const bool monitor = alpha && argc >= 7 && !strcmp(argv[6], "monitor");
  const bool layer = alpha && argc >= 8 && !strcmp(argv[7], "1");
  const char *vsync = getenv("GE_TEST_VSYNC");
  syncInterval = alpha && vsync && !strcmp(vsync, "1") ? 1 : 0;
  const char *stall = getenv("GE_TEST_STALL");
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
  wc.lpfnWndProc = alpha ? mouseProc : DefWindowProcW;
  if (alpha)
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hInstance = GetModuleHandle(nullptr);
  wc.lpszClassName = L"UnityWndClass";
  RegisterClassW(&wc);
  HWND hwnd = CreateWindowExW(WS_EX_LAYERED, L"UnityWndClass",
                              L"Simulated Unity main", WS_POPUP, 35, 60, 320,
                              240, nullptr, nullptr, wc.hInstance, nullptr);
  SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
  ShowWindow(hwnd, SW_SHOW);
  void (*setThrough)(BOOL) = nullptr;
  if (alpha) {
    if (argc < 6 || !(mod = LoadLibraryA(argv[5])))
      return 9;
    LOAD(AttachWindowHandle, BOOL (*)(HWND));
    LOAD(SetClickThrough, void (*)(BOOL));
    if (!AttachWindowHandle(hwnd))
      return 10;
    setThrough = SetClickThrough;
  }
  const bool verify = layer && monitor && getenv("GE_TEST_MASK");
  const char *damage = getenv("GOGH_WAYLAND_DAMAGE");
  const bool coverCorners = verify && damage && !strcmp(damage, "0");
  // Match the game's 3839-wide canvas at 4K. At 1280, leave a final
  // group of two valid bytes and two padding bytes in each mask row.
  const int screenWidth = GetSystemMetrics(SM_CXSCREEN);
  const int inset = verify ? (screenWidth == 3840 ? 1 : 17) : 0;
  const int width = monitor ? screenWidth - inset : 320;
  const int height = monitor ? GetSystemMetrics(SM_CYSCREEN) - (verify ? 3 : 0) : 240;
  DXGI_SWAP_CHAIN_DESC desc = {};
  desc.BufferDesc = {UINT(width), UINT(height), {0, 1}, DXGI_FORMAT_R8G8B8A8_UNORM};
  if (monitor && syncInterval) {
    desc.BufferDesc.Width = 320;
    desc.BufferDesc.Height = 240;
  }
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
  std::vector<UINT> pixels(width * height);
  for (int pass = 0; pass < 2; pass++) {
    // The game already has a presenting window when DComp switches its role.
    if (syncInterval) {
      pump();
      CHECK(chain->Present(syncInterval, 0));
    }
    if (monitor && getenv("GE_TEST_ROOM") && !checkRoom(hwnd, pass))
      return 25;
    // A nonzero toplevel origin must not move the companion's canvas.
    const int x0 = layer && pass ? 35 : 0, y0 = layer && pass ? 60 : 0;
    // Exercise both an unshaped window and a pre-existing window region.
    if (alpha && pass && !SetWindowRgn(hwnd, CreateRectRgn(2, 2, 318, 238), FALSE))
      return 13;
    if (monitor) {
      // gogh expands an already mapped, windowed Unity popup before DC_Start.
      for (int i = 0; i < 10; i++) {
        pump();
        Sleep(15);
      }
      if (!SetWindowPos(hwnd, nullptr, x0, y0, width, height, SWP_NOZORDER | SWP_NOACTIVATE))
        return 14;
      if (syncInterval) {
        CHECK(chain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0));
        // Exhaust a stalled FIFO and require recovery before entering DComp.
        int frames = !pass && stall && !strcmp(stall, "resize") ? 16 : 1;
        for (int n = 0; n < frames; ++n) {
          pump();
          HRESULT status = chain->Present(syncInterval, 0);
          if (FAILED(status) || (frames > 1 && n == frames - 1 && status != S_OK)) {
            printf("resize frame %d hr=%#lx\n", n, status);
            return 23;
          }
          Sleep(17);
        }
      }
      for (int i = 0; i < 10; i++) {
        pump();
        Sleep(15);
      }
      printf("requested %dx%d before DC_Start\n", width, height);
    }
    if (!DC_Start()) {
      printf("start failed\n");
      return 5;
    }
    printf("pass %d plugin started\n", pass);
    if (verify && !pass) {
      for (bool noisy : {false, true})
        if (!checkMask(hwnd, ctx, width, height, pixels, render, DC_SyncWindow, noisy))
          return 21;
      if (!checkCompanions(hwnd, ctx, width, height, pixels, render, DC_SyncWindow))
        return 22;
    }
    int ready = -1;
    std::string lastFocus;
    clicks = 0;
    centerX = 80;
    // Exercise both Wayland's implicit grab and Win32 mouse capture.
    captureDrag = pass != 0;
    // A real character produces a complex region. Leave the three rows
    // sampled by the drag test intact and cut a notch between two of them.
    const bool notch = alpha && pass != 0;
    bool menu = false, menuReady = false, menuEntered = false, menuClosed = false;
    const bool testHandle = notch && getenv("GE_TEST_HANDLE");
    bool handle = false, handleReady = false, handleEntered = false;
    for (int i = 0; i < count; i++) {
      if (!alpha && i == count / 2)
        SetWindowPos(hwnd, nullptr, 100, 120, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
      pump();
      if (alpha) {
        if (i % 10 == 0)
          setThrough(TRUE);
        HRGN region = CreateRectRgn(0, 0, 0, 0);
        const int shape = GetWindowRgn(hwnd, region);
        if (!dragging && shape != ERROR && clicks != ready && (clicks != 2 || shape == NULLREGION) &&
            (!notch || clicks == 2 ||
             (shape == COMPLEXREGION && !PtInRegion(region, centerX + 32, 92))) &&
            !(GetWindowLongW(hwnd, GWL_EXSTYLE) & WS_EX_TRANSPARENT) &&
            !!PtInRegion(region, 80, 120) == (clicks == 0) &&
            !!PtInRegion(region, 240, 120) == (clicks == 1)) {
          ready = clicks;
          if (monitor && ready == 0) {
            // Unity can request the same size again while the mask is active.
            if (!SetWindowPos(hwnd, nullptr, x0, y0, width, height, SWP_NOZORDER | SWP_NOACTIVATE))
              return 15;
          }
          RECT r;
          if (!!GetPropW(hwnd, L"AMUR.gogh.layer") != layer ||
              !GetClientRect(hwnd, &r) || r.right != width ||
              r.bottom != (monitor && !layer ? height - 2 : height))
            return 16;
          printf("client %ldx%ld region=%d\n", r.right, r.bottom, shape);
          if (layer && monitor && (!GetWindowRect(hwnd, &r) || r.left != x0 || r.top != y0))
            return 17;
          printf("ready %d %d\n", pass, ready);
        }
        // Like the companion, poll the Win32 cursor even without motion
        // messages. The menu must go away without a click.
        if (ready == 0 && !clicks && !menuClosed) {
          POINT pos;
          if (!GetCursorPos(&pos) || !ScreenToClient(hwnd, &pos))
            return 18;
          menu = PtInRegion(region, pos.x, pos.y);
          const bool menuHit = PtInRegion(region, 80, 208);
          if (verify && menu && menuHit && PtInRegion(region, 319, 239))
            return 20;
          if (menu && menuHit && !menuReady) {
            if (coverCorners && !pass) {
              for (int x : {0, width - 1})
                for (int y : {0, height - 1})
                  if (!PtInRegion(region, x, y))
                    return 23;
              printf("all corners occupied\n");
            }
            menuReady = true;
            printf("menu ready %d\n", pass);
          }
          if (menu && menuHit && pos.y >= 192 && !menuEntered) {
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
            mouseLeft = false;
            if (!TrackMouseEvent(&track))
              return 19;
            menuEntered = true;
            printf("menu entered %d\n", pass);
          }
          if (menuEntered && !menu && !menuHit && mouseLeft) {
            menuClosed = true;
            printf("menu closed %d\n", pass);
          }
        }
        // The roommate handle only exists while the pointer is over the
        // group or the handle itself. Leave a transparent gap above the group.
        if (testHandle && menuClosed && !clicks) {
          POINT pos;
          if (!GetCursorPos(&pos) || !ScreenToClient(hwnd, &pos))
            return 18;
          handle = PtInRegion(region, pos.x, pos.y);
          if (handleReady && !handle) {
            printf("handle disappeared before press\n");
            return 26;
          }
          if (handle && PtInRegion(region, 80, 24)) {
            if (PtInRegion(region, 80, 48))
              return 27;
            if (!handleReady) {
              handleReady = true;
              printf("handle ready\n");
            }
            if (!handleEntered && pos.y < 40) {
              handleEntered = true;
              printf("handle entered\n");
            }
          }
        }
        // An inactive layer must become active on hover alone. Check the
        // application's notification as well as Wine's actual focus.
        if (layer && ready >= 0 && clicks < 2) {
          bool active = GetForegroundWindow() == hwnd;
          std::string current = "initial";
          if (clicks)
            current = dragging ? "drag" : "released";
          else if (menuClosed)
            current = "closed";
          else if (menuEntered)
            current = "menu";
          else if (menu)
            current = "avatar";
          current += active ? " foreground" : " background";
          if (current != lastFocus && appActive == active && (GetFocus() == hwnd) == active) {
            printf("focus %d %s\n", pass, current.c_str());
            lastFocus = current;
          }
          if (lostDuringDrag)
            return 24;
        }
        DeleteObject(region);
        if (ready == 2)
          break;
        std::fill(pixels.begin(), pixels.end(), 0);
      }
      if (clicks < 2) {
        // This faint pixel must be damaged with the menu, but it must
        // never become clickable. Keep it in a separate 8x8 block.
        if (verify && menu)
          pixels[239 * width + 319] = 0x01000000;
        // Force Wine's pointer-leave fallback to find a gap between several
        // clickable islands. Keep the damage test's small menu bounds intact.
        if (coverCorners && !pass && menu) {
          for (int x : {0, width - 1})
            for (int y : {0, height - 1})
              pixels[y * width + x] = 0xff0000ff;
        }
        if (menu)
          for (int y = 192; y < 224; ++y)
            std::fill_n(pixels.begin() + y * width + 48, 64, pass ? 0xff00ff00 : 0xff0000ff);
        if (handle && !clicks)
          for (int y = 8; y < 40; y++)
            std::fill_n(pixels.begin() + y * width + 48, 64, 0xff00ff00);
        const int left = alpha ? centerX - 48 : 80;
        for (int y = 60; y < 180; y++)
          for (int x = left; x < left + (alpha ? 96 : 160); x++) {
            if (notch && y >= 80 && y < 104 && x >= centerX + 8)
              continue;
            pixels[y * width + x] = pass ? 0xff00ff00 : 0xff0000ff;
          }
      }
      ID3D11Texture2D *tex;
      CHECK(chain->GetBuffer(0, IID_PPV_ARGS(&tex)));
      ctx->UpdateSubresource(tex, 0, nullptr, pixels.data(), width * 4, 0);
      tex->Release();
      render(0);
      DC_SyncWindow();
      if (i % 300 == 0 || i == count - 1 || FAILED(DC_GetLastResult()))
        printf("frame %d step=%d hr=%#lx sourceFormat=%d presented=%d\n", i,
               DC_GetLastStep(), DC_GetLastResult(), DC_GetSourceFormat(),
               DC_HasPresented());
      if (FAILED(DC_GetLastResult()) || (i > 5 && !DC_HasPresented()))
        return 6;
      CHECK(chain->Present(syncInterval, 0));
      Sleep(20);
    }
    DC_Stop();
    render(1);
    if (alpha) {
      if (ready != 2)
        return 11;
      HRGN region = CreateRectRgn(0, 0, 0, 0);
      HRGN original = CreateRectRgn(2, 2, 318, 238);
      bool restored = false;
      for (int i = 0; i < 100; i++) {
        pump();
        bool shaped = GetWindowRgn(hwnd, region) != ERROR;
        restored = pass ? shaped && EqualRgn(region, original) : !shaped;
        if (restored)
          break;
        Sleep(10);
      }
      DeleteObject(region);
      DeleteObject(original);
      if (!restored || GetPropW(hwnd, L"AMUR.gogh.layer") || GetPropW(hwnd, L"AMUR.gogh.pointer"))
        return 12;
      setThrough(FALSE);
      if (syncInterval)
        CHECK(chain->Present(syncInterval, 0));
      printf("restored %d\n", pass);
      // Let the harness observe the remapped toplevel before destroying it.
      const std::string ack = std::string(argv[2]) + ".mapped-" + std::to_string(pass);
      for (int i = 0; GetFileAttributesA(ack.c_str()) == INVALID_FILE_ATTRIBUTES; ++i) {
        if (i == 500)
          return 20;
        pump();
        Sleep(10);
      }
    }
  }
  UnityPluginUnload();
  chain->Release();
  ctx->Release();
  dev->Release();
  DestroyWindow(hwnd);
  return 0;
}
