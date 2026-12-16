// Soliton engine - the parameter model.
// One table describes every parameter: its stable string id (used by hosts and presets), range,
// mapping curve, display unit and whether it can be automated / modulated. The plug-in layer,
// the engine, the UI and the preset tools all read this table, so they cannot drift apart.
#pragma once

#include "Common.h"
#include <string>
#include <vector>

namespace sol
{

enum class PType : uint8_t { Float, Int, Choice, Bool };
enum class PMap  : uint8_t { Linear, Pow2, Pow3, Pow4, Exp };
enum class PUnit : uint8_t { None, Percent, BiPercent, Db, Hz, Seconds, Ms, Semis, Cents, Octaves, Pan, Ratio, Degrees, Voices, Note, PerSecond, Times };

enum PFlags : uint32_t
{
    kAuto      = 1u << 0,   // exposed to the host for automation
    kModVoice  = 1u << 1,   // modulation destination, evaluated per voice
    kModGlobal = 1u << 2,   // modulation destination, evaluated once per block (effects, master)
    kSmooth    = 1u << 3,   // base value glides to new settings instead of jumping
};

struct ParamInfo
{
    std::string id, name, label, group;
    PType type = PType::Float;
    PMap  map  = PMap::Linear;
    PUnit unit = PUnit::None;
    float min = 0.0f, max = 1.0f, def = 0.0f;
    uint32_t flags = 0;
    std::vector<std::string> choices;
    float logRange = 0.0f;                           // log (max / min), cached for PMap::Exp

    bool isDiscrete() const noexcept    { return type != PType::Float; }
    bool isModulatable() const noexcept { return (flags & (kModVoice | kModGlobal)) != 0; }
    int  numSteps() const noexcept      { return isDiscrete() ? (int) std::lround (max - min) : 0; }

    float toValue (float norm) const noexcept;      // 0..1 -> real value
    float toNorm (float value) const noexcept;      // real value -> 0..1
    float defNorm() const noexcept { return toNorm (def); }

    std::string format (float value) const;         // "1.20 kHz", "-6.0 dB", "Ping Pong" ...
    bool parse (const std::string& text, float& valueOut) const;
};

// --------------------------------------------------------------------------------------------
// Per-module parameter offsets
namespace OscP { enum : int {
    On, Type, Level, Pan, Octave, Semi, Fine, Coarse, Pos, WarpMode, Warp, XmodMode, XmodSrc, Xmod,
    UniVoices, UniDetune, UniBlend, UniWidth, Phase, PhaseRand, FilterBal, KeyTrack,
    SmpLoop, SmpLoopStart, SmpLoopEnd, SmpXfade, SmpReverse, SmpRoot,
    GrnSize, GrnDensity, GrnSpray, GrnPitchRand, GrnSpeed, GrnShape, GrnWidth, GrnReverse,
    Count }; }

namespace FltP { enum : int { On, Type, Cutoff, Res, Drive, Morph, KeyTrack, Mix, Level, Pan, Count }; }
namespace EnvP { enum : int { Delay, Attack, Hold, Decay, Sustain, Release, AtkCurve, DecCurve, RelCurve, Count }; }
namespace LfoP { enum : int { Type, Sync, Rate, Div, Mode, Phase, Delay, Fade, Smooth, Count }; }

// Global parameter ids. Module blocks follow at the *Base ids.
namespace pid { enum : int {
    MasterVolume, MasterTune, Transpose, PolyVoices, VoiceMode, GlideTime, GlideLegato, BendUp, BendDown,
    VelSens, AmpLevel, VoicePan, LimiterOn, Oversample, MpeOn, MpeBend, FilterRouting,
    Macro1, Macro2, Macro3, Macro4,
    SubOn, SubShape, SubOctave, SubLevel, SubPan, SubFilterBal, SubDirect,
    NoiseOn, NoiseType, NoiseLevel, NoisePan, NoiseColor, NoiseWidth, NoiseFilterBal, NoiseDirect,
    ArpOn, ArpMode, ArpOctaves, ArpRate, ArpGate, ArpSwing, ArpHold,
    DistOn, DistType, DistDrive, DistTone, DistMix, DistLevel,
    CompOn, CompThresh, CompRatio, CompAttack, CompRelease, CompMakeup, CompMix,
    MbOn, MbDepth, MbTime, MbUp, MbDown, MbLow, MbMid, MbHigh, MbOut,
    ChorusOn, ChorusRate, ChorusDepth, ChorusDelay, ChorusFb, ChorusMix,
    FlangerOn, FlangerRate, FlangerDepth, FlangerFb, FlangerStereo, FlangerMix,
    PhaserOn, PhaserRate, PhaserDepth, PhaserFreq, PhaserFb, PhaserStereo, PhaserMix,
    DelayOn, DelaySync, DelayTime, DelayDiv, DelayFb, DelayMode, DelayLowCut, DelayHighCut, DelayMix,
    ReverbOn, ReverbSize, ReverbDecay, ReverbPredelay, ReverbDamp, ReverbLowCut, ReverbHighCut, ReverbMod, ReverbMix,
    EqOn, EqLowFreq, EqLowGain, EqMidFreq, EqMidGain, EqMidQ, EqHighFreq, EqHighGain,
    FxfOn, FxfType, FxfCutoff, FxfRes, FxfDrive, FxfMorph, FxfMix,
    HyperOn, HyperRate, HyperDetune, HyperVoices, HyperDimension, HyperMix,

    OscBase,
    FilterBase = OscBase + kNumOscs * OscP::Count,
    EnvBase    = FilterBase + kNumFilters * FltP::Count,
    LfoBase    = EnvBase + kNumEnvs * EnvP::Count,
    Count      = LfoBase + kNumLfos * LfoP::Count
}; }

constexpr int kNumParams = pid::Count;

constexpr int oscParam (int osc, int p) noexcept    { return pid::OscBase + osc * OscP::Count + p; }
constexpr int filterParam (int f, int p) noexcept   { return pid::FilterBase + f * FltP::Count + p; }
constexpr int envParam (int e, int p) noexcept      { return pid::EnvBase + e * EnvP::Count + p; }
constexpr int lfoParam (int l, int p) noexcept      { return pid::LfoBase + l * LfoP::Count + p; }

// Choice lists that the engine switches on
namespace OscType   { enum : int { Wavetable, Sample, Granular, Count }; }
namespace WarpMode  { enum : int { None, Sync, SyncSmooth, BendPlus, BendMinus, BendBoth, Pwm, Asym, Mirror, Flip, Quantize, Count }; }
namespace XmodMode  { enum : int { Off, FM, AM, RM, Count }; }
namespace XmodSrc   { enum : int { OscA, OscB, OscC, Sub, Noise, Count }; }
namespace VoiceMode { enum : int { Poly, Mono, Legato, Count }; }
namespace SubShape  { enum : int { Sine, Triangle, Saw, Square, Pulse, Count }; }
namespace NoiseType { enum : int { White, Pink, Brown, Blue, Crackle, Digital, Count }; }
namespace LoopMode  { enum : int { OneShot, Forward, PingPong, Count }; }
namespace LfoType   { enum : int { Shape, SampleHold, SmoothRandom, Count }; }
namespace LfoMode   { enum : int { Free, Trigger, OneShot, Count }; }
namespace ArpMode   { enum : int { Up, Down, UpDown, DownUp, Random, Played, Chord, Count }; }
namespace DelayMode { enum : int { Stereo, PingPong, Wide, Count }; }
namespace DistType  { enum : int { SoftClip, HardClip, Tube, Tape, Fold, SineFold, Rectify, Bitcrush, Downsample, Count }; }
namespace FilterType { enum : int {
    LP12, LP24, HP12, HP24, BP12, BP24, Notch, Peak, Morph12, Morph24,
    LadderLP12, LadderLP24, LadderBP12, LadderHP24,
    CombPlus, CombMinus, Formant, Phaser, Count }; }

// --------------------------------------------------------------------------------------------
const std::vector<ParamInfo>& paramTable();                   // size == kNumParams
inline const ParamInfo& paramInfo (int id)                    { return paramTable()[(size_t) id]; }
int findParam (const std::string& stringId);                  // -1 if unknown

// A full set of real-valued parameter settings.
struct ParamValues
{
    float v[kNumParams];
    ParamValues();                                            // defaults
    float  operator[] (int id) const noexcept { return v[id]; }
    float& operator[] (int id) noexcept       { return v[id]; }
};

} // namespace sol
