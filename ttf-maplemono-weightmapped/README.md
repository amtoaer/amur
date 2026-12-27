# ttf-maplemono-weightmapped

本目录的 `vendor-MapleMono-NF-unhinted-7.9.zip` 是 [Maple Mono v7.9](https://github.com/subframe7536/maple-font/releases/tag/v7.9) 发布的原始 `MapleMono-NF-unhinted.zip`，包含字体和许可证。构建时校验本地压缩包的 SHA-256，无需访问上游。

本包选取三个直立字重，保留 `Maple Mono NF` 字族名。构建脚本修改字体名称和字重信息，并逐个核对 Unicode 映射、字形轮廓与水平度量。

| 应用看到的样式 | OpenType 字重 | 原字体样式 |
| --- | --- | --- |
| Light | 300 | Medium |
| Medium | 500 | SemiBold |
| Bold | 700 | Bold |

没有单独的 Regular 或斜体文件。需要中文回退时，可在编辑器的字体列表中把 [MiSans](../ttf-misans-global-weightmapped/README.md) 放在 `Maple Mono NF` 后面。

## 构建与验证

在本目录运行以下命令。安装后，三次查询应分别匹配 Light、Medium 和 Bold。

```bash
makepkg -si
fc-match 'Maple Mono NF:weight=light'
fc-match 'Maple Mono NF:weight=medium'
fc-match 'Maple Mono NF:weight=bold'
```

要恢复上游完整字重和斜体，可改装 `ttf-maplemono-nf-unhinted`，按提示移除冲突包后重启应用。
