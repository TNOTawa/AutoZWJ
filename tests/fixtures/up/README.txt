REAPERMedia 剪贴板测试样本

basic.txt 是用户提供的剪贴板转储，包含 81 个顶层 ITEM 及其 SOURCE。样本没有
TRACK 块，包含 UTF-8 中文路径和变速条目（PLAYRATE 有多个字段）。测试会断言
解析出的具体值。

待补的样本
- multi_track.txt   以 TRACKSKIP 分隔的多轨数据，目前没有 TRACK 或 TRACKSKIP 样本。
- section.txt       SECTION 反向播放数据，目前没有 SECTION 样本。

在 REAPER 中执行「复制带媒体条目」（Copy items with media），然后运行这条命令。
  build/dump_clipboard.exe tests/fixtures/up/<文件名>
