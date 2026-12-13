// つまみ・スイッチの一覧。音の部分・画面・保存・MIDI LEARN のすべてがここを参照します。
#pragma once

namespace uro
{

enum class Kind { knob, toggle, choice };

// X(変数名, 名前, 種類, 最小, 最大, 初期値, 単位)
//   上の kNumPresetParams 個は「音色」(プリセットで入れ替わる)。残りは曲や接続の設定。
#define URO_PARAMS(X) \
    X(keroOn,   "KERO ON",   toggle,  0.0f,  1.0f,  0.0f,  "")    \
    X(snap,     "SNAP",      knob,    0.0f,  1.0f,  0.9f,  "")    \
    X(amount,   "AMOUNT",    knob,    0.0f,  1.0f,  1.0f,  "")    \
    X(shapeOn,  "SHAPE ON",  toggle,  0.0f,  1.0f,  1.0f,  "")    \
    X(pitch,    "PITCH",     knob,  -12.0f, 12.0f,  0.0f,  "st")  \
    X(formant,  "FORMANT",   knob,   -1.0f,  1.0f,  0.0f,  "+-")  \
    X(air,      "AIR",       knob,    0.0f,  1.0f,  0.3f,  "")    \
    X(shapeMix, "SHAPE MIX", knob,    0.0f,  1.0f,  1.0f,  "")    \
    X(stackOn,  "STACK ON",  toggle,  0.0f,  1.0f,  1.0f,  "")    \
    X(doubled,  "DOUBLE",    knob,    0.0f,  1.0f,  0.5f,  "")    \
    X(wide,     "WIDE",      knob,    0.0f,  1.0f,  0.6f,  "")    \
    X(low,      "LOW",       knob,    0.0f,  1.0f,  0.0f,  "")    \
    X(high,     "HIGH",      knob,    0.0f,  1.0f,  0.0f,  "")    \
    X(wornOn,   "WORN ON",   toggle,  0.0f,  1.0f,  1.0f,  "")    \
    X(wornMode, "WORN TYPE", choice,  0.0f,  1.0f,  0.0f,  "")    \
    X(wobble,   "WOBBLE",    knob,    0.0f,  1.0f,  0.25f, "")    \
    X(rot,      "ROT",       knob,    0.0f,  1.0f,  0.2f,  "")    \
    X(muffle,   "MUFFLE",    knob,    0.0f,  1.0f,  0.25f, "")    \
    X(hiss,     "HISS",      knob,    0.0f,  1.0f,  0.06f, "")    \
    X(hazeOn,   "HAZE ON",   toggle,  0.0f,  1.0f,  1.0f,  "")    \
    X(time,     "TIME",      knob,   40.0f, 1000.0f, 420.0f, "ms") \
    X(repeat,   "REPEAT",    knob,    0.0f,  0.9f,  0.35f, "")    \
    X(space,    "SPACE",     knob,    0.0f,  1.0f,  0.7f,  "")    \
    X(hazeMix,  "HAZE MIX",  knob,    0.0f,  1.0f,  0.35f, "")    \
    X(fade,     "FADE",      knob,    0.0f,  1.0f,  0.15f, "")    \
    /* ここから下はプリセットを切り替えても変わりません */ \
    X(key,      "KEY",       choice,  0.0f, 24.0f,  0.0f,  "")    \
    X(input,    "INPUT",     knob,  -18.0f, 18.0f,  0.0f,  "dB")  \
    X(output,   "OUTPUT",    knob,  -18.0f, 18.0f,  0.0f,  "dB")  \
    X(inSource, "INPUT CH",  choice,  0.0f,  2.0f,  0.0f,  "")    \
    X(mode,     "MODE",      choice,  0.0f,  1.0f,  0.0f,  "")

struct Params
{
#define URO_FIELD(id, label, kind, lo, hi, def, unit) float id = def;
    URO_PARAMS (URO_FIELD)
#undef URO_FIELD
};

struct ParamInfo
{
    const char* id;
    const char* label;
    Kind kind;
    float min, max, def;
    const char* unit;
    float Params::* field;
};

inline constexpr ParamInfo kParams[] =
{
#define URO_INFO(id, label, kind, lo, hi, def, unit) { #id, label, Kind::kind, lo, hi, def, unit, &Params::id },
    URO_PARAMS (URO_INFO)
#undef URO_INFO
};

enum ParamIndex
{
#define URO_ENUM(id, label, kind, lo, hi, def, unit) p_##id,
    URO_PARAMS (URO_ENUM)
#undef URO_ENUM
    kNumParams
};

inline constexpr int kNumPresetParams = p_key;   // 先頭からここまでがプリセット

inline constexpr const char* kWornModeNames[] = { "TAPE", "RADIO" };
inline constexpr const char* kInSourceNames[] = { "MONO 1", "MONO 2", "L+R" };
inline constexpr const char* kModeNames[] = { "LIVE", "MIX" };
inline constexpr const char* kKeyNames[] = {
    "CHROMA",
    "C MAJ", "C# MAJ", "D MAJ", "D# MAJ", "E MAJ", "F MAJ", "F# MAJ", "G MAJ", "G# MAJ", "A MAJ", "A# MAJ", "B MAJ",
    "C MIN", "C# MIN", "D MIN", "D# MIN", "E MIN", "F MIN", "F# MIN", "G MIN", "G# MIN", "A MIN", "A# MIN", "B MIN" };

} // namespace uro
