#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class CenturyKnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CenturyKnobLookAndFeel();
    void setKnobSprite (const juce::Image& sprite) { knobSprite = sprite; }
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

private:
    juce::Image knobSprite;
};

class ADIDTubeAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit ADIDTubeAudioProcessorEditor (ADIDTubeAudioProcessor&);
    ~ADIDTubeAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    // Resolución nativa exacta del panel fotorrealista aprobado (16:9)
    static constexpr int kBaseW = 1344;
    static constexpr int kBaseH = 756;

private:
    void timerCallback() override;
    void updateScale (int percent);
    void drawDynamicVU (juce::Graphics&);
    void drawDynamicRatioButtons (juce::Graphics&);
    void drawDynamicModeToggle (juce::Graphics&);
    void drawDynamicTopBar (juce::Graphics&);
    void drawDynamicBottomBar (juce::Graphics&);
    void drawLed (juce::Graphics&, float cx, float cy, float r, juce::Colour base, float brightness);
    void drawTubeIcon (juce::Graphics&, float cx, float cy, float height, float driveGlow);
    void drawSoundwaveIcon (juce::Graphics&, float cx, float cy, float width, float activity);
    void drawCompressionScope (juce::Graphics&, juce::Rectangle<float> frame);
    void drawInfoOverlay (juce::Graphics&);
    void savePresetToFile();

    ADIDTubeAudioProcessor& audioProcessor;
    CenturyKnobLookAndFeel knobLAF;

    juce::Image baseplateImage;
    juce::Image knobImage;
    juce::Image logoImage;

    // Contenedor lógico 1344x756 escalado dinámicamente
    juce::Component contentRoot;

    // 6 perillas fotorrealistas
    juce::Slider driveKnob, compKnob, attackKnob, releaseKnob, outputKnob, mixKnob;

    // 4 botones invisibles sobre los botones físicos RATIO
    juce::TextButton ratioBtns[4];

    // 3 botones directos clicables para ACORD / VOZ / INST (dentro de contentRoot)
    juce::TextButton modeBtns[3];
    juce::Rectangle<float> modeHitArea;

    // Barra superior / inferior
    juce::ComboBox scaleBox;
    juce::TextButton bypassBtn;
    juce::TextButton prevPresetBtn, nextPresetBtn;
    juce::ComboBox presetBox;
    juce::TextButton saveBtn, infoBtn;
    bool showInfo = false;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> driveAtt, compAtt, attackAtt, releaseAtt, outputAtt, mixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;

    // Estado animado para aguja VU y luces dinámicas
    float displayGrDb = 0.0f;
    float displayOl   = 0.0f;
    float displayGlow = 0.0f;
    float pulsePhase  = 0.0f;
    bool inInternalScaleUpdate = false;

    // Historial para el visor de compresión en vivo (128 muestras visuales)
    static constexpr int kScopePoints = 128;
    float grHistory[kScopePoints]  = {};
    float envHistory[kScopePoints] = {};
    int scopeWriteIdx = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ADIDTubeAudioProcessorEditor)
};
