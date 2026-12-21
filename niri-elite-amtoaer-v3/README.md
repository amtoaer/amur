# niri-elite-amtoaer-v3

让浮动窗口里明确排除在输入区之外的地方可以点到下层窗口。这个改动适用于所有遵守 Wayland 输入区协议的应用。它不会读取像素的透明度，也不需要写 gogh 专用窗口规则。

## 基线与补丁顺序

基于 [MEKCCK/niri-elite 的 v26.04-elite.1](https://github.com/MEKCCK/niri-elite/releases/tag/v26.04-elite.1)，对应提交 `842bb6360e501dbe5ae6621e4c0585b84aed2a84`。Arch 的 `pkgver` 用 `26.04.elite.1` 表示。包的文件布局参照 [Elite 随附的 AUR 配方](https://github.com/MEKCCK/niri-elite/blob/v26.04-elite.1/packaging/aur/PKGBUILD)，保留 Elite 的 Smithay 提交和 Cargo.lock。上游发布版和主分支可能有差异。

| 文件 | 应用位置 | 维护目的 |
| --- | --- | --- |
| `0001-libdisplay-info-0.4.patch` | Elite 根目录 | 让 Elite 和 Smithay 共用支持系统 libdisplay-info 0.4 的 Rust 绑定 |
| `0002-libdisplay-info-cta-vic.patch` | 解压后的 `libdisplay-info-rs` 根目录 | 为 Elite 启用的 CTA 解析补上 `di_cta_vic` 到 `u8` 的转换 |
| `0003-respect-input-region.patch` | Elite 根目录 | 调整命中判断并添加浮窗穿透测试 |

前两份补丁解决构建依赖。可对照 [niri #4916](https://github.com/niri-wm/niri/pull/4916) 和 [Arch 的打包补丁](https://gitlab.archlinux.org/archlinux/packaging/packages/niri/-/blob/main/switch_to_libdisplay-info-rs_0.4.0_fork.patch)。这里将 [PolyMeilex 的绑定](https://github.com/PolyMeilex/libdisplay-info-rs/tree/a2890463af474e4ec3f0037d54d53caba2b9f38b) 固定为带 SHA-256 的归档，通过相对路径引入。绑定 crate 自己的版本号仍为 0.3.0。Elite 启用了 `v0_2`，系统 0.4 将 `di_cta_svr.vic` 包装为结构体，单用第一份补丁会在 `Svr` 的 `FFIFrom` 派生处报 E0277。第二份只在绑定的 `v0_4` 模块里取 `vic.code`。若重新生成 `auto.rs`，复查这处转换。

第三份对应 [niri #4380](https://github.com/niri-wm/niri/issues/4380)。`src/layout/tile.rs` 的 `Tile::hit` 先判断真实输入区。原本未命中时还会把整块 tile 当成可激活区域，浮窗就会挡住下层。现在只允许在客户区几何范围以外的 tile 区域触发这层激活逻辑，保留边框和全屏留白的行为。客户区内的空洞返回未命中，继续查找下层。子窗口的真实输入优先级没有改变。测试中的模拟窗口默认使用整个窗口的输入区，再明确设置空区模拟穿透。

## 构建与安装前检查

使用 x86-64-v3 CPU 和 Arch 系的 `base-devel`。可用 `/lib/ld-linux-x86-64.so.2 --help` 查看 `x86-64-v3 (supported, searched)`。包管理器架构字段仍为 `x86_64`，文件名中的 `-v3` 标识额外的 CPU 要求，pacman 不会替你检查这些指令。构建和测试都指定 `-C target-cpu=x86-64-v3`，本地 C/C++ 依赖指定 `-march=x86-64-v3`。保留 Cargo release 配置中的 ThinLTO 和溢出检查。

在本目录下以普通用户运行。`-s` 会让 makepkg 通过 pacman 补齐缺少的依赖，`-C` 清理本包上次的源码构建目录，先保存手改的源码。当前版本已经有成品时才需要用 `-f` 覆盖。

```bash
makepkg -f --verifysource
CARGO_BUILD_JOBS=7 makepkg -Csf
makepkg --packagelist
root=$(mktemp -d)
bsdtar -xf "$(makepkg --packagelist)" -C "$root"
"$root/usr/bin/niri" --version
ldd "$root/usr/bin/niri" | grep -E 'libdisplay-info|not found'
"$root/usr/bin/niri" validate -c "$HOME/.config/niri/config.kdl"
```

`check()` 校验默认配置并执行 `layout::tests::`，包括 `floating_input_hole_reaches_tiled_window`。期望浮窗有输入时命中它，置空后命中下方平铺窗口。当前依赖应解析到 `libdisplay-info.so.4`，所有库都应找到。可用下列命令检查 Cargo 实际收到的参数，若设置了 `BUILDDIR`，将 `src` 换成实际源码目录。

```bash
grep -o '"rustflags":\[[^]]*\]' src/target/release/.fingerprint/niri-*/bin-niri.json
```

配合 [xwayland-satellite 的隔离测试](../xwayland-satellite-amtoaer-v3/README.md) 验证分数缩放下的实际点击。对 gogh 还需要 [GE-Proton 包](../ge-proton-amtoaer/README.md) 保持单层、透明和有效的 X Shape 区域。若客户区上报整个矩形，这个补丁仍会按矩形命中。

## 切换与回退

包提供 `niri`、`niri-elite` 和 `wayland-compositor`，占用 `/usr/bin/niri`、`niri-session`、用户服务、门户和会话文件。会与 `niri-elite-bin`、`niri` 等冲突。保留一个已验证能在当前系统启动的旧包和 TTY 登录方式。不要在当前图形会话里终止 niri。确认包名、配置和依赖后，可在本目录执行 `sudo pacman -U "$(makepkg --packagelist)"`。若同时切换 satellite，可以把两个包路径放在同一条 `pacman -U` 命令中。保存工作，正常注销并重新登录后验证 `niri --version`。

若旧包依赖 `libdisplay-info.so.3` 而系统只有 `.so.4`，旧进程可能仍能运行，但重新启动会失败。不要用跨 ABI 的软链接替代缺失的库。仅撤销穿透行为时，保留前两份补丁，移除第三份的 `source` 条目和 `patch` 命令，提高 `pkgrel` 后重建。也可在 TTY 中用 `pacman -U` 装回与当前 ABI 匹配的包。

## 升级与重打补丁

1. 核对 [最新正式版](https://github.com/MEKCCK/niri-elite/releases/latest)、提交及 `packaging/aur/PKGBUILD`。更新 `pkgver`，检查 `_version` 的标签转换和归档顶层目录，升级版本时将 `pkgrel` 设为 1。只改本地补丁时递增 `pkgrel`。
2. 先检查新版的 `Cargo.toml`、`Cargo.lock`、`libdisplay-info` 绑定和 `pkg-config --modversion libdisplay-info`。若原生支持当前 ABI，试着一起删除 `0001`、`0002`、绑定归档和软链接。若只缺转换，确认补丁仍指向正确的绑定目录。不要用一次全量 `cargo update` 改写 Elite 的 Smithay 版本。
3. 在临时工作目录解压已核对的源码。在 Elite 树和绑定树分别建 Git 基线，用 `git init`、`git add -A`、`git commit -m baseline` 记录原状。逐份执行 `git apply --check /绝对路径/补丁.patch` 后再应用。上下文改变时，先读新版 `Tile::hit`、`is_in_input_region`、`is_in_activation_region` 和 `window_under`。若上游已有相同语义，只保留仍有价值的测试。
4. 每次只调整一份补丁。执行 `git add -A`、`git diff --cached --check` 和 `git diff --cached --binary > /绝对路径/新补丁.patch`，保留原来源说明，再提交这个临时基线以制作下一份。锁文件只应有预期依赖变化。
5. 核对归档出处和变更后，在包目录用 `updpkgsums` 更新校验值，用 `makepkg --printsrcinfo > .SRCINFO` 同步元数据。`updpkgsums` 由 `pacman-contrib` 提供。重新干净构建并重复上面的配置、ABI、布局和双缩放测试。真实桌面再检查普通浮窗内点击、边框调整大小、弹窗和全屏留白。

## 本次验证记录

2026-12-21 的 `26.04.elite.1-1` 使用 Rust 1.98.1 和系统 libdisplay-info 0.4.0。构建时设置 `CARGO_BUILD_JOBS=7 CARGO_PROFILE_RELEASE_DEBUG=0`，以减少内存占用，随包成品的回溯行号信息相应减少。配方保留上游的调试信息策略，普通重建时可省略后一项。默认配置和本机配置均验证通过，323 项布局测试通过。已在嵌套桌面与对应 satellite 联测，未切换实际登录会话。
