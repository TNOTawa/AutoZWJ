#include "ui_components.h"
#include "i18n/i18n.h"
#include "ui/ui_config.h"
#include "core/app_message.h"
#include "effect/effect_dict.h"
#include "ui/file_picker.h"
#include "ui/imgui_window.h"
#include "ui/effect_chain_editor.h"
#include "chain/template_chain.h"
#include "tools/tempo/tempo_apply.h"
#include "adapters/menu_registry.h"
#include "adapters/motion_curves.h"
#include "adapters/configuration_defaults_store.h"
#include <algorithm>
#include <sstream>

AppPage g_current_page = AppPage::Config;
static bool g_show_no_project_popup = false;
static bool g_show_feature_switches = false;
static bool g_show_preferences = false;
static void render_preferences_popup();
static bool g_show_preferences_reset_confirm = false;
static std::vector<std::wstring> g_available_fonts;
static bool g_available_fonts_loaded = false;

void request_preferences_popup() {
    g_show_preferences = true;
}

struct FontEnumContext {
    std::vector<std::wstring>* fonts;
};

static void enum_font_callback(void* param, LPCWSTR name) {
    auto* ctx = static_cast<FontEnumContext*>(param);
    if (ctx && ctx->fonts && name && name[0]) ctx->fonts->push_back(name);
}

static void refresh_available_fonts() {
    g_available_fonts.clear();
    if (g_host.edit_handle && g_host.edit_handle->enum_font_name) {
        FontEnumContext ctx{&g_available_fonts};
        g_host.edit_handle->enum_font_name(&ctx, enum_font_callback);
    }
    std::sort(g_available_fonts.begin(), g_available_fonts.end());
    g_available_fonts.erase(std::unique(g_available_fonts.begin(), g_available_fonts.end()), g_available_fonts.end());
    g_available_fonts_loaded = true;
}

// ---------------------------------------------------------------------------
// 目录持久化
// ---------------------------------------------------------------------------
std::wstring load_last_directory() {
    return g_app.project.last_directory;
}

void save_last_directory(const std::wstring& dir) {
    g_app.project.last_directory = dir;
}

// ---------------------------------------------------------------------------
// REAPER.ini 最近文件（直接读取原始字节，自适应编码）
// ---------------------------------------------------------------------------
static std::vector<std::wstring> get_reaper_recent_files_internal() {
    std::vector<std::wstring> result;

    wchar_t ini_path_w[MAX_PATH] = {};
    ExpandEnvironmentStringsW(L"%APPDATA%\\REAPER\\REAPER.ini", ini_path_w, MAX_PATH);

    HANDLE hFile = CreateFileW(ini_path_w, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return result;

    LARGE_INTEGER size;
    if (!GetFileSizeEx(hFile, &size) || size.QuadPart <= 0) { CloseHandle(hFile); return result; }
    std::string raw((size_t)size.QuadPart, '\0');
    DWORD read = 0;
    BOOL ok = ReadFile(hFile, &raw[0], (DWORD)size.QuadPart, &read, nullptr);
    CloseHandle(hFile);
    if (!ok || read != (DWORD)size.QuadPart) return result;
    raw.resize(read);

    std::string content;
    if (raw.size() >= 3 && (unsigned char)raw[0] == 0xEF && (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF) {
        content = raw.substr(3);
    } else if (raw.size() >= 2 && (unsigned char)raw[0] == 0xFF && (unsigned char)raw[1] == 0xFE) {
        int len = WideCharToMultiByte(CP_UTF8, 0, (const wchar_t*)(raw.c_str() + 2), -1, nullptr, 0, nullptr, nullptr);
        if (len > 0) {
            content.resize(len - 1);
            WideCharToMultiByte(CP_UTF8, 0, (const wchar_t*)(raw.c_str() + 2), -1, &content[0], len, nullptr, nullptr);
        }
    } else {
        content = raw;
        if (!is_valid_utf8(content)) {
            content = maybe_cp932_to_utf8(content);
        }
    }

    struct RecentEntry {
        int num;
        std::wstring path;
    };
    std::vector<RecentEntry> entries;

    std::istringstream iss(content);
    std::string line;
    bool in_recent = false;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "[Recent]") {
            in_recent = true;
            continue;
        }
        if (in_recent) {
            if (!line.empty() && line[0] == '[') {
                in_recent = false;
                continue;
            }
            size_t eq = line.find('=');
            if (eq != std::string::npos) {
                std::string key = line.substr(0, eq);
                if (key.find("recent") == 0) {
                    int num = std::atoi(key.c_str() + 6);
                    std::string val = line.substr(eq + 1);
                    entries.push_back({num, utf8_to_wide(val)});
                }
            }
        }
    }

    std::sort(entries.begin(), entries.end(), [](const RecentEntry& a, const RecentEntry& b) {
        return a.num > b.num;
    });
    for (auto& e : entries) result.push_back(e.path);
    return result;
}

// ---------------------------------------------------------------------------
// 幽灵按钮（暗底 + 白字 + 白边框）
// ---------------------------------------------------------------------------
static bool GhostButton(const char* label, const ImVec2& size = ImVec2(0,0)) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UI::COL_BG_ELEVATED);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, UI::COL_BG_SURFACE_ACTIVE);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    bool ret = ImGui::Button(label, size);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    return ret;
}

static bool GhostSmallButton(const char* label) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UI::COL_BG_ELEVATED);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, UI::COL_BG_SURFACE_ACTIVE);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    bool ret = ImGui::SmallButton(label);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    return ret;
}

// ---------------------------------------------------------------------------
// 结果栏（最近一次操作结果：成功次要色 / 失败警告色）
// ---------------------------------------------------------------------------
void render_message_bar() {
    const AppMessage& msg = app_msg_current();
    if (msg.text.empty()) return;

    ImGui::PushStyleColor(ImGuiCol_Text,
        (msg.severity == AppMsgSeverity::Error || msg.severity == AppMsgSeverity::Warn)
            ? UI::COL_WARNING_TEXT : UI::COL_TEXT_SECONDARY);
    ImGui::TextUnformatted(msg.text.c_str());
    ImGui::PopStyleColor();
}

// ---------------------------------------------------------------------------
// 轨道树（复用组件，制表符直角分支可视化）
// ---------------------------------------------------------------------------
static void render_flat_track_node(size_t idx, bool read_only) {
    auto& tracks = g_app.project.tracks;
    TrackNode& node = tracks[idx];
    int d = node.depth;
    bool is_empty = (node.count <= 0);

    ImGui::PushID(node.number);

    // 构建制表符前缀
    std::string prefix;
    for (int level = 0; level < d; level++) {
        bool ancestor_has_next = false;
        int ancestor_idx = -1;
        for (int j = (int)idx - 1; j >= 0; j--) {
            if (tracks[j].depth == level) {
                ancestor_idx = j;
                break;
            }
        }
        if (ancestor_idx >= 0) {
            for (size_t j = ancestor_idx + 1; j < tracks.size(); j++) {
                if (tracks[j].depth < level) break;
                if (tracks[j].depth == level) {
                    ancestor_has_next = true;
                    break;
                }
            }
        }
        prefix += ancestor_has_next ? u8"│   " : u8"    ";
    }

    if (d > 0) {
        bool has_next_sibling = false;
        for (size_t j = idx + 1; j < tracks.size(); j++) {
            if (tracks[j].depth < d) break;
            if (tracks[j].depth == d) {
                has_next_sibling = true;
                break;
            }
        }
        prefix += has_next_sibling ? u8"├── " : u8"└── ";
    }

    float line_h = UI::TREE_LINE_HEIGHT();
    ImVec2 cursor_start = ImGui::GetCursorScreenPos();

    // 整行 Selectable（空标签，仅作交互区域）
    ImGuiSelectableFlags flags = ImGuiSelectableFlags_SpanAllColumns;
    if (read_only || is_empty) {
        flags |= ImGuiSelectableFlags_Disabled;
    }

    bool selected = node.selected;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    if (ImGui::Selectable(("##sel" + std::to_string(node.number)).c_str(), selected, flags, ImVec2(0, line_h))) {
        if (!read_only && !is_empty) {
            node.selected = !node.selected;
            capture_track_selection(g_app.config_memory, g_app.project);
        }
    }
    ImGui::PopStyleVar();

    // 选中指示：最左侧蓝色竖线
    if (node.selected) {
        ImVec2 rmin = ImGui::GetItemRectMin();
        ImVec2 rmax = ImGui::GetItemRectMax();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(
            ImVec2(rmin.x, rmin.y + 3),
            ImVec2(rmin.x + 3, rmax.y - 3),
            ImGui::GetColorU32(UI::COL_ACCENT),
            1.5f
        );
    }

    // 在同一行渲染文本
    ImGui::SameLine();
    ImVec2 text_pos = ImGui::GetCursorScreenPos();
    float text_y_offset = (line_h - ImGui::GetTextLineHeight()) * 0.5f;
    ImGui::SetCursorScreenPos(ImVec2(text_pos.x, cursor_start.y + text_y_offset));

    // 前缀（分支线，灰色）
    ImGui::PushStyleColor(ImGuiCol_Text, UI::COL_TREE_BRANCH);
    ImGui::TextUnformatted(prefix.c_str());
    ImGui::PopStyleColor();
    ImGui::SameLine();

    // 编号（粗体）
    std::string num_str = std::to_string(node.number);
    if (g_font_bold && g_font_bold != g_font_normal) {
        ImGui::PushFont(g_font_bold);
    }
    ImGui::TextColored(UI::COL_TRACK_NUM, "%s", num_str.c_str());
    if (g_font_bold && g_font_bold != g_font_normal) {
        ImGui::PopFont();
    }
    ImGui::SameLine();

    // 名称
    std::string name_utf8 = wide_to_utf8(node.name);
    if (name_utf8.empty()) {
        name_utf8 = "Track " + std::to_string(node.number);
    }
    if (is_empty) {
        name_utf8 += tr(u8" (空)");
        ImGui::PushStyleColor(ImGuiCol_Text, UI::COL_TRACK_EMPTY);
    }
    ImGui::TextUnformatted(name_utf8.c_str());
    if (is_empty) {
        ImGui::PopStyleColor();
    }

    ImGui::PopID();
}

void render_track_tree(bool read_only) {
    if (!g_app.project.has_data) {
        ImGui::TextDisabled("%s", tr(u8"未加载音频工程"));
        return;
    }

    ImGui::Text("%s", tr(u8"轨道选择"));
    ImGui::SameLine();

    if (!read_only) {
        if (GhostSmallButton(tr(u8"全选"))) select_all_tracks(g_app);
        ImGui::SameLine();
        if (GhostSmallButton(tr(u8"取消"))) deselect_all_tracks(g_app);
        ImGui::SameLine();
        if (GhostSmallButton(tr(u8"反选"))) invert_track_selection(g_app);
    } else {
        ImGui::TextDisabled("%s", tr(u8"(只读预览)"));
    }

    ImGui::Separator();

    for (size_t i = 0; i < g_app.project.tracks.size(); i++) {
        render_flat_track_node(i, read_only);
    }
}

// ---------------------------------------------------------------------------
// 导航栏
// ---------------------------------------------------------------------------
void render_nav_bar() {
    if (!ImGui::BeginMenuBar()) return;

    bool confirm_cleanup = false;
    // 工具菜单
    if (ImGui::BeginMenu(tr(u8"工具"))) {
        if (ImGui::MenuItem(tr(u8"应用BPM网格到时间轴"))) {
            if (g_app.project.has_data) {
                apply_bpm_grid();
            } else {
                g_show_no_project_popup = true;
            }
        }
        confirm_cleanup = ImGui::MenuItem(tr(u8"清理未使用的运动曲线"));
        ImGui::Separator();
        if (ImGui::MenuItem(tr(u8"功能开关页面"))) {
            // 不能在此处直接 OpenPopup：菜单内弹出的 popup 会因 ID 上下文
            // 与菜单关闭连带问题无法显示，须在菜单外延迟打开（同 BPM 提示）
            g_show_feature_switches = true;
        }
        if (ImGui::MenuItem(tr(u8"首选项..."))) {
            request_preferences_popup();
        }
        ImGui::EndMenu();
    }

    // 语言设置菜单
    if (ImGui::BeginMenu(tr(u8"语言设置"))) {
        int lang_idx = get_language_index();
        if (ImGui::MenuItem(u8"中文", nullptr, lang_idx == 0)) {
            set_language(Lang::ZhCN);
        }
        if (ImGui::MenuItem("English", nullptr, lang_idx == 1)) {
            set_language(Lang::En);
        }
        if (ImGui::MenuItem(u8"日本語", nullptr, lang_idx == 2)) {
            set_language(Lang::Ja);
        }
        ImGui::Separator();
        ImGui::TextDisabled("%s", tr(u8"宿主菜单需重启 AviUtl2 生效"));
        ImGui::EndMenu();
    }

    if (g_current_page == AppPage::Config) {
        // 右侧：效果链编辑（粗体、高亮背景）
        float bar_width = ImGui::GetWindowWidth();
        float left_x = ImGui::GetCursorPosX();
        float right_x = bar_width - UI::EFFECT_CHAIN_BUTTON_WIDTH() - ImGui::GetStyle().FramePadding.x * 2 - UI::S(12.0f);
        float space = right_x - left_x;
        if (space > 0) {
            ImGui::SameLine(space);
        }

        if (g_show_effect_editor) {
            ImGui::PushStyleColor(ImGuiCol_Button, UI::COL_ACCENT);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UI::COL_ACCENT_HOVER);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, UI::COL_ACCENT_ACTIVE);
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, UI::COL_EFFECT_CHAIN_BG);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, UI::COL_EFFECT_CHAIN_HOVER);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, UI::COL_EFFECT_CHAIN_ACTIVE);
        }
        ImGui::PushStyleColor(ImGuiCol_Text, UI::COL_TEXT_PRIMARY);

        if (g_font_bold && g_font_bold != g_font_normal) {
            ImGui::PushFont(g_font_bold);
        }

        if (ImGui::Button(tr(u8"效果链编辑"), ImVec2(UI::EFFECT_CHAIN_BUTTON_WIDTH(), 0))) {
            g_show_effect_editor = !g_show_effect_editor;
        }

        if (g_font_bold && g_font_bold != g_font_normal) {
            ImGui::PopFont();
        }
        ImGui::PopStyleColor(4);
    }

    ImGui::EndMenuBar();

    if (confirm_cleanup) ImGui::OpenPopup(tr(u8"清理未使用的运动曲线"));
    if (ImGui::BeginPopupModal(tr(u8"清理未使用的运动曲线"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(tr(u8"将检查所有场景，只删除没有物件使用的曲线。"));
        ImGui::TextUnformatted(tr(u8"清理无法撤销。剪贴板和撤销记录中的物件可能丢失动效。"));
        if (ImGui::Button(tr(u8"取消"), ImVec2(UI::S(100), 0))) ImGui::CloseCurrentPopup();
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button(tr(u8"清理"), ImVec2(UI::S(100), 0))) {
            ImGui::CloseCurrentPopup();
            const auto result = motion::cleanup(g_host.edit_handle);
            if (!result.complete) {
                app_msg_set(AppMsgSeverity::Warn, tr_str(u8"未能检查所有场景或返回原场景，未清理曲线"));
                if (g_host.logger) g_host.logger->warn(g_host.logger, L"AutoZWJ: curve cleanup aborted");
            } else if (!result.removed) {
                app_msg_set(AppMsgSeverity::Info, tr_fmt(u8"已检查 {} 个场景，没有未使用的运动曲线", result.scenes));
            } else {
                app_msg_set(AppMsgSeverity::Success,
                    tr_fmt(u8"已检查 {} 个场景，清理 {} 条曲线（{} 字节）。请保存工程。",
                           result.scenes, result.removed, result.bytes));
            }
        }
        ImGui::EndPopup();
    }

    if (g_show_no_project_popup) {
        g_show_no_project_popup = false;
        ImGui::OpenPopup(tr(u8"BPM网格提示"));
    }
    if (ImGui::BeginPopupModal(tr(u8"BPM网格提示"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%s", tr(u8"请先导入工程文件"));
        if (ImGui::Button(tr(u8"确定"), ImVec2(UI::S(80), 0))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // 功能开关页面：右键菜单注册项与解析功能开关
    if (g_show_feature_switches) {
        g_show_feature_switches = false;
        ImGui::OpenPopup(tr(u8"功能开关页面"));
    }
    if (ImGui::BeginPopupModal(tr(u8"功能开关页面"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%s", tr(u8"右键菜单注册项"));
        ImGui::Separator();

        bool menu_changed = false;
        for (auto& e : menu_registry_all()) {
            bool enabled = e.enabled;
            if (ImGui::Checkbox(tr(e.label_key.c_str()), &enabled)) {
                e.enabled = enabled;
                menu_changed = true;
            }
        }
        if (menu_changed) {
            menu_registry_save();
        }

        if (!feature_registry_all().empty()) {
            ImGui::Spacing();
            ImGui::Text("%s", tr(u8"解析功能"));
            ImGui::Separator();

            bool feature_changed = false;
            for (auto& e : feature_registry_all()) {
                bool enabled = e.enabled;
                if (ImGui::Checkbox(tr(e.label_key.c_str()), &enabled)) {
                    e.enabled = enabled;
                    feature_changed = true;
                }
            }
            if (feature_changed) {
                feature_registry_save();
            }
            ImGui::TextDisabled("%s", tr(u8"解析功能设置在下次导入工程时生效"));
        }

        ImGui::Separator();
        ImGui::TextDisabled("%s", tr(u8"宿主菜单需重启 AviUtl2 生效"));
        if (ImGui::Button(tr(u8"关闭"), ImVec2(UI::S(80), 0))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    render_preferences_popup();
}

static void render_preferences_popup() {
    if (g_show_preferences) {
        g_show_preferences = false;
        ImGui::OpenPopup(tr(u8"首选项"));
    }
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0),
        ImVec2(std::max(1.0f, display.x - UI::S(32.0f)), std::max(1.0f, display.y - UI::S(32.0f))));
    if (!ImGui::BeginPopupModal(tr(u8"首选项"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

    Preferences& pref = preferences();
    if (!g_available_fonts_loaded) refresh_available_fonts();

    ImGui::Text("%s", tr(u8"解析设置"));
    ImGui::Separator();
    bool parse_xmidi = pref.parse_rpp_xmidi_notes;
    if (ImGui::Checkbox(tr(u8"将XMIDI物件按音符解析"), &parse_xmidi)) {
        pref.parse_rpp_xmidi_notes = parse_xmidi;
        preferences_save();
    }
    if (ImGui::Button(tr(u8"恢复默认##xmidi"))) {
        preferences_reset_xmidi();
    }

    ImGui::Spacing();
    ImGui::Text("%s", tr(u8"生成设置"));
    ImGui::Separator();
    if (ImGui::Checkbox(tr(u8"使用旧版生成逻辑"), &pref.legacy_generation))
        preferences_save();

    ImGui::Spacing();
    ImGui::Text("%s", tr(u8"窗口设置"));
    ImGui::Separator();
    int width = pref.window_width;
    int height = pref.window_height;
    bool size_edited = false;
    ImGui::SetNextItemWidth(UI::S(180.0f));
    ImGui::InputInt(tr(u8"宽度##window"), &width, 10, 100);
    if (ImGui::IsItemDeactivatedAfterEdit()) size_edited = true;
    ImGui::SetNextItemWidth(UI::S(180.0f));
    ImGui::InputInt(tr(u8"高度##window"), &height, 10, 100);
    if (ImGui::IsItemDeactivatedAfterEdit()) size_edited = true;
    if (size_edited) {
        pref.window_width = std::clamp(width, Preferences::kMinWindowWidth, Preferences::kMaxWindowWidth);
        pref.window_height = std::clamp(height, Preferences::kMinWindowHeight, Preferences::kMaxWindowHeight);
        preferences_save();
        imgui_window_apply_window_size();
    }
    if (ImGui::Button(tr(u8"恢复默认##window"))) {
        preferences_reset_window_size();
        imgui_window_apply_window_size();
    }

    ImGui::Spacing();
    ImGui::Text("%s", tr(u8"字体设置"));
    ImGui::Separator();
    std::wstring host_font;
    host_get_default_font(host_font);
    std::string preview = pref.font_name.empty()
        ? tr_str(u8"跟随AviUtl2主题") : wide_to_utf8(pref.font_name);
    ImGui::SetNextItemWidth(std::min(UI::S(360.0f), std::max(UI::S(100.0f), display.x - UI::S(96.0f))));
    if (ImGui::BeginCombo("##UIFont", preview.c_str())) {
        bool follow_selected = pref.font_name.empty();
        if (ImGui::Selectable(tr(u8"跟随AviUtl2主题"), follow_selected)) {
            pref.font_name.clear();
            preferences_save();
            imgui_window_reload_fonts();
        }
        for (const auto& font : g_available_fonts) {
            bool selected = pref.font_name == font;
            std::string label = wide_to_utf8(font);
            if (ImGui::Selectable(label.c_str(), selected)) {
                pref.font_name = font;
                preferences_save();
                imgui_window_reload_fonts();
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    if (ImGui::Button(tr(u8"刷新字体列表"))) refresh_available_fonts();
    if (!host_font.empty()) {
        ImGui::TextDisabled("%s: %s", tr(u8"当前主题字体"), wide_to_utf8(host_font).c_str());
    }
    if (ImGui::Button(tr(u8"恢复默认##font"))) {
        preferences_reset_font();
        imgui_window_reload_fonts();
    }

    float font_size = pref.font_size;
    ImGui::SetNextItemWidth(UI::S(180.0f));
    if (ImGui::InputFloat(tr(u8"字号"), &font_size, 1.0f, 2.0f, "%.1f")) {
        pref.font_size = std::clamp(font_size, Preferences::kMinFontSize, Preferences::kMaxFontSize);
        preferences_save();  // 字号由逐帧同步生效，不重建字体集也不动窗口尺寸
    }
    if (ImGui::Button(tr(u8"恢复默认##font_size"))) {
        preferences_reset_font_size();
    }

    ImGui::Spacing();
    ImGui::Text("%s", tr(u8"编辑器设置"));
    ImGui::Separator();
    bool editor_default = pref.effect_editor_default;
    if (ImGui::Checkbox(tr(u8"效果链编辑器默认开启"), &editor_default)) {
        pref.effect_editor_default = editor_default;
        preferences_save();
    }
    if (ImGui::Button(tr(u8"恢复默认##editor"))) {
        preferences_reset_effect_editor();
    }

    ImGui::Spacing();
    ImGui::Separator();
    if (ImGui::Button(tr(u8"恢复所有默认配置"))) {
        g_show_preferences_reset_confirm = true;
    }
    ImGui::SameLine();
    if (ImGui::Button(tr(u8"关闭"))) ImGui::CloseCurrentPopup();

    if (g_show_preferences_reset_confirm) {
        g_show_preferences_reset_confirm = false;
        ImGui::OpenPopup(tr(u8"确认恢复所有默认配置"));
    }
    if (ImGui::BeginPopupModal(tr(u8"确认恢复所有默认配置"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%s", tr(u8"确定要恢复所有首选项的默认配置吗？"));
        if (ImGui::Button(tr(u8"确定"), ImVec2(UI::S(90), 0))) {
            preferences_reset_all();
            imgui_window_apply_window_size();
            imgui_window_reload_fonts();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr(u8"取消"), ImVec2(UI::S(90), 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::EndPopup();
}

// ---------------------------------------------------------------------------
// 工程导入独立页面
// ---------------------------------------------------------------------------
void render_import_page() {
    ImGui::Text("%s", tr(u8"工程导入"));
    ImGui::Separator();

    // --- REAPER 最近文件下拉框 ---
    static std::vector<std::wstring> recent_files;
    static int selected_recent_idx = -1;
    static AppPage last_page = AppPage::Config;

    if (last_page != g_current_page) {
        last_page = g_current_page;
        if (g_current_page == AppPage::Import) {
            recent_files = get_reaper_recent_files_internal();
            selected_recent_idx = -1;
        }
    }

    if (GhostButton(tr(u8"刷新"))) {
        recent_files = get_reaper_recent_files_internal();
        selected_recent_idx = -1;
    }
    ImGui::SameLine();

    std::string combo_preview = tr_str(u8"选择 REAPER 最近文件...");
    if (selected_recent_idx >= 0 && selected_recent_idx < (int)recent_files.size()) {
        std::string name = wide_to_utf8(recent_files[selected_recent_idx]);
        size_t sep = name.find_last_of("\\/");
        combo_preview = (sep != std::string::npos) ? name.substr(sep + 1) : name;
    }

    ImGui::SetNextItemWidth(UI::S(280));
    if (ImGui::BeginCombo("##RecentCombo", combo_preview.c_str())) {
        for (int i = 0; i < (int)recent_files.size(); i++) {
            std::string name = wide_to_utf8(recent_files[i]);
            bool is_selected = (selected_recent_idx == i);
            if (ImGui::Selectable(name.c_str(), is_selected)) {
                selected_recent_idx = i;
                if (select_project(g_app, recent_files[i])) {
                    size_t sep = recent_files[i].find_last_of(L"\\/");
                    if (sep != std::wstring::npos) {
                        save_last_directory(recent_files[i].substr(0, sep));
                    }
                }
            }
            if (is_selected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }

    ImGui::SameLine();
    if (GhostButton(tr(u8"浏览..."))) {
        std::wstring init_dir = load_last_directory();
        show_file_picker(GetActiveWindow(), [](const std::wstring& path) {
            if (select_project(g_app, path)) {
                size_t sep = path.find_last_of(L"\\/");
                if (sep != std::wstring::npos) {
                    save_last_directory(path.substr(0, sep));
                }
            }
        }, init_dir);
    }

    ImGui::Spacing();
    ImGui::Separator();

    // --- 轨道树（可滚动区域，留空间给底部按钮）---
    float msg_height = app_msg_current().text.empty() ? 0.0f : ImGui::GetFrameHeightWithSpacing();
    float button_height = UI::S(45.0f);
    float avail_h = ImGui::GetContentRegionAvail().y - button_height - msg_height - ImGui::GetStyle().ItemSpacing.y;

    ImGui::BeginChild("ImportTreeScroll", ImVec2(0, std::max(avail_h, UI::S(100.0f))), true);
    render_track_tree(true);
    ImGui::EndChild();

    // --- 结果栏 ---
    render_message_bar();

    // --- 底部固定按钮区：确认导入 / 取消 ---
    if (ImGui::Button(tr(u8"确认导入"), ImVec2(UI::S(140), UI::S(35)))) {
        if (g_app.project.has_data) {
            // 恢复上次使用的模板（如有），无条件进入配置页；无模板时由配置页横幅引导
            if (!g_app.project.template_alias.empty() && g_app.templates.empty()) {
                TemplateEntry te;
                te.alias = g_app.project.template_alias;
                te.chain = extract_template_chain(te.alias);
                g_app.templates.push_back({std::move(te), {}, {}, {}});
                refresh_template_effects();
            }
            g_current_page = AppPage::Config;
        } else {
            ImGui::OpenPopup(tr(u8"提示"));
        }
    }
    ImGui::SameLine();
    if (ImGui::Button(tr(u8"取消"), ImVec2(UI::S(100), UI::S(35)))) {
        // 误触进入导入页的退出通道：有工程回配置页，无工程关闭窗口
        if (g_app.project.has_data) {
            g_current_page = AppPage::Config;
        } else {
            imgui_window_hide();
        }
    }

    if (ImGui::BeginPopupModal(tr(u8"提示"), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%s", tr(u8"请先选择一个工程文件"));
        if (ImGui::Button(tr(u8"确定"), ImVec2(UI::S(80), 0))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

// ---------------------------------------------------------------------------
// 配置导入页面（主页面）
// ---------------------------------------------------------------------------
static void render_header_panel() {
    std::string preview;
    std::string stats;
    if (g_app.project.has_data) {
        preview = wide_to_utf8(g_app.project.file_name);
        std::wstring summary = get_project_summary(g_app);
        std::string summary_utf8 = wide_to_utf8(summary);
        size_t sep = summary_utf8.find(" | ");
        if (sep != std::string::npos) {
            stats = summary_utf8.substr(sep + 3);
        }
    } else {
        preview = tr_str(u8"未加载音频工程");
    }

    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.45f);
    if (ImGui::BeginCombo("##ProjectCombo", preview.c_str())) {
        if (ImGui::Selectable(tr(u8"导入新工程..."))) {
            g_current_page = AppPage::Import;
        }
        if (!g_app.project.file_history.empty()) {
            ImGui::Separator();
            ImGui::TextDisabled("%s", tr(u8"历史记录"));
        }
        for (int i = 0; i < (int)g_app.project.file_history.size(); i++) {
            const std::wstring& path = g_app.project.file_history[i].path;
            std::string name = wide_to_utf8(path);
            size_t sep = name.find_last_of("\\/");
            std::string display = (sep != std::string::npos) ? name.substr(sep + 1) : name;
            bool is_selected = (g_app.project.has_data && g_app.project.file_path == path);

            ImGui::PushID(i);
            if (ImGui::Selectable(display.c_str(), is_selected)) {
                select_project(g_app, path);
            }
            if (ImGui::BeginPopupContextItem()) {
                if (ImGui::MenuItem(tr(u8"删除记录"))) {
                    remove_file_from_history(g_app, i);
                    ImGui::CloseCurrentPopup();
                    i--;   // 删除后回退索引，避免列表跳过下一项
                }
                ImGui::EndPopup();
            }
            if (is_selected) {
                ImGui::SetItemDefaultFocus();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }

    if (!stats.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("| %s", stats.c_str());
    } else if (!g_app.project.has_data) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", tr(u8"(从下拉框选择历史工程，或导入新工程)"));
    }
}

void render_config_page() {
    render_header_panel();
    ImGui::Separator();

    // 无模板引导横幅：未选择模板物件时提示下一步操作，生成按钮由 render_action_bar 禁用
    if (g_app.project.has_data && g_app.templates.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, UI::COL_WARNING_TEXT);
        ImGui::Text("%s", tr(u8"未选择模板物件：请在时间轴右键任意物件 → 配置导入..."));
        ImGui::PopStyleColor();
        ImGui::Separator();
    }

    float msg_h = app_msg_current().text.empty() ? 0.0f : ImGui::GetFrameHeightWithSpacing();
    float avail_h = ImGui::GetContentRegionAvail().y - UI::S(50.0f) - msg_h;
    float avail_w = ImGui::GetContentRegionAvail().x;

    static float anim_width = 0.0f;
    float target_w = g_show_effect_editor ? (avail_w * 0.34f) : 0.0f;
    anim_width = anim_width + (target_w - anim_width) * 0.15f;
    const float kMinRemaining = UI::S(260.0f);
    anim_width = std::max(0.0f, std::min(anim_width, std::max(avail_w - kMinRemaining, 0.0f)));

    if (anim_width < 1.0f) {
        // === 双列模式 ===
        ImGui::Columns(2, "main_cols", false);
        ImGui::SetColumnWidth(0, avail_w * 0.50f);

        // 左列
        ImGui::BeginChild("ConfigLeft", ImVec2(0, avail_h), true);
        render_track_tree(false);
        ImGui::EndChild();

        ImGui::NextColumn();

        // 右列
        ImGui::BeginChild("ConfigRight", ImVec2(0, avail_h), true);
        render_config_panel();
        ImGui::EndChild();
    } else {
        // === 三列模式 ===
        float remaining = avail_w - anim_width;
        float left_w = remaining * 0.50f;
        float mid_w = remaining - left_w;

        ImGui::Columns(3, "main_cols", false);
        ImGui::SetColumnWidth(0, left_w);
        ImGui::SetColumnWidth(1, mid_w);

        // 左列：轨道树
        ImGui::BeginChild("ConfigLeft", ImVec2(0, avail_h), true);
        render_track_tree(false);
        ImGui::EndChild();

        ImGui::NextColumn();

        // 中列：参数编辑
        ImGui::BeginChild("ConfigMid", ImVec2(0, avail_h), true);
        render_config_panel();
        ImGui::EndChild();

        ImGui::NextColumn();

        // 右列：效果链编辑器
        ImGui::BeginChild("ConfigRight", ImVec2(0, avail_h), true);
        render_effect_chain_panel();
        ImGui::EndChild();
    }

    ImGui::Columns(1);
    render_message_bar();
    render_action_bar();
}

// ---------------------------------------------------------------------------
// 参数设置面板
// ---------------------------------------------------------------------------
// 参数旁悬浮帮助：悬停 (?) 显示说明文字
static void HelpTooltip(const char* text) {
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

void render_config_panel() {
    OutputConfig& cfg = g_app.project.config;
    SceneInfo& info = g_app.scene;

    ImGui::Text("%s", tr(u8"场景信息"));
    ImGui::Separator();
    ImGui::Text("%d x %d @ %d/%d fps  |  %d Hz",
        info.width, info.height, info.rate, info.scale, info.sample_rate);

    if (g_app.scene.valid) {
        cfg.fps_num = info.rate;
        cfg.fps_den = info.scale;
    }

    ImGui::Spacing();
    ImGui::Text("%s", tr(u8"导入设置"));
    ImGui::Separator();
    if (ImGui::InputDouble(tr(u8"基准时间（秒）"), &cfg.base_time_sec, 0.1, 1.0, "%.1f")) {
        update_current_project_offset(g_app, cfg.base_time_sec);
    }
    HelpTooltip(tr(u8"基准时间偏移：正值延后、负值提前，按工程文件自动记忆"));

    ImGui::Spacing();
    ImGui::Text("%s", tr(u8"参数设置"));
    ImGui::Separator();

    bool flip_highlight = (g_highlight_param_id == "flip_config" && g_highlight_timer > 0);
    if (flip_highlight) {
        ImGui::PushStyleColor(ImGuiCol_FrameBg, UI::COL_FLIP_FRAME);
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, UI::COL_FLIP_FRAME_HOVER);
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, UI::COL_FLIP_FRAME_ACTIVE);
        ImGui::PushStyleColor(ImGuiCol_Header, UI::COL_FLIP_HEADER);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, UI::COL_FLIP_HEADER_HOVER);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, UI::COL_FLIP_HEADER_ACTIVE);
    }
    ImGui::Checkbox(tr(u8"交替翻转"), &cfg.alt_flip);
    if (cfg.alt_flip) {
        ImGui::Indent(UI::S(16.0f));
        const char* flip_types[] = {
            tr(u8"左右翻转"),
            tr(u8"上下翻转"),
            tr(u8"顺时针旋转"),
            tr(u8"逆时针旋转")
        };
        int flip_idx = 0;
        if (cfg.flip_type == FLIP_HORIZONTAL) flip_idx = 0;
        else if (cfg.flip_type == FLIP_VERTICAL) flip_idx = 1;
        else if (cfg.flip_type == FLIP_CW) flip_idx = 2;
        else if (cfg.flip_type == FLIP_CCW) flip_idx = 3;
        ImGui::SetNextItemWidth(UI::S(120.0f));
        ImGui::Combo(tr(u8"翻转方向"), &flip_idx, flip_types, 4);
        if (flip_idx == 0) cfg.flip_type = FLIP_HORIZONTAL;
        else if (flip_idx == 1) cfg.flip_type = FLIP_VERTICAL;
        else if (flip_idx == 2) cfg.flip_type = FLIP_CW;
        else cfg.flip_type = FLIP_CCW;

        const bool legacy = preferences().legacy_generation;
        const char* counter_modes[] = { legacy ? tr(u8"全部") : tr(u8"起音"), tr(u8"图层") };
        ImGui::SetNextItemWidth(UI::S(100.0f));
        ImGui::Combo(tr(u8"计数模式"), &cfg.flip_counter_mode, counter_modes, 2);
        HelpTooltip(legacy ? tr(u8"全部：按全局物件顺序计数；图层：仅按当前图层内物件计数")
                           : tr(u8"按起音时，同一轨道内同帧开始的音符一起翻转。按图层时，各层独立计数。"));
        ImGui::Unindent(UI::S(16.0f));
    }
    if (flip_highlight) {
        ImGui::PopStyleColor(6);
    }
    ImGui::Checkbox(tr(u8"向上取整帧"), &cfg.use_round_up);
    HelpTooltip(tr(u8"与 AviUtl2 的 BPM 网格算法一致（向上取整），默认开启；关闭后物件可能与网格不对齐"));

    ImGui::Spacing();
    ImGui::Text("%s", tr(u8"物件与音符同步"));
    ImGui::Separator();

    const char* sync_labels[] = {
        tr(u8"与音符对齐"),
        tr(u8"拉伸到下一音符"),
        tr(u8"拉伸到固定值"),
        tr(u8"仅在间隙生成"),
        tr(u8"仅在间隙并拉伸固定值"),
        tr(u8"拉伸并固定最后一帧")
    };
    const bool legacy = preferences().legacy_generation;
    int mode = cfg.effective_sync_mode(legacy);
    if (ImGui::BeginCombo(tr(u8"同步模式"), sync_labels[mode])) {
        if (!legacy) {
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, 0.0f));
            ImGui::Checkbox(tr(u8"转换运动曲线"), &cfg.convert_curves);
            ImGui::PopStyleVar();
            HelpTooltip(tr(u8"按模板原速播放动效。物件较短时截断，较长时保持结束值。"));
            ImGui::Separator();
        }
        const int count = legacy ? IM_ARRAYSIZE(sync_labels) : SYNC_MODE_STRETCH_HOLD_LAST;
        for (int i = 0; i < count; ++i) {
            if (ImGui::Selectable(sync_labels[i], i == mode))
                cfg.sync_mode = mode = i;
            if (i == mode) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    if (mode == SYNC_MODE_FIXED || mode == SYNC_MODE_GAP_FIXED ||
        mode == SYNC_MODE_STRETCH_HOLD_LAST) {
        ImGui::Indent(UI::S(16.0f));
        if (ImGui::InputInt(tr(u8"固定帧数"), &cfg.fixed_duration_frames, 1, 10)) {
            g_app.project.fixed_duration_frames_initialized = true;
        }
        if (cfg.fixed_duration_frames < 1) cfg.fixed_duration_frames = 1;
        if (mode == SYNC_MODE_STRETCH_HOLD_LAST) {
            ImGui::Checkbox(tr(u8"拉伸至下一音符"), &cfg.stretch_hold_last_to_next);
        }
        ImGui::Unindent(UI::S(16.0f));
    }

    const char* layer_strategy_labels[] = { tr(u8"优化模式"), tr(u8"持续累加模式"), tr(u8"交替换行") };
    ImGui::Combo(tr(u8"层分配策略"), &cfg.layer_strategy, layer_strategy_labels, 3);
    HelpTooltip(tr(u8"优化模式：复用已结束的图层紧凑排列；持续累加模式：始终追加新图层；交替换行：奇偶物件分到不同图层组"));
    ImGui::Checkbox(tr(u8"反转轨道顺序"), &cfg.reverse_layer_order);

    const char* track_filter_labels[] = { tr(u8"全部独立"), tr(u8"仅取第N轨"), tr(u8"仅取倒数第N轨") };
    ImGui::Combo(tr(u8"多音符策略"), &cfg.track_filter_mode, track_filter_labels, 3);
    HelpTooltip(tr(u8"全部独立：每个音符生成一个物件；仅取第N轨/倒数第N轨：仅保留层分配后第 N 层或倒数第 N 层的物件"));
    if (cfg.track_filter_mode != 0) {
        ImGui::Indent(UI::S(16.0f));
        ImGui::InputInt(tr(u8"N"), &cfg.track_filter_n, 1, 1);
        if (cfg.track_filter_n < 1) cfg.track_filter_n = 1;
        ImGui::Unindent(UI::S(16.0f));
    }

    // Phase 4: 多源映射（仅当模板池 >= 2 时显示）
    if (g_app.templates.size() >= 2) {
        ImGui::Spacing();
        ImGui::Text("%s", tr(u8"多模板映射"));
        ImGui::Separator();

        ImGui::TextDisabled(tr(u8"当前模板池: %d 个物件（按时间轴顺序）"), (int)g_app.templates.size());
        for (size_t i = 0; i < g_app.templates.size(); i++) {
            if (i > 0) ImGui::SameLine();
            ImGui::Text("[%s]", g_app.templates[i].source.display_name.c_str());
        }

        int strategy_idx = cfg.mapping_strategy - 1;
        if (strategy_idx < 0) strategy_idx = 0;
        if (strategy_idx > 3) strategy_idx = 3;

        ImGui::RadioButton(tr(u8"顺序轮替"), &strategy_idx, 0);
        if (strategy_idx == 0) {
            ImGui::Indent(UI::S(24.0f));
            const char* order_labels[] = { tr(u8"顺序"), tr(u8"倒序"), tr(u8"洗牌") };
            ImGui::Combo("##seq_order", &cfg.mapping_sequential_order, order_labels, 3);
            ImGui::Unindent(UI::S(24.0f));
        }

        ImGui::RadioButton(tr(u8"随机抽选"), &strategy_idx, 1);
        if (strategy_idx == 1) {
            ImGui::Indent(UI::S(24.0f));
            ImGui::Checkbox(tr(u8"禁止连续重复"), &cfg.mapping_no_consecutive);
            ImGui::Unindent(UI::S(24.0f));
        }

        ImGui::RadioButton(tr(u8"和弦映射"), &strategy_idx, 2);
        if (strategy_idx == 2) {
            ImGui::Indent(UI::S(24.0f));
            if (cfg.track_filter_mode != 0) {
                ImGui::TextColored(UI::COL_WARNING_TEXT, "⚠ %s", tr(u8"需要多音符策略设为\"全部独立\""));
            } else {
                ImGui::TextDisabled("%s", tr(u8"使用和弦位置分配模板"));
            }
            ImGui::Unindent(UI::S(24.0f));
        }

        ImGui::RadioButton(tr(u8"动画序列 [beta]"), &strategy_idx, 3);
        if (strategy_idx == 3) {
            ImGui::Indent(UI::S(24.0f));
            ImGui::Checkbox(tr(u8"允许拉伸"), &cfg.animation_sequence_allow_stretch);
            ImGui::TextDisabled("%s", tr(u8"动画序列允许拉伸说明"));
            ImGui::TextDisabled("%s", tr(u8"将模板物件视为同一音的动画序列"));
            ImGui::Unindent(UI::S(24.0f));
        }

        cfg.mapping_strategy = strategy_idx + 1;
    }
    if (ImGui::BeginPopupContextWindow("##RegularConfigMenu", ImGuiPopupFlags_MouseButtonRight |
                                      ImGuiPopupFlags_NoOpenOverItems)) {
        if (ImGui::MenuItem(tr(u8"设为常规配置默认值"))) {
            auto defaults = configuration_defaults();
            defaults.has_regular_config = true;
            defaults.regular_config = cfg;
            if (configuration_defaults_save(defaults)) {
                app_msg_set(AppMsgSeverity::Success, tr_str(u8"已保存常规配置默认值"));
            } else if (g_host.logger) {
                g_host.logger->error(g_host.logger,
                    utf8_to_wide("AutoZWJ: " + tr_str(u8"保存常规配置默认值失败")).c_str());
            }
        }
        ImGui::EndPopup();
    }
}

// ---------------------------------------------------------------------------
// 底部操作栏
// ---------------------------------------------------------------------------
void render_action_bar() {
    ImGui::Separator();
    if (ImGui::Button(tr(u8"重新选择文件..."), ImVec2(UI::S(140), 0))) {
        imgui_window_hide();
        show_file_picker(GetActiveWindow(), [](const std::wstring& path) {
            if (select_project(g_app, path)) {
                imgui_window_show();
            }
        });
    }

    float right_x = ImGui::GetContentRegionAvail().x - UI::S(110.0f) - UI::S(110.0f) - ImGui::GetStyle().ItemSpacing.x;
    ImGui::SameLine(right_x);

    // 无工程或无模板时禁用生成（on_generate_from_imgui 内部检查保留作双保险）
    bool can_generate = g_app.project.has_data && !g_app.templates.empty();
    ImGui::BeginDisabled(!can_generate);

    if (ImGui::Button(tr(u8"应用"), ImVec2(UI::S(110), UI::S(30)))) {
        if (g_app.project.has_data)
            imgui_window_trigger_generate();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr(u8"确定"), ImVec2(UI::S(110), UI::S(30)))) {
        if (g_app.project.has_data && imgui_window_trigger_generate()) {
            imgui_window_hide();
        }
    }

    ImGui::EndDisabled();
}
