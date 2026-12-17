#include "adapters/configuration_defaults_store.h"

#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>

namespace {

constexpr uintmax_t kMaxDefaultsFileBytes = 16 * 1024 * 1024;

ConfigurationDefaults g_defaults;
std::filesystem::path g_defaults_path;

} // namespace

const ConfigurationDefaults& configuration_defaults() {
    return g_defaults;
}

bool configuration_defaults_load(const std::wstring& app_data_dir) {
    g_defaults = ConfigurationDefaults{};
    g_defaults_path.clear();
    if (app_data_dir.empty()) return false;

    g_defaults_path = std::filesystem::path(app_data_dir) / L"AutoZWJ.configuration-defaults.bin";
    std::error_code error;
    const bool exists = std::filesystem::exists(g_defaults_path, error);
    if (error) return false;
    if (!exists) return true;

    const uintmax_t file_size = std::filesystem::file_size(g_defaults_path, error);
    if (error || file_size > kMaxDefaultsFileBytes) return false;

    std::ifstream input(g_defaults_path, std::ios::binary);
    if (!input) return false;
    std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    if (input.bad()) return false;

    ConfigurationDefaults decoded;
    if (!deserialize_configuration_defaults(bytes, decoded)) return false;
    g_defaults = std::move(decoded);
    return true;
}

bool configuration_defaults_save(const ConfigurationDefaults& defaults) {
    if (g_defaults_path.empty()) return false;

    std::string bytes;
    try {
        bytes = serialize_configuration_defaults(defaults);
    } catch (...) {
        return false;
    }
    if (bytes.empty() || bytes.size() > kMaxDefaultsFileBytes) return false;

    std::filesystem::path temporary_path = g_defaults_path;
    temporary_path += L".tmp";
    {
        std::ofstream output(temporary_path, std::ios::binary | std::ios::trunc);
        if (!output) return false;
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        output.flush();
        if (!output) {
            output.close();
            std::error_code remove_error;
            std::filesystem::remove(temporary_path, remove_error);
            return false;
        }
        output.close();
        if (!output) {
            std::error_code remove_error;
            std::filesystem::remove(temporary_path, remove_error);
            return false;
        }
    }

    if (!MoveFileExW(temporary_path.c_str(), g_defaults_path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::error_code remove_error;
        std::filesystem::remove(temporary_path, remove_error);
        return false;
    }

    g_defaults = defaults;
    return true;
}
