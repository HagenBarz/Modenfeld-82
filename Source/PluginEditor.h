/*
  ==============================================================================

    PluginEditor.h
    Proportionally resizable 1982 German 2U rack faceplate UI for
    Modenfeld '82 (Haba the Jut).

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "QrsLookAndFeel.h"

//==============================================================================
class Modenfeld82AudioProcessorEditor  : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    static constexpr int kBaseWidth  = 980;
    static constexpr int kBaseHeight = 436;

    explicit Modenfeld82AudioProcessorEditor (Modenfeld82AudioProcessor&);
    ~Modenfeld82AudioProcessorEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // Inner vector faceplate container scaled proportionally via AffineTransform
    class FaceplateCanvas : public juce::Component
    {
    public:
        explicit FaceplateCanvas (Modenfeld82AudioProcessorEditor& o) : owner (o) {}
        void paint (juce::Graphics& g) override { owner.paintFaceplate (g); }
    private:
        Modenfeld82AudioProcessorEditor& owner;
    };

    void paintFaceplate (juce::Graphics& g) const;
    void layoutFaceplate();

    void timerCallback() override;
    void updateDisplays();
    void updatePresetButtonText();
    void selectPreset (int index);
    void stepPreset (int delta);
    void openPresetMenu();
    void showSavePresetDialog();
    void openPresetFolder();

    void drawRackEar (juce::Graphics& g, juce::Rectangle<float> area) const;
    void drawSectionHeader (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text) const;

    //==============================================================================
    Modenfeld82AudioProcessor& audioProcessor;
    QrsUi::QrsRackLookAndFeel rackLookAndFeel;
    FaceplateCanvas faceplate { *this };
    juce::TooltipWindow tooltipWindow { this, 500 };

    // Telemetry Display Bay
    QrsUi::SevenSegmentDisplay preDelayLed  { "PRE-DLY  [MS]",   5 };
    QrsUi::SevenSegmentDisplay roomSizeLed  { "ROOM SIZE  [m3]", 6 };
    QrsUi::SevenSegmentDisplay decayTimeLed { "DECAY  [SEC]",    5 };
    QrsUi::DecayContourDisplay contourDisplay;
    QrsUi::DepthBusLeds        depthBusLeds;

    // External XML Preset Bar (< [Preset Selector v] > [SAVE])
    QrsUi::PresetStepButton     prevPresetBtn { false };
    QrsUi::PresetStepButton     nextPresetBtn { true };
    QrsUi::PresetSelectorButton presetNameBtn;
    QrsUi::RackActionButton     savePresetBtn { "SAVE" };
    std::unique_ptr<juce::FileChooser> fileChooser;

    // Peak Meters
    QrsUi::LedPeakMeter inputMeter  { "IN" };
    QrsUi::LedPeakMeter outputMeter { "OUT" };

    // Illuminated Tactile Pushbuttons
    QrsUi::RackPushButton vintageButton {
        "VINTAGE '82",
        QrsUi::Palette::ledAmberLit,
        QrsUi::Palette::ledAmberGlow,
        QrsUi::Palette::ledGreenLit,
        "MODERN 64B",
        "32.8k / 12B"
    };
    QrsUi::RackPushButton freezeButton {
        "FREEZE",
        QrsUi::Palette::ledRedLit,
        QrsUi::Palette::ledRedGlow,
        QrsUi::Palette::ledRedUnlit,
        "OFF",
        "HOLD"
    };
    QrsUi::RackMiniToggleButton mixLockBtn { "LOCK", QrsUi::Palette::ledAmberLit };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> vintageAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAttachment;

    // Rotary Controls (15 knobs, symmetrical 2-row studio rack grid)
    std::unique_ptr<QrsUi::RackKnobControl> inputKnob;
    std::unique_ptr<QrsUi::RackKnobControl> firstReflDlyKnob;
    std::unique_ptr<QrsUi::RackKnobControl> firstReflLvlKnob;
    std::unique_ptr<QrsUi::RackKnobControl> preDelayKnob;
    std::unique_ptr<QrsUi::RackKnobControl> roomSizeKnob;
    std::unique_ptr<QrsUi::RackKnobControl> decayTimeKnob;
    std::unique_ptr<QrsUi::RackKnobControl> widthKnob;
    std::unique_ptr<QrsUi::RackKnobControl> depthSpreadKnob;
    std::unique_ptr<QrsUi::RackKnobControl> reverbLvlKnob;
    std::unique_ptr<QrsUi::RackKnobControl> lowMultKnob;
    std::unique_ptr<QrsUi::RackKnobControl> lowFreqKnob;
    std::unique_ptr<QrsUi::RackKnobControl> highMultKnob;
    std::unique_ptr<QrsUi::RackKnobControl> highFreqKnob;
    std::unique_ptr<QrsUi::RackKnobControl> mixKnob;
    std::unique_ptr<QrsUi::RackKnobControl> outputKnob;

    std::vector<QrsUi::RackKnobControl*> allKnobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Modenfeld82AudioProcessorEditor)
};
