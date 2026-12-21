# xwayland-satellite-amtoaer-v3

让 X11 应用设置的输入区在分数缩放下与实际显示位置重合。对 gogh 的直接影响是点击小人时，指针位置能落在它的输入区里。若透明部分仍挡住底下的窗口，另见 [niri-elite 的激活区域补丁](../niri-elite-amtoaer-v3/README.md)。

## 来源和范围

- 基线是 [v0.8.3](https://github.com/Supreeeme/xwayland-satellite/releases/tag/v0.8.3)，提交 `b83eab900644e4c7c77982ce3d44cb490f0c5e1d`。
- `0001-scale-surface-input-regions.patch` 取自 gimgiwer 的 [PR #452](https://github.com/Supreeeme/xwayland-satellite/pull/452)，参考提交 `02c035e6636aa5095e41eed1db38e48d7d9223c6`。相关报告见 [issue #562](https://github.com/Supreeeme/xwayland-satellite/issues/562)。本地只移植输入区部分及相关测试，保留 0.8.3 的显示器布局、每个 surface 的缩放策略、XSETTINGS 和弹窗定位。升级时请按提交比对，PR 分支可能已经变化。
- 运行时仍用系统 `Xwayland`。补丁在 X11 与 Wayland 的桥接层里，不依赖修改 Xorg 或游戏文件。`systemd` 特性与服务文件一同打包，服务路径调整为 `/usr/bin/xwayland-satellite`。如果 niri 已经按需启动 satellite，无须再启动第二个服务。

## 为什么会点偏

应用通过 X Shape 设定一块或多块可点击区域。Xwayland 转发给 satellite 时，图像经 viewport 缩小，输入区原本却仍按缩小前的坐标传给合成器。例如显示器缩放 160% 时，X11 中从 `(320,240)` 开始、大小为 `160×96` 的矩形，在 Wayland 表面坐标中应始于 `(200,150)`，大小为 `100×60`。原坐标可能完全落在绘制位置之外。不能靠固定除以 1.6 解决换屏问题。

补丁在 `src/server/dispatch.rs` 记录 `wl_region.add/subtract` 的顺序，在 `set_input_region` 时保存快照。按当前 `SurfaceScaleFactor` 分别换算左右、上下边界后取整，再得到宽高。这样相邻矩形的公共边界不会各自舍入出缝隙。指针约束等用途仍能使用原始 region。`src/server/event.rs` 在 viewport 改变时从原始快照重算，避免跨屏反复缩放造成累计误差。显式空区表示全穿透，`NULL` 恢复整面输入。超过 65,536 次操作的单个 region 会打警告并使用空区，避免只应用一部分而漏掉后续挖空操作。极复杂遮罩若完全无法点击，先检查这个警告。

## 构建与单元测试

需支持 x86-64-v3 的 CPU。`/lib/ld-linux-x86-64.so.2 --help` 应列出 `x86-64-v3 (supported, searched)`。Arch 架构字段保留 `x86_64`，pacman 不会额外验证 v3。构建和测试都显式设置 Rust `-C target-cpu=x86-64-v3` 及本地 C/C++ 的 `-march=x86-64-v3`。使用 Arch 的 `base-devel`，以普通用户在本目录执行。`-s` 会安装所缺依赖，`-C` 清理旧源码目录，`-f` 覆盖本版已有的成品。先保存所有手改源码。

```bash
makepkg -f --verifysource
CARGO_BUILD_JOBS=7 makepkg -Csf
makepkg --packagelist
grep -o '"rustflags":\[[^]]*\]' src/target/release/.fingerprint/xwayland-satellite-*/bin-xwayland-satellite.json
```

若自定义了 `BUILDDIR`，调整最后一行的 `src` 路径。`prepare()` 用锁文件获取依赖，之后用 `--frozen` 编译。`check()` 串行执行 `cargo test --release --frozen --features systemd --lib`。本版共 89 项，涉及此补丁的五项覆盖 160% 缩放、负坐标和挖空、修改原始区域后切换缩放、弹窗的空区与 NULL、遮罩操作数上限。测试需要能创建本机 Unix 套接字。

## 无需安装的双缩放回归测试

在本目录执行。需要两个已构建的包、`Xvfb`、`Xwayland`、`dbus-run-session`、`mcookie`、Python、C 编译器、libX11、libXext、libXtst 和 Mesa 软件渲染。Arch 通常由 `xorg-server-xvfb xorg-xwayland dbus util-linux python gcc libx11 libxext libxtst mesa` 提供。脚本在 `/tmp/shape-check.*` 创建私有 X 认证文件和两个嵌套显示器，只向有本次随机标记的 Xvfb 发送测试点击。退出时关闭自己的进程，保留日志以便排查。

```bash
root=$(mktemp -d)
bsdtar -xf "$(makepkg --packagelist)" -C "$root"
niri_pkg=$(cd ../niri-elite-amtoaer-v3 && makepkg --packagelist)
bsdtar -xf "$niri_pkg" -C "$root"
"$root/usr/bin/xwayland-satellite" -version
dbus-run-session -- bash tests/click-through.sh \
  "$root/usr/bin/niri" "$root/usr/bin/xwayland-satellite"
```

`tests/desktop.kdl.in` 关闭 niri 自动拉起的 satellite，显式使用传入的二进制。`tests/probe.c` 创建下层背景和上层带 X Shape 的模拟浮窗。分别在 160% 和 100% 下执行这四次点击，允许坐标有两个像素的取整偏差。

| 位置 | 预期接收者 |
| --- | --- |
| `400,288` 与 `410,290` | 前景 `steam_app_3213850` |
| `64,76` 与 `640,461` | 下层 `TestBackground` |

成功时输出 `Both input masks passed`。看 `sat-1.6.log` 中的 `wl_region.add` 和 `set_input_region` 对应的对象 ID。日志中可能同时存在原始 region 和转换后的 region。若蒙版正确但点不到下层，检查 niri 的 `Tile::hit`。若前景矩形命中正确但游戏动作没有变化，继续检查游戏的交互逻辑，桥接层不会为应用合成动作。

## 更新和回退

1. 从 [最新正式版](https://github.com/Supreeeme/xwayland-satellite/releases/latest) 核对标签和源码，调整 `pkgver`、归档名，升级版本重置 `pkgrel=1`。同版本只改补丁则递增 `pkgrel`。先看上游是否已合入输入区处理和用例。若已合入，移除对应本地补丁条目和 `prepare()` 中的应用步骤，重跑双缩放测试以免重复缩放。
2. 在临时目录展开已核对的新归档。用 `git init`、`git add -A`、`git commit -m baseline` 留下干净基线。执行 `git apply --check /绝对路径/0001-scale-surface-input-regions.patch`。若有冲突，先比较新版 `WlRegion` 的数据、`SetInputRegion`、`update_surface_viewport` 与指针坐标换算逻辑。重新移植原始快照和刷新时机，并同步 `src/server/tests.rs` 与 `testwl/src/lib.rs` 的模拟器。
3. 在临时仓库执行 `git add -A`、`git diff --cached --check`，确认改动后用 `git diff --cached --binary > /绝对路径/新补丁.patch` 导出，保留补丁头中的上游作者、提交和取舍。核对测试变化和服务文件的 `ExecStart`。
4. 回到包目录，确认下载来源和变更后运行 `updpkgsums` 与 `makepkg --printsrcinfo > .SRCINFO`，然后干净构建。`updpkgsums` 由 `pacman-contrib` 提供。重复单元和双缩放测试，另在真实多屏环境确认拖动窗口跨屏、菜单定位与指针约束。
5. 可用 `sudo pacman -U "$(makepkg --packagelist)"` 切换。它会替换提供同一路径的 `xwayland-satellite` 或 `-git` 版。请保存工作，在下次正常登录后检查版本，不要在有未保存 X11 应用时重启 satellite。回退可用 `sudo pacman -S xwayland-satellite` 或安装与系统匹配的旧包。

## 本次验证记录

2026-12-21 的 `0.8.3-1` 使用 Rust 1.98.1，89 项库测试通过。与 `niri-elite-amtoaer-v3 26.04.elite.1-1` 联合验证，两档缩放下四个测试点都命中预期目标。160% 的协议日志中可以看到换算后发出的 `add(200, 150, 100, 60)`。测试覆盖单屏两种缩放，未做真实混合 DPI 多屏测试。
