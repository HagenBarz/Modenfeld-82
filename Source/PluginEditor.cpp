/*
  ==============================================================================

    PluginEditor.cpp
    Proportionally resizable 1982 German 2U rack faceplate UI for
    Modenfeld '82 (Haba the Jut).

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String formatLedRoomSize (float m3)
    {
        if (m3 < 10.0f)
            return juce::String (m3, 1);
        return juce::String (juce::roundToInt (m3));
    }

    juce::String formatLedDecay (float sec, bool frozen)
    {
        if (frozen)
            return "HOLd";
        if (sec < 10.0f)
            return juce::String (sec, 2);
        if (sec < 100.0f)
            return juce::String (sec, 1);
        return "100.0";
    }

    juce::String formatLedPreDelay (float ms)
    {
        if (ms < 100.0f)
            return juce::String (ms, 1);
        return juce::String (juce::roundToInt (ms));
    }
}

//==============================================================================
Modenfeld82AudioProcessorEditor::Modenfeld82AudioProcessorEditor (Modenfeld82AudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&rackLookAndFeel);
    auto& apvts = audioProcessor.getAPVTS();

    faceplate.setBounds (0, 0, kBaseWidth, kBaseHeight);
    addAndMakeVisible (faceplate);

    // Telemetry Display Bay
    faceplate.addAndMakeVisible (preDelayLed);
    faceplate.addAndMakeVisible (roomSizeLed);
    faceplate.addAndMakeVisible (decayTimeLed);
    faceplate.addAndMakeVisible (contourDisplay);
    faceplate.addAndMakeVisible (depthBusLeds);

    // External XML Preset Bar (< [Preset Selector] > [SAVE])
    prevPresetBtn.setTooltip ("Previous preset");
    nextPresetBtn.setTooltip ("Next preset");
    presetNameBtn.setTooltip ("Browse XML presets ("
        + QrsParams::PresetManager::getPresetsRootDirectory().getFullPathName() + ")");
    savePresetBtn.setTooltip ("Save current settings as XML preset");

    prevPresetBtn.onClick = [this] { stepPreset (-1); };
    nextPresetBtn.onClick = [this] { stepPreset (+1); };
    presetNameBtn.onClick = [this] { openPresetMenu(); };
    savePresetBtn.onClick = [this] { showSavePresetDialog(); };

    faceplate.addAndMakeVisible (prevPresetBtn);
    faceplate.addAndMakeVisible (presetNameBtn);
    faceplate.addAndMakeVisible (nextPresetBtn);
    faceplate.addAndMakeVisible (savePresetBtn);
    updatePresetButtonText();

    // Peak Meters
    faceplate.addAndMakeVisible (inputMeter);
    faceplate.addAndMakeVisible (outputMeter);

    // Illuminated Pushbuttons
    faceplate.addAndMakeVisible (vintageButton);
    faceplate.addAndMakeVisible (freezeButton);
    vintageAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, QrsParams::vintageMode, vintageButton);
    freezeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, QrsParams::freeze, freezeButton);

    // Mix Lock Toggle (preserves Dry/Wet Mix when auditioning presets on a bus)
    mixLockBtn.setToggleState (audioProcessor.isMixLocked(), juce::dontSendNotification);
    mixLockBtn.setTooltip ("Lock Dry/Wet Mix when switching presets");
    mixLockBtn.onClick = [this]
    {
        audioProcessor.setMixLocked (mixLockBtn.getToggleState());
    };
    faceplate.addAndMakeVisible (mixLockBtn);

    // Rotary Controls (symmetrical 2-row studio rack grid)
    auto makeKnob = [&] (const char* id, const char* label, juce::Colour accent)
    {
        auto k = std::make_unique<QrsUi::RackKnobControl> (apvts, id, label, accent);
        faceplate.addAndMakeVisible (*k);
        allKnobs.push_back (k.get());
        return k;
    };

    inputKnob        = makeKnob (QrsParams::inputGain,      "INPUT",       QrsUi::Palette::knobWhiteAccent);
    firstReflDlyKnob = makeKnob (QrsParams::firstReflDelay, "1ST DELAY",   QrsUi::Palette::knobSilverAccent);
    firstReflLvlKnob = makeKnob (QrsParams::firstReflLevel, "ER LVL",      QrsUi::Palette::knobSilverAccent);
    preDelayKnob     = makeKnob (QrsParams::preDelay,       "PRE-DELAY",   QrsUi::Palette::knobSilverAccent);
    roomSizeKnob     = makeKnob (QrsParams::roomSize,       "ROOM SIZE",   QrsUi::Palette::knobRedAccent);
    decayTimeKnob    = makeKnob (QrsParams::decayTime,      "DECAY",       QrsUi::Palette::knobRedAccent);
    widthKnob        = makeKnob (QrsParams::stereoWidth,    "WIDTH",       QrsUi::Palette::knobSilverAccent);
    depthSpreadKnob  = makeKnob (QrsParams::depthSpread,    "DEPTH",       QrsUi::Palette::knobSilverAccent);
    reverbLvlKnob    = makeKnob (QrsParams::reverbLevel,    "RVB LVL",     QrsUi::Palette::knobSilverAccent);
    lowMultKnob      = makeKnob (QrsParams::lowMult,        "LOW MULT",    QrsUi::Palette::knobAmberAccent);
    lowFreqKnob      = makeKnob (QrsParams::lowFreq,        "LOW FREQ",    QrsUi::Palette::knobAmberAccent);
    highMultKnob     = makeKnob (QrsParams::highMult,       "HIGH MULT",   QrsUi::Palette::knobAmberAccent);
    highFreqKnob     = makeKnob (QrsParams::highFreq,       "HIGH FREQ",   QrsUi::Palette::knobAmberAccent);
    mixKnob          = makeKnob (QrsParams::mix,            "DRY / WET",   QrsUi::Palette::knobWhiteAccent);
    outputKnob       = makeKnob (QrsParams::outputGain,     "OUTPUT",      QrsUi::Palette::knobWhiteAccent);

    layoutFaceplate();

    // Proportional vector resizing locked to 2U rack aspect ratio (80% .. 180%)
    setResizable (true, true);
    if (auto* boundsConstrainer = getConstrainer())
        boundsConstrainer->setFixedAspectRatio (static_cast<double> (kBaseWidth) / static_cast<double> (kBaseHeight));
    setResizeLimits (784, 349, 1764, 785);
    setSize (kBaseWidth, kBaseHeight);

    updateDisplays();
    startTimerHz (30);
}

Modenfeld82AudioProcessorEditor::~Modenfeld82AudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void Modenfeld82AudioProcessorEditor::timerCallback()
{
    constexpr float dt = 1.0f / 30.0f;
    inputMeter.pushPeakLinear  (audioProcessor.consumeInputPeak(), dt);
    outputMeter.pushPeakLinear (audioProcessor.consumeOutputPeak(), dt);
    depthBusLeds.pushPlanePeaks (audioProcessor.consumePlanePeak (0),
                                 audioProcessor.consumePlanePeak (1),
                                 audioProcessor.consumePlanePeak (2),
                                 audioProcessor.consumePlanePeak (3),
                                 dt);
    if (mixLockBtn.getToggleState() != audioProcessor.isMixLocked())
        mixLockBtn.setToggleState (audioProcessor.isMixLocked(), juce::dontSendNotification);

    updateDisplays();

    for (auto* k : allKnobs)
        k->updateValueLabel();
}

void Modenfeld82AudioProcessorEditor::updateDisplays()
{
    auto& apvts = audioProcessor.getAPVTS();
    const float roomSz  = apvts.getRawParameterValue (QrsParams::roomSize)->load();
    const float decay   = apvts.getRawParameterValue (QrsParams::decayTime)->load();
    const float preDly  = apvts.getRawParameterValue (QrsParams::preDelay)->load();
    const float frDly   = apvts.getRawParameterValue (QrsParams::firstReflDelay)->load();
    const float frLvl   = QrsParams::levelDbToLinear (apvts.getRawParameterValue (QrsParams::firstReflLevel)->load());
    const float loM     = apvts.getRawParameterValue (QrsParams::lowMult)->load();
    const float loF     = apvts.getRawParameterValue (QrsParams::lowFreq)->load();
    const float hiM     = apvts.getRawParameterValue (QrsParams::highMult)->load();
    const float hiF     = apvts.getRawParameterValue (QrsParams::highFreq)->load();
    const bool  vintage = apvts.getRawParameterValue (QrsParams::vintageMode)->load() > 0.5f;
    const bool  frozen  = apvts.getRawParameterValue (QrsParams::freeze)->load() > 0.5f;

    preDelayLed.setText  (formatLedPreDelay (preDly));
    roomSizeLed.setText  (formatLedRoomSize (roomSz));
    decayTimeLed.setText (formatLedDecay (decay, frozen));

    contourDisplay.updateState (decay, loM, loF, hiM, hiF, preDly, frDly, frLvl, vintage, frozen);
    updatePresetButtonText();
}

void Modenfeld82AudioProcessorEditor::updatePresetButtonText()
{
    const auto name = audioProcessor.getPresetManager().getCurrentPresetName();
    if (presetNameBtn.getButtonText() != name)
        presetNameBtn.setButtonText (name);
}

void Modenfeld82AudioProcessorEditor::selectPreset (int index)
{
    audioProcessor.loadPresetByIndex (index);
    updateDisplays();
}

void Modenfeld82AudioProcessorEditor::stepPreset (int delta)
{
    auto& pm = audioProcessor.getPresetManager();
    const int count = pm.getNumPresets();
    if (count <= 0)
        return;

    const int cur = std::max (0, pm.getCurrentPresetIndex());
    const int next = (cur + delta + count) % count;
    selectPreset (next);
}

void Modenfeld82AudioProcessorEditor::openPresetFolder()
{
    const auto dir = QrsParams::PresetManager::getPresetsRootDirectory();
    dir.createDirectory();
   #if JUCE_LINUX
    dir.startAsProcess();
   #else
    dir.revealToUser();
   #endif
}

void Modenfeld82AudioProcessorEditor::showSavePresetDialog()
{
    auto& pm = audioProcessor.getPresetManager();
    const auto defaultDir = pm.getSuggestedSaveDirectory();
    const auto currentName = pm.getCurrentPresetName();
    const auto suggestedFile = defaultDir.getChildFile (
        (currentName.isNotEmpty() ? currentName : juce::String ("New Preset")) + ".xml");

    fileChooser = std::make_unique<juce::FileChooser> (
        "Save Modenfeld '82 Preset",
        suggestedFile,
        "*.xml");

    constexpr int chooserFlags = juce::FileBrowserComponent::saveMode
                               | juce::FileBrowserComponent::canSelectFiles
                               | juce::FileBrowserComponent::warnAboutOverwriting;

    juce::Component::SafePointer<Modenfeld82AudioProcessorEditor> safeThis (this);
    fileChooser->launchAsync (chooserFlags, [safeThis] (const juce::FileChooser& fc)
    {
        if (safeThis == nullptr)
            return;

        const auto chosen = fc.getResult();
        if (chosen != juce::File())
        {
            safeThis->audioProcessor.saveCurrentPresetToFile (chosen);
            safeThis->updatePresetButtonText();
        }
    });
}

void Modenfeld82AudioProcessorEditor::openPresetMenu()
{
    auto& pm = audioProcessor.getPresetManager();
    pm.rescan();

    static constexpr int kActionSaveAs         = 1;
    static constexpr int kActionOpenFolder     = 2;
    static constexpr int kActionRescan         = 3;
    static constexpr int kActionRestoreFactory = 4;
    static constexpr int kPresetIdBase         = 100;

    juce::PopupMenu menu;
    pm.populatePopupMenu (menu, kPresetIdBase);

    if (pm.getNumPresets() == 0)
        menu.addItem (-1, "(No XML presets found)", false, false);

    menu.addSeparator();
    menu.addItem (kActionSaveAs,         "Save Preset As...");
    menu.addItem (kActionOpenFolder,     "Open Preset Folder");
    menu.addItem (kActionRescan,         "Rescan Presets");
    menu.addItem (kActionRestoreFactory, "Restore Factory Presets");

    juce::Component::SafePointer<Modenfeld82AudioProcessorEditor> safeThis (this);
    auto options = juce::PopupMenu::Options()
        .withTargetComponent (&presetNameBtn)
        .withMinimumWidth (std::max (190, presetNameBtn.getWidth()));

    menu.showMenuAsync (options, [safeThis] (int result)
    {
        if (safeThis == nullptr || result <= 0)
            return;

        if (result >= kPresetIdBase)
        {
            safeThis->selectPreset (result - kPresetIdBase);
        }
        else if (result == kActionSaveAs)
        {
            safeThis->showSavePresetDialog();
        }
        else if (result == kActionOpenFolder)
        {
            safeThis->openPresetFolder();
        }
        else if (result == kActionRescan)
        {
            safeThis->audioProcessor.getPresetManager().rescan();
            safeThis->updatePresetButtonText();
        }
        else if (result == kActionRestoreFactory)
        {
            safeThis->audioProcessor.getPresetManager().restoreFactoryPresets();
            safeThis->updatePresetButtonText();
        }
    });
}

//==============================================================================
void Modenfeld82AudioProcessorEditor::drawRackEar (juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xFF1A1E24), area.getX(), area.getY(),
                                             juce::Colour (0xFF121519), area.getRight(), area.getBottom(), false));
    g.fillRect (area);

    g.setColour (juce::Colour (0xFF2E343C));
    g.drawVerticalLine (static_cast<int> (area.getX() < 50.0f ? area.getRight() - 1.0f : area.getX()),
                        area.getY(), area.getBottom());

    for (float cy : { 58.0f, area.getHeight() - 58.0f })
    {
        const float cx = area.getCentreX();
        const float slotW = 14.0f;
        const float slotH = 8.0f;

        g.setColour (juce::Colour (0xFF07080A));
        g.fillRoundedRectangle (cx - slotW * 0.5f, cy - slotH * 0.5f, slotW, slotH, 4.0f);
        g.setColour (juce::Colour (0xFF39404A));
        g.drawRoundedRectangle (cx - slotW * 0.5f, cy - slotH * 0.5f, slotW, slotH, 4.0f, 1.0f);

        const float screwR = 6.2f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xFF474E57), cx - screwR, cy - screwR,
                                                 juce::Colour (0xFF1A1E24), cx + screwR, cy + screwR, false));
        g.fillEllipse (cx - screwR, cy - screwR, screwR * 2.0f, screwR * 2.0f);
        g.setColour (juce::Colour (0xFF0D0F12));
        g.drawEllipse (cx - screwR, cy - screwR, screwR * 2.0f, screwR * 2.0f, 1.0f);

        g.setColour (juce::Colour (0xFF0F1216));
        g.drawLine (cx - 3.6f, cy - 1.5f, cx + 3.6f, cy + 1.5f, 1.4f);
    }
}

void Modenfeld82AudioProcessorEditor::drawSectionHeader (juce::Graphics& g,
                                                        juce::Rectangle<int> area,
                                                        const juce::String& text) const
{
    g.setColour (QrsUi::Palette::silkWhite.withAlpha (0.86f));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (text, area, juce::Justification::centredLeft, false);

    g.setColour (QrsUi::Palette::panelDivider.withAlpha (0.75f));
    g.drawHorizontalLine (area.getBottom() - 1,
                          static_cast<float> (area.getX()),
                          static_cast<float> (area.getRight()));
}

void Modenfeld82AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (QrsUi::Palette::chassisBot);
}

void Modenfeld82AudioProcessorEditor::paintFaceplate (juce::Graphics& g) const
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f,
                                                static_cast<float> (kBaseWidth),
                                                static_cast<float> (kBaseHeight));

    // 1. Main anodized dark charcoal aluminum rack faceplate
    g.setGradientFill (juce::ColourGradient (QrsUi::Palette::chassisTop, 0.0f, 0.0f,
                                             QrsUi::Palette::chassisBot, 0.0f, bounds.getHeight(), false));
    g.fillRect (bounds);

    g.setColour (juce::Colours::white.withAlpha (0.015f));
    for (int y = 4; y < kBaseHeight; y += 4)
        g.drawHorizontalLine (y, 26.0f, static_cast<float> (kBaseWidth - 26));

    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine (0, 26.0f, static_cast<float> (kBaseWidth - 26));
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawHorizontalLine (kBaseHeight - 1, 26.0f, static_cast<float> (kBaseWidth - 26));

    // 2. Left & Right 19" Rack Ears
    drawRackEar (g, { 0.0f, 0.0f, 26.0f, bounds.getHeight() });
    drawRackEar (g, { bounds.getWidth() - 26.0f, 0.0f, 26.0f, bounds.getHeight() });

    // 3. Top Telemetry Bay recessed frame
    const auto telemetryRect = juce::Rectangle<float> (292.0f, 14.0f, 654.0f, 118.0f);
    g.setColour (juce::Colour (0xFF13161A));
    g.fillRoundedRectangle (telemetryRect, 5.0f);
    g.setColour (QrsUi::Palette::displayBezel);
    g.drawRoundedRectangle (telemetryRect.reduced (0.5f), 5.0f, 1.2f);

    // 4. Left Manufacturer & Model Brand Plate
    {
        g.setColour (QrsUi::Palette::silkWhite);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText ("HABA THE JUT", 36, 13, 246, 14, juce::Justification::centredLeft, false);

        g.setColour (QrsUi::Palette::ledAmberLit);
        g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
        g.drawText ("MODENFELD '82", 36, 27, 246, 25, juce::Justification::centredLeft, false);

        g.setColour (QrsUi::Palette::knobRedAccent);
        g.fillRect (36.0f, 54.0f, 246.0f, 2.0f);

        g.setColour (QrsUi::Palette::silkMuted);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText ("ROOM SIMULATOR", 36, 58, 246, 15, juce::Justification::centredLeft, false);

        g.setColour (QrsUi::Palette::silkMuted.withAlpha (0.85f));
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText ("PRESETS", 36, 79, 246, 13, juce::Justification::centredLeft, false);
    }

    // 5. Horizontal Rack Strip Divider
    g.setColour (juce::Colour (0xFF0F1216));
    g.drawHorizontalLine (141, 34.0f, 946.0f);
    g.setColour (QrsUi::Palette::panelDivider.withAlpha (0.65f));
    g.drawHorizontalLine (142, 34.0f, 946.0f);

    // 6. Symmetrical 4-Bay Two-Row Studio Rack Control Matrix:
    //    Bay 1 (146px): INPUT & MODE  (IN meter | INPUT, VINTAGE '82, FREEZE)
    //    Bay 2  (98px): EARLY REFL    (1ST DELAY / ER LVL)
    //    Bay 3 (504px): REVERB        (Row 1: PRE-DELAY, ROOM SIZE, DECAY, WIDTH, DEPTH
    //                                  Row 2: RVB LVL | RT60: LOW MULT, LOW FREQ, HIGH MULT, HIGH FREQ)
    //    Bay 4 (146px): OUTPUT        (LOCK | DRY/WET, OUTPUT | OUT meter)
    const std::array<juce::Rectangle<float>, 4> bayRects {{
        {  34.0f, 150.0f, 146.0f, 272.0f }, // Bay 1: Input & Mode
        { 186.0f, 150.0f,  98.0f, 272.0f }, // Bay 2: Early Reflections (1 col x 2 rows)
        { 290.0f, 150.0f, 504.0f, 272.0f }, // Bay 3: Reverb (5 cols x 2 rows)
        { 800.0f, 150.0f, 146.0f, 272.0f }  // Bay 4: Output
    }};

    for (const auto& r : bayRects)
    {
        g.setColour (QrsUi::Palette::sectionBg.withAlpha (0.72f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (QrsUi::Palette::panelDivider.withAlpha (0.55f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    }

    drawSectionHeader (g, {  42, 154, 130, 17 }, "INPUT & MODE");
    drawSectionHeader (g, { 192, 154,  86, 17 }, "EARLY REFL");
    drawSectionHeader (g, { 298, 154, 488, 17 }, "REVERB");
    drawSectionHeader (g, { 808, 154, 130, 17 }, "OUTPUT");

    // Subtle internal structure guides inside ER & REVERB blocks
    g.setColour (QrsUi::Palette::panelDivider.withAlpha (0.38f));
    g.drawHorizontalLine (288, 194.0f, 276.0f); // ER row divider
    g.drawHorizontalLine (288, 298.0f, 786.0f); // REVERB row divider
    g.drawVerticalLine   (393, 294.0f, 414.0f); // Separates RVB LVL from RT60

    g.setColour (QrsUi::Palette::silkWhite.withAlpha (0.75f));
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.drawText ("RT60", 400, 292, 80, 14, juce::Justification::centredLeft, false);
}

void Modenfeld82AudioProcessorEditor::layoutFaceplate()
{
    // External XML Preset Bar: [<] [Preset Selector] [>] [SAVE] (x: 36..282)
    prevPresetBtn.setBounds ( 36, 95,  26, 30);
    presetNameBtn.setBounds ( 65, 95, 142, 30);
    nextPresetBtn.setBounds (210, 95,  26, 30);
    savePresetBtn.setBounds (239, 95,  43, 30);

    // Telemetry Display Bay (inside x: 292..946, y: 14..132)
    // Order matches Row 1 knobs directly below: PRE-DELAY -> ROOM SIZE -> DECAY
    preDelayLed.setBounds    (302,  24, 116, 98);
    roomSizeLed.setBounds    (428,  24, 144, 98);
    decayTimeLed.setBounds   (582,  24, 116, 98);
    contourDisplay.setBounds (708,  22, 228, 76);
    depthBusLeds.setBounds   (708, 102, 228, 22);

    // Bay 1: INPUT & MODE (x: 34..180)
    inputMeter.setBounds    (40, 176, 26, 238);
    inputKnob->setBounds    (78, 175, 94, 104);
    vintageButton.setBounds (76, 296, 98,  54);
    freezeButton.setBounds  (76, 358, 98,  56);

    // Bay 2: EARLY REFLECTIONS (x: 186..284)
    firstReflDlyKnob->setBounds (189, 175, 92, 104);
    firstReflLvlKnob->setBounds (189, 310, 92, 104);

    // Bay 3: REVERB — 5x2 Grid (x: 290..794)
    // Row 1: PRE-DELAY, ROOM SIZE, DECAY, WIDTH, DEPTH
    preDelayKnob->setBounds     (296, 175, 95, 104);
    roomSizeKnob->setBounds     (395, 175, 95, 104);
    decayTimeKnob->setBounds    (494, 175, 95, 104);
    widthKnob->setBounds        (593, 175, 95, 104);
    depthSpreadKnob->setBounds  (692, 175, 95, 104);

    // Row 2: RVB LVL | RT60 (LOW MULT, LOW FREQ, HIGH MULT, HIGH FREQ)
    reverbLvlKnob->setBounds    (296, 310, 95, 104);
    lowMultKnob->setBounds      (395, 310, 95, 104);
    lowFreqKnob->setBounds      (494, 310, 95, 104);
    highMultKnob->setBounds     (593, 310, 95, 104);
    highFreqKnob->setBounds     (692, 310, 95, 104);

    // Bay 4: OUTPUT (x: 800..946)
    mixLockBtn.setBounds        (886, 152, 54,  17);
    mixKnob->setBounds          (806, 175, 94, 104);
    outputKnob->setBounds       (806, 310, 94, 104);
    outputMeter.setBounds       (914, 176, 26, 238);
}

void Modenfeld82AudioProcessorEditor::resized()
{
    const float sx = static_cast<float> (getWidth())  / static_cast<float> (kBaseWidth);
    const float sy = static_cast<float> (getHeight()) / static_cast<float> (kBaseHeight);
    const float scale = std::min (sx, sy);

    const float scaledW = static_cast<float> (kBaseWidth)  * scale;
    const float scaledH = static_cast<float> (kBaseHeight) * scale;
    const float offsetX = (static_cast<float> (getWidth())  - scaledW) * 0.5f;
    const float offsetY = (static_cast<float> (getHeight()) - scaledH) * 0.5f;

    faceplate.setTransform (juce::AffineTransform::scale (scale).translated (offsetX, offsetY));
}
