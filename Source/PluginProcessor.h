#pragma once

#include <JuceHeader.h>
#include <atomic>

class ADIDTubeAudioProcessor : public juce::AudioProcessor
{
public:
    ADIDTubeAudioProcessor();
    ~ADIDTubeAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void applyPreset (int presetIndex);
    int getActivePresetIndex() const noexcept { return currentPresetIndex; }

    juce::AudioProcessorValueTreeState apvts;

    // Medidores thread-safe para la interfaz
    std::atomic<float> gainReductionDb { 0.0f };  // 0.0 a 20.0 dB positivos
    std::atomic<float> overloadLevel   { 0.0f };  // 0.0 a 1.0 para el LED OL
    std::atomic<float> vuGlowLevel     { 0.0f };  // 0.0 a 1.0 para las luces dinámicas del vúmetro
    std::atomic<float> inputPeakDb     { -60.0f };

    // Escala UI persistente (75, 100, 125, 150, 175, 200)
    int savedScalePercent = 100;

private:
    void updateSidechainFilter (int modeIndex);
    static inline float triodeSaturate (float x, float driveAmt) noexcept;
    static inline float softLimitSample (float x) noexcept;

    double currentSampleRate = 44100.0;
    int currentPresetIndex = 0;

    // Sobremuestreo 4x para evitar aliasing en saturación de tubo
    juce::dsp::Oversampling<float> oversampling { 2, 2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };

    // Filtros sidechain HPF (ajustados según ACORD / VOZ / INST)
    juce::dsp::IIR::Filter<float> scFilterL, scFilterR;
    int lastMode = -1;

    // Bloqueador DC (HPF 18 Hz tras la saturación asimétrica de triodo)
    juce::dsp::IIR::Filter<float> dcBlockL, dcBlockR;

    // Calidez sutil de transformador de salida + EQ tonal por modo (ACORD / VOZ / INST)
    juce::dsp::IIR::Filter<float> airShelfL, airShelfR;
    juce::dsp::IIR::Filter<float> modeLowL,  modeLowR;
    juce::dsp::IIR::Filter<float> modeMidL,  modeMidR;
    juce::dsp::IIR::Filter<float> modeSubL,  modeSubR;

    // Envolvente híbrida estéreo enlazada (óptica / Vari-Mu)
    float fastEnvDb  = 0.0f;
    float slowEnvDb  = 0.0f;
    float rmsState   = 0.0f;
    float limEnv     = 1.0f;
    float olSmooth   = 0.0f;
    float grSmooth   = 0.0f;

    // Suavizado de parámetros (cero clics ni zipper noise)
    juce::SmoothedValue<float> driveSmoothed;
    juce::SmoothedValue<float> compSmoothed;
    juce::SmoothedValue<float> outputGainSmoothed;
    juce::SmoothedValue<float> mixSmoothed;
    juce::SmoothedValue<float> activeMixSmoothed; // 1 = activo, 0 = bypass

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ADIDTubeAudioProcessor)
};
