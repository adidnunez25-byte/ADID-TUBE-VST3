#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    const juce::Colour kFaceplateBase  { 0xffdfdfd4 };
    const juce::Colour kFaceplateEdge  { 0xffcecec2 };
    const juce::Colour kBarDark        { 0xff1e1f20 };
    const juce::Colour kBarBorder      { 0xff2d2f31 };
    const juce::Colour kInkDark        { 0xff222220 };
    const juce::Colour kInkMuted       { 0xff5a5a54 };
    const juce::Colour kIvoryDial      { 0xfff5f0e1 };
    const juce::Colour kGreenLed       { 0xff4ade7b };
    const juce::Colour kAmberLed       { 0xffff8a2b };
    const juce::Colour kRedArc         { 0xffd1432a };
    const juce::Colour kOffWhite       { 0xffe8e6dc };

    constexpr int kScaleOptions[] = { 75, 100, 125, 150, 175, 200 };
    constexpr const char* kRatioLabels[] = { "4", "8", "12", "20" };

    void drawScallopedBody (juce::Graphics& g, float cx, float cy, float r, int flutes)
    {
        juce::Path p;
        const int steps = flutes * 6;
        for (int i = 0; i <= steps; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) steps;
            const float ripple = 0.042f * std::cos ((float) flutes * a);
            const float rr = r * (0.958f + ripple);
            const float px = cx + rr * std::cos (a);
            const float py = cy + rr * std::sin (a);
            if (i == 0) p.startNewSubPath (px, py);
            else p.lineTo (px, py);
        }
        p.closeSubPath();

        juce::ColourGradient bodyGrad (juce::Colour (0xff3c3e40), cx - r * 0.4f, cy - r * 0.45f,
                                       juce::Colour (0xff151618), cx + r * 0.5f, cy + r * 0.55f, true);
        g.setGradientFill (bodyGrad);
        g.fillPath (p);

        g.setColour (juce::Colour (0xff4d5054).withAlpha (0.55f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }
}

CenturyKnobLookAndFeel::CenturyKnobLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff26282a));
    setColour (juce::ComboBox::textColourId, kOffWhite);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3c3f42));
    setColour (juce::ComboBox::arrowColourId, kOffWhite.withAlpha (0.85f));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1e1f20));
    setColour (juce::PopupMenu::textColourId, kOffWhite);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff325a3d));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}

void CenturyKnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                               float sliderPos, float startAngle, float endAngle, juce::Slider&)
{
    const float cx = (float) x + (float) width * 0.5f;
    const float cy = (float) y + (float) height * 0.5f;
    const float r  = juce::jmin ((float) width, (float) height) * 0.405f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Sombra suave realista hacia abajo-derecha (estilo UA Century)
    for (int i = 3; i >= 1; --i)
    {
        const float off = (float) i * 2.1f;
        const float sr  = r * (0.98f + (float) i * 0.025f);
        g.setColour (juce::Colours::black.withAlpha (0.11f));
        g.fillEllipse (cx - sr + off, cy - sr + off * 1.15f, sr * 2.0f, sr * 2.0f);
    }

    // Cuerpo estriado negro mate (bakelita)
    drawScallopedBody (g, cx, cy, r, 12);

    // Aro biselado interno
    const float midR = r * 0.77f;
    juce::ColourGradient bevelGrad (juce::Colour (0xff2c2e30), cx - midR * 0.5f, cy - midR * 0.5f,
                                    juce::Colour (0xff111213), cx + midR * 0.6f, cy + midR * 0.6f, false);
    g.setGradientFill (bevelGrad);
    g.fillEllipse (cx - midR, cy - midR, midR * 2.0f, midR * 2.0f);
    g.setColour (juce::Colour (0xff4f5256).withAlpha (0.65f));
    g.drawEllipse (cx - midR, cy - midR, midR * 2.0f, midR * 2.0f, 1.0f);

    // Tapa superior satinada
    const float capR = r * 0.64f;
    juce::ColourGradient capGrad (juce::Colour (0xff282a2c), cx - capR * 0.35f, cy - capR * 0.4f,
                                  juce::Colour (0xff18191b), cx + capR * 0.45f, cy + capR * 0.5f, true);
    g.setGradientFill (capGrad);
    g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

    // Línea indicadora blanca nítida
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -r * 0.89f, 3.0f, r * 0.50f, 1.2f);
    g.setColour (juce::Colour (0xfff4f4f0));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (cx, cy));
}

ADIDTubeAudioProcessorEditor::ADIDTubeAudioProcessorEditor (ADIDTubeAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&knobLAF);

    logoImage = juce::ImageCache::getFromMemory (BinaryData::adidlogodark_png,
                                                 BinaryData::adidlogodark_pngSize);
    buildNoiseTexture();

    addAndMakeVisible (contentRoot);

    auto setupKnob = [this] (juce::Slider& s, double dblClickVal)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f,
                               juce::MathConstants<float>::pi * 2.78f, true);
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
        ratioBtns[i].setAlpha (0.0f); // Dibujamos los botones con estilo hardware en paint()
        ratioBtns[i].onClick = [this, i]
        {
            if (auto* param = processor.apvts.getParameter ("ratio"))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            updateButtonStates();
            repaint();
        };
        contentRoot.addAndMakeVisible (ratioBtns[i]);
    }

    // Escala UI: 75%, 100%, 125%, 150%, 175%, 200%
    for (int pct : kScaleOptions)
        scaleBox.addItem (juce::String (pct) + "%", pct);
    scaleBox.setSelectedId (processor.savedScalePercent, juce::dontSendNotification);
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
    bypassBtn.onClick = [this] { updateButtonStates(); repaint(); };
    addAndMakeVisible (bypassBtn);

    // Presets (barra inferior centro)
    for (int i = 0; i < processor.getNumPrograms(); ++i)
        presetBox.addItem (processor.getProgramName (i), i + 1);
    presetBox.setSelectedId (processor.getActivePresetIndex() + 1, juce::dontSendNotification);
    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setLookAndFeel (&knobLAF);
    presetBox.onChange = [this]
    {
        processor.applyPreset (presetBox.getSelectedId() - 1);
        updateButtonStates();
        repaint();
    };
    addAndMakeVisible (presetBox);

    prevPresetBtn.setButtonText ("<");
    prevPresetBtn.setAlpha (0.0f);
    prevPresetBtn.onClick = [this]
    {
        int next = processor.getActivePresetIndex() - 1;
        if (next < 0) next = processor.getNumPrograms() - 1;
        presetBox.setSelectedId (next + 1, juce::sendNotificationSync);
    };
    addAndMakeVisible (prevPresetBtn);

    nextPresetBtn.setButtonText (">");
    nextPresetBtn.setAlpha (0.0f);
    nextPresetBtn.onClick = [this]
    {
        int next = (processor.getActivePresetIndex() + 1) % processor.getNumPrograms();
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
    driveAtt   = std::make_unique<SliderAttachment> (processor.apvts, "drive",   driveKnob);
    compAtt    = std::make_unique<SliderAttachment> (processor.apvts, "comp",    compKnob);
    attackAtt  = std::make_unique<SliderAttachment> (processor.apvts, "attack",  attackKnob);
    releaseAtt = std::make_unique<SliderAttachment> (processor.apvts, "release", releaseKnob);
    outputAtt  = std::make_unique<SliderAttachment> (processor.apvts, "output",  outputKnob);
    mixAtt     = std::make_unique<SliderAttachment> (processor.apvts, "mix",     mixKnob);
    bypassAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "bypass", bypassBtn);

    // Redimensionado libre con el mouse manteniendo proporción
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / (double) kBaseH);
    setResizeLimits (static_cast<int> (kBaseW * 0.70), static_cast<int> (kBaseH * 0.70),
                     static_cast<int> (kBaseW * 2.20), static_cast<int> (kBaseH * 2.20));

    updateScale (processor.savedScalePercent);
    updateButtonStates();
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

void ADIDTubeAudioProcessorEditor::buildNoiseTexture()
{
    grainImage = juce::Image (juce::Image::ARGB, 256, 256, true);
    juce::Random rng (762026);
    for (int y = 0; y < 256; ++y)
    {
        for (int x = 0; x < 256; ++x)
        {
            const int v = rng.nextBool() ? 255 : 0;
            const juce::uint8 a = static_cast<juce::uint8> (rng.nextInt (9));
            grainImage.setPixelAt (x, y, juce::Colour::fromRGBA ((juce::uint8) v, (juce::uint8) v, (juce::uint8) v, a));
        }
    }
}

void ADIDTubeAudioProcessorEditor::updateScale (int percent)
{
    int clamped = 100;
    for (int opt : kScaleOptions)
        if (opt == percent) clamped = opt;

    processor.savedScalePercent = clamped;
    const float f = (float) clamped / 100.0f;
    setSize (static_cast<int> (std::lround (kBaseW * f)),
             static_cast<int> (std::lround (kBaseH * f)));
}

void ADIDTubeAudioProcessorEditor::updateButtonStates()
{
    repaint();
}

void ADIDTubeAudioProcessorEditor::timerCallback()
{
    const float targetGr   = processor.gainReductionDb.load();
    const float targetOl   = processor.overloadLevel.load();
    const float targetGlow = processor.vuGlowLevel.load();

    displayGrDb += (targetGr - displayGrDb) * 0.28f;
    displayOl   += (targetOl - displayOl) * 0.35f;
    displayGlow += (targetGlow - displayGlow) * 0.30f;

    pulsePhase += 0.22f;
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
        auto state = processor.apvts.copyState();
        if (auto xml = state.createXml())
            xml->writeTo (file);
    });
}

void ADIDTubeAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) kBaseW;

    contentRoot.setBounds (0, 0, kBaseW, kBaseH);
    contentRoot.setTransform (juce::AffineTransform::scale (scale));

    // Perillas grandes (izquierda) - centradas con espacio para logo pequeño arriba de DRIVE
    driveKnob.setBounds   ( 54, 212, 198, 198);
    compKnob.setBounds    (272, 212, 198, 198);

    // Perillas medianas apiladas (centro)
    attackKnob.setBounds  (504, 134, 146, 146);
    releaseKnob.setBounds (504, 344, 146, 146);

    outputKnob.setBounds  (676, 134, 146, 146);
    mixKnob.setBounds     (676, 344, 146, 146);

    // Botones RATIO (4 | 8 | 12 | 20) debajo del vúmetro ampliado
    const int rx = 860, ry = 382, rw = 52, rh = 34, rgap = 6;
    for (int i = 0; i < 4; ++i)
        ratioBtns[i].setBounds (rx + i * (rw + rgap), ry, rw, rh);

    modeHitArea = { 862.0f, 444.0f, 224.0f, 52.0f };

    // Controles nativos escalados sobre las barras superior/inferior
    scaleBox.setBounds (juce::roundToInt (896 * scale), juce::roundToInt (10 * scale),
                        juce::roundToInt (78 * scale),  juce::roundToInt (28 * scale));

    const int by = juce::roundToInt (562 * scale);
    const int bh = juce::roundToInt (44 * scale);
    bypassBtn.setBounds     (juce::roundToInt (14 * scale),  by, juce::roundToInt (122 * scale), bh);
    prevPresetBtn.setBounds (juce::roundToInt (392 * scale), by + juce::roundToInt (6 * scale), juce::roundToInt (32 * scale), bh - juce::roundToInt (12 * scale));
    presetBox.setBounds     (juce::roundToInt (426 * scale), by + juce::roundToInt (6 * scale), juce::roundToInt (268 * scale), bh - juce::roundToInt (12 * scale));
    nextPresetBtn.setBounds (juce::roundToInt (696 * scale), by + juce::roundToInt (6 * scale), juce::roundToInt (32 * scale), bh - juce::roundToInt (12 * scale));
    saveBtn.setBounds       (juce::roundToInt (1016 * scale), by + juce::roundToInt (4 * scale), juce::roundToInt (36 * scale), bh - juce::roundToInt (8 * scale));
    infoBtn.setBounds       (juce::roundToInt (1058 * scale), by + juce::roundToInt (4 * scale), juce::roundToInt (36 * scale), bh - juce::roundToInt (8 * scale));

    // Actualiza texto del selector si fue redimensionado arrastrando
    const int pctNow = juce::roundToInt (scale * 100.0f);
    for (int opt : kScaleOptions)
    {
        if (std::abs (pctNow - opt) <= 3 && scaleBox.getSelectedId() != opt)
        {
            inInternalScaleUpdate = true;
            scaleBox.setSelectedId (opt, juce::dontSendNotification);
            inInternalScaleUpdate = false;
            processor.savedScalePercent = opt;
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
        auto* p = processor.apvts.getParameter ("mode");
        if (p != nullptr)
        {
            const int cur = static_cast<int> (processor.apvts.getRawParameterValue ("mode")->load());
            const int next = (cur + 1) % 3;
            p->setValueNotifyingHost (p->convertTo0to1 ((float) next));
            repaint();
        }
    }
}

void ADIDTubeAudioProcessorEditor::mouseDrag (const juce::MouseEvent&) {}

void ADIDTubeAudioProcessorEditor::drawScrew (juce::Graphics& g, float cx, float cy, float r)
{
    g.setColour (juce::Colours::black.withAlpha (0.30f));
    g.fillEllipse (cx - r + 1.0f, cy - r + 1.5f, r * 2.0f, r * 2.0f);

    juce::ColourGradient grad (juce::Colour (0xffc8c8c0), cx - r * 0.5f, cy - r * 0.5f,
                               juce::Colour (0xff5c5d5a), cx + r * 0.6f, cy + r * 0.6f, false);
    g.setGradientFill (grad);
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
    g.setColour (juce::Colour (0xff3c3c3a));
    g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 0.8f);

    // Ranura en cruz
    g.setColour (juce::Colour (0xff2c2d2c).withAlpha (0.85f));
    g.drawLine (cx - r * 0.55f, cy + r * 0.25f, cx + r * 0.55f, cy - r * 0.25f, 1.4f);
    g.drawLine (cx - r * 0.25f, cy - r * 0.55f, cx + r * 0.25f, cy + r * 0.55f, 1.4f);
}

void ADIDTubeAudioProcessorEditor::drawLed (juce::Graphics& g, float cx, float cy, float r,
                                            juce::Colour base, float brightness)
{
    const float b = juce::jlimit (0.0f, 1.0f, brightness);
    if (b > 0.05f)
    {
        g.setColour (base.withAlpha (0.28f * b));
        g.fillEllipse (cx - r * 2.1f, cy - r * 2.1f, r * 4.2f, r * 4.2f);
        g.setColour (base.withAlpha (0.50f * b));
        g.fillEllipse (cx - r * 1.35f, cy - r * 1.35f, r * 2.7f, r * 2.7f);
    }

    g.setColour (juce::Colour (0xff242422));
    g.fillEllipse (cx - r - 1.2f, cy - r - 1.2f, (r + 1.2f) * 2.0f, (r + 1.2f) * 2.0f);

    const auto lit = base.darker (0.65f * (1.0f - b)).brighter (0.45f * b);
    g.setColour (lit);
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);

    g.setColour (juce::Colours::white.withAlpha (0.25f + 0.45f * b));
    g.fillEllipse (cx - r * 0.45f, cy - r * 0.50f, r * 0.55f, r * 0.40f);
}

void ADIDTubeAudioProcessorEditor::drawKnobScale (juce::Graphics& g, juce::Rectangle<float> area,
                                                  const juce::String& label, const juce::StringArray& marks,
                                                  bool isLarge, bool showUnitMs)
{
    const float cx = area.getCentreX();
    const float cy = area.getCentreY();
    const float r  = area.getWidth() * 0.42f;
    const float startA = juce::MathConstants<float>::pi * 1.22f;
    const float endA   = juce::MathConstants<float>::pi * 2.78f;

    // Marcas radiales finas estilo Century
    const int numTicks = isLarge ? 30 : 20;
    for (int i = 0; i <= numTicks; ++i)
    {
        const float t = (float) i / (float) numTicks;
        const float a = startA + t * (endA - startA);
        const bool major = (i % (isLarge ? 6 : 4) == 0);
        const float rIn  = r * (isLarge ? 1.03f : 1.05f);
        const float rOut = r * (major ? (isLarge ? 1.15f : 1.18f) : (isLarge ? 1.10f : 1.13f));
        g.setColour (kInkDark.withAlpha (major ? 0.90f : 0.62f));
        g.drawLine (cx + rIn * std::sin (a), cy - rIn * std::cos (a),
                    cx + rOut * std::sin (a), cy - rOut * std::cos (a),
                    major ? 1.4f : 0.95f);
    }

    // Números alrededor de la perilla
    g.setFont (juce::FontOptions (isLarge ? 13.5f : 11.5f, juce::Font::plain));
    g.setColour (kInkDark);
    const int nMarks = marks.size();
    for (int i = 0; i < nMarks; ++i)
    {
        const float t = (nMarks > 1) ? (float) i / (float) (nMarks - 1) : 0.5f;
        const float a = startA + t * (endA - startA);
        const float nr = r * (isLarge ? 1.28f : 1.33f);
        const float tx = cx + nr * std::sin (a);
        const float ty = cy - nr * std::cos (a);
        g.drawText (marks[i], static_cast<int> (tx - 24), static_cast<int> (ty - 8), 48, 16,
                    juce::Justification::centred, false);
    }

    if (showUnitMs)
    {
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (kInkMuted);
        g.drawText ("ms", static_cast<int> (cx - 18), static_cast<int> (cy + r * 1.12f), 36, 14,
                    juce::Justification::centred, false);
    }

    // Etiqueta principal inferior
    g.setFont (juce::FontOptions (isLarge ? 15.5f : 13.5f, juce::Font::bold));
    g.setColour (kInkDark);
    g.drawText (label, static_cast<int> (cx - 75),
                static_cast<int> (area.getBottom() + (isLarge ? 4 : 8)),
                150, 20, juce::Justification::centred, false);
}

void ADIDTubeAudioProcessorEditor::drawVUMeter (juce::Graphics& g, juce::Rectangle<float> frame)
{
    // Sombra suave del bisel
    g.setColour (juce::Colours::black.withAlpha (0.28f));
    g.fillRoundedRectangle (frame.translated (4.0f, 5.0f), 8.0f);

    // Marco carbón mate
    juce::ColourGradient bezelGrad (juce::Colour (0xff2c2e30), frame.getX(), frame.getY(),
                                    juce::Colour (0xff151618), frame.getX(), frame.getBottom(), false);
    g.setGradientFill (bezelGrad);
    g.fillRoundedRectangle (frame, 8.0f);
    g.setColour (juce::Colour (0xff404346));
    g.drawRoundedRectangle (frame.reduced (0.5f), 8.0f, 1.0f);

    // Ventana iluminada marfil ampliada
    const auto dial = frame.reduced (14.0f, 14.0f).withTrimmedBottom (26.0f);
    const float glow = displayGlow;
    const float shimmer = 0.5f + 0.5f * std::sin (pulsePhase * 2.1f);
    const float dynamicGlow = juce::jlimit (0.0f, 1.0f, glow * (0.78f + 0.22f * shimmer));

    // Fondo marfil con calidez dinámica según movimiento del vúmetro
    const auto dialTop = kIvoryDial.interpolatedWith (juce::Colour (0xffffe2a8), dynamicGlow * 0.45f);
    const auto dialBot = kIvoryDial.darker (0.06f).interpolatedWith (juce::Colour (0xffffd085), dynamicGlow * 0.30f);
    juce::ColourGradient dialGrad (dialTop, dial.getCentreX(), dial.getY(),
                                   dialBot, dial.getCentreX(), dial.getBottom(), false);
    g.setGradientFill (dialGrad);
    g.fillRoundedRectangle (dial, 3.0f);

    // Resplandor ámbar/cálido en la parte superior del visor al comprimir
    if (dynamicGlow > 0.04f)
    {
        juce::ColourGradient lamp (juce::Colour (0xffffc66b).withAlpha (0.42f * dynamicGlow),
                                   dial.getCentreX(), dial.getY(),
                                   juce::Colours::transparentBlack,
                                   dial.getCentreX(), dial.getBottom(), false);
        g.setGradientFill (lamp);
        g.fillRoundedRectangle (dial, 3.0f);
    }

    // Sombra interior del vidrio
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.drawRoundedRectangle (dial, 3.0f, 2.0f);

    // Escala de arco (0 a -20 dB)
    const float pivX = dial.getCentreX();
    const float pivY = dial.getBottom() + 42.0f;
    const float arcR = dial.getHeight() + 14.0f;
    const float a0   = -0.64f; // izquierda = 0 dB
    const float aMax =  0.64f; // derecha = -20 dB

    // Arco principal negro
    juce::Path arcMain;
    arcMain.addCentredArc (pivX, pivY, arcR, arcR, 0.0f, a0, a0 + (aMax - a0) * 0.60f, true);
    g.setColour (kInkDark);
    g.strokePath (arcMain, juce::PathStrokeType (1.7f));

    // Arco rojo de sobrecarga (-12 a -20 dB)
    juce::Path arcRed;
    arcRed.addCentredArc (pivX, pivY, arcR, arcR, 0.0f, a0 + (aMax - a0) * 0.60f, aMax, true);
    g.setColour (kRedArc);
    g.strokePath (arcRed, juce::PathStrokeType (3.8f));

    // Marcas y números de la escala GR
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    for (int db = 0; db <= 20; ++db)
    {
        const float t = (float) db / 20.0f;
        const float a = a0 + t * (aMax - a0);
        const bool major = (db % 4 == 0);
        const float r1 = arcR - (major ? 8.0f : 4.0f);
        const float r2 = arcR + (major ? 4.0f : 1.0f);
        g.setColour (db >= 12 ? kRedArc : kInkDark);
        g.drawLine (pivX + r1 * std::sin (a), pivY - r1 * std::cos (a),
                    pivX + r2 * std::sin (a), pivY - r2 * std::cos (a),
                    major ? 1.6f : 0.9f);

        if (major)
        {
            const float nr = arcR + 17.0f;
            const juce::String txt = (db == 0) ? "0" : ("-" + juce::String (db));
            g.drawText (txt, static_cast<int> (pivX + nr * std::sin (a) - 18),
                        static_cast<int> (pivY - nr * std::cos (a) - 8), 36, 16,
                        juce::Justification::centred, false);
        }
    }

    // Textos GR y dB
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.setColour (kInkDark);
    g.drawText ("GR", static_cast<int> (dial.getX() + 10), static_cast<int> (dial.getBottom() - 24), 40, 18,
                juce::Justification::left, false);
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText ("dB", static_cast<int> (dial.getRight() - 48), static_cast<int> (dial.getBottom() - 24), 38, 18,
                juce::Justification::right, false);

    // Aguja del vúmetro (recortada dentro del cristal)
    {
        juce::Graphics::ScopedSaveState clipState (g);
        g.reduceClipRegion (dial.toNearestInt());

        const float grNorm = juce::jlimit (0.0f, 1.0f, displayGrDb / 20.0f);
        const float nAngle = a0 + grNorm * (aMax - a0);
        const float nx = pivX + (arcR + 8.0f) * std::sin (nAngle);
        const float ny = pivY - (arcR + 8.0f) * std::cos (nAngle);

        // Sombra de aguja
        g.setColour (juce::Colours::black.withAlpha (0.20f));
        g.drawLine (pivX + 2.0f, pivY + 2.0f, nx + 2.0f, ny + 2.0f, 2.2f);
        // Aguja oscura nítida
        g.setColour (juce::Colour (0xff1a1a18));
        g.drawLine (pivX, pivY, nx, ny, 2.0f);
    }

    // Tira de 9 LEDs dinámicos parpadeantes sincronizados al vúmetro
    const int numLeds = 9;
    const float ledSpacing = 14.0f;
    const float startX = frame.getCentreX() - (numLeds - 1) * 0.5f * ledSpacing;
    const float ledY = dial.getBottom() + 19.0f;
    for (int i = 0; i < numLeds; ++i)
    {
        const float thresh = (float) (i + 1) / (float) numLeds;
        const float grNorm = juce::jlimit (0.0f, 1.0f, displayGrDb / 16.0f);
        const float amt = juce::jlimit (0.0f, 1.0f, (grNorm - (thresh - 0.14f)) / 0.18f);
        const float pulse = amt * (0.78f + 0.22f * std::sin (pulsePhase * 2.5f + i * 0.4f));
        const juce::Colour c = (i < 5) ? kGreenLed : (i < 7 ? kAmberLed : kRedArc);
        drawLed (g, startX + i * ledSpacing, ledY, 3.2f, c, pulse);
    }
}

void ADIDTubeAudioProcessorEditor::drawModeToggle (juce::Graphics& g, juce::Rectangle<float> area)
{
    const int modeIdx = juce::jlimit (0, 2, static_cast<int> (processor.apvts.getRawParameterValue ("mode")->load()));
    const float cx = area.getCentreX();
    const float slotW = 60.0f;
    const float slotH = 18.0f;
    const juce::Rectangle<float> slot (cx - slotW * 0.5f, area.getCentreY() - slotH * 0.5f + 4.0f, slotW, slotH);

    // Ranura oscura
    g.setColour (juce::Colour (0xff191a1b));
    g.fillRoundedRectangle (slot, 9.0f);
    g.setColour (juce::Colour (0xff484a4d));
    g.drawRoundedRectangle (slot, 9.0f, 1.0f);

    // Posición de la palanca metálica (ACORD=izq, VOZ=centro, INST=der)
    const float hx = slot.getX() + 13.0f + modeIdx * 17.0f;
    const float hy = slot.getCentreY();

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (hx - 8.5f, hy - 7.5f, 19.0f, 19.0f);

    juce::ColourGradient chrome (juce::Colour (0xfff4f4f2), hx - 6.0f, hy - 6.0f,
                                 juce::Colour (0xff5c5f64), hx + 7.0f, hy + 7.0f, false);
    g.setGradientFill (chrome);
    g.fillEllipse (hx - 9.0f, hy - 9.0f, 18.0f, 18.0f);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.fillEllipse (hx - 4.0f, hy - 5.0f, 6.0f, 4.0f);

    // Etiquetas
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.setColour (modeIdx == 0 ? kInkDark : kInkMuted);
    g.drawText ("ACORD", static_cast<int> (slot.getX() - 62), static_cast<int> (hy - 8), 54, 16,
                juce::Justification::right, false);

    g.setColour (modeIdx == 1 ? kInkDark : kInkMuted);
    g.drawText ("VOZ", static_cast<int> (cx - 24), static_cast<int> (slot.getY() - 20), 48, 15,
                juce::Justification::centred, false);

    g.setColour (modeIdx == 2 ? kInkDark : kInkMuted);
    g.drawText ("INST", static_cast<int> (slot.getRight() + 8), static_cast<int> (hy - 8), 48, 16,
                juce::Justification::left, false);
}

void ADIDTubeAudioProcessorEditor::drawFaceplate (juce::Graphics& g)
{
    const juce::Rectangle<float> panel (0.0f, 48.0f, (float) kBaseW, 514.0f);

    // Degradado mate cálido estilo WESTCOMP
    juce::ColourGradient bg (juce::Colour (0xffe5e4d9), panel.getCentreX(), panel.getY(),
                             kFaceplateEdge, panel.getCentreX(), panel.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRect (panel);

    // Textura sutil de metal mate
    if (grainImage.isValid())
    {
        g.setTiledImageFill (grainImage, 0, 0, 1.0f);
        g.fillRect (panel);
    }

    // Líneas sutiles de división superior e inferior
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawLine (0.0f, 48.5f, (float) kBaseW, 48.5f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.20f));
    g.drawLine (0.0f, 561.5f, (float) kBaseW, 561.5f, 1.0f);

    // 4 tornillos en las esquinas
    drawScrew (g, 28.0f, 76.0f, 8.5f);
    drawScrew (g, kBaseW - 28.0f, 76.0f, 8.5f);
    drawScrew (g, 28.0f, 534.0f, 8.5f);
    drawScrew (g, kBaseW - 28.0f, 534.0f, 8.5f);

    // Logo ADID pequeño (mitad del tamaño anterior), carbón mate, centrado exactamente sobre DRIVE
    if (logoImage.isValid())
    {
        const float lw = 68.0f;
        const float lh = lw * (float) logoImage.getHeight() / (float) logoImage.getWidth();
        const float lx = 153.0f - lw * 0.5f; // centro de driveKnob (54 + 198/2 = 153)
        const float ly = 110.0f;
        g.setOpacity (0.94f);
        g.drawImageWithin (logoImage, static_cast<int> (lx), static_cast<int> (ly),
                           static_cast<int> (lw), static_cast<int> (lh),
                           juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }

    // Escalas y etiquetas de las 6 perillas
    drawKnobScale (g, {  54.0f, 212.0f, 198.0f, 198.0f }, "DRIVE",   { "0", "2", "4", "6", "8", "10" }, true);
    drawKnobScale (g, { 272.0f, 212.0f, 198.0f, 198.0f }, "COMP",    { "0", "2", "4", "6", "8", "10" }, true);

    drawKnobScale (g, { 504.0f, 134.0f, 146.0f, 146.0f }, "ATTACK",  { "1", "18", "34", "51", "67", "100" }, false, true);
    drawKnobScale (g, { 504.0f, 344.0f, 146.0f, 146.0f }, "RELEASE", { "10", "92", "173", "255", "337", "500" }, false, true);

    drawKnobScale (g, { 676.0f, 134.0f, 146.0f, 146.0f }, "OUTPUT",  { juce::String::fromUTF8 ("\xe2\x88\x9e"), "", "", "0 dB", "", "+12" }, false);
    drawKnobScale (g, { 676.0f, 344.0f, 146.0f, 146.0f }, "MIX",     { "DRY", "", "", "", "", "WET" }, false);

    // LED ámbar OL junto a DRIVE (brilla con la saturación de tubo)
    drawLed (g, 224.0f, 214.0f, 5.2f, kAmberLed, displayOl);
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.setColour (kInkDark);
    g.drawText ("OL", 234, 206, 26, 16, juce::Justification::left, false);

    // Vúmetro ampliado GR dB (protagonista arriba a la derecha)
    drawVUMeter (g, { 854.0f, 92.0f, 236.0f, 240.0f });

    // Título RATIO con líneas laterales
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.setColour (kInkDark);
    g.drawText ("RATIO", 936, 354, 72, 18, juce::Justification::centred, false);
    g.setColour (kInkDark.withAlpha (0.45f));
    g.drawLine (860.0f, 363.0f, 934.0f, 363.0f, 1.0f);
    g.drawLine (1010.0f, 363.0f, 1086.0f, 363.0f, 1.0f);

    // 4 botones RATIO (4 | 8 | 12 | 20)
    const int activeRatio = juce::jlimit (0, 3, static_cast<int> (processor.apvts.getRawParameterValue ("ratio")->load()));
    const int rx = 860, ry = 382, rw = 52, rh = 34, rgap = 6;
    for (int i = 0; i < 4; ++i)
    {
        const juce::Rectangle<float> br ((float) (rx + i * (rw + rgap)), (float) ry, (float) rw, (float) rh);
        const bool on = (i == activeRatio);

        g.setColour (on ? juce::Colour (0xff1a2b20) : juce::Colour (0xff26282a));
        g.fillRoundedRectangle (br, 4.0f);
        g.setColour (on ? kGreenLed : juce::Colour (0xff44474a));
        g.drawRoundedRectangle (br.reduced (0.5f), 4.0f, on ? 1.8f : 1.0f);

        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.setColour (on ? kGreenLed : kOffWhite.withAlpha (0.85f));
        g.drawText (kRatioLabels[i], br.toNearestInt(), juce::Justification::centred, false);
    }

    // Palanca ACORD / VOZ / INST
    drawModeToggle (g, modeHitArea);
}

void ADIDTubeAudioProcessorEditor::drawTopBar (juce::Graphics& g)
{
    g.setColour (kBarDark);
    g.fillRect (0, 0, kBaseW, 48);
    g.setColour (kBarBorder);
    g.drawLine (0.0f, 47.5f, (float) kBaseW, 47.5f, 1.0f);

    g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.setColour (kOffWhite);
    g.drawText ("ADID TUBE", 22, 11, 130, 26, juce::Justification::left, false);

    g.setFont (juce::FontOptions (13.5f, juce::Font::plain));
    g.setColour (kOffWhite.withAlpha (0.55f));
    g.drawText ("TUBE COMPRESSOR", 142, 13, 180, 22, juce::Justification::left, false);

    // Lectura digital en vivo GR
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.setColour (kOffWhite.withAlpha (0.65f));
    g.drawText ("GR", 988, 12, 32, 24, juce::Justification::right, false);

    g.setColour (displayGrDb > 0.2f ? kGreenLed : kOffWhite.withAlpha (0.85f));
    g.drawText (juce::String (displayGrDb, 1) + " dB", 1024, 12, 74, 24, juce::Justification::right, false);
}

void ADIDTubeAudioProcessorEditor::drawBottomBar (juce::Graphics& g)
{
    g.setColour (kBarDark);
    g.fillRect (0, 562, kBaseW, 48);
    g.setColour (kBarBorder);
    g.drawLine (0.0f, 562.5f, (float) kBaseW, 562.5f, 1.0f);

    const bool isBypassed = processor.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    const auto pwrCol = isBypassed ? kOffWhite.withAlpha (0.40f) : kGreenLed;

    // Icono power + texto BYPASS
    const float pcx = 30.0f, pcy = 586.0f, pr = 9.0f;
    if (! isBypassed)
    {
        g.setColour (kGreenLed.withAlpha (0.20f));
        g.fillEllipse (pcx - 15.0f, pcy - 15.0f, 30.0f, 30.0f);
    }
    juce::Path arc;
    arc.addCentredArc (pcx, pcy, pr, pr, 0.0f, 0.55f, juce::MathConstants<float>::twoPi - 0.55f, true);
    g.setColour (pwrCol);
    g.strokePath (arc, juce::PathStrokeType (2.0f));
    g.drawLine (pcx, pcy - pr - 2.0f, pcx, pcy - 1.0f, 2.0f);

    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.setColour (isBypassed ? kAmberLed : kOffWhite.withAlpha (0.85f));
    g.drawText (isBypassed ? "BYPASS ON" : "BYPASS", 48, 574, 92, 24, juce::Justification::left, false);

    // Flechas < > de preset
    g.setColour (juce::Colour (0xff2b2d30));
    g.fillRoundedRectangle (392.0f, 568.0f, 32.0f, 32.0f, 3.0f);
    g.fillRoundedRectangle (696.0f, 568.0f, 32.0f, 32.0f, 3.0f);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.setColour (kOffWhite.withAlpha (0.80f));
    g.drawText ("<", 392, 568, 32, 32, juce::Justification::centred, false);
    g.drawText (">", 696, 568, 32, 32, juce::Justification::centred, false);

    // Icono Save (disquete minimalista)
    g.setColour (kOffWhite.withAlpha (0.72f));
    g.drawRoundedRectangle (1024.0f, 576.0f, 18.0f, 18.0f, 2.0f, 1.5f);
    g.drawRect (1028.0f, 576.0f, 10.0f, 6.0f, 1.2f);
    g.drawRect (1029.0f, 586.0f, 8.0f, 8.0f, 1.2f);

    // Icono Info (i)
    g.drawEllipse (1064.0f, 576.0f, 18.0f, 18.0f, 1.5f);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("i", 1064, 576, 18, 18, juce::Justification::centred, false);

    // Agarre diagonal para redimensionar
    g.setColour (kOffWhite.withAlpha (0.35f));
    for (int i = 0; i < 3; ++i)
    {
        const float off = (float) i * 4.5f;
        g.drawLine (kBaseW - 14.0f + off, 606.0f, kBaseW - 3.0f, 595.0f + off, 1.2f);
    }
}

void ADIDTubeAudioProcessorEditor::drawInfoOverlay (juce::Graphics& g)
{
    g.setColour (juce::Colours::black.withAlpha (0.72f));
    g.fillRect (0, 0, kBaseW, kBaseH);

    const juce::Rectangle<float> card (330.0f, 175.0f, 460.0f, 250.0f);
    g.setColour (juce::Colour (0xff1e1f20));
    g.fillRoundedRectangle (card, 10.0f);
    g.setColour (kGreenLed.withAlpha (0.7f));
    g.drawRoundedRectangle (card, 10.0f, 1.5f);

    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.setColour (kOffWhite);
    g.drawText ("ADID TUBE v1.0", 350, 204, 420, 32, juce::Justification::centred, false);

    g.setFont (juce::FontOptions (14.0f, juce::Font::plain));
    g.setColour (kOffWhite.withAlpha (0.85f));
    g.drawFittedText (
        juce::String::fromUTF8 ("Compresor de tubo Clase A con sobremuestreo 4x.\n"
                                "Dise" "\xc3\xb1" "ado especialmente para acorde" "\xc3\xb3" "n t" "\xc3\xad" "pico, voces e instrumentos.\n\n"
                                "Adid N" "\xc3\xba" "\xc3\xb1" "ez Custom DSP\n"
                                "(Haz clic en cualquier lugar para cerrar)"),
        360, 256, 400, 130, juce::Justification::centred, 6);
}

void ADIDTubeAudioProcessorEditor::paint (juce::Graphics& g)
{
    const float scale = (float) getWidth() / (float) kBaseW;
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::scale (scale));

    drawFaceplate (g);
    drawTopBar (g);
    drawBottomBar (g);

    if (showInfo)
        drawInfoOverlay (g);
}
