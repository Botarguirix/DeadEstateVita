// Audio, sistema, dialogos y servicios de tienda (sin implementar: devuelven "no disponible").
#include "rt.h"
#include "audio.h"
#include <ctime>
#define N(k) (k < n ? a[k].num() : 0.0)
#define NF(k) ((float)N(k))
#define I(k) (k < n ? a[k].ival() : 0)
#define S(k) cadRef(a[k])
constexpr int kVoice = 300000;   // instancia de sonido = kVoice + voz del mezclador
struct Vo { int snd; float gain, pitch; }; static std::unordered_map<int, Vo> gV; static std::unordered_map<int, float> gGrp, gSnd, gPit;
static float grp(int g) { auto it = gGrp.find(g); return it == gGrp.end() ? 1.f : it->second; } static float sg(int s) { auto it = gSnd.find(s); return it == gSnd.end() ? 1.f : it->second; } static float sp(int s) { auto it = gPit.find(s); return it == gPit.end() ? 1.f : it->second; }
static float eff(const Vo& v) { const Sound& s = G.sounds[v.snd]; return v.gain * sg(v.snd) * grp(s.group) * s.vol; }
static void clean() { for (auto it = gV.begin(); it != gV.end();) if (!audio::playing(it->first) && !audio::paused(it->first, -1)) it = gV.erase(it); else ++it; }
static bool okS(int k) { return k >= 0 && k < (int)G.sounds.size(); }
FN(audio_play_sound) { int s = I(0); if (!okS(s)) return Value(-1); const Sound& q = G.sounds[s]; if (gV.size() > 64) clean(); Vo v{s, n > 3 ? NF(3) : 1.f, n > 5 ? NF(5) : 1.f}; if (q.audio < 0 || q.audio >= (int)G.audioFile.size() || G.audioFile[q.audio].empty()) return Value(-1); const std::string& f = G.audioFile[q.audio]; bool ogg = f.size() > 4 && f.compare(f.size() - 4, 4, ".wav") != 0; int id = audio::play(f, ogg, a[2].truthy(), eff(v), v.pitch * sp(s) * q.pitch, s); if (id <= 0) return Value(-1); gV[id] = v; if (n > 4 && N(4) > 0) audio::seek(id, N(4)); return Value(kVoice + id); }
template <class F> static void voices(int k, F f) { if (k >= kVoice) { auto it = gV.find(k - kVoice); if (it != gV.end()) f(it->first, it->second); } else for (auto& e : gV) if (e.second.snd == k) f(e.first, e.second); }
FN(audio_is_playing) { int k = I(0); if (!a[0].isNum()) return Value(false); return Value(k >= kVoice ? audio::playing(k - kVoice) : k >= 0 && audio::playingTag(k)); }
FN(audio_is_paused) { int k = I(0); return Value(k >= kVoice ? audio::paused(k - kVoice, -1) : audio::paused(-1, k)); }
FN(audio_exists) { int k = I(0); return Value(a[0].isNum() && (k >= kVoice ? audio::playing(k - kVoice) : okS(k))); }
FN(audio_stop_sound) { int k = I(0); if (k >= kVoice) audio::stop(k - kVoice); else if (k >= 0) audio::stopTag(k); return Value(); }
FN(audio_stop_all) { audio::stopAll(); return Value(); }
FN(audio_pause_sound) { int k = I(0); if (k >= kVoice) audio::pause(k - kVoice, -1, true); else audio::pause(-1, k, true); return Value(); }
FN(audio_resume_sound) { int k = I(0); if (k >= kVoice) audio::pause(k - kVoice, -1, false); else audio::pause(-1, k, false); return Value(); }
FN(audio_pause_all) { for (auto& e : gV) audio::pause(e.first, -1, true); return Value(); }
FN(audio_resume_all) { for (auto& e : gV) audio::pause(e.first, -1, false); return Value(); }
FN(audio_sound_gain) { int k = I(0), ms = I(2); if (k >= kVoice) voices(k, [&](int v, Vo& o) { o.gain = NF(1); audio::setGain(v, eff(o), ms); }); else if (k >= 0) { gSnd[k] = NF(1); voices(k, [&](int v, Vo& o) { audio::setGain(v, eff(o), ms); }); } return Value(); }
FN(audio_sound_get_gain) { int k = I(0); if (k >= kVoice) { auto it = gV.find(k - kVoice); if (it == gV.end()) return Value(0); const Sound& s = G.sounds[it->second.snd]; float d = sg(it->second.snd) * grp(s.group) * s.vol; return Value(d > 0 ? (double)(audio::gain(it->first) / d) : (double)it->second.gain); } return Value((double)sg(k)); }
FN(audio_sound_pitch) { int k = I(0); if (k >= kVoice) voices(k, [&](int v, Vo& o) { o.pitch = NF(1); audio::setPitch(v, o.pitch * sp(o.snd) * G.sounds[o.snd].pitch); }); else { gPit[k] = NF(1); voices(k, [&](int v, Vo& o) { audio::setPitch(v, o.pitch * sp(k) * G.sounds[k].pitch); }); } return Value(); }
FN(audio_sound_get_pitch) { int k = I(0); if (k >= kVoice) { auto it = gV.find(k - kVoice); return Value(it == gV.end() ? 1.0 : (double)it->second.pitch); } return Value((double)sp(k)); }
FN(audio_sound_get_track_position) { double p = 0; int k = I(0); voices(k, [&](int v, Vo&) { p = audio::position(v); }); return Value(p); }
FN(audio_sound_set_track_position) { voices(I(0), [&](int v, Vo&) { audio::seek(v, N(1)); }); return Value(); }
FN(audio_sound_length) { int k = I(0); if (k >= kVoice) { auto it = gV.find(k - kVoice); if (it == gV.end()) return Value(0); k = it->second.snd; } if (!okS(k)) return Value(0); Sound& s = G.sounds[k]; if (s.len <= 0 && s.audio >= 0 && s.audio < (int)G.audioFile.size()) { const std::string& f = G.audioFile[s.audio]; s.len = audio::lengthSeconds(f, f.compare(f.size() - 4, 4, ".wav") != 0); } return Value((double)s.len); }
FN(audio_sound_loop) { return Value(); }
FN(audio_get_name) { int k = I(0); if (k >= kVoice) { auto it = gV.find(k - kVoice); k = it == gV.end() ? -1 : it->second.snd; } return Value(okS(k) ? G.sounds[k].name : std::string("<undefined>")); }
FN(audio_get_type) { return Value(0); }
FN(audio_group_load) { G.asyncEvent(74, {{"type", Value("audiogroup_load")}, {"group_id", Value(I(0))}}); return Value(true); }
FN(audio_group_is_loaded) { return Value(true); }
FN(audio_group_load_progress) { return Value(100); }
FN(audio_group_set_gain) { gGrp[I(0)] = NF(1); for (auto& e : gV) if (G.sounds[e.second.snd].group == I(0)) audio::setGain(e.first, eff(e.second), I(2)); return Value(); }
FN(audio_group_stop_all) { for (auto& e : gV) if (G.sounds[e.second.snd].group == I(0)) audio::stop(e.first); return Value(); }
FN(audio_master_gain) { audio::setMasterGain(NF(0)); return Value(); }
FN(audio_channel_num) { return Value(); }

// ---- sistema
FN(get_timer) { return Value((G.cfg.seed >= 0 ? G.frame * 1000.0 / 60 : nowMs() - G.t0) * 1000); }
static double gmDate(time_t t) { return t / 86400.0 + 25569; } static time_t unDate(double d) { return (time_t)std::llround((d - 25569) * 86400); }
FN(date_current_datetime) { return Value(gmDate(G.cfg.seed >= 0 ? 1700000000 + G.frame / 60 : std::time(nullptr))); }
FN(date_create_datetime) { struct tm t = {}; t.tm_year = I(0) - 1900; t.tm_mon = I(1) - 1; t.tm_mday = I(2); t.tm_hour = I(3); t.tm_min = I(4); t.tm_sec = I(5); return Value(gmDate(std::mktime(&t))); }
#define DG(f, e) FN(f) { time_t q = unDate(N(0)); struct tm t = *std::localtime(&q); return Value((double)(e)); }
DG(date_get_year, t.tm_year + 1900) DG(date_get_month, t.tm_mon + 1) DG(date_get_day, t.tm_mday) DG(date_get_hour, t.tm_hour) DG(date_get_minute, t.tm_min) DG(date_get_second, t.tm_sec) DG(date_get_weekday, t.tm_wday)
FN(date_second_span) { return Value(std::fabs(N(0) - N(1)) * 86400); }
FN(date_datetime_string) { time_t q = unDate(N(0)); char b[64]; std::strftime(b, sizeof b, "%d/%m/%Y %H:%M:%S", std::localtime(&q)); return Value(b); }
FN(date_date_string) { time_t q = unDate(N(0)); char b[64]; std::strftime(b, sizeof b, "%d/%m/%Y", std::localtime(&q)); return Value(b); }
FN(date_time_string) { time_t q = unDate(N(0)); char b[64]; std::strftime(b, sizeof b, "%H:%M:%S", std::localtime(&q)); return Value(b); }
FN(parameter_count) { return Value(0); }
FN(parameter_string) { return Value(""); }
FN(environment_get_variable) { return Value(""); }
FN(clipboard_get_text) { return Value(""); }
FN(os_get_language) { return Value("en"); }
FN(os_get_region) { return Value("US"); }
FN(get_string) { return n > 1 ? a[1] : Value(""); }
FN(get_integer) { return n > 1 ? a[1] : Value(0); }
FN(show_question) { return Value(false); }
FN(debug_get_callstack) { return Value(newArr()); }
FN(video_open) { logf("[video] %s: sin reproducir\n", S(0).c_str()); G.asyncEvent(70, {{"type", Value("video_end")}}); return Value(); }
FN(video_draw) { ArrObj* r = newArr(1); r->v[0] = Value(-1); return Value(r); }
FN(video_get_status) { return Value(0); }
static Value nada(Ctx&, Value*, int) { return Value(0); }
Fn stubFor(const std::string& s) { for (const char* p : {"steam_", "psn_", "ps4_", "ps5_", "xboxone_", "xboxlive_", "switch_", "video_", "window_set_", "display_reset", "clipboard_", "url_open", "http_", "show_debug_", "debug_", "gml_release", "get_string_async", "get_integer_async", "get_login", "network_", "gif_", "display_set_", "texture_debug", "draw_enable_", "draw_flush", "audio_listener", "audio_falloff", "os_", "window_center", "screen_save", "exception_"}) if (!s.compare(0, std::strlen(p), p)) return nada; return nullptr; }
// ---- partidas: todo va plano en la carpeta de guardado (sin subcarpetas)
std::string savePath(const std::string& f) { std::string r = f; for (char& c : r) if (c == '/' || c == '\\' || c == ':') c = '_'; return G.cfg.save + "/" + r; }
void initGlobals() {}
#include <cstdarg>
namespace vs { void logf(const char* f, ...) { char b[1024]; va_list ap; va_start(ap, f); std::vsnprintf(b, sizeof b, f, ap); va_end(ap); ::logf("%s", b); } }
static Reg reg_eh("event_inherited", nada);   // lo resuelve la VM (instruccion INHERIT)
FN(sprite_prefetch) { return Value(0); }
FN(get_open_filename) { return Value(""); }
