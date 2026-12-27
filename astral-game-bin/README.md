# astral-game-bin

本包使用 [Astral Game](https://github.com/AstralNext/AstralGame) 发布的 Linux x86_64 二进制文件。客户端安装到 `/opt/astral-game`，可用 `astral-game` 或旧命令 `astral_game` 启动。

## 打包差异

安装和升级时，安装脚本用 `setcap` 为主程序设置 `CAP_NET_ADMIN` 和 `CAP_NET_RAW`。启用这些权限后，动态链接器可能无法通过 `$ORIGIN` 找到随包提供的库。为此，本包把主程序和 Flutter 引擎的 RPATH 固定为 `/opt/astral-game/lib`，并移除插件中指向上游构建目录的 RUNPATH。这样无需把客户端的私有库目录加入系统的 `ld.so.conf.d`。

## 构建与验证

在本目录运行以下命令，构建并安装后检查网络权限和邀请链接关联。

```bash
makepkg -si
getcap /opt/astral-game/astral_game
xdg-mime query default x-scheme-handler/astralgame
```

`getcap` 应显示 `cap_net_admin,cap_net_raw=ep`。如果加入房间后一直拿不到虚拟 IP，先检查这两项权限。若授权失败，可安装 `polkit` 后按客户端提示重新授权。

邀请链接的桌面入口是 `fan.astral.next.game.desktop`。打开好友发来的 `astralgame://` 链接，确认客户端能识别邀请，并在加入房间后获得虚拟 IP。

如需回退，用 `sudo pacman -U` 安装保留的旧版 `.pkg.tar.zst` 文件，然后重新检查网络权限。
