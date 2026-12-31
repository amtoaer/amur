# yingke-v3

[映刻 0.2.1](https://github.com/amtoaer/yingke/tree/0.2.1) 是 Linux 上的红果短剧客户端。可从应用菜单启动「映刻」，也可运行 `yingke`。按 `Ctrl+K` 搜索或粘贴红果链接，按 `?` 查看播放快捷键。

主包安装 `/usr/bin/yingke` 和 `/usr/bin/yingke-mpv`，以及桌面入口、图标、文档和许可声明。与 `yingke` 冲突。请确保已安装中文字体，例如 `noto-fonts-cjk`。

## 播放与转码

内嵌播放需要 Wayland、Vulkan 和支持 DMA-BUF 的驱动。若无法内嵌，按 `Ctrl+Q` 完全退出映刻，再运行 `yingke --window` 尝试独立窗口。关闭窗口可能只会将映刻隐藏到托盘。

未安装 [`yingke-ffmpeg-v3`](../yingke-ffmpeg-v3/README.md) 时，映刻会跳过 ByteVC2 片源，可能降低清晰度。仅提供 ByteVC2 的剧集需要加装该组件。两个包可分开构建和安装。

## 构建与验证

CPU 须支持 **x86-64-v3**。以下命令的输出应包含 `x86-64-v3 (supported, searched)`。

```bash
LC_ALL=C /lib/ld-linux-x86-64.so.2 --help | grep x86-64-v3
```

在本目录运行 `makepkg -s`。项目要求 Rust 1.99 或更新版本，使用 rustup 时按上游配置选择 1.99.1。源码固定到上游重新标记的 0.2.1 提交 [`efe2a140`](https://github.com/amtoaer/yingke/commit/efe2a1401ab9814de3e95e159f3f7cd3cd2b072b)，归档文件名包含提交号，避免复用旧标签的缓存。

构建按 `Cargo.lock` 获取依赖，使用系统的 libmpv 和 libcrypto-awslc。构建和测试均使用 Cargo 的 `--frozen` 选项。

Rust 和 C/C++ 均以 `x86-64-v3` 为目标。默认 Arch 环境下包的架构标记为 `x86_64`，仍要求 CPU 支持 v3。若 `pacman-conf Architecture` 列出 `x86_64_v3`，可用 `CARCH=x86_64_v3 makepkg -s` 生成带对应标记的包。

构建时会校验桌面入口、检查程序版本与包版本一致，并运行工作区测试。安装前可在本目录检查两个程序，主程序版本应为 0.2.1，播放进程应能找到 `libmpv.so.2`。

```bash
pkg/yingke-v3/usr/bin/yingke --version
pkg/yingke-v3/usr/bin/yingke --help
ldd pkg/yingke-v3/usr/bin/yingke-mpv | grep libmpv
```

`namcap` 可能提示部分依赖多余。Rune 在运行时加载 Fontconfig、libxkbcommon、Vulkan 和 Wayland 客户端库，映刻还会调用 `xdg-open` 打开链接，因此保留这些依赖。

## 卸载

退出映刻后运行 `sudo pacman -R yingke-v3`。可选转码组件可单独卸载。默认保存在 `~/.local/share/yingke/` 的追剧记录和偏好会保留。
