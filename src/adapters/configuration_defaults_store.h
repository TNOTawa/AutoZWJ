#pragma once

#include <string>

#include "core/configuration_settings.h"

const ConfigurationDefaults& configuration_defaults();
bool configuration_defaults_load(const std::wstring& app_data_dir);
bool configuration_defaults_save(const ConfigurationDefaults& defaults);
