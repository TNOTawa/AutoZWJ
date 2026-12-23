<p align="center">
  <a href="../../README.md">English</a> |
  简体中文 |
  <a href="../ja/README.md">日本語</a>
</p>

<p align="center">
  <img src="../images/logo.svg" alt="AutoZWJ" width="180">
</p>

<h1 align="center">AutoZWJ</h1>

<p align="center">
  AviUtl2 的音MAD／YTPMV 对轨插件
</p>

<p align="center">
  <a href="https://github.com/TNOTawa/AutoZWJ/releases/latest">
    <img src="https://img.shields.io/github/v/release/TNOTawa/AutoZWJ?display_name=tag" alt="最新版本">
  </a>
  <a href="https://github.com/TNOTawa/AutoZWJ/blob/main/LICENSE">
    <img src="https://img.shields.io/github/license/TNOTawa/AutoZWJ" alt="许可证">
  </a>
  <a href="https://github.com/TNOTawa/AutoZWJ/releases/latest">
    <img src="https://img.shields.io/github/downloads/TNOTawa/AutoZWJ/total" alt="下载量">
  </a>
  <a href="https://github.com/TNOTawa/AutoZWJ">
    <img src="https://img.shields.io/github/stars/TNOTawa/AutoZWJ" alt="Stars">
  </a>
  <img src="https://img.shields.io/github/last-commit/TNOTawa/AutoZWJ" alt="最近提交">
</p>

AutoZWJ 读取 REAPER（`.rpp`）、MIDI（`.mid`）、UTAU（`.ust`）、OpenUTAU（`.ustx`）和 LRC 歌词（`.lrc`）文件。选中 AviUtl2 时间轴上的物件作为模板，就能按文件里的时间批量生成物件。

## 功能

- 新物件继承模板的效果链和参数，自动排在模板下方，尽量复用图层。
- 选中多个模板后，可以顺序轮替、随机抽选、按和弦分配，或用作动画序列（beta）。
- 在效果链编辑器里查看模板效果，勾选要 bake 的参数，再填固定值、变量或表达式，例如 `$note.velocity$ / 127 * 200`。
- 物件时长可跟随音符、拉伸到下一音符、按固定帧数生成，也可以只填间隙。
- 「同步模式」下拉菜单顶部的「转换运动曲线」默认开启。短物件截断动效，长物件保持结束值。插件首次启动时自动写出回放脚本。
- 交替翻转可按起音或按图层计数。按起音时，同一轨道内同帧开始的音符一起翻转，模板仍按原规则分配。
- 将 MIDI 或 REAPER 工程的速度图应用到 AviUtl2 的 BPM 网格。
- 界面有简体中文、英语和日语，首次使用时会检测 AviUtl2 的界面语言。
- 插件从当前场景读取帧率和分辨率，并保存导入设置。

## 安装

### 通过 AviUtl2 Catalog 安装

在 [AviUtl2 Catalog](https://github.com/Neosku/aviutl2-catalog) 中安装 AutoZWJ，之后也可以在那里更新。

### 拖放安装

把 `AutoZWJ.aux2` 拖到 AviUtl2 的预览窗口，AviUtl2 会自动安装。

### 手动安装

把 `AutoZWJ.aux2` 放入 AviUtl2 的 `Plugin` 目录，然后启动 AviUtl2。

## 快速上手

1. 在时间轴上选中要用作模板的物件，右键选择 **「[AutoZWJ] 配置导入...」**。时间轴为空时，可以先放一个素材，也可以直接拖入工程文件。
2. 如果还没载入工程，插件会打开工程导入页。把 `.rpp`、`.mid`、`.ust` 或 `.ustx` 文件拖到 AviUtl2 窗口，也可以在导入页选最近文件或点「浏览...」。查看轨道预览后，点 **「确认导入」**。
3. 在配置页勾选要生成的轨道，调整参数，再点 **「确定」** 或 **「应用」**。

[使用指南和功能说明](index.md)

## 构建

需要 MinGW-w64（g++ 15.2 或更新版本）和 CMake 3.20 或更新版本。AviUtl2 SDK 是 Git 子模块，项目所用的 Dear ImGui 源码已放在 `src/thirdparty/imgui`。首次克隆后，在项目根目录执行以下命令。

```powershell
git submodule update --init
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -G "MinGW Makefiles"
cmake --build build
```

构建产物是 `build/AutoZWJ.aux2`。推送 `v*` 标签后，GitHub Actions 会构建 Release 版并发布到 GitHub Releases。[构建指南](build.md)

## 参考

- [AviUtl2 / AviUtl ExEdit2 Plugin SDK](https://spring-fragrance.mints.ne.jp/aviutl/)
- [Dear ImGui](https://github.com/ocornut/imgui)
- [RPPtoEXO ver2.0](https://github.com/Garech-mas/RPPtoEXO-ver2.0)
- [OtomadHelper](https://github.com/otomad/OtomadHelper)
- [om_midi](https://github.com/otomad/om_midi)
- [import_midi_tempos.aux2](https://github.com/sevenc-nanashi/import_midi_tempos.aux2)
- [UltraPaste](https://github.com/zzzzzz9125/UltraPaste)

## 参与贡献

欢迎提交修复、新功能、文档更新和翻译。

1. Fork 仓库，新建工作分支。
2. 修改后，在提交前完成相关的构建和测试。
3. 开 Pull Request，写清改了什么、为什么改，以及怎么验证的。

较大的功能或架构改动建议先开 Issue 讨论。

<p align="center">
  <a href="https://github.com/TNOTawa/AutoZWJ/graphs/contributors">
    <img src="https://contrib.rocks/image?repo=tnotawa/autozwj" alt="贡献者">
  </a>
</p>

## 提交 Issue

有问题或功能建议，可以到 [Issues](https://github.com/TNOTawa/AutoZWJ/issues) 搜一下，看看是否已有相同的反馈。新开问题时，尽量附上这些信息。

- AutoZWJ、AviUtl2 和 Windows 的版本
- 工程格式（RPP、MIDI、UST、USTX 或 LRC）和复现步骤
- 你预期看到的结果，以及实际发生的情况
- 相关日志和截图。需要时，附一个已去掉私人信息的最小示例文件

## 捐赠

如果 AutoZWJ 帮到了你，欢迎通过下面的平台赞助开发。

<p align="center">
  <a href="https://ifdian.net/a/tnotawa">
    <img src="https://img.shields.io/badge/Afdian-Sponsor-946CE6?style=flat-square" alt="在爱发电赞助">
  </a>
  <a href="https://tnot.fanbox.cc/">
    <img src="https://img.shields.io/badge/pixivFANBOX-Sponsor-0096FA?style=flat-square" alt="在 pixivFANBOX 赞助">
  </a>
</p>

## 许可

MIT License
