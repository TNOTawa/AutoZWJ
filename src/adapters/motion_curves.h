#pragma once
#include "core/generation_model.h"
#include "host/host_context.h"
#include <span>

namespace motion {
void install_script(const wchar_t* app_data, LOG_HANDLE* logger);
void register_module(HOST_APP_TABLE* host);
void load(PROJECT_FILE* project);
void save(PROJECT_FILE* project);

// Collect handles before reading any script-driven values. Keep SDK calls out of generate().
void convert(EDIT_SECTION* edit, std::span<const TemplateSession> templates,
             std::vector<GeneratedObject>& objects, std::vector<std::string>& warnings);
struct CleanupResult {
    bool complete = false;
    size_t scenes = 0;
    size_t removed = 0;
    size_t bytes = 0;
};
CleanupResult cleanup(EDIT_HANDLE* app);
size_t checkpoint();
void rollback(size_t count);
}
