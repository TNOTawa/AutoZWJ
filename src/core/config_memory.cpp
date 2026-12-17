#include "core/config_memory.h"
#include "chain/motion_value.h"

#include <algorithm>

namespace {

void capture_tracks(SessionConfigMemory& memory, const std::vector<TrackNode>& tracks) {
    for (const auto& track : tracks) {
        memory.track_selection[track.number] = track.selected;
        capture_tracks(memory, track.children);
    }
}

void restore_tracks(const SessionConfigMemory& memory, std::vector<TrackNode>& tracks) {
    for (auto& track : tracks) {
        auto it = memory.track_selection.find(track.number);
        if (it != memory.track_selection.end()) track.selected = it->second;
        restore_tracks(memory, track.children);
    }
}

int effect_occurrence(const std::vector<ParsedEffect>& effects, int effect_index) {
    if (effect_index < 0 || effect_index >= static_cast<int>(effects.size())) return -1;
    const std::string& name = effects[effect_index].effect_name;
    int occurrence = 0;
    for (int i = 0; i < effect_index; i++) {
        if (effects[i].effect_name == name) occurrence++;
    }
    return occurrence;
}

int find_effect(const std::vector<ParsedEffect>& effects, const ParamBake& bake) {
    if (bake.effect_name.empty()) return -1;
    int occurrence = 0;
    for (int i = 0; i < static_cast<int>(effects.size()); i++) {
        if (effects[i].effect_name != bake.effect_name) continue;
        if (occurrence == bake.effect_occurrence) return i;
        occurrence++;
    }
    return -1;
}

bool has_parameter(const ParsedEffect& effect, const std::string& parameter_name) {
    return std::any_of(effect.params.begin(), effect.params.end(),
        [&](const auto& parameter) { return parameter.first == parameter_name; });
}

}  // namespace

void capture_track_selection(SessionConfigMemory& memory, const ProjectState& project) {
    memory.track_selection.clear();
    capture_tracks(memory, project.tracks);
}

void restore_track_selection(const SessionConfigMemory& memory, ProjectState& project) {
    restore_tracks(memory, project.tracks);
}

TemplateSettings capture_template_settings(const TemplateSession& session) {
    TemplateSettings captured;
    for (auto bake : session.bakes) {
        if (bake.effect_index < 0 || bake.effect_index >= static_cast<int>(session.effects.size())) continue;
        bake.effect_name = session.effects[bake.effect_index].effect_name;
        bake.effect_occurrence = effect_occurrence(session.effects, bake.effect_index);
        captured.bakes.push_back(std::move(bake));
    }
    captured.presets = session.presets;
    return captured;
}

void capture_template_memory(SessionConfigMemory& memory, const TemplateSession& session) {
    if (session.source.source_object_id == 0) return;
    TemplateConfigMemory captured{capture_template_settings(session), session.source.source_object_id};

    auto it = std::find_if(memory.templates.begin(), memory.templates.end(),
        [&](const TemplateConfigMemory& item) { return item.source_object_id == captured.source_object_id; });
    if (it == memory.templates.end()) {
        memory.templates.push_back(std::move(captured));
    } else {
        *it = std::move(captured);
    }
}

void restore_template_memory(const SessionConfigMemory& memory, TemplateSession& session,
                             const TemplateSettings* fallback) {
    const TemplateSettings* settings = fallback;
    if (session.source.source_object_id != 0) {
        auto it = std::find_if(memory.templates.begin(), memory.templates.end(),
            [&](const auto& item) { return item.source_object_id == session.source.source_object_id; });
        // 即使用户取消了全部勾选，也应保留该物件的空配置。
        if (it != memory.templates.end()) settings = &*it;
    }
    if (!settings) return;

    session.bakes.clear();
    for (const auto& stored : settings->bakes) {
        int effect_index = find_effect(session.effects, stored);
        if (effect_index < 0) continue;
        const auto& effect = session.effects[effect_index];
        auto param = std::find_if(effect.params.begin(), effect.params.end(),
            [&](const auto& entry) { return entry.first == stored.param_name; });
        if (param == effect.params.end()) continue;
        ParamBake restored = stored;
        // 目标运动类型由新模板决定，保留目标的曲线和未设置的终点。
        std::string end;
        restored.is_motion = !has_parameter(effect, stored.param_name + ".1") &&
            chain_parse_motion_value(param->second, nullptr, &end, nullptr);
        if (restored.is_motion && !stored.is_motion) restored.motion_end_value = end;
        if (!restored.is_motion) restored.motion_end_value.clear();
        restored.effect_index = effect_index;
        session.bakes.push_back(std::move(restored));
    }
    session.presets = settings->presets;
    for (auto& preset : session.presets) {
        if (preset.position > static_cast<int>(session.effects.size())) preset.position = -1;
    }
}

// 用固定的翻译键保存位置。生成器从首项读取当前翻转位置。
void synchronize_flip_preset(std::vector<PresetEntry>& presets, int flip_type, bool enabled) {
    const char* key = nullptr;
    switch (flip_type) {
        case FLIP_HORIZONTAL: key = u8"左右翻转"; break;
        case FLIP_VERTICAL: key = u8"上下翻转"; break;
        case FLIP_CW: key = u8"顺时针旋转"; break;
        case FLIP_CCW: key = u8"逆时针旋转"; break;
        default: break;
    }
    for (auto& preset : presets) preset.active = false;
    if (!key || !enabled) return;
    auto it = std::find_if(presets.begin(), presets.end(),
        [&](const auto& preset) { return preset.display_name == key; });
    if (it == presets.end()) {
        presets.insert(presets.begin(), PresetEntry{key, "", -1, true, "flip_config"});
    } else {
        std::iter_swap(presets.begin(), it);
        presets.front().active = true;
    }
}
