#include "core/configuration_settings.h"

#include <algorithm>
#include <unordered_set>
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <utility>

namespace {

constexpr std::string_view kMagic = "AZWC";
constexpr uint32_t kFormatVersion = 2;
constexpr size_t kMaxSerializedBytes = 16 * 1024 * 1024;
constexpr uint32_t kMaxStringBytes = 1024 * 1024;
constexpr uint32_t kMaxCollectionItems = 10000;

class Writer {
public:
    void write_u8(uint8_t value) {
        if (bytes_.size() >= kMaxSerializedBytes) {
            throw std::length_error("configuration data is too large");
        }
        bytes_.push_back(static_cast<char>(value));
    }

    void write_u32(uint32_t value) {
        for (int shift = 0; shift < 32; shift += 8) {
            write_u8(static_cast<uint8_t>(value >> shift));
        }
    }

    void write_i32(int value) {
        write_u32(static_cast<uint32_t>(static_cast<int32_t>(value)));
    }

    void write_double(double value) {
        write_u64(std::bit_cast<uint64_t>(value));
    }

    void write_string(const std::string& value) {
        if (value.size() > kMaxStringBytes) {
            throw std::length_error("configuration string is too large");
        }
        if (bytes_.size() > kMaxSerializedBytes - sizeof(uint32_t) ||
            value.size() > kMaxSerializedBytes - bytes_.size() - sizeof(uint32_t)) {
            throw std::length_error("configuration data is too large");
        }
        write_u32(static_cast<uint32_t>(value.size()));
        bytes_.append(value);
    }

    void write_count(size_t count) {
        if (count > kMaxCollectionItems) {
            throw std::length_error("configuration collection is too large");
        }
        write_u32(static_cast<uint32_t>(count));
    }

    void write_bool(bool value) {
        write_u8(value ? 1 : 0);
    }

    std::string finish() {
        if (bytes_.size() > kMaxSerializedBytes) {
            throw std::length_error("configuration data is too large");
        }
        return std::move(bytes_);
    }

    void write_header() {
        bytes_.append(kMagic);
        write_u32(kFormatVersion);
    }

private:
    void write_u64(uint64_t value) {
        for (int shift = 0; shift < 64; shift += 8) {
            write_u8(static_cast<uint8_t>(value >> shift));
        }
    }

    std::string bytes_;
};

class Reader {
public:
    explicit Reader(std::string_view bytes) : bytes_(bytes) {}

    bool read_header(uint32_t& version) {
        if (bytes_.size() > kMaxSerializedBytes || bytes_.substr(0, kMagic.size()) != kMagic) {
            return false;
        }
        position_ = kMagic.size();
        return read_u32(version) && (version == 1 || version == kFormatVersion);
    }

    bool read_u8(uint8_t& value) {
        if (position_ >= bytes_.size()) return false;
        value = static_cast<uint8_t>(bytes_[position_++]);
        return true;
    }

    bool read_bool(bool& value) {
        uint8_t encoded = 0;
        if (!read_u8(encoded) || encoded > 1) return false;
        value = encoded != 0;
        return true;
    }

    bool read_u32(uint32_t& value) {
        value = 0;
        for (int shift = 0; shift < 32; shift += 8) {
            uint8_t byte = 0;
            if (!read_u8(byte)) return false;
            value |= static_cast<uint32_t>(byte) << shift;
        }
        return true;
    }

    bool read_i32(int& value) {
        uint32_t encoded = 0;
        if (!read_u32(encoded)) return false;
        value = static_cast<int32_t>(encoded);
        return true;
    }

    bool read_double(double& value) {
        uint64_t encoded = 0;
        for (int shift = 0; shift < 64; shift += 8) {
            uint8_t byte = 0;
            if (!read_u8(byte)) return false;
            encoded |= static_cast<uint64_t>(byte) << shift;
        }
        value = std::bit_cast<double>(encoded);
        return true;
    }

    bool read_string(std::string& value) {
        uint32_t length = 0;
        if (!read_u32(length) || length > kMaxStringBytes || length > remaining()) return false;
        value.assign(bytes_.data() + position_, length);
        position_ += length;
        return true;
    }

    bool read_count(uint32_t& count) {
        return read_u32(count) && count <= kMaxCollectionItems;
    }

    size_t remaining() const {
        return bytes_.size() - position_;
    }

    bool finished() const {
        return position_ == bytes_.size();
    }

private:
    std::string_view bytes_;
    size_t position_ = 0;
};

void write_output_config(Writer& writer, const OutputConfig& config) {
    writer.write_i32(config.fps_num);
    writer.write_i32(config.fps_den);
    writer.write_bool(config.alt_flip);
    writer.write_i32(config.flip_type);
    writer.write_i32(config.flip_counter_mode);
    writer.write_bool(config.use_round_up);
    writer.write_i32(config.clipping);
    writer.write_i32(config.is_ex_set);
    writer.write_i32(config.sync_mode);
    writer.write_i32(config.fixed_duration_frames);
    writer.write_bool(config.stretch_hold_last_to_next);
    writer.write_i32(config.layer_strategy);
    writer.write_bool(config.reverse_layer_order);
    writer.write_i32(config.track_filter_mode);
    writer.write_i32(config.track_filter_n);
    writer.write_i32(config.mapping_strategy);
    writer.write_i32(config.mapping_sequential_order);
    writer.write_bool(config.mapping_no_consecutive);
    writer.write_bool(config.animation_sequence_allow_stretch);
    writer.write_double(config.base_time_sec);
}

bool read_output_config(Reader& reader, OutputConfig& config) {
    return reader.read_i32(config.fps_num) &&
        reader.read_i32(config.fps_den) &&
        reader.read_bool(config.alt_flip) &&
        reader.read_i32(config.flip_type) &&
        reader.read_i32(config.flip_counter_mode) &&
        reader.read_bool(config.use_round_up) &&
        reader.read_i32(config.clipping) &&
        reader.read_i32(config.is_ex_set) &&
        reader.read_i32(config.sync_mode) &&
        reader.read_i32(config.fixed_duration_frames) &&
        reader.read_bool(config.stretch_hold_last_to_next) &&
        reader.read_i32(config.layer_strategy) &&
        reader.read_bool(config.reverse_layer_order) &&
        reader.read_i32(config.track_filter_mode) &&
        reader.read_i32(config.track_filter_n) &&
        reader.read_i32(config.mapping_strategy) &&
        reader.read_i32(config.mapping_sequential_order) &&
        reader.read_bool(config.mapping_no_consecutive) &&
        reader.read_bool(config.animation_sequence_allow_stretch) &&
        reader.read_double(config.base_time_sec);
}

void write_effect_chain(Writer& writer, const std::vector<TemplateSettings>& settings) {
    writer.write_count(settings.size());
    for (const auto& template_settings : settings) {
        writer.write_count(template_settings.bakes.size());
        for (const auto& setting : template_settings.bakes) {
            writer.write_string(setting.effect_name);
            writer.write_i32(setting.effect_occurrence);
            writer.write_string(setting.param_name);
            writer.write_string(setting.param_value);
            writer.write_i32(setting.value_mode);
            writer.write_bool(setting.active);
            writer.write_bool(setting.is_motion);
            writer.write_string(setting.motion_end_value);
        }

        writer.write_count(template_settings.presets.size());
        for (const auto& preset : template_settings.presets) {
            writer.write_string(preset.display_name);
            writer.write_string(preset.effect_block);
            writer.write_i32(preset.position);
            writer.write_bool(preset.active);
            writer.write_string(preset.highlight_target);
        }
    }
}

bool read_effect_chain(Reader& reader, std::vector<TemplateSettings>& settings) {
    uint32_t template_count = 0;
    if (!reader.read_count(template_count)) return false;

    settings.clear();
    settings.reserve(template_count);
    for (uint32_t template_index = 0; template_index < template_count; ++template_index) {
        TemplateSettings template_settings;
        uint32_t bake_count = 0;
        if (!reader.read_count(bake_count)) return false;
        template_settings.bakes.reserve(bake_count);
        for (uint32_t bake_index = 0; bake_index < bake_count; ++bake_index) {
            ParamBake setting;
            if (!reader.read_string(setting.effect_name) ||
                !reader.read_i32(setting.effect_occurrence) || setting.effect_occurrence < 0 ||
                !reader.read_string(setting.param_name) ||
                !reader.read_string(setting.param_value) ||
                !reader.read_i32(setting.value_mode) ||
                setting.value_mode < 0 || setting.value_mode > 2 ||
                !reader.read_bool(setting.active) ||
                !reader.read_bool(setting.is_motion) ||
                !reader.read_string(setting.motion_end_value)) {
                return false;
            }
            template_settings.bakes.push_back(std::move(setting));
        }

        uint32_t preset_count = 0;
        if (!reader.read_count(preset_count)) return false;
        template_settings.presets.reserve(preset_count);
        for (uint32_t preset_index = 0; preset_index < preset_count; ++preset_index) {
            PresetEntry preset;
            if (!reader.read_string(preset.display_name) ||
                !reader.read_string(preset.effect_block) ||
                !reader.read_i32(preset.position) ||
                !reader.read_bool(preset.active) ||
                !reader.read_string(preset.highlight_target)) {
                return false;
            }
            template_settings.presets.push_back(std::move(preset));
        }
        settings.push_back(std::move(template_settings));
    }
    return true;
}

} // namespace

void save_effect_defaults(ConfigurationDefaults& defaults, const std::vector<TemplateSession>& templates) {
    defaults.effect_chain.clear();
    for (const auto& session : templates) {
        auto settings = capture_template_settings(session);
        // 展开面板会创建未勾选的条目。只保留启用的参数及其独立终点。
        std::unordered_set<std::string> endpoints;
        for (const auto& bake : session.bakes) {
            if (bake.active) endpoints.insert(std::to_string(bake.effect_index) + ":" + bake.param_name + ".1");
        }
        std::erase_if(settings.bakes, [&](const ParamBake& bake) {
            return !bake.active && !endpoints.contains(std::to_string(bake.effect_index) + ":" + bake.param_name);
        });
        for (auto& bake : settings.bakes) bake.effect_index = -1;
        defaults.effect_chain.push_back(std::move(settings));
    }
}

void restore_template_settings(const SessionConfigMemory& memory, const ConfigurationDefaults& defaults,
                               std::vector<TemplateSession>& templates) {
    // 仅全局默认值按时间轴排序后的槽位匹配。会话记忆始终按物件 ID 查找。
    for (size_t i = 0; i < templates.size(); ++i) {
        const auto* fallback = i < defaults.effect_chain.size() ? &defaults.effect_chain[i] : nullptr;
        restore_template_memory(memory, templates[i], fallback);
    }
}

std::string serialize_configuration_defaults(const ConfigurationDefaults& defaults) {
    Writer writer;
    writer.write_header();
    writer.write_bool(defaults.has_regular_config);
    // 保留 v1 字段顺序，场景帧率和源文件偏移不进入全局默认值。
    OutputConfig regular = defaults.regular_config;
    regular.fps_num = OutputConfig{}.fps_num;
    regular.fps_den = OutputConfig{}.fps_den;
    regular.base_time_sec = 0.0;
    write_output_config(writer, regular);
    writer.write_bool(regular.convert_curves);
    writer.write_bool(!defaults.effect_chain.empty());
    write_effect_chain(writer, defaults.effect_chain);
    return writer.finish();
}

bool deserialize_configuration_defaults(std::string_view bytes,
                                        ConfigurationDefaults& defaults) {
    Reader reader(bytes);
    uint32_t version = 0;
    if (!reader.read_header(version)) return false;

    ConfigurationDefaults decoded;
    bool has_effect_chain = false;
    if (!reader.read_bool(decoded.has_regular_config) ||
        !read_output_config(reader, decoded.regular_config) ||
        (version >= 2 && !reader.read_bool(decoded.regular_config.convert_curves)) ||
        !reader.read_bool(has_effect_chain) ||
        !read_effect_chain(reader, decoded.effect_chain) ||
        !reader.finished() ||
        decoded.regular_config.mapping_strategy < MAPPING_STRATEGY_SEQUENTIAL ||
        decoded.regular_config.mapping_strategy > MAPPING_STRATEGY_ANIMATION_SEQUENCE ||
        decoded.regular_config.sync_mode < SYNC_MODE_NOTE ||
        decoded.regular_config.sync_mode > SYNC_MODE_STRETCH_HOLD_LAST ||
        decoded.regular_config.fixed_duration_frames < 1 ||
        decoded.regular_config.track_filter_n < 1) {
        return false;
    }
    if (!has_effect_chain) decoded.effect_chain.clear();
    for (auto& settings : decoded.effect_chain) {
        for (auto& preset : settings.presets) {
            if (preset.position < -1) return false;
        }
    }
    defaults = std::move(decoded);
    return true;
}
