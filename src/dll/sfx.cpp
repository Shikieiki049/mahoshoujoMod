// DredMod: sound effects of the magical-girl spells, played with XAudio2 (xaudio2_9.dll, part of Windows 10/11).
// The sounds are our own (src/sfx/gen_sfx.py synthesises them into DredMod\sfx\*.wav, 44.1 kHz 16-bit mono);
// none of the game's sounds are reused. Volume = the game's own sound volume (global SoundVolume, muted when
// SoundsEnabled is 0) x DredMod\config.ini [Sound] Volume. Everything fails safe: without XAudio2 or the files
// the spells are simply silent.
#include "gml.h"
#include <windows.h>
#include <xaudio2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <map>
#include <string>
#include <vector>
extern std::string g_modDir;
RValue* GlobalSlot(int slot);

enum { G_SOUNDSENABLED = 179, G_SOUNDVOLUME = 180, VOICES = 40 };
struct Clip { std::vector<unsigned char> pcm; double norm = 1; };   // norm: gain that brings it to the game's loudness
static std::map<std::string, Clip> s_clips;
static IXAudio2* s_xa; static IXAudio2MasteringVoice* s_master;
static IXAudio2SourceVoice* s_voice[VOICES]; static DWORD s_voiceAt[VOICES];
static double c_volume = 1.0, c_target = 0.10; static bool c_on = true;
static std::map<std::string, DWORD> s_lastPlay;   // the same sound again within a few ms is merged (volleys)

static bool LoadWav(const std::string& path, Clip* out) {
    FILE* f = fopen(path.c_str(), "rb"); if (!f) return false;
    std::vector<unsigned char> d; unsigned char b[65536]; size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n);
    fclose(f);
    if (d.size() < 44 || memcmp(&d[0], "RIFF", 4) || memcmp(&d[8], "WAVE", 4)) return false;
    size_t p = 12; bool fmtOk = false;
    while (p + 8 <= d.size()) {
        unsigned sz = *(unsigned*)&d[p + 4];
        if (!memcmp(&d[p], "fmt ", 4)) { unsigned short ch = *(unsigned short*)&d[p + 10], bits = *(unsigned short*)&d[p + 22]; unsigned sr = *(unsigned*)&d[p + 12]; fmtOk = ch == 1 && bits == 16 && sr == 44100; }
        else if (!memcmp(&d[p], "data", 4) && fmtOk) { size_t e = p + 8 + sz; if (e > d.size()) e = d.size(); out->pcm.assign(d.begin() + p + 8, d.begin() + e); return true; }
        p += 8 + sz + (sz & 1);
    }
    return false;
}

// XAudio2 starts threads and waits for them: it must not be created while the game is still loading us (loader
// lock), so it is set up on a thread of its own; until that thread is done SfxPlay stays silent.
static volatile LONG s_ready;
static void SfxSetup();
static DWORD WINAPI SetupThread(void*) {
    typedef HRESULT (WINAPI* CoInitExFn)(void*, DWORD);
    HMODULE ole = LoadLibraryA("ole32.dll"); CoInitExFn cie = ole ? (CoInitExFn)GetProcAddress(ole, "CoInitializeEx") : nullptr;
    if (cie) cie(nullptr, COINIT_MULTITHREADED);
    SfxSetup();
    InterlockedExchange(&s_ready, s_xa ? 1 : 0);
    return 0;
}
void SfxInit() { HANDLE h = CreateThread(nullptr, 0, SetupThread, nullptr, 0, nullptr); if (h) CloseHandle(h); else Log("SFX: no setup thread"); }
static void SfxSetup() {
    std::string ini = g_modDir + "config.ini"; char b[32];
    GetPrivateProfileStringA("Sound", "Volume", "1.0", b, sizeof b, ini.c_str()); c_volume = atof(b);
    GetPrivateProfileStringA("Sound", "Loudness", "0.10", b, sizeof b, ini.c_str()); c_target = atof(b); if (c_target <= 0) c_target = 0.10;
    c_on = GetPrivateProfileIntA("Sound", "Enabled", 1, ini.c_str()) != 0;
    if (!c_on) { Log("SFX: off (config)"); return; }
    HMODULE m = LoadLibraryA("xaudio2_9.dll");
    typedef HRESULT (WINAPI* CreateFn)(IXAudio2**, UINT32, XAUDIO2_PROCESSOR);
    CreateFn create = m ? (CreateFn)GetProcAddress(m, "XAudio2Create") : nullptr;
    if (!create) { Log("SFX: xaudio2_9.dll unavailable -> silent"); return; }
    if (FAILED(create(&s_xa, 0, XAUDIO2_DEFAULT_PROCESSOR)) || !s_xa) { Log("SFX: XAudio2Create failed"); s_xa = nullptr; return; }
    HRESULT hr = s_xa->CreateMasteringVoice(&s_master, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, nullptr, nullptr, AudioCategory_GameEffects);
    if (FAILED(hr)) { Log("SFX: no mastering voice (%08lx)", (unsigned long)hr); s_xa->Release(); s_xa = nullptr; return; }
    WAVEFORMATEX wf = {}; wf.wFormatTag = WAVE_FORMAT_PCM; wf.nChannels = 1; wf.nSamplesPerSec = 44100; wf.wBitsPerSample = 16;
    wf.nBlockAlign = 2; wf.nAvgBytesPerSec = 88200;
    int nv = 0;
    for (int i = 0; i < VOICES; i++) if (SUCCEEDED(s_xa->CreateSourceVoice(&s_voice[i], &wf, 0, 4.0f, nullptr, nullptr, nullptr))) nv++; else s_voice[i] = nullptr;
    WIN32_FIND_DATAA fd; std::string dir = g_modDir + "sfx\\";
    HANDLE h = FindFirstFileA((dir + "*.wav").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { Clip c; std::string nm = fd.cFileName; nm = nm.substr(0, nm.size() - 4);
             if (LoadWav(dir + fd.cFileName, &c)) {
                 // loudness = the loudest 100 ms (RMS); the game's own effects sit around 0.05..0.15 -> ours to c_target
                 const short* x = (const short*)c.pcm.data(); size_t n = c.pcm.size() / 2, w = 4410; double best = 0;
                 for (size_t i = 0; i + w <= n || (i == 0 && n); i += w / 2) { double e = 0; size_t m = i + w <= n ? w : n - i; for (size_t k = 0; k < m; k++) { double v = x[i + k] / 32768.0; e += v * v; } e = sqrt(e / (m ? m : 1)); if (e > best) best = e; if (i + w > n) break; }
                 c.norm = best > c_target ? c_target / best : 1;
                 s_clips[nm] = std::move(c); } else Log("SFX: %s is not 44.1 kHz 16-bit mono", fd.cFileName);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    { double lo = 9, hi = 0; for (auto& kv : s_clips) { if (kv.second.norm < lo) lo = kv.second.norm; if (kv.second.norm > hi) hi = kv.second.norm; } Log("SFX: loudness to %.2f: gains %.2f..%.2f", c_target, lo, hi); }
    Log("SFX: XAudio2 ready, %d voices, %d sounds, volume x%.2f", nv, (int)s_clips.size(), c_volume);
}

// the game's own sound volume (0..1; some builds keep 0..100)
static double GameVolume() {
    RValue* v = GlobalSlot(G_SOUNDVOLUME);   // (SoundsEnabled is 0 even with sound on: not a mute flag)
    double x = v && (v->kind & 0xFFFFFF) == VALUE_REAL ? v->real : 1;
    if (x > 1.5) x /= 100;
    return x < 0 ? 0 : x > 1 ? 1 : x;
}

// play a sound: gain 0..1+, pitch ratio (1 = as made), vary = random pitch spread (0.05 = +-5%)
void SfxPlay(const char* name, double gain, double pitch, double vary) {
    if (!s_ready || !s_xa || !name) return;
    auto it = s_clips.find(name);
    if (it == s_clips.end()) { static int n; if (n++ < 20) Log("SFX: no sound '%s'", name); return; }
    DWORD now = GetTickCount();
    DWORD& last = s_lastPlay[name];
    if (now - last < 25) return;
    last = now;
    double vol = gain * c_volume * GameVolume() * it->second.norm;
    if (vol <= 0.001) return;
    // a free voice, or else the one playing the longest
    int pick = -1; DWORD oldest = 0xFFFFFFFF;
    for (int i = 0; i < VOICES; i++) {
        if (!s_voice[i]) continue;
        XAUDIO2_VOICE_STATE st; s_voice[i]->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if (st.BuffersQueued == 0) { pick = i; break; }
        if (s_voiceAt[i] < oldest) { oldest = s_voiceAt[i]; pick = i; }
    }
    if (pick < 0) return;
    IXAudio2SourceVoice* v = s_voice[pick];
    v->Stop(0); v->FlushSourceBuffers();
    XAUDIO2_BUFFER buf = {}; buf.AudioBytes = (UINT32)it->second.pcm.size(); buf.pAudioData = it->second.pcm.data(); buf.Flags = XAUDIO2_END_OF_STREAM;
    if (FAILED(v->SubmitSourceBuffer(&buf, nullptr))) return;
    if (vary > 0) pitch *= 1 + vary * (2.0 * rand() / RAND_MAX - 1);
    v->SetVolume((float)vol); v->SetFrequencyRatio((float)(pitch < 0.25 ? 0.25 : pitch > 3.9 ? 3.9 : pitch));
    v->Start(0); s_voiceAt[pick] = now;
    static int logged; if (logged < 40) { logged++; DLog("SFX: %s voice %d volume %.2f pitch %.2f", name, pick, vol, pitch); }
}

// the sound of a spell when it is cast (impacts and delayed parts are played by the spells themselves)
void SfxCast(int ab) {
    switch (ab) {
    case 194: SfxPlay("nanoha_shoot", 0.8, 1, 0.04); break;
    case 195: SfxPlay("nanoha_buster", 0.9); break;
    case 196: SfxPlay("starlight_charge", 0.9); break;
    case 303: SfxPlay("transform", 0.9); break;
    case 306: SfxPlay("madoka_arrow", 0.8, 1, 0.05); break;
    case 307: SfxPlay("madoka_heal", 0.8); break;
    case 308: SfxPlay("madoka_rain_up", 0.8); break;
    case 309: SfxPlay("timestop", 1.0); break;
    case 311: SfxPlay("rewind", 0.9); break;
    case 312: SfxPlay("lancer", 0.75, 1, 0.06); break;
    case 313: SfxPlay("sonic_move", 0.9); break;
    case 316: case 319: case 325: case 328: case 330: SfxPlay("familiar", 0.8); break;
    case 317: SfxPlay("grief_orb", 0.9); break;
    case 321: SfxPlay("law_of_cycles", 1.0); break;
    case 322: SfxPlay("salvation_arrow", 1.0); break;
    case 323: SfxPlay("angel_wings", 0.9); break;
    case 324: SfxPlay("devil_wings", 0.9); break;
    case 326: SfxPlay("order_of_love", 0.9); break;
    case 327: SfxPlay("drain", 0.9); break;
    case 329: SfxPlay("tower", 0.9); break;
    case 336: SfxPlay("excellion", 1.0); break;
    case 339: SfxPlay("riot_blink", 0.9); break;
    case 380: SfxPlay("sayaka_slash", 0.85, 1.05, 0.05); break;
    case 381: SfxPlay("sayaka_rondo", 0.9); break;
    case 382: SfxPlay("sayaka_pain", 0.95); break;
    case 383: SfxPlay("oktavia_wheel", 0.9); break;
    case 384: SfxPlay("oktavia_hall", 0.9, 1.15); break;
    case 385: SfxPlay("oktavia_cleave", 0.95); break;
    case 386: SfxPlay("sayaka_slash", 0.85, 1.15); break;
    case 387: SfxPlay("sayaka_aria", 0.95); break;
    case 388: SfxPlay("sayaka_symphony", 0.9, 1.1); break;
    case 391: SfxPlay("sayaka_rondo", 0.85, 1.2); break;
    }
}
bool SfxReady() { return s_ready != 0; }
int SfxCount() { return (int)s_clips.size(); }
