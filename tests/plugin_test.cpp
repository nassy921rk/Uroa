// プラグイン本体を直接動かすテスト(開発用)。引数のフォルダーに画面の画像を書き出します
#include <cstdio>
#include "../Source/PluginEditor.h"

using namespace uro;
static int failures = 0;
static void check (bool ok, const char* what) { if (! ok) { ++failures; std::printf ("FAIL: %s\n", what); } }


int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    UroaProcessor p;
    auto& map = p.getMidiMap();
    map.clear();
    p.prepareToPlay (48000.0, 512);

    juce::AudioBuffer<float> buffer (2, 512);
    auto block = [&] (const juce::MidiMessage* m)
    {
        for (int i = 0; i < 512; ++i) { buffer.setSample (0, i, 0.2f * std::sin (i * 0.03f)); buffer.setSample (1, i, 0.0f); }
        juce::MidiBuffer midi;
        if (m != nullptr) midi.addEvent (*m, 100);
        p.processBlock (buffer, midi);
    };
    auto send = [&] (juce::MidiMessage m) { block (&m); };

    for (int i = 0; i < 8; ++i) block (nullptr);
    check (buffer.getMagnitude (1, 0, 512) > 0.01f, "voice on input 1 comes out of both sides");

    // CC → つまみ
    p.setLearnTarget (p_snap);
    send (juce::MidiMessage::controllerEvent (1, 20, 127));
    check (map.ccFor (p_snap) == 20 && p.value (p_snap) > 0.99f, "CC learn for a knob");
    send (juce::MidiMessage::controllerEvent (1, 20, 0));
    check (p.value (p_snap) < 0.01f, "CC moves the learned knob");

    // ノートはつまみには割り当てない
    p.setLearnTarget (p_fade);
    send (juce::MidiMessage::noteOn (1, 60, 0.8f));
    check (map.noteFor (p_fade) < 0 && p.getLearnTarget() == p_fade, "note is ignored while learning a knob");
    p.setLearnTarget (-1);

    // ノート → スイッチ
    p.setLearnTarget (p_keroOn);
    send (juce::MidiMessage::noteOn (1, 60, 0.8f));
    check (p.value (p_keroOn) < 0.5f, "learning a switch does not toggle it");
    send (juce::MidiMessage::noteOn (1, 60, 0.8f));
    check (p.value (p_keroOn) > 0.5f, "note toggles on");
    send (juce::MidiMessage::noteOn (1, 60, 0.8f));
    check (p.value (p_keroOn) < 0.5f, "note toggles off");

    // ノート・CC → プリセット送り
    p.setLearnTarget (kTargetNext);
    send (juce::MidiMessage::noteOn (1, 62, 0.8f));
    send (juce::MidiMessage::noteOn (1, 62, 0.8f));
    p.flushPending();
    check (p.getCurrentProgram() == 1, "note steps to next preset");
    p.setLearnTarget (kTargetPrev);
    send (juce::MidiMessage::controllerEvent (1, 80, 127));
    p.flushPending();
    check (p.getCurrentProgram() == 1, "learning preset switch does not step");
    send (juce::MidiMessage::controllerEvent (1, 80, 0));
    send (juce::MidiMessage::controllerEvent (1, 80, 127));
    p.flushPending();
    check (p.getCurrentProgram() == 0, "CC steps to previous preset");

    // 割り当ての保存と読み直し
    p.flushPending();
    {
        MidiMap again;
        check (again.ccFor (p_snap) == 20 && again.noteFor (p_keroOn) == 60, "MIDI map is saved and reloaded");
    }
    check (MidiMap::getFile().getFullPathName().contains ("Uroa"), "MIDI map has its own folder");

    // 状態の保存
    p.loadPreset (17);
    p.param (p_snap).setValueNotifyingHost (0.77f);
    p.param (p_inSource).setValueNotifyingHost (1.0f);
    juce::MemoryBlock saved;
    p.getStateInformation (saved);
    p.flushPending();
    {
        UroaProcessor q;
        q.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
        q.setCurrentProgram (17);
        check (q.getCurrentProgram() == 17 && std::abs (q.value (p_snap) - 0.77f) < 0.01f && q.value (p_inSource) > 1.5f,
               "state is restored (and not overwritten by the program number)");
    }

    // モノラル入力 → ステレオ出力 / モノラル出力
    for (int outs : { 2, 1 })
    {
        UroaProcessor q;
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::mono());
        layout.outputBuses.add (outs == 2 ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::mono());
        check (q.setBusesLayout (layout), "mono input layout");
        q.prepareToPlay (44100.0, 256);
        juce::AudioBuffer<float> b (outs, 256);
        juce::MidiBuffer midi;
        for (int i = 0; i < 256; ++i) b.setSample (0, i, 0.3f);
        for (int k = 0; k < 16; ++k)
        {
            for (int i = 0; i < 256; ++i) b.setSample (0, i, 0.3f * std::sin ((k * 256 + i) * 0.03f));
            q.processBlock (b, midi);
        }
        check (b.getMagnitude (outs - 1, 0, 256) > 0.01f && b.getMagnitude (0, 0, 256) < 1.0f, "mono input produces sound");
    }

    // 遅れの申告と、LIVE / MIX の切り替え、KEY の保存
    {
        UroaProcessor q;
        q.prepareToPlay (48000.0, 512);
        check (q.getLatencySamples() == 864, "LIVE latency is reported");
        q.param (p_mode).setValueNotifyingHost (1.0f);
        juce::AudioBuffer<float> b (2, 512); b.clear();
        juce::MidiBuffer midi;
        q.processBlock (b, midi);
        q.flushPending();
        check (q.getLatencySamples() == 1584, "MIX latency is reported");
        q.param (p_key).setValueNotifyingHost (10.0f / 24.0f);
        q.loadPreset (5);
        check (juce::roundToInt (q.value (p_key)) == 10 && q.value (p_mode) > 0.5f, "presets keep KEY and MODE");
        juce::MemoryBlock data; q.getStateInformation (data);
        UroaProcessor other; other.setStateInformation (data.getData(), static_cast<int> (data.getSize()));
        check (juce::roundToInt (other.value (p_key)) == 10 && other.getCurrentProgram() == 5, "KEY and preset are restored");
    }

    // 画面の画像
    if (argc > 1)
    {
        p.loadPreset (0);
        p.param (p_inSource).setValueNotifyingHost (0.0f);
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        const auto shot = editor->createComponentSnapshot (editor->getLocalBounds());
        juce::File file = juce::File (argv[1]).getChildFile ("editor.png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        check (juce::PNGImageFormat().writeImageToStream (shot, out), "screen image written");
    }

    map.clear();
    p.flushPending();
    std::printf (failures == 0 ? "ALL PLUGIN TESTS PASSED\n" : "%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
