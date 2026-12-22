# proton-ge-gogh

这是为 Steam 上 gogh（AppID `3213850`）的陪伴模式准备的独立兼容工具。使用普通 x86-64 目标，保留 GE 发行版的运行时，从源代码重建 64 位 Wine `dcomp.dll`、`winewayland.so` 和 DXVK `dxgi.dll`、`d3d11.dll`。安装到 `/usr/share/steam/compatibilitytools.d/proton-ge-gogh`，Steam 标识为 `proton-ge-gogh`，显示名为 `GE-Proton11-19 (gogh)`。可以和原版 GE 共存。没有修改游戏目录或重新分发游戏插件。

从 `11.19-12` 起，定制的 DirectComposition 接口和 DXGI 窗口绑定只对 `gogh.exe` 启用。其他进程保留 GE 的合成交换链默认行为。若游戏将来更名，需要一起调整 `0002`、`0003`、`0005`、`0010`、`0011` 和 `0012` 的进程名检查。

## 使用和回退

在本目录中可用 `sudo pacman -U "$(makepkg --packagelist)"` 安装已构建的包。若已安装旧包 `ge-proton-amtoaer`，pacman 会提示移除旧包。

从 `11.19-13` 起，包名和 Steam 工具标识都改为 `proton-ge-gogh`。安装后彻底退出并重启 Steam，在 gogh 的属性中选择 `GE-Proton11-19 (gogh)`。从旧版迁移时也要重新选择，原有启动选项可沿用。默认路径无需修改 niri 窗口规则。

**建议仅为 gogh 关闭 Steam 叠加层**，尤其是游戏加载期间调整窗口大小会卡住时。在 Steam 库中右键点击 gogh，进入「属性 → 通用」，关闭「在游戏中启用 Steam 界面」，然后重开游戏。这样可以排除叠加层对窗口切换的干扰。无需更改 Steam 全局设置，也不影响下文的 Wayland `overlay` 层级。

### 原生 Wayland 陪伴层和动态输入区（实验）

```text
PROTON_ENABLE_WAYLAND=1 %command%
```

从 `11.19-18` 起，只需显式启用 Wayland。Wine 和 DXVK 在 `gogh.exe` 实际使用 `winewayland.drv` 时默认启用下列选项。已有的 `=1` 启动项仍然可用。其他进程和 X11 路径保留原有默认值。

| 启动项覆盖 | 效果 |
| --- | --- |
| `GOGH_WAYLAND_DAMAGE=0` | 关闭[增量呈现](#增量呈现)，保留透明度和点击穿透。 |
| `GOGH_WAYLAND_LAYER_SHELL=0` | 改用普通窗口，保留动态输入区。建议将窗口设为浮动。 |
| `GOGH_WAYLAND_ALPHA_INPUT=0` | 关闭动态输入区、陪伴层、室友坐标修正和增量呈现。 |
| `GOGH_SINGLE_LAYER=0` | 恢复插件的双窗口路径，关闭依赖单层的功能。 |
| `WINE_LAYERED_OVERLAY_ALPHA=0` | 关闭分层透明合成和单层路径，仅用于排查问题。 |
| `WAYLANDDRV_FOCUS_LOSS=0` | 禁止按鼠标位置切换 Wine 前后台状态。 |

进入陪伴模式时，Wine 把 Unity 主窗口切换为 `gogh-companion` 图层。角色跟随所在的显示器，在该显示器的工作区之间切换时保持可见。点击角色可直接互动，透明处的点击交给下方窗口。图层不申请键盘焦点，不占用工作区，也不需要 xwayland-satellite。退出陪伴模式后恢复普通窗口。

从 `11.19-8` 开始，默认使用 Top 层。需要切换时，在 Steam 启动选项的 `%command%` 前加上对应变量，完全退出并重新打开 gogh 即可。

| 启动选项 | niri 中的表现 |
| --- | --- |
| `GOGH_WAYLAND_LAYER=top`（默认） | 角色显示在普通窗口上方。全屏应用会盖住角色，退出全屏后角色重新出现。 |
| `GOGH_WAYLAND_LAYER=overlay` | 角色在全屏应用上方仍可见、可点击。 |

取值不区分大小写，未设置或无法识别时使用 Top。`GOGH_WAYLAND_LAYER_SHELL=0` 优先关闭图层。两个窗口同属 Top 时，layer-shell 协议不保证它们的前后顺序。当前 niri 的 `layer-rule` 可以按层级匹配，没有同层 `z-index` 设置。

用 `niri msg -j layers | jq '.[] | select(.namespace == "gogh-companion")'` 检查状态。预期只有一条记录，`layer` 为所选的 `Top` 或 `Overlay`，`keyboard_interactivity` 为 `None`。进入陪伴模式前的普通窗口位置不会变成图层边距。图层从目标显示器的左上角绘制，保留应用请求的画布大小。角色在画布内的具体位置由 gogh 决定。

鼠标停在角色上时，检查菜单是否展开。移到菜单上应能操作，移到透明处应能自动收起。可以在不同工作区分别拖动角色，确认边缘完整，松开后原位置可以点击下方应用，新位置能直接响应第一次点击。退出陪伴模式后，检查图层记录消失、主界面可以正常点击。

若需比较原来的浮窗行为，在 `%command%` 前加 `GOGH_WAYLAND_LAYER_SHELL=0` 并重启游戏。合成器缺少 `zwlr_layer_shell_v1` 时也会使用普通窗口。此时请将陪伴窗口设为浮窗。透明处能否点击下方应用取决于合成器如何处理浮窗输入区。部分版本的 niri 会优先激活浮窗，遇到此问题建议保留默认的 layer-shell。仅普通窗口路径会把铺满显示器的陪伴窗口下沿收进 2 像素以避免自动全屏。游戏在创建合成目标前就可能先要求全屏，切换时仍可能短暂闪黑。

从 `11.19-11` 起，启用动态输入区后，Wine 会在陪伴窗口的父表面保持全透明时单独提交鼠标轮廓，避免角色的细微动作反复刷新整张父表面。图层和普通浮窗都可使用，无需额外开关。即使关闭增量呈现或显卡驱动缺少相应 Vulkan 扩展，这项优化也能生效。

### 多人房间的室友位置和拖动

从 `11.19-16` 起，使用上面的原生 Wayland 启动项即可从普通小窗进入陪伴模式，无需先把窗口放大或拖到右下角。关闭 layer-shell 后，启用单层和动态输入区的浮窗也使用这项修正。

gogh 在切换到陪伴画布之前就读取普通窗口的客户区位置。若客户区下沿离工作区底部较远，右下角的室友可能只露出一小部分，甚至完全落在画布外。Wine 现在为带标题栏的 Unity 主窗口选择一个虚拟纵坐标，让客户区下沿与当前显示器的工作区底部对齐。调整大小或重新聚焦时会重新计算。桌面上的窗口位置仍由合成器决定，窗口宽高、陪伴层边距和角色拖动位置保持原有处理。

验证时，在同一多人房间开启「显示室友」，缩小普通窗口，切走焦点再切回来，然后进入陪伴模式。先不要点击右下角，检查室友首次出现时是否完整。退出陪伴模式后换一个小窗尺寸再试一次。

从 `11.19-17` 起，鼠标悬停在室友身上后，可以越过透明空隙去拖动上方的六点按钮。离开角色后，Wine 会保留游戏读到的最后一个鼠标位置约 250 毫秒。在此期间移入按钮或其他角色就会取消这次离开。停在空隙或移到桌面上超过这段时间，悬停控件仍会收起。空隙一直可以点穿。这个处理随动态输入区启用，也适用于浮窗，无需额外设置。

### VSync 和窗口切换

从 `11.19-15` 起，在 `PROTON_ENABLE_WAYLAND=1` 下，gogh 的普通窗口和陪伴窗口都会处理持续取不到交换链图像的情况。直接在游戏里开启 VSync 即可。若试过强制 Mailbox 的启动项，请移除 `dxgi.syncInterval = 0` 和 `dxvk.tearFree = True` 这两项覆盖设置。

短暂超时会重试。同一交换链连续 4 次取图超时后，下次取图会重建 Vulkan 表面和 Wayland 子表面，首帧完整刷新。角色可能短暂消失。打开 `PROTON_LOG=1` 后，可搜索 `Gogh: acquire stalled` 确认是否触发了恢复。恢复需要游戏继续调用 `Present`，无法处理驱动在队列提交或 GPU 同步栅栏内卡住的情况。

### 前后台帧率

从 `11.19-14` 起，Top 和 Overlay 陪伴层默认按鼠标所在位置切换 Wine 内部的前后台状态。鼠标移到角色或菜单上就进入前台，无需先点击。移到透明处或离开图层后，等待约 250 毫秒再切到后台。在这段时间内移回角色或菜单会取消切换。拖动或捕获鼠标期间保留当前状态，下层应用仍可接收键盘输入。

帧率由 gogh 的「帧率」设置控制。可用前台 60 FPS、后台 15 FPS 验证。若后台选择「与前台一致」，切换焦点也不会降帧。启动项无需增加变量。显式设置 `WAYLANDDRV_FOCUS_LOSS=0` 会禁止这项切换。普通窗口和关闭 layer-shell 后的浮窗沿用 Wine 原有的焦点处理。

### 增量呈现

从 `11.19-18` 起，DXVK 默认在原生 Wayland 陪伴模式下告诉合成器哪些位置需要刷新。普通房间继续使用原有呈现方式。若遇到拖影、卡顿或耗电增加，可用下面这行启动项关闭增量呈现并重开游戏。

```text
PROTON_ENABLE_WAYLAND=1 GOGH_WAYLAND_DAMAGE=0 %command%
```

驱动不支持 `VK_KHR_incremental_present` 或 DXVK 的 HUD 正在显示内容时，DXVK 会自动回退到普通呈现。陪伴层、点击穿透和透明父表面的刷新优化仍然生效。

增量呈现可以减少桌面合成的更新面积。游戏仍绘制完整画面，DXVK 仍做整帧输出，还需要每帧计算掩码并等待结果。实际收益取决于驱动、合成器和下方窗口的更新频率。打开 `PROTON_LOG=1` 后，`Gogh: incremental present hint` 表示 DXVK 生成了局部更新矩形。驱动可以忽略提示。

多人同屏时，同一画布上的角色共用一张掩码。鼠标按块命中各自的轮廓，角色之间的透明空隙仍可穿透。呈现使用一个覆盖前后两帧所有角色和菜单的矩形。角色移动或离开时会刷新旧位置，角色相距较远时也会刷新中间的空白，能节省的合成开销相应减少。

### 回退

若新版本只在单层模式下不显示人物，在 `%command%` 前追加 `GOGH_SINGLE_LAYER=0`，重新启动游戏比较两层呈现。需要完全回退时，在 Steam 里切回原版 GE，移除本包专用启动项。确认没有游戏再使用这个工具后，可用 `sudo pacman -R proton-ge-gogh` 卸载通过 pacman 安装的版本。不需要删除 compatdata、存档或整个前缀。

## 源码基线

| 组件 | 来源与固定版本 |
| --- | --- |
| 官方兼容工具 | [GE-Proton11-19](https://github.com/GloriousEggroll/proton-ge-custom/releases/tag/GE-Proton11-19) 的 `GE-Proton11-19-x86_64.tar.gz` |
| GE 的 Wine 补丁 | [同标签源码归档](https://github.com/GloriousEggroll/proton-ge-custom/tree/ba902ccae8f8a56cce149154490078c8f0b780be/patches) 中的 `patches` 目录，提交 `ba902ccae8f8a56cce149154490078c8f0b780be` |
| Wine | [ValveSoftware/wine](https://github.com/ValveSoftware/wine/tree/7f082c6bc0fefc57c20b6081f65046a22ee8441e) 的 `7f082c6bc0fefc57c20b6081f65046a22ee8441e` |
| DXVK | [doitsujin/dxvk](https://github.com/doitsujin/dxvk/tree/167f9de161a4f1b71a5e53f6202ac3d241952ae1) 的 `167f9de161a4f1b71a5e53f6202ac3d241952ae1` |
| DXVK 子模块 | `_directx`、`_spirv`、`_vulkan`、`_dxbc`、`_display` 取自上述 DXVK 提交的 gitlink，完整 SHA 在 PKGBUILD 中。dxbc-spirv 与父项目共用 SPIRV-Headers |

归档、本地补丁和提取脚本都有 SHA-256。构建不读取本机已安装的 GE 文件。发行版的 `ntdll.so`、`win32u.so`、32 位 DLL 和 Steam 运行时选择保持不变。兼容工具目录内只有 `compatibilitytool.vdf` 和以下四个文件的内容发生变化。

- `files/lib/wine/x86_64-windows/dcomp.dll`
- `files/lib/wine/dxvk/x86_64-windows/dxgi.dll`
- `files/lib/wine/dxvk/x86_64-windows/d3d11.dll`
- `files/lib/wine/x86_64-unix/winewayland.so`

[ge-wayland.py](ge-wayland.py) 按 GE 的准备顺序提取 Wayland 驱动及相关头文件、服务器协议、Vulkan 生成器和键盘组合键检测的补丁。配方校验提取结果，重新生成协议头文件，只编译 Unix 侧驱动并链接发行版的运行库。该驱动使用 Wine 私有接口，请勿跨版本替换。

构建时会将生成的每个请求编号与 GE 发行版 `wineserver` 中的处理函数逐个核对。即使是手柄补丁也可能改变后续请求的编号。漏掉 `proton-ds5-haptic` 里的两条定义会让驱动无法取回复杂窗口区域对应的画面，此时 niri 仍可能列出图层。更新 GE 后若校验失败，先检查 `server/protocol.def` 的补丁顺序和发行版的符号表。

## 补丁如何配合

[PKGBUILD](PKGBUILD) 中的 `source` 是补丁顺序的唯一来源。`prepare()` 先恢复 GE 的 Wine 基线，再按文件名选择 Wine 或 DXVK 源码树。下表的旧编号对应 `11.19-11`。

| 补丁 | 旧编号 | 职责 |
| --- | --- | --- |
| [0001 · DXVK 基线](0001-dxvk-ge-proton.patch) | 01 | 合并 [GE 准备脚本](https://github.com/GloriousEggroll/proton-ge-custom/blob/GE-Proton11-19/patches/protonprep-valve-staging.sh) 的 10 份 DXVK 源码变更，保留上游分层透明处理。 |
| [0002 · DXGI 目标绑定](0002-dxvk-bind-composition-target.patch) | 02 | 对 gogh 延迟创建合成表面。目标尚未绑定时返回 `DXGI_STATUS_OCCLUDED`。其他程序沿用原版配置和占位窗口。 |
| [0003 · Wine DirectComposition](0003-wine-dcomp-target.patch) | 03 | 实现插件使用的单根视觉对象和单目标，校验对象所属设备，同步替换内容和 `Commit`。 |
| [0004 · 单层与模式标记](0004-wine-gogh-single-layer.patch) | 04、05 | 隐藏插件的 `ChambrDesktopCompositionWindow`。在原生 Wayland 动态输入模式下为同进程的 Unity 主窗口分配本次激活标识。退出时核对标识、移除属性并通知窗口线程。 |
| [0005 · Wine Wayland 陪伴层](0005-wine-gogh-layer-shell.patch) | 09、11 | 从目标显示器原点定位 Top 或 Overlay 层，保留 Vulkan 子表面，解除鼠标约束。用 `AMUR.gogh.pointer` 记录指针进入的陪伴层激活标识，离开时立即清除。需要更新 Wine 的鼠标位置时优先选透明的角落，四角都被占用时从透明间隙选点。 |
| [0006 · D3D11 掩码](0006-dxvk-gogh-gpu-mask.patch) | 12 的 GPU 部分 | 计算着色器将每个 8×8 块压为一个字节，四块打包进一个 RGBA8_UINT 元素。3839×2160 画面每次回读 480×270 字节。 |
| [0007 · DXGI 动态命中](0007-dxvk-gogh-alpha-input.patch) | 06、07、08、10 和采样接口 | 在窗口线程更新 `SetWindowRgn`，屏蔽插件反复设置的整窗穿透。根据陪伴层的指针标识切换 Wine 前后台。左键按住时临时撤掉形状以保留连续拖动。只有普通窗口回退才缩短高度。 |
| [0008 · 增量呈现](0008-dxvk-gogh-incremental-present.patch) | 13 的呈现部分 | 根据相邻两帧的非零内容生成局部刷新提示，采用相同的私有掩码接口。可单独移除此补丁。 |
| [0009 · Wine 输入区提交](0009-wine-gogh-input-commit.patch) | 14 | 满足条件时只提交父表面的鼠标命中区，避免重复提交透明缓冲区。可独立于增量呈现使用。 |
| [0010 · DXVK 呈现恢复](0010-dxvk-gogh-wayland-recovery.patch) | 新增 | 在原生 Wayland 的 gogh 进程中默认请求每像素透明合成。单次取图和呈现反馈的超时均设为 250 毫秒。保留原有同步间隔、呈现模式和 GPU 栅栏等待。持续取图超时后由应用线程发起重建。 |
| [0011 · Wine Vulkan 子表面](0011-wine-gogh-fresh-vulkan-surface.patch) | 新增 | 仅对 `gogh.exe` 禁用 Wine Wayland 跨 Vulkan 表面的客户端缓存，让 `0010` 重建时得到新的 `wl_surface`。正常切换角色或只重建交换链仍可沿用原来的子表面。 |
| [0012 · Wine 室友布局](0012-wine-gogh-room-layout.patch) | 新增 | 在收到显示器、焦点或尺寸变化时对齐普通窗口的客户区下沿。按 Wine 的物理像素计算，保留显示器原点和标题栏高度。处理延迟消息前重查窗口状态，跳过已切换的陪伴窗口。 |
| [0013 · Wine 悬停控件](0013-wine-gogh-hover-gap.patch) | 新增 | 在 Wayland 事件循环中延迟 250 毫秒发送模拟的鼠标移出事件。重新进入时取消，超时后核对本次陪伴模式的激活标识。保留原有的透明输入区和前后台切换逻辑。 |

### 接口与回退条件

- **目标绑定**沿用 [Zhiyi Zhang 的 DirectComposition 原型](https://list.winehq.org/hyperkitty/list/wine-devel@list.winehq.org/message/OMIIVWXQAWX7HEEEFIW4U4PCBGY3CXWT/) 和 DXVK 的 `3c4c6899`。Wine 的 `Commit` 通过私有 GUID `8b085368-525e-4560-89fb-b8d89a4237c1` 传递 HWND。DXGI 首次取得有效目标后绑定。该实现没有通用视觉树、动画、特效和任意重新绑定支持。
- **模式切换**由 `AMUR.gogh.alpha.target` 标记。Wine 成功创建图层才设置 `AMUR.gogh.layer`。DXGI 在应用输入区前检查实际角色，退出时通过 `AMUR.gogh.alpha.update` 唤醒窗口线程，恢复之前的输入区和透明样式。互相配套的补丁是 `0004`、`0005`、`0007`。
- **输入和呈现**共用一个字节。最低位表示块内至少一个像素的 Alpha 达到 16/255。启用增量呈现时，第二位标记任意 RGBA 通道非零的块，保留淡阴影。D3D11 提交命令后等待当前帧掩码，每 32×8 像素读四个标记，合并前后两帧的包围盒，向外留两像素并裁到画布内。连续两帧为空时提示 1×1。首次采样、缺帧、尺寸不符、HUD 开启或没有 `VK_KHR_incremental_present` 时按整帧呈现。
- **透明父表面**即使收到 `SetWindowRgn(..., FALSE)`，仍可能被 Wine 标成整窗需要刷新。只有 GDI 可见区域为空、同一父表面成功提交过全透明缓冲区、Vulkan 子表面已挂接和呈现、没有其他绘制需要处理时，驱动才单独提交输入区。重建、初次映射和可见 GDI 内容仍走完整流程。

DXGI 在 `Present` 前检查输入区采样间隔，两次输入采样至少相隔 80 毫秒。后续帧用 `DO_NOT_WAIT` 尝试读取结果。只处理非多重采样的 RGBA8 或 BGRA8（UNORM 和 sRGB）。CPU 将命中的相邻块按行合并，超过 4096 个矩形时对相邻块取并集，逐次加倍块尺寸。全透明时提交空区域。采样依赖游戏持续呈现，松手时最近一次采样可能落后于角色位置，下一次更新会校正。边缘可能多出少量可点击区域。

使用原有启动项即可。打开 `PROTON_LOG=1` 后，搜索 `Gogh: sampling alpha input`。日志中的 `GPU 8x8 mask` 表示选用了计算着色器。若私有 D3D11 接口、掩码缓冲区格式或计算管线不可用，DXGI 会退回整帧复制和 CPU 扫描，日志会出现 `CPU fallback` 或 `GPU alpha mask unavailable`。若游戏的后缓冲区本身不符合上述格式，动态输入区会停用。成功调用 `ResizeBuffers` 后会重新检测。

## 干净构建与隔离验证

以普通用户使用 Arch 的 `base-devel`。构建依赖中的系统 Wine 提供 `winegcc` 和 `winebuild`。构建时另需 MinGW-w64 GCC 工具链、Clang、Meson、Ninja、glslang、hwdata、Perl、libglvnd、Wayland 和 libxkbcommon。`-s` 让 pacman 补齐缺少的构建依赖。`-C` 会清理旧源码目录，先保存手改源码。`-f` 允许覆盖同版成品。保持 MinGW 的默认 x86-64 指令集和 `-O2`。交叉编译时清空宿主 C/C++ 和链接参数，以免把 Linux 的 `-Wl,-z` 或 `-march=native` 传给 Windows 工具链。DXVK 此版在 MinGW GCC 下明确拒绝 AVX，原因见 [util_bit.h](https://github.com/doitsujin/dxvk/blob/167f9de161a4f1b71a5e53f6202ac3d241952ae1/src/util/util_bit.h#L13-L17)。

```bash
makepkg -f --verifysource
makepkg -Csf
root=$(mktemp -d)
bsdtar -xf "$(makepkg --packagelist)" -C "$root"
tool="$root/usr/share/steam/compatibilitytools.d/proton-ge-gogh"
grep -F '"proton-ge-gogh"' "$tool/compatibilitytool.vdf"
grep -F '"display_name" "GE-Proton11-19 (gogh)"' "$tool/compatibilitytool.vdf"
```

`check()` 核对原版布局、三个 PE32+ 文件和 `DCompositionCreateDevice2`、`CreateDXGIFactory2`、`D3D11CreateDeviceAndSwapChain` 导出，并检查 Unix 驱动的入口及其与 GE 运行库的动态链接。

### 原生 Wayland 的失焦点击和拖动测试

测试需要支持 layer-shell 的 niri、dbus、zenity、jq、Xvfb、libX11、libxtst、Vulkan loader 和 Mesa Lavapipe。默认 ICD 文件为 `/usr/share/vulkan/icd.d/lvp_icd.x86_64.json`，可用 `VK_DRIVER_FILES` 指向另一份可用的 ICD 文件。另需本机游戏的 `DesktopCompositionWin.dll` 和同目录下的 `LibUniWinC.dll`。以下示例使用默认 Steam 库，沿用上面的 `tool`。

```bash
plugin=("$HOME"/.local/share/Steam/steamapps/common/gogh*/gogh_Data/Plugins/x86_64/DesktopCompositionWin.dll)
GE_TEST_DEFAULTS=1 dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1
dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1
dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1.6
GE_TEST_VSYNC=1 dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1.6
GE_TEST_ROOM=1 GE_TEST_HANDLE=1 GE_TEST_VSYNC=1 dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1.6 4k
GOGH_WAYLAND_LAYER=overlay dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1.6
dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1.6 small
GOGH_WAYLAND_LAYER_SHELL=0 dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1.6
# 4K 需要较多资源。可用 VK_DRIVER_FILES 选择硬件驱动。
DXVK_FRAME_RATE=15 dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1.6 4k
GOGH_WAYLAND_DAMAGE=0 GE_TEST_MASK=1 DXVK_FRAME_RATE=15 dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1.6 4k
# 核对双角色移动、消失时的更新矩形和父表面的输入提交。
GE_TEST_VSYNC=1 GE_TEST_MASK=1 DXVK_FRAME_RATE=15 dbus-run-session -- bash tests/wayland.sh "$tool" "${plugin[0]}" 1.6 4k
```

`GE_TEST_DEFAULTS=1` 只检查默认值和进程隔离。测试清除透明合成、单层、动态输入和增量呈现的环境变量，先检查默认行为，再分别关闭动态输入、单层和透明合成，最后将同一程序改名为 `control.exe`，确认它保留 GE 的行为。

常规交互测试只设置 `PROTON_ENABLE_WAYLAND=1`，从启动命令继承其他功能开关。脚本核对前缀中的 DComp 和两份 DXVK DLL。常规测试中，若掩码采样意外回退到 CPU，测试会报错。指定 `GE_TEST_MASK=1` 时，`4k` 图层测试使用 3839×2157 的画布。默认 `monitor` 测试把宽度减少 17 像素，在 1280×800 输出上会得到 158 列有效标记和两个填充字节。程序将实际窗口区域与 CPU 扫描结果逐一比对，覆盖 Alpha 15 和 16 的分界、右下角的残块和超过矩形上限的棋盘图。

脚本在独立 Xvfb 上运行嵌套 niri，关闭其中的 xwayland-satellite。Xvfb 只负责承载 niri 和模拟鼠标，测试程序通过 `winewayland.drv` 连接 niri。程序加载两个本机插件，反复请求整窗穿透。默认在创建合成目标前让模拟 Unity 窗口铺满显示器，采样开始后再次请求相同尺寸。第二轮故意把窗口移到 `(35,60)`，核对图层在屏幕上的像素位置与程序收到的鼠标坐标。`small` 测试 320×240 小窗，`4k` 把嵌套输出调整为 3840×2160。

`GE_TEST_ROOM=1` 在每轮创建合成目标前，先把主窗口改成带标题栏的普通小窗，调整大小后在它和下层窗口间切换焦点。测试用 `GetClientRect`、`ClientToScreen` 和 `GetMonitorInfoW` 检查客户区下沿与工作区底部的差值。4K 输出使用 2026×1268 的客户区，其他测试输出使用 560×348。两轮共六次读数都应为 `gap=0`。使用 `monitor` 或 `4k`，保留默认的焦点处理。

`GE_TEST_HANDLE=1` 把第二轮的慢拖起点改到角色上方的悬停按钮。鼠标在透明空隙停留 150 毫秒，再移入按钮并等待 350 毫秒才按下。脚本检查空隙不属于命中区，按钮在按下前始终可见，按下位置为 `(80,24)`，并且能拖到 `(240,120)` 再松开。

启用图层时，先检查 niri 报告的层级和键盘交互，再将下方窗口切到全屏并恢复。脚本对同一位置取样，确认 Top 在全屏期间被遮挡，Overlay 始终可见。

默认测试还会比对模拟窗口的 `WM_ACTIVATEAPP`、`GetForegroundWindow()` 和 `GetFocus()`。首次进入时鼠标在外应切到后台，悬停在角色和菜单上应回到前台，移出后和拖动结束再移出时应回到后台。检查这些状态时，niri 的焦点应留在下层窗口。

第一轮从 `(80,120)` 快速拖到 `(240,120)`，窗口不调用 `SetCapture`。第二轮用带透明缺口的角色触发 `COMPLEXREGION`，切到工作区 2 慢拖并测试 Win32 鼠标捕获。回到工作区 1 后，核对松键位置、原位置穿透和新位置首次点击。浮窗回退测试会先切回原工作区再拖动。

每轮先悬停展开模拟菜单，移入菜单后再移到透明处。脚本检查 `GetCursorPos` 对应的命中状态、`WM_MOUSELEAVE`、菜单像素和输入区是否在点击前恢复。随后从嵌套 niri 的合成画面取样，检查角色是否可见、拖动时上中下三行的宽度是否稳定。下层窗口应收到 6 次点击，其中 2 次穿过拖动前后的透明缺口。退出陪伴模式后还要恢复窗口区域和普通窗口角色。可在脚本打印的临时目录查看 `result.log`、`layers.log`、`background.log` 和 `steam-0.log`。

测试使用模拟的 Unity 窗口，默认采用软件渲染。真实游戏仍需检查角色边缘、画布内的位置和退出后重新进入陪伴模式时的表现。

### FIFO 停顿与恢复测试

`GE_TEST_VSYNC=1` 让模拟窗口在进入陪伴模式前、陪伴期间和退出后都调用 `Present(1, 0)`。放大普通窗口时还会调用 `ResizeBuffers`。脚本核对 FIFO 呈现模式，并检查正常操作期间没有触发超时恢复。

要主动模拟一次停顿，需要支持 `wp_fifo_v1` 的嵌套合成器和使用该协议的驱动。以下命令使用构建后保留的 Wine 源码树和上面解包的兼容工具，按实际 `BUILDDIR` 调整 `src` 路径。[测试补丁](tests/wayland-stall.patch) 只应用到临时副本，不参与打包。

```bash
probe=$(mktemp -d)
cp -a --reflink=auto "$tool" "$probe/tool"
cp -a --reflink=auto src/wine-7f082c6bc0fefc57c20b6081f65046a22ee8441e "$probe/wine"
patch -Np1 --fuzz=0 -d "$probe/wine" < tests/wayland-stall.patch
make -C "$probe/wine" -j6 -o dlls/ntdll/ntdll.so -o dlls/win32u/win32u.so dlls/winewayland.drv/winewayland.so
install -m755 "$probe/wine/dlls/winewayland.drv/winewayland.so" "$probe/tool/files/lib/wine/x86_64-unix/"
for stage in resize layer; do
  GE_TEST_STALL="$stage" VK_DRIVER_FILES=/usr/share/vulkan/icd.d/nvidia_icd.json \
    dbus-run-session -- bash tests/wayland.sh "$probe/tool" "${plugin[0]}" 1.6
done
```

测试驱动让普通窗口（`resize`）或陪伴层（`layer`）的第一个 Vulkan 子表面保持未挂接状态。Vulkan 仍由本机驱动处理。两次测试各自要求观察到 FIFO 屏障和恰好一次恢复，并继续检查角色像素、透明背景、悬停、拖动和退出后重新进入。

### 进程隔离与回退测试

`bash tests/smoke.sh "$tool"` 用 Xvfb 分别以 `smoke.exe` 和 `gogh.exe` 运行同一个最小测试程序。前者验证 GE 默认拒绝创建合成交换链和显式启用占位窗口。后者验证绑定前的返回值、跨设备视觉对象、重复绑定和两次创建释放。附加 `"${plugin[0]}"` 可以另测旧版 X11 的插件窗口和透明像素，需 libXext 和 libXcomposite。测试专用的 `gogh.exe` 在临时目录编译，实际游戏不参与运行。

`GE_TEST_MASK=1` 会逐步检查两个角色分开、移动、消失后的命中区。关闭增量呈现时，还用四个角都有可点击内容的画面检查悬停菜单是否收起。开启时则核对 Vulkan 子表面的更新矩形和父表面提交，后者不应随着每次命中区变化重绑缓冲区。

要强制验证缺少私有接口时的 CPU 回退，用同版本 GE 原包中的 `d3d11.dll` 构造临时测试副本。下例的 `ge` 应指向原版兼容工具根目录。

```bash
cpu=$(mktemp -d)
cp -a "$tool/." "$cpu/"
dll=files/lib/wine/dxvk/x86_64-windows/d3d11.dll
cp -L "$ge/$dll" "$cpu/$dll"
GE_TEST_CPU_FALLBACK=1 WINE_LAYERED_OVERLAY_ALPHA=1 GE_TEST_MASK=1 DXVK_FRAME_RATE=15 \
  dbus-run-session -- bash tests/wayland.sh "$cpu" "${plugin[0]}" 1.6
```

原版 `d3d11.dll` 没有 gogh 的透明合成默认值，测试时需显式指定 `WINE_LAYERED_OVERLAY_ALPHA=1`。`GE_TEST_CPU_FALLBACK=1` 只改变测试断言。脚本会确认 DXGI 确实记录了 CPU 回退，且 D3D11 没有产生增量呈现提示。

## 更新或重打补丁

1. 在 [GE 发布页](https://github.com/GloriousEggroll/proton-ge-custom/releases/latest) 核对新标签、Linux x86-64 资产名和发布校验值，调整 `pkgver` 和 `_tag` 换算。换版重置 `pkgrel=1`，仅修改本地补丁时递增 `pkgrel`。再次确认 VDF 格式、工具目录、三处 DLL 和 Unix 驱动路径。
2. 在临时 GE 源码仓库用 `git ls-tree 新标签 wine dxvk` 取得子模块 SHA。在对应 DXVK 仓库运行 `git ls-tree -r 新提交 | grep '^160000'` 并检查 `.gitmodules`，同步所有子模块归档和目录。不要混用其他 GE 版的 D3D11 与 DXGI。确认新的 GE Wine 准备步骤是否额外修改 `dlls/dcomp` 或相关头文件。
3. 用干净的 DXVK 临时树做基线。逐条核对新版 `patches/protonprep-valve-staging.sh` 中的 DXVK 段，在临时树手动依序应用对应的 GE 补丁。**只执行相关补丁步骤**，整个上游脚本会清理子模块工作区。检查 `git diff --stat`，若改到子模块，需要单独导出子模块的差异。用 `git diff --binary` 重建 `0001`，更新补丁头和顺序，再提交临时基线。确认 GE 本身已合入的改动没有重复应用。
4. 在 GE 的 DXVK 基线上按 `source` 的顺序应用剩余的 `-dxvk-` 补丁。在干净的 Wine 源码上先应用 `ge-wayland.py` 提取的差异，核对协议表和合并补丁校验值，再按同样方式应用 `-wine-` 补丁。每层先用 `git apply --check` 检查，修改后用 `git add` 纳入新增文件，再用 `git diff --cached --check` 和 `git -c diff.suppressBlankEmpty=true diff --cached --binary` 校验、导出差异，保留来源说明。每层之间提交临时基线。如果新版 GE 已支持所需的 DComp 功能，同时复核 `0002` 和 `0003`，再检查单层和模式标记依赖。

5. 核对下载来源与补丁差异后，在包目录运行 `updpkgsums` 和 `makepkg --printsrcinfo > .SRCINFO`。前者由 `pacman-contrib` 提供。清洁重建，运行原生 Wayland 隔离测试，并与原版工具比较内容差异。若普通游戏在合成交换链创建处出现新行为，继续让它们使用原版 GE。

## 本次验证记录

2026-12-23 的 `11.19-18` 使用临时 MinGW 工具链，跳过 pacman 构建依赖探测，通过源码校验、干净构建、323 个 Wine 请求编号核对和 `check()`。首次打包时 libfakeroot 报告一次 `payload not recognized`。重新打包时未复现，两份包的安装文件内容、权限和归属一致。与 GE 原版相比，兼容工具目录内的差异限于 VDF、DComp、Wine Wayland 驱动和两份 DXVK DLL。

嵌套 niri 下，省略各项功能开关的 `gogh.exe`、逐项指定 `=0` 和改名为 `control.exe` 的对照均通过。4K、160% 缩放、15 FPS 上限和 VSync 下，默认 Top 层通过前后台切换、悬停按钮拖动、点击穿透和双角色增量呈现测试，六次室友布局的底部偏差均为 0。另测了关闭增量呈现的 Overlay、沿用旧启动项的浮窗和缺少私有接口时的 CPU 回退。NVIDIA 驱动下，普通窗口缩放和进入陪伴层的 FIFO 停顿测试各触发一次恢复。这些测试使用模拟窗口，未覆盖真实游戏中的 Steam 叠加层。

2026-12-23 的 `11.19-17` 通过源码校验、干净构建、323 个 Wine 请求编号核对、`check()` 和进程隔离测试。使用临时 MinGW 工具链，跳过 pacman 构建依赖探测。解包后与 GE 原版相比，差异限于 VDF、DComp、Wine Wayland 驱动和两份 DXVK DLL。

在嵌套 niri 和 Lavapipe 下，`11.19-16` 的模拟悬停按钮在指针经过空隙时消失。`11.19-17` 解包后使用 Top、4K、160% 缩放、15 FPS 上限、VSync 和增量呈现。指针跨过空隙进入按钮，停留 350 毫秒后仍能按下并完成拖动。两轮菜单移出收起、双角色命中、透明处穿透和工作区切换均通过，六次客户区底部偏差均为 0。同一驱动还通过关闭前后台切换的 Overlay 和 100% 缩放的浮窗测试。测试使用本机插件和模拟 Unity 窗口，实际多人房间的六点按钮仍需在游戏中验证。

2026-12-23 的 `11.19-16` 通过源码校验、干净构建、323 个 Wine 请求编号核对和 `check()`。使用临时 MinGW 工具链，跳过 pacman 构建依赖探测。在嵌套 niri 的 4K 输出和 160% 缩放下，`11.19-15` 的 2026×1268 客户区下沿比工作区底部高 862 像素。`11.19-16` 解包后重复两轮，缩放、失焦和重新聚焦后的六次读数均为 0。关闭动态输入、改用双层或换用其他程序名时，普通小窗保留原始坐标。

2026-12-23 的 `11.19-15` 通过源码校验、干净构建、323 个 Wine 请求编号核对和 `check()`。使用临时 MinGW 工具链，跳过 pacman 构建依赖探测。

在嵌套 niri 26.04-elite.1 和 NVIDIA 驱动下，模拟窗口开启 VSync，实际使用 FIFO。强制第一个陪伴子表面保持未挂接时，旧版反复等待约 3 秒，单独更新 DXVK 仍会复用失效的子表面。两个补丁一起使用时，普通窗口缩放和进入陪伴模式的故障测试各触发一次恢复，前后两次 FIFO 屏障请求相隔约 1.1 秒。恢复后两轮显示、鼠标交互及返回普通窗口的检查均通过。

正常使用 4K 输出、160% 缩放、15 FPS 上限和增量呈现时，双角色命中及刷新矩形检查通过，未触发超时恢复。测试使用实际插件和模拟 Unity 窗口，真实游戏中偶发黑屏的触发条件仍未确认。

2026-12-23 的 `11.19-14` 使用临时 MinGW 工具链，跳过 pacman 依赖探测，通过了源码校验、干净构建、323 个 Wine 请求编号核对、`check()` 和进程隔离测试。新版前后台测试在 `11.19-13` 上复现了指针在外时仍停留在前台的问题。新版在嵌套 niri、Lavapipe 下通过了 Top、Overlay、小画布以及 4K 输出、160% 缩放、15 FPS、增量呈现的测试。这里验证的是模拟 Unity 窗口的前后台状态，实际帧率仍需在游戏中核对。

2026-12-22 的 `11.19-13` 改名后通过了源码校验、干净构建和 `check()`。构建使用临时 MinGW 工具链，跳过了 pacman 的依赖探测。解包核对了新安装路径、Steam 标识、显示名和旧包替换关系。独立前缀中的进程隔离测试通过。

使用 Arch 官方仓库的 niri `26.04-2` 运行嵌套测试，关闭 xwayland-satellite。Top 层在 160% 缩放、Lavapipe 和增量呈现下通过了全屏遮挡、双角色命中、菜单收起、拖动、点击穿透和工作区切换测试。此轮使用本机插件和模拟窗口，未测试普通浮窗。

2026-12-22 的 `11.19-12` 将 14 份补丁整理为 9 份。临时 MinGW 工具链构建时跳过了 pacman 依赖检查。源码校验、干净构建、`check()` 和 323 个 Wine 请求编号核对均通过。逐一应用 GE 的 10 份 DXVK 补丁后，`src` 与 `0001` 的结果一致。GE 对示例 `dxvk.conf` 的注释改动不参与编译。解包后与原版 GE 比较了整个兼容工具目录，差异仅限 VDF、三个 DLL 和 Unix 驱动。

| 隔离测试 | 验证结果 |
| --- | --- |
| 普通进程与模拟 gogh | 原版默认行为、显式占位窗口、延迟绑定、跨设备检查和重复进入退出均通过。 |
| Top，NVIDIA，4K，160%，15 FPS | 双角色移动和消失后的命中区、父表面输入提交、Vulkan 更新矩形、淡阴影、快慢拖动、切换工作区均通过。 |
| Overlay，Lavapipe，160% | 全屏覆盖和四角都有可点击内容时的菜单收起均通过。 |
| 原版 GE D3D11，Lavapipe，160% | 日志确认回退到 CPU 扫描，双角色命中和点击穿透正常。 |
| 关闭 layer-shell，Lavapipe，100% | 在带浮窗输入区补丁的 niri 上，浮窗点击、拖动和退出恢复均通过。 |

以上使用临时前缀和模拟窗口验证，未测真实多人房间或游戏重启后的整卡占用。

<details>
<summary>11.19-11 及之前的验证记录与历史性能数据</summary>

2026-12-22 的 `11.19-11` 使用临时 MinGW 工具链，跳过 pacman 依赖探测，通过源码校验、干净构建和 `check()`。在嵌套 niri 的 4K、160% 缩放环境下，用 Lavapipe 测试开发构建，用 NVIDIA 显卡测试解包后的驱动，两次均通过。测试用两个独立色块模拟同一画布上的角色，逐次核对第二个角色移动、消失后的完整命中区域。再从 Wayland 日志定位 `gogh-companion` 的父表面和 Vulkan 子表面，确认旧位置和新位置均获刷新，父表面只提交输入区。另用 Lavapipe 在关闭增量呈现时验证了 Overlay 和普通浮窗回退。

独立隔离对照中，先呈现固定画面，停止 `Present` 后再调用 24 次 `SetWindowRgn`。旧版产生 24 次父表面整缓冲区更新，新版产生 24 次输入提交、0 次缓冲区绑定和 0 次整窗更新。连续呈现的另一组测试中，70 帧的局部呈现均保留，父表面的整窗更新从 35 次降为 0 次。该对照统计 Wayland 请求，无法据此直接换算整卡 GPU 利用率。

2026-12-22 的 `11.19-10` 通过源码校验、干净构建和 `check()`。使用临时目录中的 MinGW，跳过 pacman 依赖检查。普通版与独立计时版均通过 4K、160% 缩放、NVIDIA ICD、15 FPS 的嵌套 niri 测试。启用增量呈现时，3839×2157 的测试画布上，静止的 96×120 角色通过 Wayland 的 `damage_buffer` 更新 100×132。菜单旁 Alpha 为 1/255 的像素扩大了更新区域，仍不可点击。快慢拖动、工作区切换、全屏遮挡、悬停菜单收起和普通窗口恢复均通过。关闭开关后复测 1263×797，角色表面恢复整面更新。

2026-12-22 的 `11.19-9` 通过源码校验、干净构建和 `check()`。MinGW 从临时目录加载，构建跳过 pacman 依赖检查。嵌套 niri 使用 4K 输出、160% 缩放、NVIDIA ICD 和 15 FPS。普通版和独立计时版的 3839×2157 测试均通过，稀疏图案和棋盘图分别得到 2,025 个和 135 个矩形，与 CPU 参考结果一致。悬停菜单、快慢拖动、点击穿透、全屏遮挡和切换工作区均通过。1263×797 测试通过行尾填充检查。另配同版 GE 原始 D3D11 验证了整帧回退。

真实陪伴模式下，用独立计时版对比 `11.19-8` 和 `11.19-9`。RTX 4070 Ti SUPER、Top 层、3839×2160、15 FPS、关闭 VSync，两组均处于 P5，各 35 秒、525 帧、263 次采样。Alpha 采样命令的 GPU 均值从每次 10.550 ms 降至 0.169 ms，CPU 扫描和合并矩形从 2.819 ms 降至 0.305 ms。游戏进程内计时的 GPU 命令区间合计从每帧 7.642 ms 降至 2.493 ms。整卡平均利用率从 34.8% 降至 30.2%，平均功耗从 30.1 W 升至 32.1 W。整卡数据包含桌面合成和其他进程，单次结果不能代表其他机器或场景。计时补丁不随包发布。

2026-12-22 的 `11.19-8` 通过源码校验、干净构建、`check()` 和 323 个 Wine 请求的编号核对。MinGW 从临时目录加载，构建跳过 pacman 依赖检查。嵌套 niri 中，默认值、`top` 和无效值均得到 Top，`overlay` 与 `Overlay` 均得到 Overlay。下方窗口全屏时，只有 Top 上的角色被遮住，退出全屏后恢复。正式包在 4K、160% 缩放、NVIDIA ICD 和 15 FPS 下通过了 Top 测试。安装目录复测默认值时，悬停菜单、拖动、穿透、切换工作区和恢复普通窗口均通过。指定 `GOGH_WAYLAND_LAYER_SHELL=0` 时仍可回退到浮窗。

2026-12-22 的 `11.19-7` 通过源码校验、干净构建和 `check()`。MinGW 从临时目录加载，构建跳过 pacman 依赖检查。解包后核对了驱动与 GE wineserver 的 323 个请求。嵌套 niri 使用本机 gogh 插件和模拟 Unity 窗口。在同一悬停用例中，`11.19-6` 移开后直到第 1,000 帧菜单仍未消失，修复后 Overlay 和浮窗均能在点击前收起菜单。4K 输出、160% 缩放、NVIDIA ICD 和 `DXVK_FRAME_RATE=15` 下，屏幕下方的两轮菜单、快慢拖动、跨工作区点击穿透和普通窗口恢复均通过。安装目录另测了 100% 缩放小窗。真实游戏在 Overlay 下也已验证角色显示、点击、拖动和悬停菜单收起。

2026-12-22 的 `11.19-5` 通过源码校验、干净构建、`check()` 和发行包内容比对。MinGW 从临时目录加载，构建跳过 pacman 依赖检查。解包后在嵌套 niri 验证了 100% 缩放、160% 缩放小窗、160% 缩放的浮窗回退和 4K 输出。4K 使用 NVIDIA ICD、160% 缩放及 `DXVK_FRAME_RATE=15`，两次进入均保持 3840×2160，图层为 `Overlay`、键盘交互为 `None`。快拖和跨工作区慢拖的采样宽度均为 96 像素，下层收到四次透明处点击。此处只验证显示与交互。

2026-12-22 的 `11.19-4` 通过源码校验、干净构建和 `check()`。MinGW 从临时目录加载，构建时跳过了 pacman 的依赖检查。旧版 `11.19-3` 在无 Win32 鼠标捕获的快拖测试中收不到后续移动和松键，色块中心停在 `x=112`。新版在 100% 和 160% 缩放、320×240 小窗及 3840×2160 宿主的 160% 缩放下，快拖和慢拖均到达 `x=240`。从独立安装目录复测 4K 时，拖动期间三行采样的宽度均保持稳定，松开后原位置能点到下层。旧版在软件渲染下也没有测到色块缺边，测试结果只能确认拖动丢事件得到修复。

2026-12-22 的 `11.19-3` 在嵌套 niri 上复现了旧版小窗测试遗漏的问题。把模拟窗口铺满显示器后，`11.19-2` 请求了 `set_fullscreen` 和 `confine_pointer`，透明处采样为黑色。新版在 100% 和 160% 缩放下均能回到浮窗。将嵌套 niri 的宿主窗口调整到 3840×2160、缩放设为 160% 后，两轮都得到 3840×2158 的客户区，鼠标移出色块后可以点击下层。测试使用本机游戏插件、模拟 Unity 窗口和软件渲染，未覆盖真实游戏的所有切换时序。

2026-12-22 的 `11.19-2` 通过了源码校验、干净构建和 `check()`。MinGW 仍使用临时目录中的工具链。解包后与 GE 发行版比较，内容差异仍限于 VDF、DComp 和 DXGI。从独立安装目录运行原有的 X11 测试及新版 Wayland 测试，均通过。嵌套测试使用带浮窗输入区补丁的 niri-elite `26.04.elite.1-1`，分别以 100% 和 160% 缩放验证了失焦时的首次点击、透明区穿透、工作区往返以及两次进入和退出陪伴模式。这些结果来自模拟 Unity 窗口和本机游戏插件，尚未验证完整游戏。

2026-12-21 的 `11.19-1` 使用 Wine 11.23、MinGW-w64 GCC 16.2.0、Meson 1.13.0 和 glslang 1.4.370.0。构建机未全局安装 MinGW，验证时将已核对的仓库包解压到临时目录并加入 PATH，因此这次 makepkg 跳过了 pacman 的构建依赖探测。配方仍完整声明工具链依赖，常规重建用上面的 `makepkg -Csf`。验证时比对了发行版和解包后的兼容工具目录，确认当时只有 VDF、DComp 和 DXGI 三个文件不同。隔离接口测试及本机插件 220 帧测试均通过。

</details>
