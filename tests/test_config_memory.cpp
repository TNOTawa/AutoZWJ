#include "core/config_memory.h"
#include <cstdio>
#include <cstdlib>

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

ParsedEffect effect(const char* name, const char* param) {
    ParsedEffect result;
    result.effect_name = name;
    result.params.push_back({param, "0"});
    return result;
}

void test_track_selection_migrates_by_track_number() {
    SessionConfigMemory memory;
    memory.project_path = L"song.rpp";
    memory.track_selection[2] = false;

    ProjectState project;
    project.tracks.push_back(TrackNode{L"A", 1, 0, 1, false, 0, false, false, true, {}});
    project.tracks.push_back(TrackNode{L"B", 2, 0, 1, false, 0, false, false, true, {}});
    project.tracks.push_back(TrackNode{L"C", 3, 0, 1, false, 0, false, false, true, {}});

    restore_track_selection(memory, project);
    check(project.tracks[0].selected, "unremembered track should keep its current selection");
    check(!project.tracks[1].selected, "remembered track should restore its selection");
    check(project.tracks[2].selected, "unremembered track should keep its current selection");
}

void test_bakes_match_effect_name_occurrence_and_parameter() {
    SessionConfigMemory memory;
    TemplateSession saved;
    saved.source.source_object_id = 11;
    saved.effects = {effect("Blur", "Amount"), effect("Blur", "Amount"), effect("Color", "Brightness")};
    ParamBake first;
    first.effect_index = 0;
    first.param_name = "Amount";
    first.param_value = "10";
    first.active = true;
    ParamBake second = first;
    second.effect_index = 1;
    second.param_value = "20";
    ParamBake missing = first;
    missing.effect_index = 2;
    missing.param_name = "Missing";
    saved.bakes = {first, second, missing};
    capture_template_memory(memory, saved);

    TemplateSession target;
    target.source.source_object_id = 11;
    target.effects = {effect("Blur", "Amount"), effect("Blur", "Amount")};
    restore_template_memory(memory, target);

    check(target.bakes.size() == 2, "unmatched bake should be skipped");
    check(target.bakes[0].effect_index == 0 && target.bakes[0].param_value == "10",
          "first repeated effect should restore to its occurrence");
    check(target.bakes[1].effect_index == 1 && target.bakes[1].param_value == "20",
          "second repeated effect should restore to its occurrence");
}

void test_bakes_do_not_migrate_to_another_template_object() {
    SessionConfigMemory memory;
    TemplateSession saved;
    saved.source.source_object_id = 11;
    saved.effects = {effect("Blur", "Amount")};
    ParamBake bake;
    bake.effect_index = 0;
    bake.param_name = "Amount";
    bake.param_value = "10";
    bake.active = true;
    saved.bakes.push_back(bake);
    capture_template_memory(memory, saved);

    TemplateSession other;
    other.source.source_object_id = 22;
    other.effects = saved.effects;
    restore_template_memory(memory, other);
    check(other.bakes.empty(), "bakes must not be copied to another template object");

    capture_template_memory(memory, other);
    TemplateSession original;
    original.source.source_object_id = 11;
    original.effects = saved.effects;
    restore_template_memory(memory, original);
    check(original.bakes.size() == 1 && original.bakes[0].param_value == "10",
          "opening another template without editing must not overwrite the original memory");
}

}  // namespace

int main() {
    test_track_selection_migrates_by_track_number();
    test_bakes_match_effect_name_occurrence_and_parameter();
    test_bakes_do_not_migrate_to_another_template_object();
    std::printf("PASS: configuration memory tests passed\n");
    return 0;
}
