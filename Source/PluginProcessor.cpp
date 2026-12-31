#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    constexpr const char* kPresets[] = {
        "Acordeon Calido",
        "Acordeon Brillante",
        "Voz Principal",
        "Voz Intima",
        "Bajo / Cuerpo",
        "Bus / Pegamento",
        "Inicial (Neutro)"
    };
    constexpr int kNumPresets = 7;

    constexpr float kRatios[] = { 4.0f, 8.0f, 12.0f, 20.0f };
    constexpr float kModeScFreq[] = { 130.0f, 85.0f, 45.0f }; // ACORD, VOZ, INST

    // Mapea perilla OUTPUT (0..1) a ganancia en dB: 0.5 => 0 dB, 1.0 => +12 dB, 0.0 => -60 dB (∞)
    inline float outputNormToDb (float norm) noexcept
    {
        if (norm <= 0.002f) return -80.0f;
        if (norm <= 0.5f)
        {
            const float t = norm / 0.5f;
            return -60.0f * (1.0f - std::pow (t, 0.42f));
        }
        return (norm - 0.5f) * 24.0f; // +12 dB máx en 1.0
    }
}

ADIDTubeAudioProcessor::ADIDTubeAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
#else
    :
#endif
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    applyPreset (0); // Inicia en "Acordeon Calido"
}

ADIDTubeAudioProcessor::~ADIDTubeAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout ADIDTubeAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // DRIVE (0..10): Saturación de tubo Clase A + empujón hacia el compresor
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "drive", 1 }, "Drive",
        juce::NormalisableRange<float> (0.0f, 10.0f, 0.05f), 4.2f));

    // COMP (0..10): Cantidad de compresión óptica / Vari-Mu
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "comp", 1 }, "Comp",
        juce::NormalisableRange<float> (0.0f, 10.0f, 0.05f), 4.0f));

    // ATTACK (1..100 ms)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "attack", 1 }, "Attack (ms)",
        juce::NormalisableRange<float> (1.0f, 100.0f, 0.1f, 0.55f), 14.0f));

    // RELEASE (10..500 ms)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "release", 1 }, "Release (ms)",
        juce::NormalisableRange<float> (10.0f, 500.0f, 0.5f, 0.55f), 180.0f));

    // OUTPUT (0..1 normalizado; 0.5 = 0 dB, 1.0 = +12 dB, 0.0 = ∞)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "output", 1 }, "Output",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.002f), 0.52f));

    // MIX (0..100% paralelo)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 }, "Mix (%)",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 100.0f));

    // RATIO (4:1, 8:1, 12:1, 20:1)
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "ratio", 1 }, "Ratio",
        juce::StringArray { "4:1", "8:1", "12:1", "20:1" }, 0));

    // MODO (ACORD / VOZ / INST)
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 }, "Mode",
        juce::StringArray { "ACORD", "VOZ", "INST" }, 0));

    // BYPASS (true = en bypass, false = activo)
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 }, "Bypass", false));

    return { params.begin(), params.end() };
}

void ADIDTubeAudioProcessor::applyPreset (int presetIndex)
{
    currentPresetIndex = juce::jlimit (0, kNumPresets - 1, presetIndex);

    auto setParam = [this] (const char* id, float val)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (val));
    };

    switch (currentPresetIndex)
    {
        case 0: // Acordeon Calido
            setParam ("drive", 4.2f); setParam ("comp", 4.0f);
            setParam ("attack", 14.0f); setParam ("release", 180.0f);
            setParam ("output", 0.54f); setParam ("mix", 92.0f);
            setParam ("ratio", 0); setParam ("mode", 0);
            break;
        case 1: // Acordeon Brillante
            setParam ("drive", 5.5f); setParam ("comp", 4.8f);
            setParam ("attack", 24.0f); setParam ("release", 140.0f);
            setParam ("output", 0.56f); setParam ("mix", 85.0f);
            setParam ("ratio", 1); setParam ("mode", 0);
            break;
        case 2: // Voz Principal
            setParam ("drive", 4.6f); setParam ("comp", 5.2f);
            setParam ("attack", 12.0f); setParam ("release", 210.0f);
            setParam ("output", 0.56f); setParam ("mix", 100.0f);
            setParam ("ratio", 0); setParam ("mode", 1);
            break;
        case 3: // Voz Intima
            setParam ("drive", 3.4f); setParam ("comp", 3.8f);
            setParam ("attack", 18.0f); setParam ("release", 260.0f);
            setParam ("output", 0.53f); setParam ("mix", 88.0f);
            setParam ("ratio", 0); setParam ("mode", 1);
            break;
        case 4: // Bajo / Cuerpo
            setParam ("drive", 5.0f); setParam ("comp", 5.6f);
            setParam ("attack", 28.0f); setParam ("release", 220.0f);
            setParam ("output", 0.55f); setParam ("mix", 90.0f);
            setParam ("ratio", 1); setParam ("mode", 2);
            break;
        case 5: // Bus / Pegamento
            setParam ("drive", 2.8f); setParam ("comp", 3.0f);
            setParam ("attack", 32.0f); setParam ("release", 190.0f);
            setParam ("output", 0.52f); setParam ("mix", 65.0f);
            setParam ("ratio", 0); setParam ("mode", 2);
            break;
        default: // Inicial (Neutro)
            setParam ("drive", 1.5f); setParam ("comp", 0.0f);
            setParam ("attack", 15.0f); setParam ("release", 180.0f);
            setParam ("output", 0.50f); setParam ("mix", 100.0f);
            setParam ("ratio", 0); setParam ("mode", 2);
            break;
    }
}

const juce::String ADIDTubeAudioProcessor::getName() const { return JucePlugin_Name; }
bool ADIDTubeAudioProcessor::acceptsMidi() const { return false; }
bool ADIDTubeAudioProcessor::producesMidi() const { return false; }
bool ADIDTubeAudioProcessor::isMidiEffect() const { return false; }
double ADIDTubeAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int ADIDTubeAudioProcessor::getNumPrograms() { return kNumPresets; }
int ADIDTubeAudioProcessor::getCurrentProgram() { return currentPresetIndex; }
void ADIDTubeAudioProcessor::setCurrentProgram (int index) { applyPreset (index); }
const juce::String ADIDTubeAudioProcessor::getProgramName (int index)
{
    if (index >= 0 && index < kNumPresets) return kPresets[index];
    return {};
}
void ADIDTubeAudioProcessor::changeProgramName (int, const juce::String&) {}

void ADIDTubeAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    oversampling.initProcessing (static_cast<size_t> (juce::jmax (1, samplesPerBlock)));
    setLatencySamples (static_cast<int> (std::lround (oversampling.getLatencyInSamples())));

    scFilterL.reset(); scFilterR.reset();
    dcBlockL.reset();  dcBlockR.reset();
    airShelfL.reset(); airShelfR.reset();
    modeLowL.reset();  modeLowR.reset();
    modeMidL.reset();  modeMidR.reset();
    modeSubL.reset();  modeSubR.reset();
    lastMode = -1;

    // Bloqueador DC en 18 Hz
    auto dcCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass (currentSampleRate, 18.0f, 0.707f);
    dcBlockL.coefficients = dcCoeffs;
    dcBlockR.coefficients = dcCoeffs;

    auto subCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass (currentSampleRate, 55.0f, 0.707f);
    modeSubL.coefficients = subCoeffs;
    modeSubR.coefficients = subCoeffs;

    fastEnvDb = 0.0f;
    slowEnvDb = 0.0f;
    rmsState  = 0.0f;
    limEnv    = 1.0f;
    olSmooth  = 0.0f;
    grSmooth  = 0.0f;

    driveSmoothed.reset (currentSampleRate, 0.02);
    compSmoothed.reset (currentSampleRate, 0.02);
    outputGainSmoothed.reset (currentSampleRate, 0.02);
    mixSmoothed.reset (currentSampleRate, 0.02);
    activeMixSmoothed.reset (currentSampleRate, 0.015);

    const bool isBypassed = apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    activeMixSmoothed.setCurrentAndTargetValue (isBypassed ? 0.0f : 1.0f);

    updateSidechainFilter (static_cast<int> (apvts.getRawParameterValue ("mode")->load()));
}

void ADIDTubeAudioProcessor::releaseResources()
{
    oversampling.reset();
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool ADIDTubeAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto outSet = layouts.getMainOutputChannelSet();
    if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
        return false;
    return outSet == layouts.getMainInputChannelSet();
}
#endif

void ADIDTubeAudioProcessor::updateSidechainFilter (int modeIndex)
{
    const int m = juce::jlimit (0, 2, modeIndex);
    if (m == lastMode) return;
    lastMode = m;

    auto scCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass (
        currentSampleRate, kModeScFreq[m], 0.707f);
    scFilterL.coefficients = scCoeffs;
    scFilterR.coefficients = scCoeffs;

    // Curvas de ecualización tímbrica claramente diferenciadas por modo
    if (m == 0) // ACORD: cuerpo del fuelle + corte de lengüeta + aire sedoso
    {
        auto lowC = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            currentSampleRate, 360.0f, 0.90f, juce::Decibels::decibelsToGain (2.2f));
        auto midC = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            currentSampleRate, 2800.0f, 1.10f, juce::Decibels::decibelsToGain (2.8f));
        auto airC = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            currentSampleRate, 9500.0f, 0.707f, juce::Decibels::decibelsToGain (1.6f));
        modeLowL.coefficients = lowC; modeLowR.coefficients = lowC;
        modeMidL.coefficients = midC; modeMidR.coefficients = midC;
        airShelfL.coefficients = airC; airShelfR.coefficients = airC;
    }
    else if (m == 1) // VOZ: limpia el cajón (-2.5 dB @ 280 Hz) + presencia al frente + aire valvular
    {
        auto lowC = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            currentSampleRate, 280.0f, 1.20f, juce::Decibels::decibelsToGain (-2.5f));
        auto midC = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            currentSampleRate, 3800.0f, 1.00f, juce::Decibels::decibelsToGain (3.4f));
        auto airC = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            currentSampleRate, 11000.0f, 0.707f, juce::Decibels::decibelsToGain (2.4f));
        modeLowL.coefficients = lowC; modeLowR.coefficients = lowC;
        modeMidL.coefficients = midC; modeMidR.coefficients = midC;
        airShelfL.coefficients = airC; airShelfR.coefficients = airC;
    }
    else // INST: respuesta abierta, balanceada y brillante
    {
        auto lowC = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            currentSampleRate, 180.0f, 0.80f, juce::Decibels::decibelsToGain (0.8f));
        auto midC = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            currentSampleRate, 3200.0f, 1.00f, juce::Decibels::decibelsToGain (0.0f));
        auto airC = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            currentSampleRate, 10500.0f, 0.707f, juce::Decibels::decibelsToGain (1.2f));
        modeLowL.coefficients = lowC; modeLowR.coefficients = lowC;
        modeMidL.coefficients = midC; modeMidR.coefficients = midC;
        airShelfL.coefficients = airC; airShelfR.coefficients = airC;
    }
}

// Transferencia de doble etapa de tubo Clase A (armónicos pares cálidos + saturación real audible)
inline float ADIDTubeAudioProcessor::triodeSaturate (float x, float driveAmt) noexcept
{
    if (driveAmt <= 0.005f) return x;

    // Empuje exponencial real (0 dB hasta +32 dB en DRIVE=10) para que pistas de -18 dBFS saturen de verdad
    const float driveDb = driveAmt * driveAmt * 18.0f + driveAmt * 14.0f;
    const float gain    = juce::Decibels::decibelsToGain (driveDb);
    const float u       = x * gain;

    // Etapa 1: Triodo asimétrico (2.º armónico cálido que engorda acordeón y voz)
    const float bias    = 0.28f * driveAmt;
    const float s1in    = u + bias;
    const float s1      = (s1in >= 0.0f)
        ? std::tanh (s1in * 1.05f)
        : (std::tanh (s1in * 1.48f) * 0.88f);
    const float s1c     = s1 - std::tanh (bias * 1.05f);

    // Etapa 2: Calor de transformador / pentodo (color y mordida musical al pasar de DRIVE 5)
    const float stage2Drive = 1.0f + driveAmt * 2.2f;
    const float s2 = (2.0f / juce::MathConstants<float>::pi) * std::atan (s1c * stage2Drive);

    // Compensación calibrada: conserva cuerpo real y un sutil empuje analógico (+0 a +2.5 dB)
    const float wet = s2 * (0.42f + 0.16f * driveAmt);

    // Mezcla suave en valores bajos, 100% carácter de tubo desde DRIVE 4+
    const float blend = juce::jlimit (0.0f, 1.0f, driveAmt * 1.85f);
    return x * (1.0f - blend) + wet * blend;
}

inline float ADIDTubeAudioProcessor::softLimitSample (float x) noexcept
{
    const float ax = std::abs (x);
    if (ax <= 0.92f) return x;
    const float sign = x >= 0.0f ? 1.0f : -1.0f;
    const float over = ax - 0.92f;
    return sign * (0.92f + 0.075f * std::tanh (over / 0.075f));
}

void ADIDTubeAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0) return;

    // Lectura de parámetros
    const float driveParam   = apvts.getRawParameterValue ("drive")->load();     // 0..10
    const float compParam    = apvts.getRawParameterValue ("comp")->load();      // 0..10
    const float attackMs     = apvts.getRawParameterValue ("attack")->load();    // 1..100
    const float releaseMs    = apvts.getRawParameterValue ("release")->load();   // 10..500
    const float outputNorm   = apvts.getRawParameterValue ("output")->load();    // 0..1
    const float mixParam     = apvts.getRawParameterValue ("mix")->load() * 0.01f;
    const int ratioIdx       = juce::jlimit (0, 3, static_cast<int> (apvts.getRawParameterValue ("ratio")->load()));
    const int modeIdx        = juce::jlimit (0, 2, static_cast<int> (apvts.getRawParameterValue ("mode")->load()));
    const bool isBypassed    = apvts.getRawParameterValue ("bypass")->load() > 0.5f;

    updateSidechainFilter (modeIdx);

    driveSmoothed.setTargetValue (driveParam / 10.0f);
    compSmoothed.setTargetValue (compParam / 10.0f);
    outputGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (outputNormToDb (outputNorm)));
    mixSmoothed.setTargetValue (mixParam);
    activeMixSmoothed.setTargetValue (isBypassed ? 0.0f : 1.0f);

    // Guarda copia seca para mezcla paralela y bypass sin clics
    juce::AudioBuffer<float> dryBuffer (numChannels, numSamples);
    for (int ch = 0; ch < numChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    const float ratio = kRatios[ratioIdx];
    const float slope = 1.0f - (1.0f / ratio);

    // Ajuste fino del carácter según modo (ACORD / VOZ / INST)
    const float kneeWidthDb = (modeIdx == 1) ? 10.0f : (modeIdx == 0 ? 8.0f : 6.0f);
    const float modeRelMult = (modeIdx == 1) ? 1.18f : (modeIdx == 0 ? 0.95f : 1.0f);
    const float modeDriveTrim = (modeIdx == 0) ? 1.08f : 1.0f;

    // Coeficientes de envolvente (híbrido rápido + cola óptica lenta)
    const float atkCoeff = std::exp (-1.0f / static_cast<float> (currentSampleRate * juce::jmax (0.001f, attackMs * 0.001f)));
    const float relCoeff = std::exp (-1.0f / static_cast<float> (currentSampleRate * juce::jmax (0.010f, releaseMs * modeRelMult * 0.001f)));
    const float slowRelCoeff = std::exp (-1.0f / static_cast<float> (currentSampleRate * 0.65f));
    const float rmsCoeff = std::exp (-1.0f / static_cast<float> (currentSampleRate * 0.012f));

    // Prepara bloque de control por muestra
    juce::HeapBlock<float> drivePerSample (static_cast<size_t> (numSamples));
    float maxGrDbBlock = 0.0f;
    float maxOlBlock   = 0.0f;
    float maxInPeak    = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float d = driveSmoothed.getNextValue() * modeDriveTrim;
        drivePerSample[i] = d;

        float l = buffer.getSample (0, i);
        float r = (numChannels > 1) ? buffer.getSample (1, i) : l;
        maxInPeak = juce::jmax (maxInPeak, juce::jmax (std::abs (l), std::abs (r)));

        // DRIVE empuja la señal antes del detector (comportamiento real de compresor de tubo)
        const float preDriveGain = juce::Decibels::decibelsToGain (d * 14.0f);
        const float dl = l * preDriveGain;
        const float dr = r * preDriveGain;

        // Sidechain HPF (evita que los graves bombeen el acordeón o la voz)
        const float scL = scFilterL.processSample (dl);
        const float scR = (numChannels > 1) ? scFilterR.processSample (dr) : scL;

        // Detector híbrido RMS + Pico estéreo enlazado (sensible y musical en niveles reales de mezcla)
        const float monoPeak = juce::jmax (std::abs (scL), std::abs (scR));
        rmsState = rmsCoeff * rmsState + (1.0f - rmsCoeff) * (0.5f * (scL * scL + scR * scR));
        const float rmsAmp = std::sqrt (rmsState + 1e-12f);
        const float detAmp = 0.65f * monoPeak + 0.35f * rmsAmp * 1.414f;
        const float detDb  = juce::Decibels::gainToDecibels (detAmp + 1e-7f);

        // Perilla COMP baja el umbral de 0 dB hasta -48 dB (agarra fuerte en pistas reales de acordeón/voz)
        const float cNorm = compSmoothed.getNextValue();
        const float threshDb = -0.5f - cNorm * 47.5f;
        const float overDb = detDb - threshDb;

        // Soft knee progresivo estilo óptico / Vari-Mu
        float targetGrDb = 0.0f;
        if (overDb > -kneeWidthDb * 0.5f)
        {
            if (overDb < kneeWidthDb * 0.5f)
            {
                const float x = overDb + kneeWidthDb * 0.5f;
                targetGrDb = slope * (x * x) / (2.0f * kneeWidthDb);
            }
            else
            {
                targetGrDb = slope * overDb;
            }
        }
        // Si COMP está casi en cero, evita compresión no deseada
        targetGrDb *= juce::jlimit (0.0f, 1.0f, cNorm * 8.0f);

        // Envolvente rápida + memoria óptica suave (program-dependent)
        if (targetGrDb > fastEnvDb)
            fastEnvDb = atkCoeff * fastEnvDb + (1.0f - atkCoeff) * targetGrDb;
        else
            fastEnvDb = relCoeff * fastEnvDb + (1.0f - relCoeff) * targetGrDb;

        if (targetGrDb > slowEnvDb)
            slowEnvDb = atkCoeff * slowEnvDb + (1.0f - atkCoeff) * targetGrDb;
        else
            slowEnvDb = slowRelCoeff * slowEnvDb + (1.0f - slowRelCoeff) * targetGrDb;

        const float totalGrDb = juce::jlimit (0.0f, 24.0f, 0.78f * fastEnvDb + 0.22f * slowEnvDb);
        const float compGain  = juce::Decibels::decibelsToGain (-totalGrDb);

        // Makeup interno suave para que al comprimir no se hunda el volumen
        const float autoMakeup = juce::Decibels::decibelsToGain (totalGrDb * 0.35f);
        l = l * compGain * autoMakeup;
        r = r * compGain * autoMakeup;

        buffer.setSample (0, i, l);
        if (numChannels > 1) buffer.setSample (1, i, r);

        // Métricas para VU y bombillo ámbar OL (reactivo en niveles reales de estudio -24 a 0 dBFS)
        maxGrDbBlock = juce::jmax (maxGrDbBlock, totalGrDb);
        const float preDb = juce::Decibels::gainToDecibels (monoPeak + 1e-6f);
        const float olFromSignal = juce::jlimit (0.0f, 1.0f, (preDb + 26.0f) / 20.0f);
        const float olFromGr     = juce::jlimit (0.0f, 1.0f, totalGrDb / 8.0f);
        const float olCandidate  = juce::jmax (olFromSignal * (0.45f + d * 0.85f), olFromGr);
        maxOlBlock = juce::jmax (maxOlBlock, juce::jlimit (0.0f, 1.0f, olCandidate));
    }

    // Etapa de saturación de tubo con sobremuestreo 4x (cero aliasing)
    juce::dsp::AudioBlock<float> baseBlock (buffer);
    auto osBlock = oversampling.processSamplesUp (baseBlock);
    const size_t osSamples = osBlock.getNumSamples();
    const int osFactor = static_cast<int> (oversampling.getOversamplingFactor());

    for (size_t ch = 0; ch < osBlock.getNumChannels(); ++ch)
    {
        float* data = osBlock.getChannelPointer (ch);
        for (size_t s = 0; s < osSamples; ++s)
        {
            const int srcIdx = juce::jmin (numSamples - 1, static_cast<int> (s) / osFactor);
            data[s] = triodeSaturate (data[s], drivePerSample[srcIdx]);
        }
    }
    oversampling.processSamplesDown (baseBlock);

    // Bloqueador DC, aire de transformador, Output, Mix paralelo, Bypass y limitador suave
    for (int i = 0; i < numSamples; ++i)
    {
        const float outGain   = outputGainSmoothed.getNextValue();
        const float mix       = mixSmoothed.getNextValue();
        const float activeMix = activeMixSmoothed.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float wet = buffer.getSample (ch, i);
            wet = (ch == 0) ? dcBlockL.processSample (wet) : dcBlockR.processSample (wet);
            if (modeIdx == 0)
                wet = (ch == 0) ? modeSubL.processSample (wet) : modeSubR.processSample (wet);
            wet = (ch == 0) ? modeLowL.processSample (wet)  : modeLowR.processSample (wet);
            wet = (ch == 0) ? modeMidL.processSample (wet)  : modeMidR.processSample (wet);
            wet = (ch == 0) ? airShelfL.processSample (wet) : airShelfR.processSample (wet);
            wet = softLimitSample (wet * outGain);

            const float dry = dryBuffer.getSample (ch, i);
            const float blended = dry * (1.0f - mix) + wet * mix;
            const float outSample = dry * (1.0f - activeMix) + blended * activeMix;
            buffer.setSample (ch, i, outSample);
        }
    }

    // Suavizado balístico para el vúmetro VU y el LED OL
    grSmooth = (maxGrDbBlock > grSmooth) ? (0.45f * grSmooth + 0.55f * maxGrDbBlock)
                                         : (0.86f * grSmooth + 0.14f * maxGrDbBlock);
    olSmooth = (maxOlBlock > olSmooth)   ? (0.35f * olSmooth + 0.65f * maxOlBlock)
                                         : (0.85f * olSmooth + 0.15f * maxOlBlock);

    gainReductionDb.store (isBypassed ? 0.0f : juce::jlimit (0.0f, 20.0f, grSmooth));
    overloadLevel.store (isBypassed ? 0.0f : olSmooth);
    vuGlowLevel.store (isBypassed ? 0.0f : juce::jlimit (0.0f, 1.0f, grSmooth / 14.0f));
    inputPeakDb.store (juce::Decibels::gainToDecibels (maxInPeak + 1e-6f));
}

bool ADIDTubeAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor* ADIDTubeAudioProcessor::createEditor() { return new ADIDTubeAudioProcessorEditor (*this); }

void ADIDTubeAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetIndex", currentPresetIndex, nullptr);
    state.setProperty ("scalePercent", savedScalePercent, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ADIDTubeAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            currentPresetIndex = static_cast<int> (vt.getProperty ("presetIndex", 0));
            savedScalePercent  = static_cast<int> (vt.getProperty ("scalePercent", 100));
            apvts.replaceState (vt);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ADIDTubeAudioProcessor();
}
