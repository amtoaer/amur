# AMUR

AMUR（Amtoaer's User Repository）收录我在 Arch Linux 上使用的自定义 PKGBUILD。点击包名可以查看补丁说明、构建步骤、测试方法和回退方式。

## 软件包

[`proton-ge-gogh`](proton-ge-gogh/README.md) 是为 Steam 版 gogh 定制的 GE-Proton。在 niri 上，陪伴角色通过原生 Wayland 的 layer-shell 跨工作区显示，点击即可互动或拖动，透明处的点击交给下方应用。默认使用 Top 层，遇到全屏应用时让位。

本包可与原版 GE-Proton 共存，安装时会替换旧包 `ge-proton-amtoaer`。重启 Steam 后，在 gogh 的属性中选择带 `(gogh)` 的兼容工具，填入以下启动选项。

```text
PROTON_ENABLE_WAYLAND=1 WINE_LAYERED_OVERLAY_ALPHA=1 GOGH_WAYLAND_ALPHA_INPUT=1 %command%
```

**[增量呈现](proton-ge-gogh/README.md#可选的增量呈现)默认关闭。** 若想减少桌面合成器每帧刷新的面积，可用下面这行启动选项开启。

```text
PROTON_ENABLE_WAYLAND=1 WINE_LAYERED_OVERLAY_ALPHA=1 GOGH_WAYLAND_ALPHA_INPUT=1 GOGH_WAYLAND_DAMAGE=1 %command%
```

驱动不支持增量呈现时会自动回退。关闭增量呈现后，陪伴层、点击穿透和透明父表面的刷新优化仍然生效。

两种配置都使用 Top 层。若希望角色显示在全屏应用上方，在 `%command%` 前加 `GOGH_WAYLAND_LAYER=overlay`。修改启动选项后需重开游戏。

## 通过 paru 安装

在 `~/.config/paru/paru.conf` 中添加以下配置。

```ini
[amur-src]
Url = https://github.com/amtoaer/amur.git
```

同步仓库、列出可用包，然后在本地构建并安装 `proton-ge-gogh`。

```bash
paru -Sy --pkgbuilds
paru -Sl amur-src
paru -S amur-src/proton-ge-gogh
```

之后运行 `paru -Syu` 时会一并检查已安装包的更新。
