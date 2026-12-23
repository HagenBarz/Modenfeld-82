/*
  ==============================================================================

    PluginProcessor.cpp
    Modenfeld '82 — Quantec Room Simulator (1982) inspired reverb plugin
    with 3-plane stage depth inputs (Near 1/2, Mid 3/4, Far 5/6).
    Manufacturer: Haba the Jut

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
Modenfeld82AudioProcessor::Modenfeld82AudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Front In", juce::AudioChannelSet::stereo(), true)
                       .withInput  ("Mid-1 In", juce::AudioChannelSet::stereo(), true)
                       .withInput  ("Mid-2 In", juce::AudioChannelSet::stereo(), true)
                       .withInput  ("Far In",   juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output",   juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
#else
     :
#endif
       apvts (*this, nullptr, "MODENFELD82_STATE", QrsParams::createParameterLayout())
{
    pRoomSize       = apvts.getRawParameterValue (QrsParams::roomSize);
    pDecayTime      = apvts.getRawParameterValue (QrsParams::decayTime);
    pPreDelay       = apvts.getRawParameterValue (QrsParams::preDelay);
    pFirstReflDelay = apvts.getRawParameterValue (QrsParams::firstReflDelay);
    pFirstReflLevel = apvts.getRawParameterValue (QrsParams::firstReflLevel);
    pReverbLevel    = apvts.getRawParameterValue (QrsParams::reverbLevel);
    pLowMult        = apvts.getRawParameterValue (QrsParams::lowMult);
    pLowFreq        = apvts.getRawParameterValue (QrsParams::lowFreq);
    pHighMult       = apvts.getRawParameterValue (QrsParams::highMult);
    pHighFreq       = apvts.getRawParameterValue (QrsParams::highFreq);
    pVintageMode    = apvts.getRawParameterValue (QrsParams::vintageMode);
    pFreeze         = apvts.getRawParameterValue (QrsParams::freeze);
    pInputGain      = apvts.getRawParameterValue (QrsParams::inputGain);
    pStereoWidth    = apvts.getRawParameterValue (QrsParams::stereoWidth);
    pDepthSpread    = apvts.getRawParameterValue (QrsParams::depthSpread);
    pMix            = apvts.getRawParameterValue (QrsParams::mix);
    pOutputGain     = apvts.getRawParameterValue (QrsParams::outputGain);

    // Initialize external XML preset folder (~/.config/Haba the Jut/Modenfeld '82/Presets)
    presetManager.initialize();
}

Modenfeld82AudioProcessor::~Modenfeld82AudioProcessor()
{
}

//==============================================================================
const juce::String Modenfeld82AudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool Modenfeld82AudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool Modenfeld82AudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool Modenfeld82AudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double Modenfeld82AudioProcessor::getTailLengthSeconds() const
{
    if (pFreeze != nullptr && pFreeze->load() > 0.5f)
        return 100.0;

    if (pDecayTime != nullptr && pLowMult != nullptr && pHighMult != nullptr)
    {
        const float d = pDecayTime->load();
        const float maxMult = std::max ({ 1.0f, pLowMult->load(), pHighMult->load() });
        return static_cast<double> (std::min (100.0f, d * maxMult));
    }

    return 5.0;
}

int Modenfeld82AudioProcessor::getNumPrograms()
{
    return std::max (1, presetManager.getNumPresets());
}

int Modenfeld82AudioProcessor::getCurrentProgram()
{
    return std::max (0, presetManager.getCurrentPresetIndex());
}

void Modenfeld82AudioProcessor::setCurrentProgram (int index)
{
    loadPresetByIndex (index);
}

const juce::String Modenfeld82AudioProcessor::getProgramName (int index)
{
    return presetManager.getPresetDisplayPath (index);
}

void Modenfeld82AudioProcessor::changeProgramName (int /*index*/, const juce::String& /*newName*/)
{
}

bool Modenfeld82AudioProcessor::loadPresetByIndex (int index)
{
    return presetManager.loadPresetByIndex (apvts, index, isMixLocked());
}

bool Modenfeld82AudioProcessor::saveCurrentPresetToFile (const juce::File& file)
{
    return presetManager.savePresetToFile (apvts, file);
}

//==============================================================================
void Modenfeld82AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

void Modenfeld82AudioProcessor::releaseResources()
{
    engine.reset();
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool Modenfeld82AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn  = layouts.getMainInputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono()
     && mainOut != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (mainIn != mainOut
     && ! (mainIn == juce::AudioChannelSet::mono() && mainOut == juce::AudioChannelSet::stereo()))
        return false;

    // Optional Mid In (Bus 1) and Far In (Bus 2): allow stereo, mono, or disabled
    for (int busIdx = 1; busIdx < layouts.inputBuses.size(); ++busIdx)
    {
        const auto busSet = layouts.getChannelSet (true, busIdx);
        if (! busSet.isDisabled()
         && busSet != juce::AudioChannelSet::mono()
         && busSet != juce::AudioChannelSet::stereo())
            return false;
    }
   #endif

    return true;
  #endif
}
#endif

void Modenfeld82AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    auto outBus = getBusBuffer (buffer, false, 0);

    std::array<const float*, QrsDsp::QrsReverbEngine::kNumDepthPlanes> planeInL {};
    std::array<const float*, QrsDsp::QrsReverbEngine::kNumDepthPlanes> planeInR {};

    const int numInBuses = std::min (getBusCount (true), QrsDsp::QrsReverbEngine::kNumDepthPlanes);
    for (int busIdx = 0; busIdx < numInBuses; ++busIdx)
    {
        if (busIdx == 0 || getBus (true, busIdx)->isEnabled())
        {
            auto inBus = getBusBuffer (buffer, true, busIdx);
            if (inBus.getNumChannels() > 0)
            {
                planeInL[static_cast<size_t> (busIdx)] = inBus.getReadPointer (0);
                planeInR[static_cast<size_t> (busIdx)] = (inBus.getNumChannels() > 1)
                                                         ? inBus.getReadPointer (1)
                                                         : planeInL[static_cast<size_t> (busIdx)];
            }
        }
    }

    if (planeInL[0] == nullptr)
    {
        outBus.clear();
        return;
    }

    QrsDsp::ParametersSnapshot snap;
    snap.roomSize       = pRoomSize->load();
    snap.decayTime      = pDecayTime->load();
    snap.preDelayMs     = pPreDelay->load();
    snap.firstReflMs    = pFirstReflDelay->load();
    snap.firstReflLevel = QrsParams::levelDbToLinear (pFirstReflLevel->load());
    snap.reverbLevel    = QrsParams::levelDbToLinear (pReverbLevel->load());
    snap.lowMult        = pLowMult->load();
    snap.lowFreqHz      = pLowFreq->load();
    snap.highMult       = pHighMult->load();
    snap.highFreqHz     = pHighFreq->load();
    snap.vintageMode    = pVintageMode->load() > 0.5f;
    snap.freeze         = pFreeze->load() > 0.5f;
    snap.inputGainDb    = pInputGain->load();
    snap.stereoWidth01  = pStereoWidth->load() * 0.01f;
    snap.depthSpread01  = pDepthSpread->load() * 0.01f;
    snap.mix01          = pMix->load() * 0.01f;
    snap.outputGainDb   = pOutputGain->load();

    engine.processBlock4Plane (outBus, planeInL, planeInR, numSamples, snap);
}

//==============================================================================
bool Modenfeld82AudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* Modenfeld82AudioProcessor::createEditor()
{
    return new Modenfeld82AudioProcessorEditor (*this);
}

//==============================================================================
void Modenfeld82AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetPath", presetManager.getCurrentPresetRelativePath(), nullptr);
    state.setProperty ("programIndex", getCurrentProgram(), nullptr);
    state.setProperty ("mixLocked", isMixLocked(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void Modenfeld82AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto relPath = tree.getProperty ("presetPath", juce::String()).toString();
            const int fallbackIdx = static_cast<int> (tree.getProperty ("programIndex", 0));
            setMixLocked (static_cast<bool> (tree.getProperty ("mixLocked", false)));
            apvts.replaceState (tree);
            presetManager.setCurrentPresetByRelativePath (relPath, fallbackIdx);
        }
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Modenfeld82AudioProcessor();
}
