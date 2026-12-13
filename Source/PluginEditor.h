// プラグインの画面(564×380 のドット絵を拡大して表示します)
#pragma once
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Raster.h"
#include "Scene.h"

class UroaEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int kCanvasW = 564, kCanvasH = 380;

    explicit UroaEditor (UroaProcessor&);
    ~UroaEditor() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    enum class Type { knob, footswitch, choice, presetPrev, presetName, presetNext, learn };
    struct Control { Type type; int target; juce::Rectangle<int> area; int radius; const char* label; };

    void timerCallback() override;
    void render();
    void drawKnob (const Control&);
    void drawLearnMarks();
    int controlAt (juce::Point<float> screen) const;
    void setParam (int index, float normalised);   // 1回分の操作として DAW に伝える
    void showPresetMenu();
    void showKeyMenu();
    void showLearnMenu (int target);
    juce::String describe (int target) const;

    UroaProcessor& processor;
    uro::Raster raster { kCanvasW, kCanvasH };
    uro::Raster sceneRaster { uro::Scene::kWidth, uro::Scene::kHeight };
    uro::Scene scene;
    juce::Image image { juce::Image::RGB, kCanvasW, kCanvasH, true };
    juce::LookAndFeel_V4 look;
    std::vector<Control> controls;

    int hovered = -1, dragged = -1;
    float dragValue = 0.0f;
    int lastDragY = 0;
    bool learnMode = false;
    int waiting = -1, assigned = -1, assignedTicks = 0;
    float time = 0.0f, inMeter = 0.0f, outMeter = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UroaEditor)
};
