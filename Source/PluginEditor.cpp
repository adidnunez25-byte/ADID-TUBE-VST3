#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    const juce::Colour kGreenLed { 0xff4ade7b };
    const juce::Colour kAmberLed { 0xffff8a2b };
    const juce::Colour kRedArc   { 0xffd94628 };
    const juce::Colour kOffWhite { 0xffeae8de };
    const juce::Colour kBarDark  { 0xff1e1f20 };

    constexpr int kScaleOptions[] = { 75, 100, 125, 150, 175, 200 };
    constexpr const char* kRatioLabels[] = { "4", "8", "12", "20" };

    // Coordenadas medidas directamente sobre Resources/faceplate-base.jpg (1344x756)
    const juce::Rectangle<float> kVuDialRect  { 1051.0f, 179.0f, 239.0f, 129.0f };
    const juce::Rectangle<float> kVuBezelRect { 1022.0f, 146.0f, 291.0f, 263.0f };
    const juce::Point<float>     kOlLedCenter {  254.0f, 276.0f };
    const juce::Rectangle<float> kModeArea    { 1055.0f, 558.0f, 224.0f,  66.0f };
}

CenturyKnobLookAndFeel::CenturyKnobLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff232527));
    setColour (juce::ComboBox::textColourId, kOffWhite);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a3d40));
    setColour (juce::ComboBox::arrowColourId, kOffWhite.withAlpha (0.85f));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1d1e1f));
    setColour (juce::PopupMenu::textColourId, kOffWhite);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2b5738));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}

void CenturyKnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                               float sliderPos, float startAngle, float endAngle, juce::Slider&)
{
    const float cx = (float) x + (float) width * 0.5f;
    const float cy = (float) y + (float) height * 0.5f;
    const float d  = juce::jmin ((float) width, (float) height) * 0.99f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    if (knobSprite.isValid())
    {
        const float srcW = (float) knobSprite.getWidth();
        const float srcH = (float) knobSprite.getHeight();
        const auto xf = juce::AffineTransform::translation (-srcW * 0.5f, -srcH * 0.5f)
                            .scaled (d / srcW, d / srcH)
                            .rotated (angle)
                            .translated (cx, cy);
        // Opacidad 100% limpia y sin círculos de sombra detrás de las estrías
        g.setColour (juce::Colours::white);
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageTransformed (knobSprite, xf, false);
    }
    else
    {
        const float r = d * 0.5f;
        g.setColour (juce::Colour (0xff1d1e20));
        g.fillEllipse (cx - r, cy - r, d, d);
    }
}

ADIDTubeAudioProcessorEditor::ADIDTubeAudioProcessorEditor (ADIDTubeAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    baseplateImage = juce::ImageCache::getFromMemory (BinaryData::faceplatebase_jpg,
                                                      BinaryData::faceplatebase_jpgSize);
    knobImage      = juce::ImageCache::getFromMemory (BinaryData::knobcentury_png,
                                                      BinaryData::knobcentury_pngSize);
    logoImage      = juce::ImageCache::getFromMemory (BinaryData::adidlogodark_png,
                                                      BinaryData::adidlogodark_pngSize);

    knobLAF.setKnobSprite (knobImage);
    setLookAndFeel (&knobLAF);

    addAndMakeVisible (contentRoot);

    auto setupKnob = [this] (juce::Slider& s, double dblClickVal)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        // Rango exacto coincidente con los anillos del faceplate aprobado
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                               juce::MathConstants<float>::pi * 2.75f, true);
        s.setDoubleClickReturnValue (true, dblClickVal);
        s.setLookAndFeel (&knobLAF);
        contentRoot.addAndMakeVisible (s);
    };

    setupKnob (driveKnob,   4.2);
    setupKnob (compKnob,    4.0);
    setupKnob (attackKnob,  14.0);
    setupKnob (releaseKnob, 180.0);
    setupKnob (outputKnob,  0.50);
    setupKnob (mixKnob,     100.0);

    for (int i = 0; i < 4; ++i)
    {
        ratioBtns[i].setButtonText (kRatioLabels[i]);
        ratioBtns[i].setAlpha (0.0f);
        ratioBtns[i].onClick = [this, i]
        {
            if (auto* param = audioProcessor.apvts.getParameter ("ratio"))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            repaint();
        };
        contentRoot.addAndMakeVisible (ratioBtns[i]);
    }

    // 3 botones clicables directos para ACORD / VOZ / INST (encima de contentRoot para recibir clics)
    static constexpr const char* kModeNames[3] = { "ACORD", "VOZ", "INST" };
    for (int i = 0; i < 3; ++i)
    {
        modeBtns[i].setButtonText (kModeNames[i]);
        modeBtns[i].setAlpha (0.0f);
        modeBtns[i].setMouseCursor (juce::MouseCursor::PointingHandCursor);
        modeBtns[i].onClick = [this, i]
        {
            if (auto* param = audioProcessor.apvts.getParameter ("mode"))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            repaint();
        };
        contentRoot.addAndMakeVisible (modeBtns[i]);
    }

    modeHitArea = kModeArea;

    // Selector de escala en la barra superior: 75% .. 200%
    for (int pct : kScaleOptions)
        scaleBox.addItem (juce::String (pct) + "%", pct);
    scaleBox.setSelectedId (audioProcessor.savedScalePercent, juce::dontSendNotification);
    scaleBox.setLookAndFeel (&knobLAF);
    scaleBox.onChange = [this]
    {
        if (! inInternalScaleUpdate)
            updateScale (scaleBox.getSelectedId());
    };
    addAndMakeVisible (scaleBox);

    // Bypass (barra inferior izquierda)
    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setAlpha (0.0f);
    bypassBtn.onClick = [this] { repaint(); };
    addAndMakeVisible (bypassBtn);

    // Presets (barra inferior centro)
    for (int i = 0; i < audioProcessor.getNumPrograms(); ++i)
        presetBox.addItem (audioProcessor.getProgramName (i), i + 1);
    presetBox.setSelectedId (audioProcessor.getActivePresetIndex() + 1, juce::dontSendNotification);
    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setLookAndFeel (&knobLAF);
    presetBox.onChange = [this]
    {
        audioProcessor.applyPreset (presetBox.getSelectedId() - 1);
        repaint();
    };
    addAndMakeVisible (presetBox);

    prevPresetBtn.setAlpha (0.0f);
    prevPresetBtn.onClick = [this]
    {
        int next = audioProcessor.getActivePresetIndex() - 1;
        if (next < 0) next = audioProcessor.getNumPrograms() - 1;
        presetBox.setSelectedId (next + 1, juce::sendNotificationSync);
    };
    addAndMakeVisible (prevPresetBtn);

    nextPresetBtn.setAlpha (0.0f);
    nextPresetBtn.onClick = [this]
    {
        int next = (audioProcessor.getActivePresetIndex() + 1) % audioProcessor.getNumPrograms();
        presetBox.setSelectedId (next + 1, juce::sendNotificationSync);
    };
    addAndMakeVisible (nextPresetBtn);

    saveBtn.setAlpha (0.0f);
    saveBtn.onClick = [this] { savePresetToFile(); };
    addAndMakeVisible (saveBtn);

    infoBtn.setAlpha (0.0f);
    infoBtn.onClick = [this] { showInfo = ! showInfo; repaint(); };
    addAndMakeVisible (infoBtn);

    // Adjuntos APVTS
    driveAtt   = std::make_unique<SliderAttachment> (audioProcessor.apvts, "drive",   driveKnob);
    compAtt    = std::make_unique<SliderAttachment> (audioProcessor.apvts, "comp",    compKnob);
    attackAtt  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "attack",  attackKnob);
    releaseAtt = std::make_unique<SliderAttachment> (audioProcessor.apvts, "release", releaseKnob);
    outputAtt  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "output",  outputKnob);
    mixAtt     = std::make_unique<SliderAttachment> (audioProcessor.apvts, "mix",     mixKnob);
    bypassAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "bypass", bypassBtn);

    // Redimensionado libre con el mouse manteniendo proporción 16:9
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / (double) kBaseH);
    setResizeLimits (static_cast<int> (kBaseW * 0.65), static_cast<int> (kBaseH * 0.65),
                     static_cast<int> (kBaseW * 2.00), static_cast<int> (kBaseH * 2.00));

    updateScale (audioProcessor.savedScalePercent);
    startTimerHz (40);
}

ADIDTubeAudioProcessorEditor::~ADIDTubeAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
    driveKnob.setLookAndFeel (nullptr);
    compKnob.setLookAndFeel (nullptr);
    attackKnob.setLookAndFeel (nullptr);
    releaseKnob.setLookAndFeel (nullptr);
    outputKnob.setLookAndFeel (nullptr);
    mixKnob.setLookAndFeel (nullptr);
    scaleBox.setLookAndFeel (nullptr);
    presetBox.setLookAndFeel (nullptr);
}

void ADIDTubeAudioProcessorEditor::updateScale (int percent)
{
    int clamped = 100;
    for (int opt : kScaleOptions)
        if (opt == percent) clamped = opt;

    audioProcessor.savedScalePercent = clamped;
    const float f = (float) clamped / 100.0f;
    // Arranca a 1120x630 para que 100% quepa cómodo en pantallas laptop/1080p
    const int baseDisplayW = 1120;
    const int baseDisplayH = 630;
    setSize (static_cast<int> (std::lround (baseDisplayW * f)),
             static_cast<int> (std::lround (baseDisplayH * f)));
}

void ADIDTubeAudioProcessorEditor::timerCallback()
{
    const float targetGr   = audioProcessor.gainReductionDb.load();
    const float targetOl   = audioProcessor.overloadLevel.load();
    const float targetGlow = audioProcessor.vuGlowLevel.load();

    displayGrDb += (targetGr - displayGrDb) * 0.30f;
    displayOl   += (targetOl - displayOl) * 0.35f;
    displayGlow += (targetGlow - displayGlow) * 0.30f;

    // Actualiza historial del visor de compresión en vivo
    const float inDbNow = audioProcessor.inputPeakDb.load();
    const float envNorm = juce::jlimit (0.0f, 1.0f, (inDbNow + 54.0f) / 54.0f);
    grHistory[scopeWriteIdx]  = displayGrDb;
    envHistory[scopeWriteIdx] = envNorm;
    scopeWriteIdx = (scopeWriteIdx + 1) % kScopePoints;

    pulsePhase += 0.24f;
    if (pulsePhase > juce::MathConstants<float>::twoPi)
        pulsePhase -= juce::MathConstants<float>::twoPi;

    repaint();
}

void ADIDTubeAudioProcessorEditor::savePresetToFile()
{
    auto fileChooser = std::make_shared<juce::FileChooser> (
        "Guardar preset ADID TUBE",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
        "*.xml");

    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, fileChooser] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        if (file == juce::File{}) return;
        if (! file.hasFileExtension ("xml")) file = file.withFileExtension ("xml");
        auto state = audioProcessor.apvts.copyState();
        if (auto xml = state.createXml())
            xml->writeTo (file);
    });
}

void ADIDTubeAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) kBaseW;

    contentRoot.setBounds (0, 0, kBaseW, kBaseH);
    contentRoot.setTransform (juce::AffineTransform::scale (scale));

    // Ubicación sub-píxel EXACTA sobre los anillos de faceplate-base.jpg (1344x756)
    driveKnob.setBounds   ( 65, 283, 190, 190);
    compKnob.setBounds    (339, 284, 190, 190);

    attackKnob.setBounds  (607, 184, 130, 130);
    releaseKnob.setBounds (606, 430, 130, 130);

    outputKnob.setBounds  (818, 184, 130, 130);
    mixKnob.setBounds     (818, 430, 130, 130);

    // 4 botones RATIO (4 | 8 | 12 | 20) alineados sobre el banco físico
    const int rx = 1048, ry = 474, rw = 58, rh = 42, rgap = 4;
    for (int i = 0; i < 4; ++i)
        ratioBtns[i].setBounds (rx + i * (rw + rgap), ry, rw, rh);

    // 3 botones directos clicables: ACORD (izq), VOZ (centro/arriba), INST (der)
    modeBtns[0].setBounds (1055, 570, 76, 54); // ACORD
    modeBtns[1].setBounds (1131, 550, 72, 74); // VOZ
    modeBtns[2].setBounds (1203, 570, 76, 54); // INST

    // Controles nativos sobre barras superior e inferior
    scaleBox.setBounds (juce::roundToInt (1076 * scale), juce::roundToInt (15 * scale),
                        juce::roundToInt (108 * scale),  juce::roundToInt (32 * scale));

    bypassBtn.setBounds     (juce::roundToInt (14 * scale),   juce::roundToInt (694 * scale),
                             juce::roundToInt (150 * scale),  juce::roundToInt (54 * scale));
    prevPresetBtn.setBounds (juce::roundToInt (476 * scale),  juce::roundToInt (700 * scale),
                             juce::roundToInt (42 * scale),   juce::roundToInt (42 * scale));
    presetBox.setBounds     (juce::roundToInt (520 * scale),  juce::roundToInt (700 * scale),
                             juce::roundToInt (304 * scale),  juce::roundToInt (42 * scale));
    nextPresetBtn.setBounds (juce::roundToInt (826 * scale),  juce::roundToInt (700 * scale),
                             juce::roundToInt (42 * scale),   juce::roundToInt (42 * scale));
    saveBtn.setBounds       (juce::roundToInt (1232 * scale), juce::roundToInt (700 * scale),
                             juce::roundToInt (44 * scale),   juce::roundToInt (42 * scale));
    infoBtn.setBounds       (juce::roundToInt (1280 * scale), juce::roundToInt (700 * scale),
                             juce::roundToInt (44 * scale),   juce::roundToInt (42 * scale));

    const int pctNow = juce::roundToInt (((float) getWidth() / 1120.0f) * 100.0f);
    for (int opt : kScaleOptions)
    {
        if (std::abs (pctNow - opt) <= 3 && scaleBox.getSelectedId() != opt)
        {
            inInternalScaleUpdate = true;
            scaleBox.setSelectedId (opt, juce::dontSendNotification);
            inInternalScaleUpdate = false;
            audioProcessor.savedScalePercent = opt;
        }
    }
}

void ADIDTubeAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const float scale = (float) getWidth() / (float) kBaseW;
    const juce::Point<float> pt (e.position.x / scale, e.position.y / scale);

    if (showInfo)
    {
        showInfo = false;
        repaint();
        return;
    }

    if (modeHitArea.contains (pt))
    {
        if (auto* p = audioProcessor.apvts.getParameter ("mode"))
        {
            const int cur = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("mode")->load());
            p->setValueNotifyingHost (p->convertTo0to1 ((float) ((cur + 1) % 3)));
            repaint();
        }
    }
}

void ADIDTubeAudioProcessorEditor::drawLed (juce::Graphics& g, float cx, float cy, float r,
                                            juce::Colour base, float brightness)
{
    const float b = juce::jlimit (0.0f, 1.0f, brightness);
    if (b > 0.04f)
    {
        g.setColour (base.withAlpha (0.28f * b));
        g.fillEllipse (cx - r * 2.4f, cy - r * 2.4f, r * 4.8f, r * 4.8f);
        g.setColour (base.withAlpha (0.55f * b));
        g.fillEllipse (cx - r * 1.4f, cy - r * 1.4f, r * 2.8f, r * 2.8f);
    }

    g.setColour (juce::Colour (0xff1a1a18));
    g.fillEllipse (cx - r - 1.0f, cy - r - 1.0f, (r + 1.0f) * 2.0f, (r + 1.0f) * 2.0f);

    const auto lit = base.darker (0.70f * (1.0f - b)).brighter (0.45f * b);
    g.setColour (lit);
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);

    g.setColour (juce::Colours::white.withAlpha (0.22f + 0.50f * b));
    g.fillEllipse (cx - r * 0.42f, cy - r * 0.48f, r * 0.52f, r * 0.36f);
}

void ADIDTubeAudioProcessorEditor::drawTubeIcon (juce::Graphics& g, float cx, float cy, float height, float driveGlow)
{
    // Símbolo minimalista de válvula/tubo estilo WESTCOMP en el mismo carbón mate del logo ADID
    const juce::Colour ink { 0xff222220 };
    const float w = height * 0.42f;
    const float top = cy - height * 0.5f;
    const float bot = cy + height * 0.5f;
    const float bodyBot = bot - height * 0.16f;
    const float domeR = w * 0.5f;

    // Resplandor cálido muy sutil del filamento según DRIVE + señal
    const float glow = juce::jlimit (0.0f, 1.0f, driveGlow);
    if (glow > 0.05f)
    {
        g.setColour (kAmberLed.withAlpha (0.20f * glow));
        g.fillEllipse (cx - w * 0.46f, cy - height * 0.24f, w * 0.92f, height * 0.42f);
    }

    // Silueta del cristal del tubo
    juce::Path bulb;
    bulb.startNewSubPath (cx - domeR, bodyBot);
    bulb.lineTo (cx - domeR, top + domeR);
    bulb.addArc (cx - domeR, top, w, w, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false);
    bulb.lineTo (cx + domeR, bodyBot);
    bulb.closeSubPath();

    g.setColour (ink);
    g.strokePath (bulb, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Base del bulbo
    g.drawLine (cx - domeR - 1.5f, bodyBot, cx + domeR + 1.5f, bodyBot, 1.9f);

    // Estructura interna (placas, rejillas y micas)
    const float pTop = top + height * 0.24f;
    const float pBot = bodyBot - height * 0.10f;
    g.drawLine (cx - w * 0.30f, pTop, cx + w * 0.30f, pTop, 1.3f);
    g.drawLine (cx - w * 0.30f, pBot, cx + w * 0.30f, pBot, 1.3f);

    // Dos líneas verticales internas + línea punteada central (exacto al tubo de WESTCOMP)
    g.drawLine (cx - w * 0.16f, pTop + 2.0f, cx - w * 0.16f, pBot - 2.0f, 1.25f);
    g.drawLine (cx + w * 0.16f, pTop + 2.0f, cx + w * 0.16f, pBot - 2.0f, 1.25f);

    // Filamento central punteado (brilla suave en ámbar al subir DRIVE)
    g.setColour (glow > 0.08f ? kAmberLed.interpolatedWith (ink, 0.30f * (1.0f - glow)) : ink);
    for (float dy = pTop + 4.0f; dy < pBot - 3.0f; dy += 4.5f)
        g.drawLine (cx, dy, cx, juce::jmin (dy + 2.2f, pBot - 3.0f), 1.4f);

    // 5 pines metálicos inferiores
    g.setColour (ink);
    for (int i = -2; i <= 2; ++i)
    {
        const float px = cx + (float) i * (w * 0.16f);
        g.drawLine (px, bodyBot, px, bot, 1.4f);
    }
}

void ADIDTubeAudioProcessorEditor::drawSoundwaveIcon (juce::Graphics& g, float cx, float cy, float width, float activity)
{
    // Emblema minimalista de ondas sonoras en el mismo carbón mate del logo ADID
    const juce::Colour ink { 0xff222220 };
    const float act = juce::jlimit (0.0f, 1.0f, activity);
    const int numBars = 15;
    const float spacing = width / (float) (numBars - 1);
    const float startX = cx - width * 0.5f;

    // Forma base armónica simétrica (perfil elegante de onda de audio)
    static constexpr float kEnv[15] = {
        0.16f, 0.28f, 0.44f, 0.30f, 0.62f, 0.88f, 0.52f, 1.00f,
        0.52f, 0.88f, 0.62f, 0.30f, 0.44f, 0.28f, 0.16f
    };

    for (int i = 0; i < numBars; ++i)
    {
        const float waveMod = 1.0f + act * 0.24f * std::sin (pulsePhase * 2.8f + (float) i * 0.65f);
        const float barH = juce::jlimit (4.0f, 44.0f, 34.0f * kEnv[i] * waveMod);
        const float bx = startX + (float) i * spacing;
        g.setColour (i == 7 && act > 0.25f ? kGreenLed.interpolatedWith (ink, 0.55f) : ink);
        g.drawLine (bx, cy - barH * 0.5f, bx, cy + barH * 0.5f, 2.2f);
    }

    // Fina línea horizontal de referencia estilo osciloscopio vintage
    g.setColour (ink.withAlpha (0.35f));
    g.drawLine (cx - width * 0.58f, cy, cx + width * 0.58f, cy, 1.0f);
}

void ADIDTubeAudioProcessorEditor::drawCompressionScope (juce::Graphics& g, juce::Rectangle<float> frame)
{
    // Sombra suave y marco carbón mate haciendo juego exacto con el vúmetro VU
    g.setColour (juce::Colours::black.withAlpha (0.24f));
    g.fillRoundedRectangle (frame.translated (2.5f, 3.0f), 6.0f);

    juce::ColourGradient bezel (juce::Colour (0xff2b2d30), frame.getX(), frame.getY(),
                                juce::Colour (0xff161718), frame.getX(), frame.getBottom(), false);
    g.setGradientFill (bezel);
    g.fillRoundedRectangle (frame, 6.0f);
    g.setColour (juce::Colour (0xff3c3f42));
    g.drawRoundedRectangle (frame.reduced (0.5f), 6.0f, 1.0f);

    // Área interior oscura estilo osciloscopio vintage
    const auto screen = frame.reduced (6.0f, 6.0f);
    g.setColour (juce::Colour (0xff121413));
    g.fillRoundedRectangle (screen, 3.0f);

    // Cuadrícula sutil de referencia (0 dB, -6, -12, -18 dB)
    g.setColour (kOffWhite.withAlpha (0.10f));
    for (int row = 1; row <= 3; ++row)
    {
        const float gy = screen.getY() + screen.getHeight() * ((float) row / 4.0f);
        g.drawHorizontalLine (static_cast<int> (gy), screen.getX(), screen.getRight());
    }

    // Silueta de señal de entrada (crema translúcido al fondo)
    juce::Path envPath;
    juce::Path grLine;
    juce::Path grFill;

    const float dx = screen.getWidth() / (float) (kScopePoints - 1);
    envPath.startNewSubPath (screen.getX(), screen.getBottom());
    grFill.startNewSubPath (screen.getX(), screen.getY());

    for (int i = 0; i < kScopePoints; ++i)
    {
        const int idx = (scopeWriteIdx + i) % kScopePoints;
        const float px = screen.getX() + (float) i * dx;

        const float envY = screen.getBottom() - envHistory[idx] * screen.getHeight() * 0.90f;
        envPath.lineTo (px, envY);

        const float grNorm = juce::jlimit (0.0f, 1.0f, grHistory[idx] / 20.0f);
        const float grY = screen.getY() + grNorm * screen.getHeight() * 0.94f;
        if (i == 0) grLine.startNewSubPath (px, grY);
        else        grLine.lineTo (px, grY);
        grFill.lineTo (px, grY);
    }

    envPath.lineTo (screen.getRight(), screen.getBottom());
    envPath.closeSubPath();
    g.setColour (kOffWhite.withAlpha (0.13f));
    g.fillPath (envPath);

    grFill.lineTo (screen.getRight(), screen.getY());
    grFill.closeSubPath();

    const juce::Colour traceCol = (displayGrDb > 12.0f) ? kRedArc : (displayGrDb > 7.0f ? kAmberLed : kGreenLed);
    juce::ColourGradient fillGrad (traceCol.withAlpha (0.40f), screen.getCentreX(), screen.getY(),
                                   traceCol.withAlpha (0.05f), screen.getCentreX(), screen.getBottom(), false);
    g.setGradientFill (fillGrad);
    g.fillPath (grFill);

    g.setColour (traceCol);
    g.strokePath (grLine, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Etiqueta discreta
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.setColour (kOffWhite.withAlpha (0.52f));
    g.drawText ("GR LIVE", static_cast<int> (screen.getX() + 5), static_cast<int> (screen.getBottom() - 13), 58, 12,
                juce::Justification::left, false);
    g.setColour (traceCol.withAlpha (0.85f));
    g.drawText (juce::String (-displayGrDb, 1) + " dB", static_cast<int> (screen.getRight() - 56),
                static_cast<int> (screen.getBottom() - 13), 51, 12, juce::Justification::right, false);
}

void ADIDTubeAudioProcessorEditor::drawDynamicVU (juce::Graphics& g)
{
    const float glow = displayGlow;
    const float shimmer = 0.5f + 0.5f * std::sin (pulsePhase * 2.2f);
    const float dynamicGlow = juce::jlimit (0.0f, 1.0f, glow * (0.75f + 0.25f * shimmer));

    // Resplandor ámbar cálido dinámico dentro del cristal marfil al comprimir
    {
        juce::Graphics::ScopedSaveState clipState (g);
        g.reduceClipRegion (kVuDialRect.reduced (2.0f).toNearestInt());

        if (dynamicGlow > 0.03f)
        {
            juce::ColourGradient lamp (juce::Colour (0xffffbe5c).withAlpha (0.36f * dynamicGlow),
                                       kVuDialRect.getCentreX(), kVuDialRect.getY(),
                                       juce::Colour (0xffffd285).withAlpha (0.06f * dynamicGlow),
                                       kVuDialRect.getCentreX(), kVuDialRect.getBottom(), false);
            g.setGradientFill (lamp);
            g.fillRect (kVuDialRect);
        }

        // Aguja animada real recortada dentro del cristal (CERO desbordamiento)
        const float pivX = kVuDialRect.getCentreX();
        const float pivY = kVuDialRect.getBottom() + 48.0f;
        const float needleLen = kVuDialRect.getHeight() + 26.0f;
        const float a0   = -0.692f; // 0 dB exacto (primera línea medida sobre el dial)
        const float aMax =  0.696f; // -20 dB exacto (última línea del arco rojo)
        const float grNorm = juce::jlimit (0.0f, 1.0f, displayGrDb / 20.0f);
        const float nAngle = a0 + grNorm * (aMax - a0);

        const float nx = pivX + needleLen * std::sin (nAngle);
        const float ny = pivY - needleLen * std::cos (nAngle);

        g.setColour (juce::Colours::black.withAlpha (0.20f));
        g.drawLine (pivX + 2.0f, pivY + 2.0f, nx + 2.0f, ny + 2.0f, 2.4f);
        g.setColour (juce::Colour (0xff191917));
        g.drawLine (pivX, pivY, nx, ny, 2.0f);
    }

    // Tira sutil de 9 LEDs dinámicos parpadeantes sobre la franja negra inferior del bisel
    const int numLeds = 9;
    const float spacing = 18.0f;
    const float startX = kVuBezelRect.getCentreX() - (numLeds - 1) * 0.5f * spacing;
    const float ledY = 334.0f;
    for (int i = 0; i < numLeds; ++i)
    {
        const float thresh = (float) (i + 1) / (float) numLeds;
        const float grNorm = juce::jlimit (0.0f, 1.0f, displayGrDb / 16.0f);
        const float amt = juce::jlimit (0.0f, 1.0f, (grNorm - (thresh - 0.14f)) / 0.18f);
        const float pulse = amt * (0.76f + 0.24f * std::sin (pulsePhase * 2.6f + i * 0.45f));
        const juce::Colour c = (i < 5) ? kGreenLed : (i < 7 ? kAmberLed : kRedArc);
        drawLed (g, startX + i * spacing, ledY, 3.3f, c, pulse);
    }
}

void ADIDTubeAudioProcessorEditor::drawDynamicRatioButtons (juce::Graphics& g)
{
    const int activeRatio = juce::jlimit (0, 3, static_cast<int> (audioProcessor.apvts.getRawParameterValue ("ratio")->load()));
    const int rx = 1048, ry = 474, rw = 58, rh = 42, rgap = 4;

    for (int i = 0; i < 4; ++i)
    {
        const juce::Rectangle<float> br ((float) (rx + i * (rw + rgap)), (float) ry, (float) rw, (float) rh);
        const bool on = (i == activeRatio);

        // Cubre limpiamente el estado anterior impreso en la imagen base
        g.setColour (on ? juce::Colour (0xff1a2b20) : juce::Colour (0xff242628));
        g.fillRoundedRectangle (br.reduced (1.5f), 4.0f);

        g.setColour (on ? kGreenLed : juce::Colour (0xff3c3f42));
        g.drawRoundedRectangle (br.reduced (1.5f), 4.0f, on ? 2.0f : 1.0f);

        if (on)
        {
            g.setColour (kGreenLed.withAlpha (0.20f));
            g.drawRoundedRectangle (br, 5.0f, 3.0f);
        }

        g.setFont (juce::FontOptions (16.5f, juce::Font::bold));
        g.setColour (on ? kGreenLed : kOffWhite.withAlpha (0.85f));
        g.drawText (kRatioLabels[i], br.toNearestInt(), juce::Justification::centred, false);
    }
}

void ADIDTubeAudioProcessorEditor::drawDynamicModeToggle (juce::Graphics& g)
{
    const int modeIdx = juce::jlimit (0, 2, static_cast<int> (audioProcessor.apvts.getRawParameterValue ("mode")->load()));
    if (modeIdx != 0)
    {
        // Para VOZ y INST reposicionamos la palanca metálica fotorrealista limpiamente
        const float slotCx = 1167.0f;
        const float slotCy = 594.0f;
        const juce::Rectangle<float> slot (slotCx - 35.0f, slotCy - 12.0f, 70.0f, 24.0f);

        g.setColour (juce::Colour (0xff1b1c1e));
        g.fillRoundedRectangle (slot, 12.0f);
        g.setColour (juce::Colour (0xff484a4d));
        g.drawRoundedRectangle (slot, 12.0f, 1.2f);

        const float hx = (modeIdx == 1) ? slotCx : (slotCx + 18.0f);
        const float hy = slotCy;

        g.setColour (juce::Colours::black.withAlpha (0.40f));
        g.fillEllipse (hx - 10.0f, hy - 8.5f, 22.0f, 22.0f);
        juce::ColourGradient chrome (juce::Colour (0xfff6f6f4), hx - 7.0f, hy - 7.0f,
                                     juce::Colour (0xff56595e), hx + 8.0f, hy + 8.0f, false);
        g.setGradientFill (chrome);
        g.fillEllipse (hx - 10.5f, hy - 10.5f, 21.0f, 21.0f);
        g.setColour (juce::Colours::white.withAlpha (0.60f));
        g.fillEllipse (hx - 5.0f, hy - 6.0f, 7.0f, 4.5f);
    }

    // Punto LED verde sutil indicador del modo activo
    const float ledPts[3][2] = { { 1094.0f, 616.0f }, { 1167.0f, 558.0f }, { 1236.0f, 616.0f } };
    drawLed (g, ledPts[modeIdx][0], ledPts[modeIdx][1], 3.2f, kGreenLed, 1.0f);
}

void ADIDTubeAudioProcessorEditor::drawDynamicTopBar (juce::Graphics& g)
{
    // Cubre el texto estático "GR 0.0 dB" para dibujar lectura en vivo
    g.setColour (kBarDark);
    g.fillRect (1198, 12, 134, 40);

    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.setColour (kOffWhite.withAlpha (0.65f));
    g.drawText ("GR", 1196, 16, 40, 30, juce::Justification::right, false);

    g.setColour (displayGrDb > 0.2f ? kGreenLed : kOffWhite.withAlpha (0.88f));
    g.drawText (juce::String (displayGrDb, 1) + " dB", 1238, 16, 88, 30, juce::Justification::right, false);
}

void ADIDTubeAudioProcessorEditor::drawDynamicBottomBar (juce::Graphics& g)
{
    const bool isBypassed = audioProcessor.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    if (isBypassed)
    {
        // Cubre el botón verde para mostrar estado BYPASS activo (ámbar)
        g.setColour (kBarDark);
        g.fillRect (12, 694, 152, 54);

        const float pcx = 39.0f, pcy = 721.0f, pr = 10.5f;
        juce::Path arc;
        arc.addCentredArc (pcx, pcy, pr, pr, 0.0f, 0.55f, juce::MathConstants<float>::twoPi - 0.55f, true);
        g.setColour (kAmberLed);
        g.strokePath (arc, juce::PathStrokeType (2.4f));
        g.drawLine (pcx, pcy - pr - 2.0f, pcx, pcy - 1.0f, 2.4f);

        g.setFont (juce::FontOptions (15.5f, juce::Font::bold));
        g.setColour (kAmberLed);
        g.drawText ("BYPASS ON", 60, 706, 108, 30, juce::Justification::left, false);
    }
}

void ADIDTubeAudioProcessorEditor::drawInfoOverlay (juce::Graphics& g)
{
    g.setColour (juce::Colours::black.withAlpha (0.72f));
    g.fillRect (0, 0, kBaseW, kBaseH);

    const juce::Rectangle<float> card (422.0f, 230.0f, 500.0f, 290.0f);
    g.setColour (juce::Colour (0xff1e1f20));
    g.fillRoundedRectangle (card, 12.0f);
    g.setColour (kGreenLed.withAlpha (0.75f));
    g.drawRoundedRectangle (card, 12.0f, 1.8f);

    g.setFont (juce::FontOptions (25.0f, juce::Font::bold));
    g.setColour (kOffWhite);
    g.drawText ("ADID TUBE v3.0", 442, 268, 460, 36, juce::Justification::centred, false);

    g.setFont (juce::FontOptions (16.0f, juce::Font::plain));
    g.setColour (kOffWhite.withAlpha (0.86f));
    g.drawFittedText (
        juce::String::fromUTF8 ("Compresor de tubo Clase A con sobremuestreo 4x.\n"
                                "Dise" "\xc3\xb1" "ado especialmente para acorde" "\xc3\xb3" "n t" "\xc3\xad" "pico, voces e instrumentos.\n\n"
                                "Adid N" "\xc3\xba" "\xc3\xb1" "ez Custom DSP\n"
                                "(Haz clic en cualquier lugar para cerrar)"),
        452, 326, 440, 146, juce::Justification::centred, 6);
}

void ADIDTubeAudioProcessorEditor::paint (juce::Graphics& g)
{
    const float scale = (float) getWidth() / (float) kBaseW;
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::scale (scale));

    // Panel base fotorrealista oficial (1344x756)
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    if (baseplateImage.isValid())
        g.drawImageWithin (baseplateImage, 0, 0, kBaseW, kBaseH, juce::RectanglePlacement::stretchToFit);

    // Logo ADID oficial en carbón mate, PEQUEÑO (mitad del tamaño anterior), centrado sobre DRIVE
    if (logoImage.isValid())
    {
        const float lw = 74.0f;
        const float lh = lw * (float) logoImage.getHeight() / (float) logoImage.getWidth();
        const float lx = 160.0f - lw * 0.5f;
        const float ly = 148.0f;
        g.setOpacity (0.94f);
        g.drawImageWithin (logoImage, static_cast<int> (lx), static_cast<int> (ly),
                           static_cast<int> (lw), static_cast<int> (lh),
                           juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }

    // Símbolo de tubo minimalista (estilo WESTCOMP), mismo color carbón mate del logo, centrado DEBAJO de DRIVE
    const float driveNorm = audioProcessor.apvts.getRawParameterValue ("drive")->load() / 10.0f;
    const float tubeGlow  = juce::jlimit (0.0f, 1.0f, driveNorm * 0.45f + displayOl * 0.55f);
    drawTubeIcon (g, 160.0f, 594.0f, 68.0f, tubeGlow);

    // Emblema de ondas sonoras minimalista sobre COMP (mismo tono carbón mate del logo ADID)
    const float waveAct = juce::jlimit (0.0f, 1.0f, displayGlow * 0.8f + displayOl * 0.4f);
    drawSoundwaveIcon (g, 434.0f, 184.0f, 92.0f, waveAct);

    // Visor de compresión en vivo (debajo de COMP, marco carbón mate haciendo juego con el vúmetro)
    drawCompressionScope (g, { 340.0f, 550.0f, 188.0f, 88.0f });

    // Brillo dinámico del LED OL junto a DRIVE
    drawLed (g, kOlLedCenter.x, kOlLedCenter.y, 6.2f, kAmberLed, displayOl);

    drawDynamicVU (g);
    drawDynamicRatioButtons (g);
    drawDynamicModeToggle (g);
    drawDynamicTopBar (g);
    drawDynamicBottomBar (g);
}

void ADIDTubeAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    if (! showInfo) return;
    const float scale = (float) getWidth() / (float) kBaseW;
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::scale (scale));
    drawInfoOverlay (g);
}
