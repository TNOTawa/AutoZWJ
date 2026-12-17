#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/generation_model.h"
#include "core/project_model.h"

struct TemplateSettings {
    std::vector<ParamBake> bakes;
    std::vector<PresetEntry> presets;
};

struct TemplateConfigMemory : TemplateSettings {
    int64_t source_object_id = 0;
};

struct SessionConfigMemory {
    std::wstring project_path;
    std::map<int, bool> track_selection;
    std::vector<TemplateConfigMemory> templates;
};

void capture_track_selection(SessionConfigMemory& memory, const ProjectState& project);
void restore_track_selection(const SessionConfigMemory& memory, ProjectState& project);
void capture_template_memory(SessionConfigMemory& memory, const TemplateSession& session);
TemplateSettings capture_template_settings(const TemplateSession& session);
void restore_template_memory(const SessionConfigMemory& memory, TemplateSession& session,
                             const TemplateSettings* fallback = nullptr);
void synchronize_flip_preset(std::vector<PresetEntry>& presets, int flip_type, bool enabled);
