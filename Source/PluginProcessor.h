/*
  ==============================================================================

    PluginProcessor.h
    Modenfeld '82 — Quantec Room Simulator (1982) inspired reverb plugin
    with 3-plane stage depth inputs (Near 1/2, Mid 3/4, Far 5/6).
    Manufacturer: Haba the Jut

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "QrsParameters.h"
#include "QrsDsp.h"

//==============================================================================
class Modenfeld82AudioProcessor  : public juce::AudioProcessor
{
public:
    //==============================================================================
    Modenfeld82AudioProcessor();
    ~Modenfeld82AudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    QrsParams::PresetManager& getPresetManager() noexcept   { return presetManager; }
    bool loadPresetByIndex (int index);
    bool saveCurrentPresetToFile (const juce::File& file);

    bool isMixLocked() const noexcept  { return mixLocked.load (std::memory_order_relaxed); }
    void setMixLocked (bool locked) noexcept { mixLocked.store (locked, std::memory_order_relaxed); }

    float consumeInputPeak() noexcept              { return engine.consumeInputPeak(); }
    float consumeOutputPeak() noexcept             { return engine.consumeOutputPeak(); }
    float consumePlanePeak (int planeIdx) noexcept { return engine.consumePlanePeak (planeIdx); }

private:
    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;
    QrsParams::PresetManager presetManager;
    QrsDsp::QrsReverbEngine engine;
    std::atomic<bool> mixLocked { false };

    // Raw atomic parameter pointers for zero-overhead real-time reads
    std::atomic<float>* pRoomSize       = nullptr;
    std::atomic<float>* pDecayTime      = nullptr;
    std::atomic<float>* pPreDelay       = nullptr;
    std::atomic<float>* pFirstReflDelay = nullptr;
    std::atomic<float>* pFirstReflLevel = nullptr;
    std::atomic<float>* pReverbLevel    = nullptr;
    std::atomic<float>* pLowMult        = nullptr;
    std::atomic<float>* pLowFreq        = nullptr;
    std::atomic<float>* pHighMult       = nullptr;
    std::atomic<float>* pHighFreq       = nullptr;
    std::atomic<float>* pVintageMode    = nullptr;
    std::atomic<float>* pFreeze         = nullptr;
    std::atomic<float>* pInputGain      = nullptr;
    std::atomic<float>* pStereoWidth    = nullptr;
    std::atomic<float>* pDepthSpread    = nullptr;
    std::atomic<float>* pMix            = nullptr;
    std::atomic<float>* pOutputGain     = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Modenfeld82AudioProcessor)
};
