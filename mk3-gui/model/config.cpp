// config.cpp - mk3-gui configuration model + JSON persistence (jsoncpp).
#include "config.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <json/json.h>
#include <sys/stat.h>

#include "../screensaver/patterns.hpp"
#include "mk3-core/default_map.h"

namespace mk3 {

// JSON conversion per field type; the MK3_*_FIELDS lists above resolve
// against these overloads, so new field types just need a new pair here.
static void to_json(Json::Value& v, int x) { v = x; }
static void to_json(Json::Value& v, double x) { v = x; }
static void to_json(Json::Value& v, uint8_t x) { v = (unsigned int)x; }
static void to_json(Json::Value& v, bool x) { v = x; }
static void to_json(Json::Value& v, const std::vector<std::string>& x)
{
    for (const auto& s : x)
        v.append(s);
}
static void from_json(const Json::Value& v, int& x) { x = v.asInt(); }
static void from_json(const Json::Value& v, double& x) { x = v.asDouble(); }
static void from_json(const Json::Value& v, uint8_t& x) { x = (uint8_t)v.asInt(); }
static void from_json(const Json::Value& v, bool& x) { x = v.asBool(); }
static void from_json(const Json::Value& v, std::vector<std::string>& x)
{
    x.clear();
    for (const auto& s : v)
        x.push_back(s.asString());
}

control_cfg& config::ctrl(const std::string& name) { return controls[name]; }

const control_cfg* config::ctrl(const std::string& name) const
{
    auto it = controls.find(name);
    return it == controls.end() ? nullptr : &it->second;
}

// Pad index (0 = top-left) -> MIDI note (delegates to the shared core).
int config::default_note_or_cc(const control& c)
{
    return mk3_default_note_or_cc(&mk3_controls[c.core_index]);
}

struct mk3_cfg_blob config::to_blob() const
{
    struct mk3_cfg_blob blob;
    blob.magic = MK3_CFG_MAGIC;
    blob.version = MK3_CFG_VERSION;
    blob.globals_len = (uint32_t)sizeof(struct mk3_cfg_globals);
    blob.globals.global_channel = global_channel;
    blob.globals.curve_p1x = curve_p1x;
    blob.globals.curve_p1y = curve_p1y;
    blob.globals.curve_p2x = curve_p2x;
    blob.globals.curve_p2y = curve_p2y;
    blob.globals.base_led_color = base_led_color;
    blob.globals.strip_gradient = strip_gradient;
    blob.globals.strip_led_left = strip_led_left;
    blob.globals.strip_led_right = strip_led_right;
    blob.globals.idle_minutes = idle_minutes;
    blob.globals.screensaver_fps = screensaver_fps;
    blob.globals.patterns_mask = 0;
    for (const auto& p : patterns) {
        pattern pat;
        if (parse_pattern(p, pat))
            blob.globals.patterns_mask |= (uint32_t)(1u << (int)pat);
    }
    for (size_t i = 0; i < control_count; i++) {
        const auto& c = control_table[i];
        struct mk3_ctrl_cfg* cc = &blob.controls[i];
        const control_cfg* o = ctrl(c.name);
        cc->note_or_cc = o ? o->note_or_cc : -1;
        cc->channel = o ? o->channel : -1;
        cc->led_color = o ? o->led_color : -1;
        cc->led_press_color = o ? o->led_press_color : -1;
        for (int d = 0; d < 4; d++)
            cc->led_dir[d] = o ? o->led_dir[d] : -1;
        cc->flags = (!o || o->midi_enabled) ? MK3_ROUTE_MIDI : 0;
    }
    return blob;
}

std::string config::default_path()
{
    const char* home = getenv("HOME");
    std::string base = home ? home : "/tmp";
    return base + "/.config/mk3-gui/config.json";
}

bool config::load(const std::string& path)
{
    std::ifstream f(path);
    if (!f)
        return false;   // no config yet: keep defaults
    Json::Value root;
    Json::CharReaderBuilder rb;
    std::string errs;
    if (!Json::parseFromStream(rb, f, &root, &errs))
        return false;

    // every field in MK3_CONFIG_FIELDS is restored if present; unknown
    // keys are ignored so newer configs load on older builds
#define X(name) \
    if (root.isMember(#name)) \
        from_json(root[#name], name);
    MK3_CONFIG_FIELDS(X)
#undef X
    screensaver_fps = std::clamp(screensaver_fps, 1, 60);
    if (root.isMember("controls")) {
        for (const auto& name : root["controls"].getMemberNames()) {
            const Json::Value& v = root["controls"][name];
            control_cfg cc;
#define X(field) \
            if (v.isMember(#field)) \
                from_json(v[#field], cc.field);
            MK3_CONTROL_CFG_FIELDS(X)
#undef X
            if (v.isMember("led_dir")) {
                const Json::Value& d = v["led_dir"];
                for (int i = 0; i < 4 && i < (int)d.size(); i++)
                    cc.led_dir[i] = d[i].asInt();
            }
            controls[name] = cc;
        }
    }
    return true;
}

bool config::save(const std::string& path) const
{
    // ensure ~/.config/mk3-gui exists
    std::string dir = path.substr(0, path.find_last_of('/'));
    mkdir(dir.c_str(), 0755);
    std::string parent = dir.substr(0, dir.find_last_of('/'));
    mkdir(parent.c_str(), 0755);

    Json::Value root;
    // every field in MK3_CONFIG_FIELDS is written, including any added later
#define X(name) to_json(root[#name], name);
    MK3_CONFIG_FIELDS(X)
#undef X
    for (const auto& [name, cc] : controls) {
        Json::Value v;
#define X(field) to_json(v[#field], cc.field);
        MK3_CONTROL_CFG_FIELDS(X)
#undef X
        for (int i = 0; i < 4; i++)
            v["led_dir"].append(cc.led_dir[i]);
        root["controls"][name] = v;
    }
    Json::StreamWriterBuilder wb;
    wb["indentation"] = "  ";
    std::ofstream f(path);
    if (!f)
        return false;
    f << Json::writeString(wb, root);
    return f.good();
}

} // namespace mk3
