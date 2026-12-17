#pragma once
#include "core/project_model.h"
#include "core/generation_model.h"
#include "core/config_memory.h"

struct AppState {
    ProjectState project;
    SceneInfo scene;
    std::vector<TemplateSession> templates;
    int current_template_index = 0;
    SessionConfigMemory config_memory;
    bool project_state_loaded = false;
};
