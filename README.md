# AMUR

AMUR（Amtoaer's User Repository）收录我在 Arch Linux 上使用的自定义 PKGBUILD。点击包名可以查看补丁说明、构建步骤、测试方法和回退方式。

## 软件包

[`astral-game-bin`](astral-game-bin/README.md) 用于和异地好友通过虚拟局域网联机。可从应用菜单启动 Astral Game，也可直接打开 `astralgame://` 邀请链接。安装和升级时自动授予创建虚拟网卡所需的网络权限。与 `astral-game` 冲突。

[`niri-grid-v3`](niri-grid-v3/README.md) 在 niri 的网格总览中平铺显示当前工作区的窗口，方便从重叠的浮窗中找到目标，也能恢复最小化的窗口。摇动鼠标可临时放大光标。网格默认向 Dux Shell 报告总览状态，可沿用总览背景模糊设置。仅适用于支持 x86-64-v3 的 CPU，与其他提供 `niri` 的包冲突。

[`proton-ge-gogh`](proton-ge-gogh/README.md) 是为 Steam 版 gogh 定制的 GE-Proton。在 niri 上，陪伴角色通过原生 Wayland 的 layer-shell 跨工作区显示，点击即可互动或拖动，透明处的点击交给下方应用。默认使用 Top 层，遇到全屏应用时让位。

本包可与原版 GE-Proton 共存，安装时会替换旧包 `ge-proton-amtoaer`。重启 Steam 后，在 gogh 的属性中选择带 `(gogh)` 的兼容工具。

**建议仅为 gogh 关闭 Steam 叠加层**，尤其是加载时调整窗口大小容易卡住的情况。在「属性 → 通用」中关闭「在游戏中启用 Steam 界面」，然后填入以下启动选项。

```text
PROTON_ENABLE_WAYLAND=1 %command%
```

从 `11.19-18` 起，原生 Wayland 下的 `gogh.exe` 默认启用透明合成、动态输入区和[增量呈现](proton-ge-gogh/README.md#增量呈现)。驱动不支持增量呈现时会自动回退。若遇到拖影，可单独关闭增量呈现，保留陪伴层和点击穿透。

```text
PROTON_ENABLE_WAYLAND=1 GOGH_WAYLAND_DAMAGE=0 %command%
```

若希望角色显示在全屏应用上方，在 `%command%` 前加 `GOGH_WAYLAND_LAYER=overlay`。修改启动选项后需重开游戏。

### 用映刻观看红果短剧

映刻支持在线追剧、弹幕、连播和续看。两个包都要求 CPU 支持 x86-64-v3。通常只需安装主包。如果某集或某档清晰度只提供 ByteVC2 片源，再加装转码组件。

- [`yingke-v3`](yingke-v3/README.md) 提供映刻和配套的 libmpv 播放进程，与 `yingke` 冲突。内嵌播放需要 Wayland、Vulkan 和支持 DMA-BUF 的驱动，也可用 `yingke --window` 尝试独立窗口。
- [`yingke-ffmpeg-v3`](yingke-ffmpeg-v3/README.md) 是主包的可选依赖，供映刻自动将 ByteVC2 转为 H.264。可与系统 FFmpeg 共存。

### 调整界面和代码字重，按语言回退字体

这两个包通过重新映射字重，让界面正文和代码显示得更粗。可以单独使用，也可以在编辑器里按 `Maple Mono NF, MiSans` 的顺序设置字体，让英文代码和图标优先使用等宽字体，中文等缺失字符由 MiSans 补齐。

两个包的原始字体和许可文件都随仓库提供。准备好构建依赖后，可以直接在包目录中运行 `makepkg` 离线构建。

- [`ttf-maplemono-weightmapped`](ttf-maplemono-weightmapped/README.md) 提供无 Hinting 的 Maple Mono NF，保留 Nerd Font 图标。只安装 Light、Medium 和 Bold 三个直立字重。与 `ttf-maplemono-nf`、`ttf-maplemono-nf-unhinted` 及旧版合包冲突。
- [`ttf-misans-global-weightmapped`](ttf-misans-global-weightmapped/README.md) 为 MiSans Global 提供四档字重，按语言匹配简繁中文、日文、韩文等字形，用 MiSans L3 补充生僻字。Fontconfig 规则仅在字体列表包含 `MiSans` 时生效。与常见 MiSans 字体包、`misans-fontconfig` 及旧版合包冲突。

## 通过 paru 安装

在 `~/.config/paru/paru.conf` 中添加以下配置。

```ini
[amur-src]
Url = https://github.com/amtoaer/amur.git
```

同步仓库并列出可用包。

```bash
paru -Sy --pkgbuilds
paru -Sl amur-src
```

按需选择一条命令，在本地构建并安装对应的软件包。

```bash
paru -S amur-src/astral-game-bin
paru -S amur-src/niri-grid-v3
paru -S amur-src/proton-ge-gogh
paru -S amur-src/yingke-v3
paru -S amur-src/yingke-v3 amur-src/yingke-ffmpeg-v3
paru -S amur-src/ttf-maplemono-weightmapped
paru -S amur-src/ttf-misans-global-weightmapped
```

之后运行 `paru -Syu` 时会一并检查已安装包的更新。
