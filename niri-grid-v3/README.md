# niri-grid-v3

基于 [niri v26.12](https://github.com/niri-wm/niri/releases/tag/v26.12)，从 [niri-elite](https://github.com/MEKCCK/niri-elite) 移植了网格总览、窗口最小化和摇动放大光标。只支持 **x86-64-v3** 及以上的 CPU。安装后仍使用 `niri` 命令和原有的登录会话，与其他提供 `niri` 的包冲突。

## 使用

默认配置下，单按 `Mod` 切换网格总览，`Mod+O` 切换普通总览，`Mod+N` 最小化当前窗口。在网格里点击变暗的窗口即可恢复。用滚轮可在工作区之间切换，也能从空工作区滚回。快速来回摇动鼠标，光标会放大到 5 倍，持续 1.5 秒。

安装不会覆盖已有配置。若要沿用这些快捷键，请在原有 `binds` 中合并对应绑定，避免重复定义。

```kdl
binds {
    Mod {
        release { toggle-grid-overview; }
    }
    Mod+O repeat=false { toggle-overview; }
    Mod+N repeat=false { minimize-window; }
}
```

网格默认通过 IPC 报告总览已打开，Dux Shell 可以沿用总览背景模糊设置。若希望桌面组件只响应普通总览，在 `grid-overview` 中设置 `report-as-overview false`。更多选项见 [网格总览说明](https://github.com/amtoaer/niri/blob/5693126d85dd0b31618b8df1bfb57b95337d8dc5/docs/wiki/Grid-Overview.md)。

## 构建

先检查 CPU 支持情况。输出应包含 `x86-64-v3 (supported, searched)`。

```bash
LC_ALL=C /lib/ld-linux-x86-64.so.2 --help | grep x86-64-v3
```

在本目录运行 `makepkg -s` 构建，需 Rust 1.88 或更新版本。Rust 和 C/C++ 均以 `x86-64-v3` 为编译目标。默认 Arch 环境产出的包标记为 `x86_64`，仍要求 CPU 支持 v3。

若 `pacman-conf Architecture` 列出 `x86_64_v3` 且 makepkg 支持通过环境变量指定架构，可改用以下命令，让包文件名和包内架构也标为 `x86_64_v3`。

```bash
CARCH=x86_64_v3 makepkg -s
```

打包参考 [Arch Linux 的 niri 26.12-1](https://gitlab.archlinux.org/archlinux/packaging/packages/niri/-/blob/26.12-1/PKGBUILD) 和 [上游打包说明](https://github.com/niri-wm/niri/blob/v26.12/docs/wiki/Packaging-niri.md)。源码固定到 fork 的 `v26.12` 分支提交 [`5693126d`](https://github.com/amtoaer/niri/commit/5693126d85dd0b31618b8df1bfb57b95337d8dc5)，按 SHA-256 校验。沿用原有 Cargo 缓存和 `Cargo.lock`，构建与测试使用 `--frozen`，排除开发用的 `niri-visual-tests`。

包内包含 26.12 新增的 `rs.bxt.niri.desktop`、PNG 和 SVG 图标，以及 Bash、Fish、Zsh 和 Nushell 补全。默认配置和网格说明安装在 `/usr/share/doc/niri-grid-v3/`。

打包时剥离调试信息，不生成独立的调试包。崩溃回溯可能缺少函数名和源码行号。

## 验证与回退

安装前可直接检查构建目录中的程序。版本应为 `niri 26.12 (5693126d)`。从 niri-elite 迁移时，先备份配置并移除仅该版本支持的选项。例如，`agent` 块即使只包含 `off` 也会导致配置解析失败。

```bash
pkg/niri-grid-v3/usr/bin/niri --version
pkg/niri-grid-v3/usr/bin/niri validate -c pkg/niri-grid-v3/usr/share/doc/niri-grid-v3/default-config.kdl
pkg/niri-grid-v3/usr/bin/niri validate
```

确认配置可用后，用 `sudo pacman -U` 安装生成的包，按提示移除冲突包，再重新登录。屏幕共享需要 `xdg-desktop-portal-gnome`，全局快捷键门户需要 `gnome-control-center`。运行 X11 应用需安装 `xwayland-satellite`。

回退前先移除或还原网格、最小化和光标放大相关的自定义配置，再运行 `sudo pacman -S extra/niri`，检查 `niri validate` 通过后重新登录。
