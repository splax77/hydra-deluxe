#include "stagetour/fmod_decoder.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/winstr.h"          // win32_path
#include "stagetour/decryptor.h"  // bind_call

// Hydra has no FMOD header. Every call signature, constant and struct layout
// below is the game's own FMOD wrapper's, read from the game's il2cpp dump
// (C:\Users\Patrick\Downloads\StageTour-decomp\il2cppdumper\dump.cs, namespace
// FMOD: the System and Sound classes' FMOD5_ imports, and the enums RESULT,
// OUTPUTTYPE, INITFLAGS, MODE, TIMEUNIT, SOUND_FORMAT and the struct
// CREATESOUNDEXINFO). What each call does is FMOD's 2.03 Core API reference
// (https://d1s9dnlmdewoh1.cloudfront.net/2.03/api/core-api-sound.html and
// core-api-system.html). The calls are the FMOD5_ names the game's wrapper
// imports; the DLL exports them (dumpbin /exports). On Windows x64 there is one
// calling convention, so these plain pointers match the exports.

namespace hydra::stagetour {

namespace {

using FmodResult = int;  // FMOD.RESULT
constexpr FmodResult kFmodOk = 0;  // RESULT.OK

// VERSION.number: the FMOD version the game's wrapper was built against, which
// FMOD5_System_Create checks against the DLL.
constexpr unsigned kFmodHeaderVersion = 131860;
constexpr int kFmodOutputNoSound = 2;          // OUTPUTTYPE.NOSOUND
constexpr unsigned kFmodInitNormal = 0;        // INITFLAGS.NORMAL
constexpr unsigned kFmodModeCreateSample = 256;  // MODE.CREATESAMPLE: decode whole to PCM at load
constexpr unsigned kFmodModeOpenMemory = 2048;   // MODE.OPENMEMORY: the bytes are the sound, copied in
constexpr unsigned kFmodTimeUnitPcm = 2;         // TIMEUNIT.PCM: samples per channel
constexpr unsigned kFmodTimeUnitPcmBytes = 4;    // TIMEUNIT.PCMBYTES
constexpr int kFmodFormatPcm16 = 2;              // SOUND_FORMAT.PCM16
constexpr int kFmodFormatPcmFloat = 5;           // SOUND_FORMAT.PCMFLOAT

// An implementation choice, in neither the game's wrapper nor FMOD's reference.
// FMOD5_System_Init takes a channel count. One is the least it takes, and enough
// because the system only decodes and never plays a sound.
constexpr int kFmodMaxChannels = 1;

// An implementation choice, in neither the game's wrapper nor FMOD's reference.
// FMOD5_Sound_GetName fills a buffer the caller sizes. This one is far longer
// than a stream's name in a song's sound bank is expected to be, and a name
// that still fills it may have been cut short, so it is refused rather than used.
constexpr int kFmodNameBuffer = 1024;

// FMOD.CREATESOUNDEXINFO, field for field, at the offsets the dump gives.
// Hydra sets only cbsize and length; every other field stays zero.
struct FmodCreateSoundExInfo {
    int cbsize;
    unsigned length;
    unsigned fileoffset;
    int numchannels;
    int defaultfrequency;
    int format;
    unsigned decodebuffersize;
    int initialsubsound;
    int numsubsounds;
    void* inclusionlist;
    int inclusionlistnum;
    void* pcmreadcallback;
    void* pcmsetposcallback;
    void* nonblockcallback;
    void* dlsname;
    void* encryptionkey;
    int maxpolyphony;
    void* userdata;
    int suggestedsoundtype;
    void* fileuseropen;
    void* fileuserclose;
    void* fileuserread;
    void* fileuserseek;
    void* fileuserasyncread;
    void* fileuserasynccancel;
    void* fileuserdata;
    int filebuffersize;
    int channelorder;
    void* initialsoundgroup;
    unsigned initialseekposition;
    unsigned initialseekpostype;
    int ignoresetfilesystem;
    unsigned audioqueuepolicy;
    unsigned minmidigranularity;
    int nonblockthreadid;
    void* fsbguid;
};
static_assert(offsetof(FmodCreateSoundExInfo, length) == 0x4, "CREATESOUNDEXINFO.length is at 0x4 in the dump");
static_assert(offsetof(FmodCreateSoundExInfo, inclusionlist) == 0x28, "inclusionlist is at 0x28 in the dump");
static_assert(offsetof(FmodCreateSoundExInfo, userdata) == 0x68, "userdata is at 0x68 in the dump");
static_assert(offsetof(FmodCreateSoundExInfo, initialsoundgroup) == 0xB8, "initialsoundgroup is at 0xB8 in the dump");
static_assert(offsetof(FmodCreateSoundExInfo, fsbguid) == 0xD8, "fsbguid, the last field, is at 0xD8 in the dump");
static_assert(sizeof(FmodCreateSoundExInfo) == 0xE0, "the struct ends after fsbguid");

[[noreturn]] void fmod_failed(const char* call, FmodResult r) {
    throw std::runtime_error(std::string("The game's FMOD call ") + call + " failed with FMOD result " +
                             std::to_string(r) + ".");
}

void fmod_check(const char* call, FmodResult r) {
    if (r != kFmodOk) fmod_failed(call, r);
}

}  // namespace

struct FmodDecoder::Calls {
    FmodResult (*system_create)(void** system, unsigned headerversion) = nullptr;
    FmodResult (*system_release)(void* system) = nullptr;
    FmodResult (*system_set_output)(void* system, int output) = nullptr;
    FmodResult (*system_init)(void* system, int maxchannels, unsigned flags, void* extradriverdata) = nullptr;
    FmodResult (*system_create_sound)(void* system, const char* name_or_data, unsigned mode,
                                      FmodCreateSoundExInfo* exinfo, void** sound) = nullptr;
    FmodResult (*sound_release)(void* sound) = nullptr;
    FmodResult (*sound_get_num_sub_sounds)(void* sound, int* numsubsounds) = nullptr;
    FmodResult (*sound_get_sub_sound)(void* sound, int index, void** subsound) = nullptr;
    FmodResult (*sound_get_name)(void* sound, char* name, int namelen) = nullptr;
    FmodResult (*sound_get_format)(void* sound, int* type, int* format, int* channels, int* bits) = nullptr;
    FmodResult (*sound_get_defaults)(void* sound, float* frequency, int* priority) = nullptr;
    FmodResult (*sound_get_length)(void* sound, unsigned* length, unsigned lengthtype) = nullptr;
    FmodResult (*sound_lock)(void* sound, unsigned offset, unsigned length, void** ptr1, void** ptr2, unsigned* len1,
                             unsigned* len2) = nullptr;
    FmodResult (*sound_unlock)(void* sound, void* ptr1, void* ptr2, unsigned len1, unsigned len2) = nullptr;
};

uint32_t pcm_sample_bytes(PcmFormat format) {
    return format == PcmFormat::Int16 ? 2u : 4u;
}

FmodDecoder::FmodDecoder(const std::string& dll_path_utf8) : calls_(std::make_unique<Calls>()) {
    HMODULE module = LoadLibraryExW(win32_path(dll_path_utf8).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!module)
        throw std::runtime_error("Could not load the game's FMOD DLL " + dll_path_utf8 + " (Windows error " +
                                 std::to_string(GetLastError()) + ").");
    module_ = module;
    try {
        Calls& c = *calls_;
        bind_call(module, "FMOD5_System_Create", &c.system_create, dll_path_utf8);
        bind_call(module, "FMOD5_System_Release", &c.system_release, dll_path_utf8);
        bind_call(module, "FMOD5_System_SetOutput", &c.system_set_output, dll_path_utf8);
        bind_call(module, "FMOD5_System_Init", &c.system_init, dll_path_utf8);
        bind_call(module, "FMOD5_System_CreateSound", &c.system_create_sound, dll_path_utf8);
        bind_call(module, "FMOD5_Sound_Release", &c.sound_release, dll_path_utf8);
        bind_call(module, "FMOD5_Sound_GetNumSubSounds", &c.sound_get_num_sub_sounds, dll_path_utf8);
        bind_call(module, "FMOD5_Sound_GetSubSound", &c.sound_get_sub_sound, dll_path_utf8);
        bind_call(module, "FMOD5_Sound_GetName", &c.sound_get_name, dll_path_utf8);
        bind_call(module, "FMOD5_Sound_GetFormat", &c.sound_get_format, dll_path_utf8);
        bind_call(module, "FMOD5_Sound_GetDefaults", &c.sound_get_defaults, dll_path_utf8);
        bind_call(module, "FMOD5_Sound_GetLength", &c.sound_get_length, dll_path_utf8);
        bind_call(module, "FMOD5_Sound_Lock", &c.sound_lock, dll_path_utf8);
        bind_call(module, "FMOD5_Sound_Unlock", &c.sound_unlock, dll_path_utf8);

        fmod_check("FMOD5_System_Create", c.system_create(&system_, kFmodHeaderVersion));
        fmod_check("FMOD5_System_SetOutput", c.system_set_output(system_, kFmodOutputNoSound));
        fmod_check("FMOD5_System_Init", c.system_init(system_, kFmodMaxChannels, kFmodInitNormal, nullptr));
    } catch (...) {
        if (system_) calls_->system_release(system_);
        system_ = nullptr;
        FreeLibrary(module);
        module_ = nullptr;
        throw;
    }
}

FmodDecoder::~FmodDecoder() {
    if (system_) calls_->system_release(system_);
    if (module_) FreeLibrary(static_cast<HMODULE>(module_));
}

std::vector<DecodedPcm> FmodDecoder::decode(const std::vector<uint8_t>& bank) {
    const Calls& c = *calls_;
    if (bank.size() > std::numeric_limits<unsigned>::max())
        throw std::runtime_error("The song's audio is " + std::to_string(bank.size()) +
                                 " bytes, more than FMOD takes from memory in one sound.");
    FmodCreateSoundExInfo info{};
    info.cbsize = static_cast<int>(sizeof(info));
    info.length = static_cast<unsigned>(bank.size());
    void* sound = nullptr;
    fmod_check("FMOD5_System_CreateSound",
               c.system_create_sound(system_, reinterpret_cast<const char*>(bank.data()),
                                     kFmodModeCreateSample | kFmodModeOpenMemory, &info, &sound));
    // Releasing the bank's sound frees its subsounds with it (Sound::release in
    // FMOD's reference), so only the bank is released.
    struct Release {
        const Calls* calls;
        void* sound;
        ~Release() { calls->sound_release(sound); }
    } release{&c, sound};

    int count = 0;
    fmod_check("FMOD5_Sound_GetNumSubSounds", c.sound_get_num_sub_sounds(sound, &count));
    std::vector<DecodedPcm> out;
    out.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        void* sub = nullptr;
        fmod_check("FMOD5_Sound_GetSubSound", c.sound_get_sub_sound(sound, i, &sub));
        DecodedPcm stream;

        char name[kFmodNameBuffer] = {};
        fmod_check("FMOD5_Sound_GetName", c.sound_get_name(sub, name, kFmodNameBuffer));
        const size_t name_len = static_cast<size_t>(std::find(name, name + kFmodNameBuffer, '\0') - name);
        if (name_len >= static_cast<size_t>(kFmodNameBuffer - 1))
            throw std::runtime_error("Stream " + std::to_string(i) + "'s name fills FMOD5_Sound_GetName's " +
                                     std::to_string(kFmodNameBuffer) + "-byte buffer, so it may be cut short.");
        stream.name.assign(name, name_len);

        int type = 0, format = 0, channels = 0, bits = 0;
        fmod_check("FMOD5_Sound_GetFormat", c.sound_get_format(sub, &type, &format, &channels, &bits));
        if (format == kFmodFormatPcm16 && bits == 16)
            stream.format = PcmFormat::Int16;
        else if (format == kFmodFormatPcmFloat && bits == 32)
            stream.format = PcmFormat::Float32;
        else
            throw std::runtime_error("FMOD5_Sound_GetFormat gives stream \"" + stream.name + "\" the format " +
                                     std::to_string(format) + " at " + std::to_string(bits) +
                                     " bits; Hydra takes only 16-bit integer or 32-bit float samples.");
        if (channels <= 0)
            throw std::runtime_error("FMOD5_Sound_GetFormat gives stream \"" + stream.name + "\" " +
                                     std::to_string(channels) + " channels.");
        stream.channels = static_cast<uint32_t>(channels);

        float frequency = 0;
        int priority = 0;
        fmod_check("FMOD5_Sound_GetDefaults", c.sound_get_defaults(sub, &frequency, &priority));
        if (!(frequency >= 1.0f))
            throw std::runtime_error("FMOD5_Sound_GetDefaults gives stream \"" + stream.name +
                                     "\" no sample rate.");
        stream.sample_rate = static_cast<uint32_t>(std::lround(frequency));

        unsigned frames = 0, bytes = 0;
        fmod_check("FMOD5_Sound_GetLength (samples)", c.sound_get_length(sub, &frames, kFmodTimeUnitPcm));
        fmod_check("FMOD5_Sound_GetLength (bytes)", c.sound_get_length(sub, &bytes, kFmodTimeUnitPcmBytes));
        const uint64_t frame_bytes = static_cast<uint64_t>(stream.channels) * pcm_sample_bytes(stream.format);
        if (static_cast<uint64_t>(frames) * frame_bytes != bytes)
            throw std::runtime_error("FMOD5_Sound_GetLength gives stream \"" + stream.name + "\" " +
                                     std::to_string(frames) + " samples but " + std::to_string(bytes) +
                                     " bytes, which do not match its format.");

        void* p1 = nullptr;
        void* p2 = nullptr;
        unsigned l1 = 0, l2 = 0;
        if (bytes > 0) {
            // Sized before the lock, so an allocation failure never leaves the sound locked.
            stream.samples.resize(bytes);
            fmod_check("FMOD5_Sound_Lock", c.sound_lock(sub, 0, bytes, &p1, &p2, &l1, &l2));
            if (static_cast<uint64_t>(l1) + l2 != bytes) {
                c.sound_unlock(sub, p1, p2, l1, l2);
                throw std::runtime_error("FMOD5_Sound_Lock gave " + std::to_string(static_cast<uint64_t>(l1) + l2) +
                                         " bytes of stream \"" + stream.name + "\", not the " +
                                         std::to_string(bytes) + " asked for.");
            }
            if (l1 > 0) std::memcpy(stream.samples.data(), p1, l1);
            if (l2 > 0) std::memcpy(stream.samples.data() + l1, p2, l2);
            fmod_check("FMOD5_Sound_Unlock", c.sound_unlock(sub, p1, p2, l1, l2));
        }
        stream.frames = stream.samples.size() / frame_bytes;
        out.push_back(std::move(stream));
    }
    return out;
}

}  // namespace hydra::stagetour
