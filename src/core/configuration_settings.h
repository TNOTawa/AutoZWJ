#pragma once
#include "core/config_memory.h"
#include <string_view>

struct ConfigurationDefaults {
    bool has_regular_config = false;
    OutputConfig regular_config;
    std::vector<TemplateSettings> effect_chain;
};

void save_effect_defaults(ConfigurationDefaults& defaults, const std::vector<TemplateSession>& templates);
void restore_template_settings(const SessionConfigMemory& memory, const ConfigurationDefaults& defaults,
                               std::vector<TemplateSession>& templates);

std::string serialize_configuration_defaults(const ConfigurationDefaults& defaults);
bool deserialize_configuration_defaults(std::string_view bytes, ConfigurationDefaults& defaults);
