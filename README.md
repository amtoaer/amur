# AMUR

AMUR（Amtoaer's User Repository）收录我在 Arch Linux 上使用的自定义 PKGBUILD。点击包名可以查看补丁说明、构建步骤、测试方法和回退方式。

## 软件包

### 在 niri 上使用 gogh 的陪伴模式

把 Steam 版 gogh 的陪伴窗口设为浮窗后，点击角色应该能与它互动，点击周围的透明区域则应该能操作下方的窗口。这三个包分别处理角色重影、分数缩放下的点击偏移和浮窗的点击穿透。

| 包 | 在陪伴模式中的作用 |
| --- | --- |
| [`ge-proton-amtoaer`](ge-proton-amtoaer/README.md) | 隐藏重复显示角色的辅助窗口，由游戏主窗口显示角色并设置输入区。 |
| [`xwayland-satellite-amtoaer-v3`](xwayland-satellite-amtoaer-v3/README.md) | 按窗口的缩放比例将 X11 输入区换算到 Wayland 坐标，让可点击区域与角色的位置对齐。 |
| [`niri-elite-amtoaer-v3`](niri-elite-amtoaer-v3/README.md) | 当点击落在浮窗内、应用声明的输入区外时，niri 会把点击交给下方窗口。 |

定制版 GE-Proton 可以与原版共存。在 Steam 中为 gogh 单独选择带 `(amtoaer)` 的兼容工具，按包内说明设置启动选项，让游戏通过 Xwayland 运行。

**两个 `-v3` 包要求 CPU 支持 `x86-64-v3`**，pacman 不会检查这一点。它们会分别替换现有的 xwayland-satellite 和 niri，切换前请查看各自的回退说明。

## 通过 paru 安装

在 `~/.config/paru/paru.conf` 中添加以下配置。

```ini
[amur-src]
Url = https://github.com/amtoaer/amur.git
```

同步仓库、列出可用包，然后以 `ge-proton-amtoaer` 为例在本地构建并安装。

```bash
paru -Sy --pkgbuilds
paru -Sl amur-src
paru -S amur-src/ge-proton-amtoaer
```

之后运行 `paru -Syu` 时会一并检查已安装包的更新。
