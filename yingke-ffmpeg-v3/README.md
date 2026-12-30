# yingke-ffmpeg-v3

[`yingke-v3`](../yingke-v3/README.md) 的可选 ByteVC2 转码组件。安装后，映刻会在主程序旁找到 `/usr/bin/yingke-bvc2-ffmpeg`，将 ByteVC2 片源转为 H.264 再播放。无需手动启动或设置环境变量。若已设置 `YINGKE_BVC2_FFMPEG`，映刻会优先使用该变量指向的可执行文件。

组件只安装专用命令，不提供或替换系统的 `ffmpeg`。若不再需要，可运行 `sudo pacman -R yingke-ffmpeg-v3`，主程序仍能使用其他片源。

## 构建

CPU 须支持 **x86-64-v3**。在本目录运行 `makepkg -s`。即使默认包架构标记为 `x86_64`，x264 和 FFmpeg 也都按 `x86-64-v3` 编译。若 `pacman-conf Architecture` 列出 `x86_64_v3`，可用 `CARCH=x86_64_v3 makepkg -s` 生成带对应标记的包。

构建使用[映刻 0.2.0 的构建脚本](https://github.com/amtoaer/yingke/blob/0.2.0/scripts/bytevc2.rs)指定的 [x264](https://github.com/mirror/x264/commit/b35605ace3ddf7c1a5d67a2eb553f034aef41d55) 和 [Jellyfin FFmpeg](https://github.com/jellyfin/jellyfin-ffmpeg/commit/f6e945886e17c2cf882143bd98222b1bd66ffe28)，校验三个归档的 SHA-256，应用映刻随附的 [ByteVC2 补丁](https://github.com/amtoaer/yingke/tree/0.2.0/vendor/bytevc2)。x264 和 FFmpeg 各库均静态链接到专用程序中。

本包启用 NASM 汇编优化。ByteVC2 解码器复用了 VVC 的图像处理代码，因此构建时将对应的 x86 汇编对象纳入 ByteVC2 解码器，无需启用独立的 VVC 解码器。

## 验证与许可

`check()` 检查 `bvc2`、`hevc` 解码器和 `libx264` 编码器。可用本地 ByteVC2 或 HEVC 格式的 MP4 进一步测试，安装系统 FFmpeg 后可用 `ffprobe` 确认输出视频为 H.264。

```bash
bin=pkg/yingke-ffmpeg-v3/usr/bin/yingke-bvc2-ffmpeg
"$bin" -hide_banner -i input.mp4 -map 0:v:0 -map '0:a:0?' \
    -c:v libx264 -preset ultrafast -crf 25 -pix_fmt yuv420p -c:a aac -movflags +faststart output.mp4
ffprobe -v error -show_entries stream=codec_name -of compact output.mp4
```

组件按上游标注采用 GPL-3.0-or-later，许可与来源声明位于 `/usr/share/licenses/yingke-ffmpeg-v3/`。如需分发二进制包，可在本目录用 `makepkg --allsource` 生成包含 PKGBUILD、补丁所在的映刻归档及两个上游源码归档的源码包，按[上游说明](https://github.com/amtoaer/yingke/blob/0.2.0/licenses/README.md)一并提供。
