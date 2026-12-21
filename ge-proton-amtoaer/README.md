# ge-proton-amtoaer

这是为 Steam 上 gogh（AppID `3213850`）的陪伴模式准备的独立兼容工具。使用普通 x86-64 目标，保留 GE 发行版的运行时，只从源代码重建 64 位 Wine `dcomp.dll` 和 DXVK `dxgi.dll`。安装到 `/usr/share/steam/compatibilitytools.d/ge-proton-amtoaer`，Steam 标识为 `ge-proton-amtoaer`，显示名为 `GE-Proton11-19 (amtoaer)`。可以和原版 GE 共存。没有修改游戏目录或重新分发游戏插件。

## 使用和回退

在本目录中可用 `sudo pacman -U "$(makepkg --packagelist)"` 安装已构建的包。彻底退出并重启 Steam，在 gogh 的属性中单独选择兼容工具 `GE-Proton11-19 (amtoaer)`。启动选项如下。

```text
PROTON_ENABLE_WAYLAND=0 WINE_LAYERED_OVERLAY_ALPHA=1 %command%
```

这条路径依赖 X11/Xwayland。`WINE_LAYERED_OVERLAY_ALPHA=1` 打开 GE 的分层透明处理，并允许针对 gogh 的辅助窗口单层逻辑。若要比较两层呈现，在 `%command%` 前追加 `GOGH_SINGLE_LAYER=0`，重新启动游戏。若新版本只在单层模式下不显示人物，先做这个对照。需要完全回退时，在 Steam 里切回原版 GE，移除本包专用启动项。确认没有游戏再使用这个工具后，可用 `sudo pacman -R ge-proton-amtoaer` 卸载。不需要删除 compatdata、存档或整个前缀。

点击链路还涉及另两个包。[xwayland-satellite](../xwayland-satellite-amtoaer-v3/README.md) 将 X Shape 的输入区域换算到 Wayland 表面坐标，[niri-elite](../niri-elite-amtoaer-v3/README.md) 让输入区之外的点击到达下层。此包不会自动打开浮窗、覆盖窗口规则或更改游戏的交互映射。

## 源码基线

| 组件 | 来源与固定版本 |
| --- | --- |
| 官方兼容工具 | [GE-Proton11-19](https://github.com/GloriousEggroll/proton-ge-custom/releases/tag/GE-Proton11-19) 的 `GE-Proton11-19-x86_64.tar.gz`，源码提交 `37128110da40e0a5a7c863b27e987958cf4c851d` |
| Wine | [ValveSoftware/wine](https://github.com/ValveSoftware/wine/tree/7f082c6bc0fefc57c20b6081f65046a22ee8441e) 的 `7f082c6bc0fefc57c20b6081f65046a22ee8441e` |
| DXVK | [doitsujin/dxvk](https://github.com/doitsujin/dxvk/tree/167f9de161a4f1b71a5e53f6202ac3d241952ae1) 的 `167f9de161a4f1b71a5e53f6202ac3d241952ae1` |
| DXVK 子模块 | `_directx`、`_spirv`、`_vulkan`、`_dxbc`、`_display` 取自上述 DXVK 提交的 gitlink，完整 SHA 在 PKGBUILD 中。dxbc-spirv 与父项目共用 SPIRV-Headers |

归档与四份本地补丁都有 SHA-256。包不会读取本机已安装的 GE 文件。官方运行时中的 Wine、D3D11、32 位 DLL 和 Steam 运行时选择均保持发行版状态。兼容工具目录内只有 `compatibilitytool.vdf` 和以下两个文件的内容发生变化。

- `files/lib/wine/x86_64-windows/dcomp.dll`
- `files/lib/wine/dxvk/x86_64-windows/dxgi.dll`

## 补丁如何配合

两棵源码树独立准备，各自按下面的编号顺序应用。原型依据 [Zhiyi Zhang 在 Wine 开发邮件列表发布的 DirectComposition 系列](https://list.winehq.org/hyperkitty/list/wine-devel@list.winehq.org/message/OMIIVWXQAWX7HEEEFIW4U4PCBGY3CXWT/)。

1. `0001-dxvk-ge-proton.patch` 是 [GE 的准备脚本](https://github.com/GloriousEggroll/proton-ge-custom/blob/GE-Proton11-19/patches/protonprep-valve-staging.sh) 中 DXVK 段落的合并差异，补丁头列出本版按顺序使用的十个文件。包含 `layered-overlay-dxvk.patch`，防止重建时丢掉原版的透明呈现逻辑。
2. `0002-dxvk-bind-composition-target.patch` 包含原型中默认启用合成交换链的修改（`3c4c6899bc6383d826824219164847e7315f9b3f`），并将表面创建推迟到目标 HWND 可用时。无有效目标时 `Present` 返回非失败状态 `DXGI_STATUS_OCCLUDED`。有有效目标时绑定到对应窗口，之后正常呈现。
3. `0003-wine-dcomp-target.patch` 适配 Wine 原型中设备、目标、根视觉及交换链内容的实现，保留查询到的交换链引用。`Commit` 用 `IDXGISwapChain1::SetPrivateData` 传递 HWND。DXGI 从同一 GUID `8b085368-525e-4560-89fb-b8d89a4237c1` 读取，双方要同时更新。这两份补丁仅覆盖此插件使用的单根视觉、单目标路径，缺少通用视觉树、动画、特效和任意重新绑定支持。
4. `0004-wine-gogh-single-layer.patch` 只在开启分层透明、窗口类名为 `ChambrDesktopCompositionWindow` 且没有指定 `GOGH_SINGLE_LAYER=0` 时启用。拦截辅助窗口显示并跳过它的目标绑定，让 Unity 主窗口负责可见画面和输入区域。释放时恢复窗口过程。若插件改变窗口类名或以后只在辅助窗口绘制，首先复查这里。

## 干净构建与隔离验证

以普通用户使用 Arch 的 `base-devel`。Wine 提供 `winegcc` 和 `winebuild`，另需 MinGW-w64 GCC 工具链、Clang、Meson、Ninja、glslang 和 hwdata。`-s` 让 pacman 补齐缺少的构建依赖。`-C` 会清理旧源码目录，先保存手改源码。`-f` 允许覆盖同版成品。保持 MinGW 的默认 x86-64 指令集和 `-O2`。交叉编译时清空宿主 C/C++ 和链接参数，以免把 Linux 的 `-Wl,-z` 或 `-march=native` 传给 Windows 工具链。DXVK 此版在 MinGW GCC 下明确拒绝 AVX，原因见 [util_bit.h](https://github.com/doitsujin/dxvk/blob/167f9de161a4f1b71a5e53f6202ac3d241952ae1/src/util/util_bit.h#L13-L17)。

```bash
makepkg -f --verifysource
makepkg -Csf
root=$(mktemp -d)
bsdtar -xf "$(makepkg --packagelist)" -C "$root"
tool="$root/usr/share/steam/compatibilitytools.d/ge-proton-amtoaer"
grep amtoaer "$tool/compatibilitytool.vdf"
bash tests/smoke.sh "$tool"
```

`check()` 核对原版布局、两个 PE32+ 文件和 `DCompositionCreateDevice2`、`CreateDXGIFactory2` 导出。可选的 `tests/smoke.sh` 还需 `Xvfb`、Vulkan loader、Mesa Lavapipe、libX11、libXext 和 libXcomposite。默认 ICD 文件为 `/usr/share/vulkan/icd.d/lvp_icd.x86_64.json`，可用 `VK_DRIVER_FILES` 指向另一份可用的 ICD 文件。脚本在 `/tmp/ge-verify.*` 建一个临时 HOME、Xvfb 和全新前缀，仅使用传入的兼容工具。`smoke.cpp` 两次创建、提交、呈现和释放 D3D11 合成交换链，每次 72 帧，同时核对前缀加载的 DLL 与包内文件一致。

若本机有游戏，可把插件绝对路径作为第二个参数，同时验证单层路径。下面按默认 Steam 库查找，其他库需更改路径。

```bash
plugin=("$HOME"/.local/share/Steam/steamapps/common/gogh*/gogh_Data/Plugins/x86_64/DesktopCompositionWin.dll)
bash tests/smoke.sh "$tool" "${plugin[0]}"
```

`plugin.cpp` 模拟 Unity 主窗口，运行插件两轮，每轮 110 帧。`observe.c` 对独立 Xvfb 采样，期望只有一个 320×240 的测试窗口，中心红绿两色均出现过，角落 alpha 为 0，输入区为 `1,0`。只通过脚本调用采样程序。测试结束保留临时目录，复查 `result.log`、`pixels.log`、`*_dxgi.log` 后可删掉该次测试目录。模拟测试没有覆盖完整 Unity、专有显卡驱动或长时间运行。真实游戏还应切换陪伴模式数次，确认无重影、点击人物和透明区分别命中，并检查退出重进。

## 更新或重打补丁

1. 在 [GE 发布页](https://github.com/GloriousEggroll/proton-ge-custom/releases/latest) 核对新标签、Linux x86-64 资产名和发布校验值，调整 `pkgver` 和 `_tag` 换算。换版重置 `pkgrel=1`，仅修改本地补丁时递增 `pkgrel`。再次确认 VDF 格式、工具目录和两处 DLL 路径。
2. 在临时 GE 源码仓库用 `git ls-tree 新标签 wine dxvk` 取得子模块 SHA。在对应 DXVK 仓库运行 `git ls-tree -r 新提交 | grep '^160000'` 并检查 `.gitmodules`，同步所有子模块归档和目录。不要混用其他 GE 版的 D3D11 与 DXGI。确认新的 GE Wine 准备步骤是否额外修改 `dlls/dcomp` 或相关头文件。
3. 用干净的 DXVK 临时树做基线。逐条核对新版 `patches/protonprep-valve-staging.sh` 中的 DXVK 段，在临时树手动依序应用对应的 GE 补丁。**只执行相关补丁步骤**，整个上游脚本会清理子模块工作区。检查 `git diff --stat`，若改到子模块，需要单独导出子模块的差异。用 `git diff --binary` 重建 `0001`，更新补丁头和顺序，再提交临时基线。确认 GE 本身已合入的改动没有重复应用。
4. 在该基线上用 `git apply --check` 检查 `0002`。在对应的干净 Wine 树依次检查和应用 `0003`、`0004`。冲突时按上面的接口、引用计数和窗口类名重新核对。先用 `git add -A` 纳入新增文件，以 `git diff --cached --check` 检查，再用 `git diff --cached --binary > /绝对路径/新补丁.patch` 导出每一层，保留来源说明。每层之间提交临时基线。如果新版已有完整 DComp 路径，先去掉配对的 `0002` 和 `0003`，再独立判断单层逻辑是否仍需要。
5. 核对下载来源与补丁差异后，在包目录运行 `updpkgsums` 和 `makepkg --printsrcinfo > .SRCINFO`。前者由 `pacman-contrib` 提供。清洁重建，跑两种隔离测试，并与原版工具比较内容差异。若普通游戏在合成交换链创建处出现新行为，继续让它们使用原版 GE。

## 本次验证记录

2026-12-21 的 `11.19-1` 使用 Wine 11.23、MinGW-w64 GCC 16.2.0、Meson 1.13.0 和 glslang 1.4.370.0。构建机未全局安装 MinGW，验证时将已核对的仓库包解压到临时目录并加入 PATH，因此这次 makepkg 跳过了 pacman 的构建依赖探测。配方仍完整声明工具链依赖，常规重建用上面的 `makepkg -Csf`。验证时比对了发行版和解包后的兼容工具目录，确认只有列出的三个文件不同。隔离接口测试及本机插件 220 帧测试均通过。

如果希望一起安装这三个相邻目录中的成品，先读两个桌面组件的冲突和回退说明。以下命令从本目录运行，会请求替换现有桌面组件。仅构建和验证时不需要执行。

```bash
sudo pacman -U "$(makepkg --packagelist)" \
  "$(cd ../niri-elite-amtoaer-v3 && makepkg --packagelist)" \
  "$(cd ../xwayland-satellite-amtoaer-v3 && makepkg --packagelist)"
```
