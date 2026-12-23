#include "adapters/motion_curves.h"
#include "chain/motion_value.h"
#include "codec/codec.h"
#include "module2.h"
#include <algorithm>
#include <cmath>
#include <charconv>
#include <set>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string_view>

namespace motion {
namespace {
using Curve = std::vector<double>;
std::mutex bank_mutex;
std::vector<Curve> bank;
bool script_ready = false;
constexpr int block_size = 4096 / sizeof(double);
constexpr char count_key[] = "rppinexo.curves.v1.count";
constexpr char script[] = R"lua(--twopoint
--param:Curve,1
-- AutoZWJ managed track v1
local a,b = obj.getpoint(0),obj.getpoint(1)
local frame = (obj.getpoint("time") - obj.getpoint("time",0)) * obj.getpoint("framerate")
local mod = obj.module("AutoZWJ")
local t = mod.progress(obj.getpoint("param"), frame)
return a + (b-a)*t
)lua";

void progress(SCRIPT_MODULE_PARAM* args) {
    const int id = args->get_param_int(0);
    const double frame = args->get_param_double(1);
    double value = 0;
    {
        std::lock_guard lock(bank_mutex);
        if (id > 0 && static_cast<size_t>(id) <= bank.size() && std::isfinite(frame)) {
            const auto& samples = bank[id - 1];
            if (!samples.empty()) {
                const double time = std::clamp(frame, 0.0, double(samples.size() - 1));
                const size_t i = static_cast<size_t>(time);
                value = std::lerp(samples[i], samples[(std::min)(i+1, samples.size()-1)], time-i);
            }
        }
    }
    args->push_result_double(value);
}

struct Track {
    OBJECT_HANDLE object;
    int source;
    std::wstring effect;
    std::wstring param;
    double a, b;
    int id = 0;
};

using Parameter = std::pair<int, std::string>;
using Bindings = std::map<Parameter, size_t>;

void collect(EDIT_SECTION* edit, const TemplateSession& tpl, int index,
             Bindings& bindings, std::vector<Track>& tracks, bool& failed) {
    const auto& src = tpl.source;
    const auto obj = edit->find_object(src.layer, static_cast<int>(src.sf));
    if (!obj || !src.source_object_id || edit->get_object_id(obj) != src.source_object_id) {
        failed = true;
        return;
    }
    const auto bounds = edit->get_object_layer_frame(obj);
    if (bounds.start != src.sf || bounds.end != src.ef) {
        failed = true;
        return;
    }
    std::map<std::string,int> occurrences;
    for (const auto& effect : tpl.effects) {
        auto name = utf8_to_wide(effect.effect_name);
        const int occurrence = occurrences[effect.effect_name]++;
        if (occurrence) name += L":" + std::to_wstring(occurrence);
        for (const auto& [key, raw] : effect.params) {
            std::string a, b, tail;
            if (!chain_parse_motion_value(raw, &a, &b, &tail) || tail.starts_with(",AutoZWJCurve,")) continue;
            if ((effect.effect_name == "動画ファイル" || effect.effect_name == "音声ファイル") &&
                (key == "再生位置" || key == "再生速度")) continue;
            auto param = utf8_to_wide(key);
            TRACK_INFO info{};
            if (!edit->get_object_track_info(obj, name.c_str(), param.c_str(), &info, sizeof(info)) ||
                !info.mode || !*info.mode) continue;
            // Multiple control points have no single editable end pair. Preserve the native track.
            if (!tail.starts_with("," + wide_to_utf8(info.mode) + ",")) continue;
            const double from = std::strtod(a.c_str(), nullptr), to = std::strtod(b.c_str(), nullptr);
            if (!std::isfinite(from) || !std::isfinite(to) || from == to) continue;
            bindings[{effect.original_index,key}] = tracks.size();
            tracks.push_back({obj,index,name,std::move(param),from,to});
        }
    }
}

int sample(EDIT_SECTION* edit, const TemplateEntry& src, const Track& track) {
    Curve values;
    for (int frame = static_cast<int>(src.sf); frame <= src.ef; ++frame) {
        double v = 0;
        if (!edit->get_object_track_value(track.object, track.effect.c_str(), track.param.c_str(), frame, &v))
            return 0;
        double t = (v-track.a)/(track.b-track.a);
        if (!std::isfinite(t)) return 0;
        values.push_back(t); // overshoot is intentional
    }
    if (values.size() < 2 || std::abs(values.front()) > 1e-5 || std::abs(values.back()-1.0) > 1e-5)
        return 0;
    std::lock_guard lock(bank_mutex);
    const auto found = std::find(bank.begin(),bank.end(),values);
    if (found != bank.end()) return int(found-bank.begin()) + 1;
    bank.push_back(std::move(values));
    return static_cast<int>(bank.size());
}

// Match the original sections in order, skipping the injected flip effect. Keep baked endpoints.
void rewrite(std::string& alias, const TemplateSession& tpl, const Bindings& bindings,
             const std::vector<Track>& tracks) {
    size_t next = 0;
    int section = -1;
    for (size_t pos=0; pos<alias.size();) {
        size_t end = alias.find('\n',pos);
        if (end == std::string::npos) end = alias.size();
        std::string_view line(alias.data()+pos,end-pos);
        if (line.ends_with('\r')) line.remove_suffix(1);
        if (line.starts_with("[0.")) section = -1;
        if (line.starts_with("effect.name=") && next < tpl.effects.size() &&
            line.substr(12) == tpl.effects[next].effect_name) {
            section = tpl.effects[next++].original_index;
        } else if (section >= 0) {
            const size_t eq = line.find('=');
            auto it = bindings.find({section,std::string(line.substr(0,eq))});
            if (eq != line.npos && it != bindings.end() && tracks[it->second].id) {
                const auto c1 = line.find(',',eq+1);
                const auto c2 = c1 == line.npos ? line.npos : line.find(',',c1+1);
                if (c2 != line.npos) {
                    auto suffix = ",AutoZWJCurve,0|" + std::to_string(tracks[it->second].id);
                    const size_t len = line.size()-c2;
                    alias.replace(pos+c2,len,suffix);
                    end = end-len+suffix.size();
                }
            }
        }
        pos=end+1;
    }
}
} // namespace

void install_script(const wchar_t* app_data, LOG_HANDLE* logger) {
    namespace fs = std::filesystem;
    script_ready = false;
    const auto folder = fs::path(app_data)/L"Script";
    const auto file = folder/L"AutoZWJCurve.tra2";
    std::error_code ec;
    fs::create_directories(folder,ec);
    if (!ec && fs::exists(file,ec)) {
        std::ifstream input(file,std::ios::binary);
        std::string contents((std::istreambuf_iterator<char>(input)), {});
        script_ready = contents == script;
    } else if (!ec) {
        HANDLE handle = CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if (handle != INVALID_HANDLE_VALUE) {
            DWORD n = 0;
            script_ready = WriteFile(handle,script,sizeof(script)-1,&n,nullptr) && n == sizeof(script)-1;
            CloseHandle(handle);
            if (!script_ready) fs::remove(file,ec);
        }
    }
    if (!script_ready && logger)
        logger->warn(logger,L"AutoZWJ: cannot install AutoZWJCurve.tra2, check permissions or file conflict");
}

void register_module(HOST_APP_TABLE* host) {
    static SCRIPT_MODULE_FUNCTION functions[] = {{L"progress",progress},{}};
    static SCRIPT_MODULE_TABLE module{L"AutoZWJ",functions};
    host->register_script_module_name(&module,L"AutoZWJ");
    host->register_project_save_handler(save);
}

void convert(EDIT_SECTION* edit, std::span<const TemplateSession> templates,
             std::vector<GeneratedObject>& objects, std::vector<std::string>& warnings) {
    if (!script_ready) return;
    std::map<int,Bindings> used;
    for (auto& obj : objects) if (obj.curve_template >= 0) used.try_emplace(obj.curve_template);
    std::vector<Track> tracks;
    bool failed = false;
    for (auto& [idx,bindings] : used)
        collect(edit,templates[idx],idx,bindings,tracks,failed);
    // No object lookup, mutation or bank lock during sampling (a track may call back into Lua).
    for (auto& track : tracks) {
        track.id = sample(edit,templates[track.source].source,track);
        if (!track.id) failed = true;
    }
    if (failed) warnings.emplace_back("AutoZWJ: some motion tracks could not be sampled, retained original motion");
    for (auto& obj : objects) {
        const int idx = obj.curve_template;
        if (idx >= 0 && !used.at(idx).empty()) rewrite(obj.alias_chain,templates[idx],used.at(idx),tracks);
    }
}

size_t checkpoint() {
    std::lock_guard lock(bank_mutex);
    return bank.size();
}
void rollback(size_t count) {
    std::lock_guard lock(bank_mutex);
    if (count < bank.size()) bank.resize(count);
}

namespace {
struct SceneScan {
    int last_layer;
    std::set<int>& used;
    bool complete = false;
};

// Read the first track parameter, not the flags or additional time-control fields.
// An unfamiliar representation makes the entire cleanup unsafe.
bool collect_ids(std::string_view alias, std::set<int>& used) {
    constexpr std::string_view marker = ",AutoZWJCurve,";
    while (true) {
        auto pos = alias.find(marker);
        if (pos == alias.npos) return true;
        alias.remove_prefix(pos + marker.size());
        auto line = alias.substr(0, alias.find_first_of("\r\n"));
        auto bar = line.find('|');
        if (bar == line.npos) return false;
        line.remove_prefix(bar + 1);
        auto token = line.substr(0, line.find_first_of(",|"));
        double id = 0;
        auto parsed = std::from_chars(token.data(), token.data() + token.size(), id);
        if (parsed.ec != std::errc{} || parsed.ptr != token.data() + token.size() ||
            !std::isfinite(id) || id < 1 || id > INT_MAX || std::trunc(id) != id) return false;
        used.insert(static_cast<int>(id));
    }
}

void scan_scene(void* context, EDIT_SECTION* edit) {
    auto& scan = *static_cast<SceneScan*>(context);
    if (!edit) return;
    for (int layer = 0; layer <= scan.last_layer; ++layer) {
        int frame = 0;
        while (auto obj = edit->find_object(layer, frame)) {
            const auto bounds = edit->get_object_layer_frame(obj);
            if (bounds.layer != layer || bounds.end < frame || bounds.end == INT_MAX) return;
            auto alias = edit->get_object_alias(obj);
            if (!alias || !*alias || !collect_ids(alias, scan.used)) return;
            frame = bounds.end + 1;
        }
    }
    scan.complete = true;
}

std::set<int> scene_ids(EDIT_HANDLE* app) {
    std::set<int> ids;
    app->enum_scene_name(&ids, [](void* data, LPCWSTR, int id) {
        static_cast<std::set<int>*>(data)->insert(id);
    });
    return ids;
}

EDIT_INFO current(EDIT_HANDLE* app) {
    EDIT_INFO info{};
    info.scene_id = -1;
    app->get_edit_info(&info, sizeof(info));
    return info;
}
} // namespace

CleanupResult cleanup(EDIT_HANDLE* app) {
    CleanupResult result;
    if (!app) return result;
    const int original = current(app).scene_id;
    const auto ids = scene_ids(app);
    if (original < 0 || ids.empty() || !ids.contains(original)) return result;
    std::set<int> used;
    for (int id : ids) {
        if (current(app).scene_id != id && !app->select_scene(id)) break;
        const auto info = current(app);
        if (info.scene_id != id || info.layer_max < -1 || info.layer_max == INT_MAX) break;
        SceneScan scan{info.layer_max, used};
        if (!app->call_read_section_param(&scan, scan_scene) || !scan.complete ||
            current(app).scene_id != id) break;
        ++result.scenes;
    }
    if (current(app).scene_id != original &&
        (!app->select_scene(original) || current(app).scene_id != original)) return result;
    if (result.scenes != ids.size() || ids != scene_ids(app)) return result;

    // Keep the slot even after cleanup. Old aliases must never resolve to a new curve.
    std::lock_guard lock(bank_mutex);
    for (size_t i = 0; i < bank.size(); ++i) {
        if (bank[i].empty() || used.contains(static_cast<int>(i + 1))) continue;
        ++result.removed;
        result.bytes += bank[i].size() * sizeof(double);
        Curve{}.swap(bank[i]);
    }
    result.complete = true;
    return result;
}

static std::string prefix(size_t i) {
    return "rppinexo.curves.v1." + std::to_string(i+1) + ".";
}

void save(PROJECT_FILE* pf) {
    if (!pf) return;
    std::lock_guard lock(bank_mutex);
    if (bank.empty()) return;
    for (size_t i=0; i<bank.size(); ++i) {
        auto& values = bank[i];
        const int n = int(values.size());
        const auto key = prefix(i);
        if (values.empty()) {
            // The SDK cannot erase one key. Overwrite the old hex payloads without
            // clearing unrelated preferences and project history.
            auto previous = pf->get_param_string((key+"size").c_str());
            const long old_size = previous ? std::strtol(previous, nullptr, 10) : 0;
            for (long long j = 0; j < old_size; j += block_size)
                pf->set_param_string((key+std::to_string(j/block_size)).c_str(), "");
        }
        pf->set_param_string((key+"size").c_str(),std::to_string(n).c_str());
        for (int j=0; j<n; j+=block_size)
            pf->set_param_binary((key+std::to_string(j/block_size)).c_str(),values.data()+j,
                (std::min)(n-j,block_size)*sizeof(double));
    }
    pf->set_param_string(count_key,std::to_string(bank.size()).c_str());
}

void load(PROJECT_FILE* pf) {
    std::vector<Curve> restored;
    auto number = [pf](const char* key) {
        auto s = pf ? pf->get_param_string(key) : nullptr;
        return s ? std::strtol(s,nullptr,10) : 0L;
    };
    const auto count = number(count_key);
    for (long i=0;i<count;++i) {
        const auto key = prefix(i);
        const auto n = number((key+"size").c_str());
        if (n < 0 || n > INT_MAX-block_size) break;
        Curve values;
        for (int j=0; j<n; j+=block_size) {
            int len = (std::min)(int(n)-j,block_size);
            double block[block_size];
            if (!pf->get_param_binary((key+std::to_string(j/block_size)).c_str(),block,len*sizeof(double))) {
                values.clear();
                break;
            }
            values.insert(values.end(),block,block+len);
        }
        restored.push_back(std::move(values));
    }
    std::lock_guard lock(bank_mutex);
    bank.swap(restored);
}
} // namespace motion
