# 功能详解

简体中文 | [English](../en/features.md) | [日本語](../ja/features.md)

## 支持的导入格式

| 格式 | 扩展名 | 说明 |
|------|--------|------|
| REAPER 工程 | `.rpp` | 支持轨道文件夹层级、音视频素材、SECTION LOOP、TEXT/NOTES |
| 标准 MIDI | `.mid` | 支持多轨道、CC7 Volume、CC10 Pan、PitchBend、Tempo 变化 |
| UTAU 工程 | `.ust` | 支持 UST 1.x/2.0 音符、休止符过滤、音符速度、Tempo 变化 |
| OpenUTAU 工程 | `.ustx` | 支持多轨道、多 Voice Part、音符位置/音高/歌词、`vel` 表达式和 Tempo 变化 |
| LRC 歌词 | `.lrc` | 支持 `[mm:ss.xx]` / `[mm:ss:xx]` 时间戳、一行多时间点、JSON 行过滤 |

---

## 起音和运动曲线

交替翻转默认按起音计数。每条音乐轨道独立计数，同一输出帧开始的音符算一次起音。选「图层」时，翻转继续按各层内的物件计数。模板分配、音符序号和力度仍按各音符计算。

- `$trigger.index$` 是当前轨道的起音序号，从 1 开始。
- `$trigger.interval$` 是到下一次起音的帧数，最后一次为 0。两个变量都按筛选前的起音计算。

在「物件与音符同步」下展开「同步模式」，可以单独切换「转换运动曲线」。默认开启。假设模板动效持续 30 帧，10 帧物件只播前 10 帧，60 帧物件从第 30 帧起保持结束值。关闭后运动随物件时长缩放。动画序列勾选「允许拉伸」时按序列比例拉伸。

插件在宿主数据目录自动创建 `Script/AutoZWJCurve.tra2`。转换后的物件通过这个脚本和 AutoZWJ 读取工程内的采样数据，删除原模板后仍可播放。换电脑时也需要安装 AutoZWJ。时长相同、起终点相同、含多个控制点或无法采样的参数保留原运动方式。

在「工具」中选择「清理未使用的运动曲线」。确认后，插件会逐个检查主场景和所有次合成，再回到原场景。只要有一个场景未能检查完，就会取消清理。清理后请保存工程。结果栏显示的是清掉的采样数据大小。

清理无法撤销。只在剪贴板或撤销记录中的物件不会计入使用量，需要保留的物件请先粘贴或恢复到时间轴。

「首选项」里的「使用旧版生成逻辑」可恢复按物件翻转及原同步模式。已有工程的「拉伸并固定最后一帧」在新版中按原先是否勾选「拉伸至下一音符」分别对应「拉伸到下一音符」或「与音符对齐」。

## 模板驱动生成

新物件沿用时间轴上已有物件的效果链。生成步骤如下。

1. 用户在时间轴上选中一个或多个已有物件
2. 插件读取这些物件的 alias，提取其 `[Object.0]` 或 `[0.0]` 起始的效果链
3. 生成时沿用模板效果链，替换再生位置、速度、循环和帧范围等参数
4. 效果链中的隐藏键（如 `Group=1`、`Group2=1`）原样保留

### 统一模板 Alias 的节标题

`get_object_alias()` 返回 `[Object]` 和 `[Object.N]`，`create_object_from_alias()` 接受 `[0]` 和 `[0.N]`。提取模板链时，插件会把 `[Object.N]` 改写为 `[0.N]`。

---

## 多模板映射

选中至少两个模板后，可以选择下列分配方式。

### 顺序轮替

按模板索引循环。以三个模板为例，顺序是 `0 → 1 → 2 → 0`，倒序是 `2 → 1 → 0 → 2`。洗牌顺序由工程文件路径的哈希决定。

### 随机抽选

插件用工程文件路径的哈希和全局物件索引抽选模板。在相同条件下，重复生成会得到同样的分配。开启「禁止连续重复」后，抽中上一个模板时改用模板列表里的下一项。

### 和弦映射

将多音符策略设为「全部独立」。同一帧起始的多个音符算作一个和弦，模板按音符在和弦中的位置分配。`chord.index` 是音符在和弦里的位置，从 1 开始。`chord.count` 是和弦的音符数。

---

### 动画序列 [beta]

选中的模板按时间轴顺序组成一个动画序列。源范围从最早的起始帧到最晚的结束帧。整段序列一起分配图层，序列内各物件的相对层差会保留。

开启「允许拉伸」后，插件把整段动画映射到同步模式算出的音符范围内，各物件的时长和间隙按比例变化。关闭后，插件尽量保留模板物件的绝对时长，超出音符范围的尾部会裁掉。

动画序列仍是 beta。部分模板链、层分配策略和复杂和弦组合还没有完整测试。

## 层分配算法

优化模式采用贪婪首次适配。从 `base_layer` 开始逐层查找，复用第一个结束位置早于新物件起始位置的图层。没有符合条件的图层时，再开一层。

### 层分配策略

- **优化模式（0）**：尽可能复用图层，使图层数最少
- **持续累加模式（1）**：每个新物件都尝试放在新图层，仅当所有图层都冲突时才复用
- **交替换行（2）**：奇数索引物件使用图层组 A，偶数索引使用图层组 B，各自内部优化

### 反转轨道顺序

层分配完成后反转图层顺序，最大和最小的图层号互换，中间层按相同规则反转。

---

## 帧计算

AviUtl2 的显示帧从 1 开始。以跟随音符时长的情况为例，先算未取整的起止位置，再得到显示帧。

```
obj_fp = pos * fps + 1.0
bf = obj_fp + length * fps - 1
sf = frame_round(obj_fp)       // 显示起始帧
ef = frame_round(bf)           // 显示结束帧
```

层分配按输出的 `sf` 和 `ef` 判断图层是否空闲。默认向上取整（`use_round_up`），和 AviUtl2 的 BPM 网格一致。关闭后改用四舍五入，物件可能和网格错开一帧。

`create_object_from_alias` 和 `create_object_from_media_file` 的 `frame` 参数从 0 开始。调用时传 `sf - 1`。`length` 参数传 `ef - sf`，按宿主包含结束端偏移的规则计算。

---

## 效果链编辑器技术细节

### 效果链解析

`parse_effect_chain()` 查找模板 Alias 中的 `[0.N]` 节，从 `effect.name=` 读取效果类型，其余 `键=值` 对作为参数。`find_effect()` 从 `effect_dict` 查询中文显示名。

### 参数 Bake 注入

`inject_param_bakes()` 在目标 `[0.N]` 节查找参数。已有的值直接替换，缺少的参数追加到节内。逗号分隔的运动参数只替换指定的起点或终点，方法、曲线等字段原样保留。带 `.1` 后缀的配对参数独立处理。

### 预设注入

`inject_presets()` 把现有效果链拆成节，再把翻转等预设插入指定位置。多个预设按位置稳定排序，插入后重新给各节编号。

### 表达式求值

`ExprEvaluator` 用递归下降分析表达式，运算优先级由下面的语法规则定义。

```
expr     = or_expr
or_expr  = and_expr ( "||" and_expr )*
and_expr = eq_expr  ( "&&" eq_expr )*
eq_expr  = rel_expr ( ( "==" | "!=" ) rel_expr )*
rel_expr = add_expr ( ( "<=" | ">=" | "<" | ">" ) add_expr )*
add_expr = mul_expr ( ( "+" | "-" ) mul_expr )*
mul_expr = unary    ( ( "*" | "/" | "%" ) unary )*
unary    = ( "!" | "-" ) unary | primary
primary  = number | identifier [ "(" args ")" ] | "(" expr ")"
```

数学函数包括 `abs`、`floor`、`ceil`、`round`、`sin`、`cos`、`sqrt`、`pow`、`min`、`max` 和 `clamp`。`rand(min, max)` 和 `rand_int(min, max)` 的结果由随机种子决定。`map_pitch(lo, hi)` 则按 `note.pitch_ratio` 线性映射到指定范围。

---

## 持久化系统

插件通过 `PROJECT_FILE` 把中间列常规参数、导入设置和工程历史写入 AviUtl2 工程，键名以 `rppinexo.` 开头。常规参数可在同一工程中从一个模板物件切换到另一个模板物件时沿用。

轨道选择以及效果链编辑器中的参数 bake、预设卡片位置保存在当前 AviUtl2 会话内。轨道选择可在同一导入工程中迁移到另一个模板物件；效果链设置按 AviUtl2 物件 ID 分开记忆。恢复 bake 时按效果名称、效果出现次序和参数名称匹配，不存在的条目会跳过。新建或加载宿主工程、退出 AviUtl2 时，会话记忆清除。

常规配置和效果链的全局默认值独立保存在 AviUtl2 应用数据目录下的 AutoZWJ.configuration-defaults.bin 文件中。常规配置按工程中缺少的字段补齐，效果链仅用于尚无物件记忆的模板。

| 键名 | 内容 |
|----------|------|
| `rppinexo.file_path` | 当前加载的工程文件路径 |
| `rppinexo.history_N` | 第 N 条历史记录的文件路径 |
| `rppinexo.history_offset_N` | 第 N 条历史记录的基准时间偏移 |
| `rppinexo.alt_flip` / `flip_type` / `flip_counter_mode` | 翻转设置 |
| `rppinexo.mapping_strategy` / `mapping_sequential_order` / `mapping_no_consecutive` | 多源映射设置 |
| ... | 其余所有 OutputConfig 字段 |

读取 AviUtl2 工程设置时，`load_project_state_from_project_file()` 会先清空当前工程状态，再从对应的 `PROJECT_FILE` 读回设置。

---

## 文件拖放支持

把 `.rpp`、`.mid`、`.midi`、`.ust` 或 `.ustx` 文件拖到 AviUtl2 窗口。插件会解析文件并加入历史记录。拖放无反应时，到「设置 → 导入插件设置」检查扩展名是否已列入支持的文件类型。

---

## BPM 网格同步工具

`src/tools/tempo/tempo_apply.cpp` 用 `set_grid_bpm_list` 写入速度图，用 `set_mark_frame` 写入 REAPER 的 `MARKER`。

### 速度图转换

`tempo_map_to_bpm_info()`（`src/parsers/tempo_convert.h`）以秒为单位把 MIDI 和 RPP 的速度图转换成 `BPM_INFO[]`。同一时间点有多个事件时，拍号事件优先于速度事件。

基准时间偏移加到每个 `BPM_INFO.start` 上，`offset` 始终为 0。每个变速点从自己的 `start` 起按 `beat` 画拍线。RPP 标记点使用同一基准时间、场景帧率和取整设置，标记名存入备忘录。

### 触发方式

在导航栏选择「工具 → 应用BPM网格到时间轴」，插件会通过 `call_edit_section_param` 回调写入。这项操作需要手动触发。

---

## 国际化（i18n）

### 语言资源

| 文件 | 语言 |
|------|------|
| `src/i18n/lang/zh-CN.ini` | 简体中文（默认） |
| `src/i18n/lang/en.ini` | 英语 |
| `src/i18n/lang/ja.ini` | 日本語 |

CMake 用 `configure_file()` 把语言文件嵌入 `i18n_embedded.h`。插件运行时直接读取内置翻译。

### 语言检测与切换

首次启动时，`HostLangDetector` 通过 AviUtl2 SDK 的 `get_language_text()` 判断宿主界面的语言。检测不到时，用 `GetUserDefaultLocaleName()` 读取系统区域设置。

在「语言设置」菜单中可以切换简体中文（`zh-CN`）、英语（`en`）或日语（`ja`）。选择保存在 `%APPDATA%\AutoZWJ\settings.ini` 的 `[AutoZWJ]` 节。

### API

```cpp
void i18n_init();                          // 初始化：加载嵌入资源 + 读取设置
const char* tr(const char* zh_key);        // 查字典，未命中返回原文
std::string tr_str(const char* zh_key);    // 返回 std::string 版本
void set_language(Lang lang);              // 切换语言并持久化
Lang get_language();                       // 获取当前语言
template<typename... Args>
std::string tr_fmt(zh_key, args...);       // 格式化翻译字符串（C++20 std::format）
```

界面文案用 `tr()` 按中文原文查翻译。效果名称在运行时交给 AviUtl2 SDK 的 `get_language_text()` 翻译。

---

## 界面字体与简体中文支持

AviUtl2 的默认主题字体 `Yu Gothic UI` 缺少部分简体字形，中文可能显示成问号。一些字体有相应字符，但会显示为日文字形。插件会在简体中文宿主下检查字体，并为缺字补上字形。

1. 首次启动时，通过 `get_language_text()` 检查宿主的界面语言。只在简体中文宿主下校正字体，并把 `font_auto_setup_done` 写入 `AutoZWJ.preferences.ini`，以后保留用户自己选的字体。
2. `src/ui/font_support.cpp` 枚举已安装字体，避免把 GDI 临时替换的字体当成用户所选字体。字体须覆盖简体中文测试文本，签名也须声明 GB2312 代码页。像 `Yu Gothic UI`、`Meiryo` 和 `MS Gothic` 这样只声明日文代码页的字体会被排除。
3. 当前字体不合适时，依次检查 `Microsoft YaHei`、`Microsoft YaHei UI`、`Noto Sans SC`、`DengXian` 和 `SimSun`，使用首个可用字体。如果都不可用，就保留原字体，并在宿主控制台写入以 `AutoZWJ:` 开头的日志。
4. 主字体缺少简体字形时，ImGui 字体图集会用微软雅黑补字。

在首选项的「字体设置」中，可以选「跟随AviUtl2主题」，也可以指定其他字体。点击「恢复默认」时会一并重置首次启动标记。
