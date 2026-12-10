# 构建指南

简体中文 | [English](../en/build.md) | [日本語](../ja/build.md)

## 依赖

| 工具 | 版本 | 说明 |
|------|------|------|
| MinGW-w64 | g++ 15.2+ (需支持 C++20) | 构建静态链接的插件 |
| CMake | 3.20+ | 构建系统 |
| AviUtl2 SDK | git 子模块 `aviutl2_sdk`（镜像仓库，跟踪上游 main） | 头文件位于 `include/aviutl2_sdk/` |
| Dear ImGui | docking 分支固定版本 | 源码在 `src/thirdparty/imgui/`，版本见 [VENDOR.md](../../src/thirdparty/imgui/VENDOR.md) |
| DirectX 11 SDK | — | Windows 自带 |

## 构建命令

首次克隆后，先初始化 SDK 子模块。

```powershell
git submodule update --init
```

本地开发用 Debug 构建。产物包含完整调试信息，约 20 MB。

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -G "MinGW Makefiles"
cmake --build build
```

> MinGW Makefiles 每个构建目录只使用一种构建类型。要在同一目录切换 Debug 和 Release，重新运行配置命令并指定 `-DCMAKE_BUILD_TYPE`。

产物为 `build/AutoZWJ.aux2`。

## 版本与发布

版本号在 `CMakeLists.txt` 的 `project(AutoZWJ VERSION x.y.z)` 中定义。CMake 用 `src/version.rc.in` 生成文件版本、作者 TNOTawa 等 DLL 属性。

发布时先修改 `project()` 中的版本号，提交并推送，再创建并推送同版本的 `v*` 标签。例如，发布 0.2.7 时依次运行 `git tag v0.2.7` 和 `git push origin v0.2.7`。

推送标签后，[GitHub Actions 构建流程](../../.github/workflows/build.yml)会核对标签和 CMake 版本号，用 MSYS2 UCRT64 和 Ninja 构建 Release 版，并将 `AutoZWJ.aux2` 附到 GitHub Release。

---

## 项目结构

```
.github/workflows/build.yml      # tag 推送 → Release 构建 + GitHub Release 发布
aviutl2_sdk/                     # AviUtl2 SDK（git 子模块，头文件在 include/aviutl2_sdk/）
src/
├── plugin.h/cpp                    # 插件入口、回调注册、生成引擎、层分配、变量绑定
├── i18n/
│   ├── i18n.h/cpp                  # 多语言运行时（tr/tr_str/tr_fmt）
│   └── lang/
│       ├── zh-CN.ini               # 简体中文语言资源（key = 中文原文）
│       ├── en.ini                   # 英语语言资源
│       └── ja.ini                  # 日本語语言资源
├── parsers/
│   ├── rpp/rpp_parser.h/cpp        # REAPER .rpp 解析器
│   ├── midi/midi_parser.h/cpp      # SMF .mid 解析器
│   ├── ust/ust_parser.h/cpp        # UTAU .ust 解析器
│   ├── ustx/ustx_parser.h/cpp      # OpenUTAU .ustx 解析器
│   ├── lrc/lrc_parser.h/cpp        # LRC 歌词解析器
│   └── tempo_convert.h             # tempo_map → BPM_INFO[] 共享转换（仅头文件）
├── codec/codec.h/cpp               # 字符编码转换（utf8/wide/cp932）
├── chain/template_chain.h/cpp      # 模板效果链提取与解析
├── generation/generation.h/cpp     # 计算要生成的物件
├── effect/effect_dict.h/cpp        # ExEdit2 效果参数字典（名称映射）
├── script/
│   ├── expr_evaluator.h            # 递归下降表达式求值器（仅头文件）
│   └── variable_subst.h            # $var$ 变量替换器（仅头文件）
├── application/
│   ├── import_service.h/cpp        # 按格式调用解析器
│   └── project_controller.h/cpp    # 工程选择和历史记录
├── adapters/
│   └── project_file_store.h/cpp    # 读写工程设置和历史记录
├── ui/
│   ├── file_picker.h/cpp           # Win32 文件选择对话框
│   ├── imgui_window.h/cpp          # Dear ImGui + DX11 独立窗口
│   ├── ui_config.h                 # 界面字体、颜色和主题
│   ├── ui_components.h/cpp         # 轨道树、导入/配置页面、参数面板
│   └── effect_chain_editor.h/cpp   # 效果链编辑器面板（参数 bake + 变量映射 + 预设拖拽）
├── tools/
│   └── tempo/tempo_apply.h/cpp     # BPM 网格同步工具
├── version.rc.in                   # VERSIONINFO 产物元数据模板（版本/作者）
└── thirdparty/imgui/               # Dear ImGui docking 分支（内联源码，固定版本）
```

---

## 设计要点

### 模板驱动生成

先在时间轴上设置好一个物件，再把它选作模板。新物件沿用模板的效果链，只替换再生位置、速度和循环等参数。各类素材可以共用这套生成流程。

### 导入和生成

插件先解析工程并预览轨道。选好模板后，在「配置导入」窗口里决定要生成哪些物件。

### 空轨过滤

轨道树保留空轨，并以灰色显示。生成时会跳过这些轨道。

### 字符串编码

| 文件/接口 | 编码 |
|-----------|------|
| `.object` 文件 | UTF-8 |
| 插件 API 名称 | 宽字符串 (LPCWSTR) |
| 插件 API alias | UTF-8 (LPCSTR) |
| PROJECT_FILE 键/值 | UTF-8 |
| RPP 文件 | cp932 或 UTF-8（自动检测转换） |

### Alias 往返读写

用 `create_object_from_alias()` 创建物件，再用 `get_object_alias()` 读回时，AviUtl2 会删去非标准的节。自定义数据应保存在 `PROJECT_FILE` 中。

### C++20

项目使用 C++20。`tr_fmt` 用 `std::format` 格式化翻译文本，界面颜色用 `constexpr` 计算。CMake 通过 `configure_file()` 在构建时嵌入语言文件。

---

## 参考

- [AviUtl2 / AviUtl ExEdit2 Plugin SDK](https://spring-fragrance.mints.ne.jp/aviutl/)
- [Dear ImGui](https://github.com/ocornut/imgui)
