#include "adapters/motion_curves.h"
#include "chain/template_chain.h"
#include "module2.h"
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>

static std::map<std::string,std::string> storage;
static SCRIPT_MODULE_TABLE* module;
static double frame, output;
static int samples;
static int curve_id=1;
static void check(bool pass, const char* message) {
    if (!pass) {
        std::fprintf(stderr, "FAIL: %s\n",message);
        std::exit(1);
    }
}

static double replay(double f) {
    SCRIPT_MODULE_PARAM args{};
    frame = f;
    args.get_param_int = [](int){return curve_id;};
    args.get_param_double = [](int){return frame;};
    args.push_result_double = [](double value){output=value;};
    module->functions[0].func(&args);
    return output;
}

int main() {
    const auto folder = std::filesystem::temp_directory_path() /
        ("AutoZWJ-test-curve-" + std::to_string(GetCurrentProcessId()));
    check(std::filesystem::create_directory(folder), "temporary lab");
    motion::install_script(folder.c_str(),nullptr);
    auto file = folder / "Script" / "AutoZWJCurve.tra2";
    check(std::filesystem::is_regular_file(file), "embedded script installed");
    std::filesystem::remove(file);
    std::filesystem::remove(folder / "Script");
    std::filesystem::remove(folder);

    HOST_APP_TABLE host{};
    host.register_script_module_name = [](SCRIPT_MODULE_TABLE* m,LPCWSTR){module=m;};
    host.register_project_save_handler = [](void (*)(PROJECT_FILE*)){};
    motion::register_module(&host);
    PROJECT_FILE pf{};
    pf.set_param_string = [](LPCSTR key,LPCSTR value){storage[key]=value;};
    pf.get_param_string = [](LPCSTR key)->LPCSTR{
        return storage.contains(key) ? storage.at(key).c_str() : nullptr;
    };
    pf.set_param_binary = [](LPCSTR key,void* data,int n) {
        check(n>0 && n<=4096,"SDK binary chunk limit");
        storage[key]=std::string(static_cast<char*>(data),n);
    };
    pf.get_param_binary = [](LPCSTR key,void* data,int n) {
        if (!storage.contains(key) || storage.at(key).size()!=size_t(n)) return false;
        std::memcpy(data,storage.at(key).data(),n);
        return true;
    };
    EDIT_SECTION edit{};
    edit.find_object = [](int,int)->OBJECT_HANDLE{return &storage;};
    edit.get_object_id = [](OBJECT_HANDLE)->int64_t{return 17;};
    edit.get_object_layer_frame = [](OBJECT_HANDLE){return OBJECT_LAYER_FRAME{0,11,610};};
    edit.get_object_track_info = [](OBJECT_HANDLE,LPCWSTR,LPCWSTR,TRACK_INFO* info,int){
        info->mode=L"Back";
        return true;
    };
    edit.get_object_track_value = [](OBJECT_HANDLE,LPCWSTR,LPCWSTR,double f,double* v) {
        ++samples;
        *v = f == 523 ? 200 : 100 + (f-11)*50/599;
        return true;
    };
    TemplateSession tpl;
    tpl.source.source_object_id=17;
    tpl.source.sf=11;
    tpl.source.ef=610;
    tpl.effects=parse_effect_chain("[0.0]\neffect.name=Draw\nscale=100,150,Back,1\n");
    GeneratedObject o{};
    o.curve_template=0;
    o.alias_chain="[0]\n[0.0]\neffect.name=反転\n[0.1]\neffect.name=Draw\nGroup=1\nscale=70,190,Back,1\r\n";
    std::vector<GeneratedObject> objects{o,o,o};
    objects.back().curve_template=-1;
    std::vector<std::string> warnings;
    motion::convert(&edit,{&tpl,1},objects,warnings);
    check(warnings.empty() && samples==600 && motion::checkpoint()==1,"sample once per template");
    check(objects[0].alias_chain.ends_with("Group=1\nscale=70,190,AutoZWJCurve,0|1\r\n") &&
          objects[1].alias_chain==objects[0].alias_chain && objects[2].alias_chain==o.alias_chain,
          "preserve baked endpoints, flip and hidden settings");
    motion::save(&pf);
    motion::load(nullptr);
    check(motion::checkpoint()==0 && replay(512)==0,"new project cannot inherit curves");
    motion::load(&pf);
    check(std::abs(replay(511)-511./599)<1e-10 && replay(512)==2 && replay(700)==1,
          "chunk boundary, overshoot and hold after reload");
    // Three independent scene IDs. The only remaining user of ID 2 is the second
    // object on the highest layer of a subcomposition that Root never references.
    storage["rppinexo.curves.v1.count"]="3";
    for (int id : {2,3}) {
        for (auto suffix : {"size","0","1"})
            storage["rppinexo.curves.v1."+std::to_string(id)+"."+suffix] =
                storage[std::string("rppinexo.curves.v1.1.")+suffix];
    }
    storage["rppinexo.file_path"]="keep.mid";
    motion::load(&pf);
    static int scene=7, fail=0;
    static EDIT_SECTION reader{};
    static int first, second;
    reader.find_object=[](int layer,int from)->OBJECT_HANDLE {
        if (scene!=23 || layer!=8) return nullptr;
        return from<=10 ? &first : from<=90 ? &second : nullptr;
    };
    reader.get_object_layer_frame=[](OBJECT_HANDLE o){
        return o==&first ? OBJECT_LAYER_FRAME{8,0,10} : OBJECT_LAYER_FRAME{8,50,90};
    };
    reader.get_object_alias=[](OBJECT_HANDLE o)->LPCSTR {
        if(o==&first)return "[Object.0]\nX=2";
        if(fail==3)return nullptr;
        if(fail==4)return "X=100,200,AutoZWJCurve,0|?";
        return "[Object.0]\r\nX=100,200,AutoZWJCurve,0|2.000\r\n";
    };
    EDIT_HANDLE app{};
    app.get_edit_info=[](EDIT_INFO* info,int){ info->scene_id=scene;info->layer_max=8; };
    app.enum_scene_name=[](void* data,void(*cb)(void*,LPCWSTR,int)){
        for(int id : {0,7,23})cb(data,L"scene",id);
    };
    app.select_scene=[](int id){if(fail==1&&id==23)return false;scene=id;return true;};
    app.call_read_section_param=[](void* data,void(*cb)(void*,EDIT_SECTION*)){
        if(fail==2&&scene==23)return false;
        cb(data,&reader);
        return true;
    };
    for(fail=1;fail<=4;++fail){
        check(!motion::cleanup(&app).complete && replay(512)==2 && scene==7,
              "incomplete scan must abort and restore original scene");
    }
    fail=0;
    const auto result=motion::cleanup(&app);
    check(result.complete && result.removed==2 && result.scenes==3 && result.bytes==9600 && scene==7,
          "scan all scenes, including unreferenced subcompositions");
    motion::save(&pf);
    check(storage["rppinexo.curves.v1.1.0"].empty() && storage["rppinexo.curves.v1.3.1"].empty() &&
          storage["rppinexo.file_path"]=="keep.mid","remove old payloads only");
    motion::load(&pf);
    check(replay(512)==0 && motion::checkpoint()==3 && !motion::cleanup(&app).removed,
          "deleted slots stay vacant and repeated cleanup does nothing");
    curve_id=2;
    check(replay(512)==2,"subcomposition keeps its curve ID across reload");
    return 0;
}
