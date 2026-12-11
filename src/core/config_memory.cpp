#include "core/config_memory.h"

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

void capture_template_memory(SessionConfigMemory& memory, const TemplateSession& session) {
    if (session.source.source_object_id == 0) return;

    TemplateConfigMemory captured;
    captured.source_object_id = session.source.source_object_id;
    captured.bakes = session.bakes;
    for (auto& bake : captured.bakes) {
        if (bake.effect_index < 0 || bake.effect_index >= static_cast<int>(session.effects.size())) continue;
        bake.effect_name = session.effects[bake.effect_index].effect_name;
        bake.effect_occurrence = effect_occurrence(session.effects, bake.effect_index);
    }
    captured.presets = session.presets;

    auto it = std::find_if(memory.templates.begin(), memory.templates.end(),
        [&](const TemplateConfigMemory& item) { return item.source_object_id == captured.source_object_id; });
    if (it == memory.templates.end()) {
        memory.templates.push_back(std::move(captured));
    } else {
        *it = std::move(captured);
    }
}

void restore_template_memory(const SessionConfigMemory& memory, TemplateSession& session) {
    if (session.source.source_object_id == 0) return;
    auto it = std::find_if(memory.templates.begin(), memory.templates.end(),
        [&](const TemplateConfigMemory& item) { return item.source_object_id == session.source.source_object_id; });
    if (it == memory.templates.end()) return;

    session.bakes.clear();
    for (const auto& stored : it->bakes) {
        int effect_index = find_effect(session.effects, stored);
        if (effect_index < 0 || !has_parameter(session.effects[effect_index], stored.param_name)) continue;
        ParamBake restored = stored;
        restored.effect_index = effect_index;
        session.bakes.push_back(std::move(restored));
    }
    session.presets = it->presets;
}
