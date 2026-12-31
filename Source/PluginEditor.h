#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class CenturyKnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CenturyKnobLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;
};

class ADIDTubeAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit ADIDTubeAudioProcessorEditor (ADIDTubeAudioProcessor&);
    ~ADIDTubeAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    static constexpr int kBaseW = 1120;
    static constexpr int kBaseH = 610;

private:
    void timerCallback() override;
    void updateScale (int percent);
    void updateButtonStates();
    void buildNoiseTexture();
    void drawFaceplate (juce::Graphics&);
    void drawTopBar (juce::Graphics&);
    void drawBottomBar (juce::Graphics&);
    void drawKnobScale (juce::Graphics&, juce::Rectangle<float> area, const juce::String& label,
                        const juce::StringArray& marks, bool isLarge, bool showUnitMs = false);
    void drawVUMeter (juce::Graphics&, juce::Rectangle<float> frame);
    void drawModeToggle (juce::Graphics&, juce::Rectangle<float> slotArea);
    void drawScrew (juce::Graphics&, float cx, float cy, float r);
    void drawLed (juce::Graphics&, float cx, float cy, float r, juce::Colour base, float brightness);
    void drawInfoOverlay (juce::Graphics&);
    void savePresetToFile();

    ADIDTubeAudioProcessor& processor;
    CenturyKnobLookAndFeel knobLAF;

    juce::Image logoImage;
    juce::Image grainImage;

    // Contenido escalable (diseñado en kBaseW x kBaseH)
    juce::Component contentRoot;

    // Perillas principales
    juce::Slider driveKnob, compKnob, attackKnob, releaseKnob, outputKnob, mixKnob;

    // Botones de ratio (4, 8, 12, 20)
    juce::TextButton ratioBtns[4];

    // Área clicable para palanca ACORD / VOZ / INST
    juce::Rectangle<float> modeHitArea;

    // Barra superior
    juce::ComboBox scaleBox;

    // Barra inferior
    juce::TextButton bypassBtn;
    juce::TextButton prevPresetBtn, nextPresetBtn;
    juce::ComboBox presetBox;
    juce::TextButton saveBtn, infoBtn;
    bool showInfo = false;

    // Adjuntos APVTS
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> driveAtt, compAtt, attackAtt, releaseAtt, outputAtt, mixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;

    // Estado animado para el vúmetro y las luces dinámicas
    float displayGrDb  = 0.0f;
    float displayOl    = 0.0f;
    float displayGlow  = 0.0f;
    float pulsePhase   = 0.0f;

    juce::Point<int> resizeDragStart;
    int dragStartW = kBaseW;
    bool inInternalScaleUpdate = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ADIDTubeAudioProcessorEditor)
};
