#include "adapters/configuration_defaults_store.h"
#include "core/configuration_settings.h"
#include "adapters/project_file_store.h"
#include <chrono>

bool g_project_state_dirty = false;

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

static void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

static ParsedEffect make_effect(
    const std::string& name,
    std::initializer_list<std::string> parameter_names) {
    ParsedEffect effect;
    effect.effect_name = name;
    for (const auto& parameter_name : parameter_names) {
        effect.params.emplace_back(parameter_name, "0");
    }
    return effect;
}

static ParamBake make_bake(int effect_index, const std::string& parameter_name,
                           const std::string& value) {
    ParamBake bake;
    bake.effect_index = effect_index;
    bake.param_name = parameter_name;
    bake.param_value = value;
    bake.value_mode = 2;
    bake.active = true;
    return bake;
}

static void test_effect_settings_match_name_occurrence_and_parameter() {
    TemplateSession source;
    source.effects = {
        make_effect("Blur", {"gain", "old_param"}),
        make_effect("Blur", {"gain"}),
    };
    source.bakes = {
        make_bake(0, "gain", "3"),
        make_bake(0, "old_param", "99"),
        make_bake(1, "gain", "8"),
    };
    source.presets.push_back(PresetEntry{"左右翻转", "", 1, true, "flip_config"});

    TemplateSession target;
    target.effects = {
        make_effect("Other", {"id"}),
        make_effect("Blur", {"gain"}),
        make_effect("Blur", {"gain", "amount"}),
    };

    ConfigurationDefaults saved;
    save_effect_defaults(saved, {source});
    std::vector<TemplateSession> targets{target};
    restore_template_settings({}, saved, targets);
    check(targets[0].bakes.size() == 2,
          "effect settings should skip parameters missing from the matching effect");
    check(targets[0].bakes[0].effect_index == 1 &&
          targets[0].bakes[0].param_name == "gain" &&
          targets[0].bakes[0].param_value == "3",
          "first duplicate effect should map by name and occurrence");
    check(targets[0].bakes[1].effect_index == 2 &&
          targets[0].bakes[1].param_name == "gain" &&
          targets[0].bakes[1].param_value == "8",
          "second duplicate effect should map by name and occurrence");
    check(targets[0].presets.size() == 1 && targets[0].presets[0].position == 1,
          "effect settings should restore preset-card positions");
}

static ConfigurationDefaults make_defaults() {
    ConfigurationDefaults defaults;
    defaults.has_regular_config = true;
    defaults.regular_config.fps_num = 24000;
    defaults.regular_config.fps_den = 1001;
    defaults.regular_config.alt_flip = true;
    defaults.regular_config.flip_type = FLIP_HORIZONTAL;
    defaults.regular_config.flip_counter_mode = 1;
    defaults.regular_config.use_round_up = false;
    defaults.regular_config.convert_curves = false;
    defaults.regular_config.clipping = 17;
    defaults.regular_config.is_ex_set = 2;
    defaults.regular_config.sync_mode = SYNC_MODE_STRETCH_HOLD_LAST;
    defaults.regular_config.fixed_duration_frames = 73;
    defaults.regular_config.stretch_hold_last_to_next = false;
    defaults.regular_config.layer_strategy = 2;
    defaults.regular_config.reverse_layer_order = true;
    defaults.regular_config.track_filter_mode = 2;
    defaults.regular_config.track_filter_n = 4;
    defaults.regular_config.mapping_strategy = MAPPING_STRATEGY_ANIMATION_SEQUENCE;
    defaults.regular_config.mapping_sequential_order = 2;
    defaults.regular_config.mapping_no_consecutive = true;
    defaults.regular_config.animation_sequence_allow_stretch = false;
    defaults.regular_config.base_time_sec = -12.75;

    TemplateSettings settings;
    auto bake = make_bake(-1, "半径", "$note.lyric$\n+1");
    bake.effect_name = "模糊";
    bake.effect_occurrence = 1;
    bake.is_motion = true;
    bake.motion_end_value = "終点";
    settings.bakes.push_back(bake);
    settings.presets.push_back(PresetEntry{"左右翻转", "", 3, true, "flip_config"});
    defaults.effect_chain.push_back(settings);
    return defaults;
}

static void test_configuration_defaults_round_trip_and_reject_corruption() {
    const ConfigurationDefaults expected = make_defaults();
    const std::string bytes = serialize_configuration_defaults(expected);

    ConfigurationDefaults decoded;
    check(deserialize_configuration_defaults(bytes, decoded),
          "configuration defaults should deserialize after serialization");
    check(serialize_configuration_defaults(decoded) == bytes,
          "configuration defaults should preserve all fields in a round trip");

    check(!decoded.regular_config.convert_curves, "disabled conversion survives default settings");
    auto old_bytes = serialize_configuration_defaults(ConfigurationDefaults{});
    old_bytes[4] = 1;
    // v1 lacks the flag immediately before has_effect_chain and the empty effect count.
    old_bytes.erase(old_bytes.size() - 6, 1);
    check(deserialize_configuration_defaults(old_bytes, decoded) && decoded.regular_config.convert_curves,
          "v1 defaults enable motion conversion");

    ConfigurationDefaults unchanged = make_defaults();
    const std::string original = serialize_configuration_defaults(unchanged);
    check(!deserialize_configuration_defaults(std::string_view(bytes).substr(0, bytes.size() - 1), unchanged),
          "truncated configuration data should be rejected");
    check(serialize_configuration_defaults(unchanged) == original,
          "failed decoding should not partially modify the output object");

    std::string unsupported_version = bytes;
    unsupported_version[4] = static_cast<char>(3);
    check(!deserialize_configuration_defaults(unsupported_version, unchanged),
          "unsupported configuration data versions should be rejected");
}

static void test_configuration_memory_uses_independent_fallbacks() {
    std::vector<TemplateSession> templates(3);
    for (int i = 0; i < 3; ++i) {
        templates[i].source.source_object_id = 10 + i;
        templates[i].effects = {make_effect("Blur", {"gain"})};
    }
    auto first = templates[0], second = templates[1];
    first.bakes = {make_bake(0, "gain", "10")};
    second.bakes = {make_bake(0, "gain", "20")};
    ConfigurationDefaults defaults;
    save_effect_defaults(defaults, {first, second});
    SessionConfigMemory memory;
    auto custom = templates[1];
    custom.bakes = {make_bake(0, "gain", "99")};
    capture_template_memory(memory, custom);
    std::swap(templates[0], templates[1]);
    restore_template_settings(memory, defaults, templates);
    check(templates[0].bakes.size() == 1 && templates[0].bakes[0].param_value == "99",
          "object memory wins after template order changes");
    check(templates[1].bakes.size() == 1 && templates[1].bakes[0].param_value == "20",
          "unseen object uses matching position from global defaults");
    check(templates[2].bakes.empty(), "no default for extra slots");
    templates[0].bakes.clear();
    capture_template_memory(memory, templates[0]);
    restore_template_settings(memory, defaults, templates);
    check(templates[0].bakes.empty(), "an explicitly empty object must suppress defaults");
}

static void test_motion_defaults() {
    TemplateSession source;
    source.effects = {make_effect("Transform", {"x", "y"})};
    source.bakes = {make_bake(0, "x", "44"), make_bake(0, "y", "33")};
    source.bakes[1].active = false;
    ConfigurationDefaults defaults;
    save_effect_defaults(defaults, {source});
    std::vector<TemplateSession> targets(1);
    targets[0].effects = source.effects;
    targets[0].effects[0].params[0].second = "10,80,linear,0";
    restore_template_settings({}, defaults, targets);
    check(targets[0].bakes.size() == 1 && targets[0].bakes[0].is_motion &&
          targets[0].bakes[0].motion_end_value == "80", "retain target motion endpoint and skip inactive defaults");
    save_effect_defaults(defaults, targets);
    targets[0].effects = source.effects;
    restore_template_settings({}, defaults, targets);
    check(targets[0].bakes.size() == 1 && !targets[0].bakes[0].is_motion &&
          targets[0].bakes[0].param_value == "44", "static target takes the start value");
}

static void test_host_project_switch() {
    static std::map<std::string, std::string> fields;
    static PROJECT_FILE pf{};
    pf.get_param_string = [](LPCSTR key) -> LPCSTR {
        auto it = fields.find(key);
        return it == fields.end() ? nullptr : it->second.c_str();
    };
    pf.set_param_string = [](LPCSTR key, LPCSTR value) { fields[key] = value; };
    EDIT_SECTION edit{};
    edit.get_project_file = [](EDIT_HANDLE*) { return &pf; };
    AppState app;
    HostContext host;
    app.scene.valid = true;
    app.scene.rate = 30;
    app.scene.scale = 1;
    load_project_state_from_project_file(&edit, app, host);
    check(app.project.config.fixed_duration_frames == 73 && app.project.fixed_duration_frames_initialized,
          "new project inherits default fixed duration before template initialization");
    check(app.project.config.fps_num == 30 && app.project.config.fps_den == 1 &&
          app.project.config.base_time_sec == 0, "scene rate and source offset are local");
    app.project.config.fixed_duration_frames = 48;
    app.project.config.alt_flip = false;
    app.project.file_path = L"shared.rpp";
    app.project.file_history.push_back({L"shared.rpp", 1.25});
    flush_project_file_state(&edit, app, host);
    const auto saved_project = fields;
    app.config_memory.project_path = app.project.file_path;
    app.config_memory.track_selection[2] = true;
    app.templates.resize(1);
    app.templates.front().source.source_object_id = 11;
    capture_template_memory(app.config_memory, app.templates.front());
    g_project_state_dirty = true;
    reset_project_session(app);
    check(!g_project_state_dirty && app.templates.empty() && app.config_memory.templates.empty() &&
          app.config_memory.track_selection.empty() && app.config_memory.project_path.empty() &&
          app.project.file_path.empty() && !app.scene.valid, "project load must discard previous session");
    fields = {{"rppinexo.file_path", "shared.rpp"}};
    flush_project_file_state(&edit, app, host);
    check(fields.size() == 1 && fields.begin()->second == "shared.rpp",
          "delayed window close cannot overwrite a newly loaded project");
    load_project_state_from_project_file(&edit, app, host);
    check(app.project.config.fixed_duration_frames == 73 && app.project.config.alt_flip &&
          app.project.config.base_time_sec == 0, "same RPP in a different project uses defaults");
    fields = saved_project;
    reset_project_session(app);
    load_project_state_from_project_file(&edit, app, host);
    check(app.project.config.fixed_duration_frames == 48 && !app.project.config.alt_flip &&
          app.project.config.base_time_sec == 1.25, "project overrides defaults, including false");
}

static void test_flip_preset_position_survives_independent_regular_settings() {
    std::vector<PresetEntry> presets{
        PresetEntry{"左右翻转", "", 4, true, "flip_config"}
    };

    synchronize_flip_preset(presets, FLIP_HORIZONTAL, false);
    check(presets.size() == 1 && !presets[0].active && presets[0].position == 4,
          "disabled flip preset should keep its card position without being active");

    synchronize_flip_preset(presets, FLIP_VERTICAL, true);
    check(presets.size() == 2 && presets[0].active && presets[0].display_name == "上下翻转" &&
          !presets[1].active && presets[1].display_name == "左右翻转" && presets[1].position == 4,
          "changing the active flip preset should retain inactive card positions");

    synchronize_flip_preset(presets, FLIP_HORIZONTAL, true);
    check(presets.size() == 2 && presets[0].active && presets[0].display_name == "左右翻转" &&
          presets[0].position == 4 && !presets[1].active,
          "re-enabling a flip preset should restore its saved card position");
}

static void test_configuration_defaults_store_round_trip_and_save_failure() {
    const auto unique_id = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path() /
        ("autozwj-config-defaults-" + std::to_string(unique_id));
    std::filesystem::create_directories(directory);

    check(configuration_defaults_load(directory.wstring()),
          "missing defaults file should load as empty defaults and remain writable");
    const ConfigurationDefaults expected = make_defaults();

    ConfigurationDefaults regular_only = expected;
    regular_only.effect_chain.clear();
    check(configuration_defaults_save(regular_only),
          "regular defaults should save independently");
    check(configuration_defaults_load(directory.wstring()),
          "regular defaults should load independently");
    check(configuration_defaults().has_regular_config &&
          configuration_defaults().effect_chain.empty(),
          "saving regular defaults should leave effect-chain defaults unset");

    ConfigurationDefaults effect_only = expected;
    effect_only.has_regular_config = false;
    effect_only.regular_config = OutputConfig{};
    check(configuration_defaults_save(effect_only),
          "effect-chain defaults should save independently");
    check(configuration_defaults_load(directory.wstring()),
          "effect-chain defaults should load independently");
    check(!configuration_defaults().has_regular_config &&
          !configuration_defaults().effect_chain.empty(),
          "saving effect-chain defaults should leave regular defaults unset");

    check(configuration_defaults_save(expected), "configuration defaults should save");
    check(configuration_defaults_load(directory.wstring()),
          "saved configuration defaults should load");
    check(serialize_configuration_defaults(configuration_defaults()) ==
          serialize_configuration_defaults(expected),
          "stored configuration defaults should preserve both sections");

    test_host_project_switch();
    const std::string before_failed_save = serialize_configuration_defaults(configuration_defaults());
    std::filesystem::create_directory(directory / "AutoZWJ.configuration-defaults.bin.tmp");
    ConfigurationDefaults replacement;
    replacement.has_regular_config = true;
    replacement.regular_config.flip_type = FLIP_NONE;
    check(!configuration_defaults_save(replacement), "a blocked temporary file should fail saving");
    check(serialize_configuration_defaults(configuration_defaults()) == before_failed_save,
          "failed saving should leave in-memory defaults unchanged");

    {
        std::ofstream corrupt_file(
            directory / "AutoZWJ.configuration-defaults.bin", std::ios::binary | std::ios::trunc);
        corrupt_file << "invalid";
    }
    check(!configuration_defaults_load(directory.wstring()),
          "corrupt defaults files should be rejected");
    check(!configuration_defaults().has_regular_config &&
          configuration_defaults().effect_chain.empty(),
          "corrupt defaults files should leave both default sections unset");

    std::filesystem::remove_all(directory);
}

int main() {
    test_effect_settings_match_name_occurrence_and_parameter();
    test_configuration_defaults_round_trip_and_reject_corruption();
    test_configuration_memory_uses_independent_fallbacks();
    test_motion_defaults();
    test_flip_preset_position_survives_independent_regular_settings();
    test_configuration_defaults_store_round_trip_and_save_failure();
    std::puts("PASS: configuration settings tests");
    return 0;
}
