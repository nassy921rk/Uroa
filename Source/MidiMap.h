// MIDI LEARN の割り当て表(CC とノート → つまみ・スイッチ・プリセット送り)
//   ・キーボードやフットスイッチ側の設定なので、曲ごとではなくパソコンに1つ保存します。
//     Windows の保存先: %APPDATA%\BedroomLab\Uroa\midi-map.xml
//   ・同じ DAW で複数の UROA を開いた場合も、この表を共有します。
#pragma once
#include <array>
#include <atomic>
#include <juce_events/juce_events.h>
#include "Params.h"

namespace uro
{

// 割り当て先の番号: 0〜kNumParams-1 はつまみ・スイッチ。その下はプリセット送り
inline constexpr int kTargetPrev = kNumParams;
inline constexpr int kTargetNext = kNumParams + 1;
inline constexpr int kNumTargets = kNumParams + 2;

// ノート(押すだけの信号)を割り当てられるのは、スイッチとプリセット送りだけ
inline bool acceptsNote (int target)
{
    return target >= kNumParams || (target >= 0 && kParams[target].kind != Kind::knob);
}

inline const char* targetId (int target)
{
    if (target == kTargetPrev) return "presetPrev";
    if (target == kTargetNext) return "presetNext";
    return kParams[target].id;
}

class MidiMap final : private juce::AsyncUpdater
{
public:
    MidiMap() { reset(); load(); }
    ~MidiMap() override { cancelPendingUpdate(); saveIfChanged(); }

    // サステインペダル(64)と、全消音などの特別な番号(120以上)は割り当てない
    static bool canAssignCc (int cc) { return cc >= 0 && cc < 120 && cc != 64; }

    int targetForCc (int cc) const    { return cc >= 0 && cc < 128 ? ccMap[static_cast<size_t> (cc)].load() : -1; }
    int targetForNote (int n) const   { return n >= 0 && n < 128 ? noteMap[static_cast<size_t> (n)].load() : -1; }
    int ccFor (int target) const      { return find (ccMap, target); }
    int noteFor (int target) const    { return find (noteMap, target); }

    // 1つの割り当て先には、CC かノートのどちらか1つだけ(音の処理中にも呼ばれる)
    void assignCc (int cc, int target)
    {
        if (! canAssignCc (cc) || target < 0 || target >= kNumTargets) return;
        erase (target);
        ccMap[static_cast<size_t> (cc)] = target;
        markChanged();
    }
    void assignNote (int note, int target)
    {
        if (note < 0 || note >= 128 || target < 0 || target >= kNumTargets || ! acceptsNote (target)) return;
        erase (target);
        noteMap[static_cast<size_t> (note)] = target;
        markChanged();
    }
    void remove (int target) { erase (target); markChanged(); }
    void clear()             { reset(); markChanged(); }

    void flush() { handleUpdateNowIfNeeded(); }   // 保存を今すぐ行う

    static juce::File getFile()
    {
        auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        folder = folder.getChildFile ("Application Support");
       #endif
        return folder.getChildFile ("BedroomLab").getChildFile ("Uroa").getChildFile ("midi-map.xml");
    }

private:
    using Table = std::array<std::atomic<int>, 128>;

    static int find (const Table& table, int target)
    {
        for (int i = 0; i < 128; ++i)
            if (table[static_cast<size_t> (i)].load() == target) return i;
        return -1;
    }
    void erase (int target)
    {
        for (auto* table : { &ccMap, &noteMap })
            for (auto& slot : *table)
            {
                int expected = target;
                slot.compare_exchange_strong (expected, -1);
            }
    }
    void reset()
    {
        for (auto& s : ccMap) s = -1;
        for (auto& s : noteMap) s = -1;
    }
    void markChanged()
    {
        unsaved = true;
        triggerAsyncUpdate(); // ファイルへの保存は、音の処理の外で行う
    }
    void handleAsyncUpdate() override { saveIfChanged(); }

    void saveIfChanged()
    {
        if (! unsaved.exchange (false)) return;
        juce::XmlElement xml ("UROA_MIDI_MAP");
        for (int i = 0; i < 128; ++i)
        {
            if (const int t = targetForCc (i); t >= 0)
            {
                auto* e = xml.createNewChildElement ("CC");
                e->setAttribute ("number", i);
                e->setAttribute ("target", targetId (t));
            }
            if (const int t = targetForNote (i); t >= 0)
            {
                auto* e = xml.createNewChildElement ("NOTE");
                e->setAttribute ("number", i);
                e->setAttribute ("target", targetId (t));
            }
        }
        const auto file = getFile();
        if (file.getParentDirectory().createDirectory().wasOk()) xml.writeTo (file);
    }

    void load()
    {
        const auto xml = juce::parseXML (getFile());
        if (xml == nullptr || ! xml->hasTagName ("UROA_MIDI_MAP")) return;
        for (auto* e : xml->getChildIterator())
        {
            const int number = e->getIntAttribute ("number", -1);
            const auto id = e->getStringAttribute ("target");
            for (int t = 0; t < kNumTargets; ++t)
            {
                if (id != targetId (t) || number < 0 || number >= 128) continue;
                if (e->hasTagName ("CC") && canAssignCc (number)) ccMap[static_cast<size_t> (number)] = t;
                if (e->hasTagName ("NOTE") && acceptsNote (t))    noteMap[static_cast<size_t> (number)] = t;
            }
        }
    }

    Table ccMap, noteMap;
    std::atomic<bool> unsaved { false };
};

} // namespace uro
