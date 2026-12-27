# ttf-misans-global-weightmapped

本目录的 `vendor-misans-flourite-OS3.0.2.0.WPRCNXM.tar.zst` 包含 [Redmi flourite 的 HyperOS OS3.0.2.0.WPRCNXM 固件](https://gitlab.com/rama-firmware-dumps/redmi/flourite/-/tree/0efea413b49a44a8802a44651a0245a19987edd6/product/fonts) 中的原始字体和[小米官网](https://hyperos.mi.com/font/download)提供的许可协议。包版本跟随简体中文字体。构建时校验本地压缩包的 SHA-256，无需访问上游。

使用前请阅读 [MiSans 字体知识产权许可协议](https://hyperos.mi.com/font-download/MiSans%E5%AD%97%E4%BD%93%E7%9F%A5%E8%AF%86%E4%BA%A7%E6%9D%83%E8%AE%B8%E5%8F%AF%E5%8D%8F%E8%AE%AE.pdf)，特别留意第 2 条对改编和再分发的限制。

## 字重与回退

构建脚本从 20 个可变字族各生成四个静态字重。韩文粗体单独使用 `wght=470`，为笔画之间留出更多空隙。生僻字沿用原始的 MiSans L3 Regular OTF。

| 应用看到的样式 | OpenType 字重 | 原字体实例 |
| --- | --- | --- |
| Light | 300 | Regular |
| Regular | 400 | Medium |
| Medium | 500 | Demibold |
| Bold | 700 | Semibold，韩文除外 |

Fontconfig 规则在已有的 `MiSans` 位置按语言插入对应字族，再按字符覆盖范围回退。排在它前面的字体仍然优先。例如设置为 `Maple Mono NF, MiSans` 时，英文代码继续使用 [Maple Mono NF](../ttf-maplemono-weightmapped/README.md)，中文字符可回退到 MiSans。本包不会更改系统的默认字体。

## 构建与验证

在本目录运行以下命令。构建会检查 80 个静态字体文件的字重、字符映射、排版表和 Unicode 异体序列，并核对 MiSans L3。安装后三次查询应分别匹配 MiSans、MiSans TC 和 MiSans Japanese。

```bash
makepkg -si
fc-match 'MiSans:lang=zh-cn'
fc-match 'MiSans:lang=zh-tw'
fc-match 'MiSans:lang=ja'
```

要回退到之前的版本，可用 `sudo pacman -U` 安装保留的旧版 `.pkg.tar.zst` 文件，重启应用后重新检查字体匹配。
