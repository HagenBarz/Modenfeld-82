/*
  ==============================================================================

    QrsParameters.h
    Parameter definitions, formatting helpers, and external XML PresetManager
    for Modenfeld '82 (Haba the Jut).

    External preset storage (XDG-compliant via JUCE userApplicationDataDirectory):
      Linux:   ~/.config/Haba the Jut/Modenfeld '82/Presets/
      macOS:   ~/Library/Application Support/Haba the Jut/Modenfeld '82/Presets/
      Windows: %APPDATA%\Haba the Jut\Modenfeld '82\Presets\

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <vector>

namespace QrsParams
{
    // Parameter IDs
    inline constexpr const char* roomSize       = "roomSize";
    inline constexpr const char* decayTime      = "decayTime";
    inline constexpr const char* preDelay       = "preDelay";
    inline constexpr const char* firstReflDelay = "firstReflDelay";
    inline constexpr const char* firstReflLevel = "firstReflLevel"; // dB (-48..-inf .. 0 dB)
    inline constexpr const char* reverbLevel    = "reverbLevel";    // dB (-48..-inf .. 0 dB)
    inline constexpr const char* lowMult        = "lowMult";
    inline constexpr const char* lowFreq        = "lowFreq";
    inline constexpr const char* highMult       = "highMult";
    inline constexpr const char* highFreq       = "highFreq";
    inline constexpr const char* vintageMode    = "vintageMode";
    inline constexpr const char* freeze         = "freeze";
    inline constexpr const char* inputGain      = "inputGain";
    inline constexpr const char* stereoWidth    = "stereoWidth";
    inline constexpr const char* depthSpread    = "depthSpread";    // 0..100% (Near/Mid/Far depth contrast)
    inline constexpr const char* mix            = "mix";
    inline constexpr const char* outputGain     = "outputGain";

    // Persistent musical parameters saved to XML presets (excludes transient Freeze hold)
    inline constexpr std::array<const char*, 16> kPresetParams = {
        roomSize, decayTime, preDelay, firstReflDelay, firstReflLevel, reverbLevel,
        lowMult, lowFreq, highMult, highFreq,
        vintageMode, inputGain, stereoWidth, depthSpread, mix, outputGain
    };

    inline constexpr float kMinusInfDb = -48.0f;

    inline float levelDbToLinear (float db) noexcept
    {
        if (db <= kMinusInfDb + 0.25f)
            return 0.0f;
        return juce::Decibels::decibelsToGain (db);
    }

    inline juce::String formatLevelDb (float db)
    {
        if (db <= kMinusInfDb + 0.25f)
            return "-inf dB";
        return juce::String (db, 1) + " dB";
    }

    // True logarithmic NormalisableRange helper
    inline juce::NormalisableRange<float> makeLogRange (float minVal, float maxVal, float step = 0.0f)
    {
        const float logMin = std::log (minVal);
        const float logMax = std::log (maxVal);

        return juce::NormalisableRange<float> (
            minVal,
            maxVal,
            [logMin, logMax, minVal, maxVal] (float /*start*/, float /*end*/, float proportion)
            {
                const float p = juce::jlimit (0.0f, 1.0f, proportion);
                return juce::jlimit (minVal, maxVal, std::exp (logMin + p * (logMax - logMin)));
            },
            [logMin, logMax] (float /*start*/, float /*end*/, float value)
            {
                const float clamped = std::max (value, 1.0e-6f);
                return juce::jlimit (0.0f, 1.0f, (std::log (clamped) - logMin) / (logMax - logMin));
            },
            [step, minVal, maxVal] (float /*start*/, float /*end*/, float value)
            {
                if (step > 0.0f)
                    value = std::round (value / step) * step;
                return juce::jlimit (minVal, maxVal, value);
            }
        );
    }

    inline juce::String formatRoomSize (float m3)
    {
        if (m3 < 10.0f)
            return juce::String (m3, 1) + " m3";
        if (m3 < 1000.0f)
            return juce::String (juce::roundToInt (m3)) + " m3";
        if (m3 < 10000.0f)
            return juce::String (m3 / 1000.0f, 2) + "k m3";
        return juce::String (m3 / 1000.0f, 1) + "k m3";
    }

    inline juce::String formatDecay (float sec)
    {
        if (sec < 10.0f)
            return juce::String (sec, 2) + " s";
        return juce::String (sec, 1) + " s";
    }

    inline juce::String formatFreq (float hz)
    {
        if (hz >= 1000.0f)
            return juce::String (hz / 1000.0f, 2) + " kHz";
        return juce::String (juce::roundToInt (hz)) + " Hz";
    }

    inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

        // Early Reflections & Pre-Delay
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { firstReflDelay, 1 }, "1st Refl. Delay",
            juce::NormalisableRange<float> (0.0f, 150.0f, 0.1f, 0.50f), 14.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (v, 1) + " ms"; })));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { firstReflLevel, 2 }, "1st Refl. Level",
            juce::NormalisableRange<float> (kMinusInfDb, 0.0f, 0.1f, 2.0f), -5.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return formatLevelDb (v); })));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { preDelay, 1 }, "Pre-Delay",
            juce::NormalisableRange<float> (0.0f, 250.0f, 0.1f, 0.45f), 22.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (v, 1) + " ms"; })));

        // Core Room Field
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { roomSize, 1 }, "Room Size",
            makeLogRange (1.0f, 100000.0f), 12000.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return formatRoomSize (v); })));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { decayTime, 1 }, "Decay Time",
            makeLogRange (0.10f, 100.0f), 2.30f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return formatDecay (v); })));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { stereoWidth, 1 }, "Stereo Width",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 100.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })));

        // Independent Reverb Tail Level (authentic 1982 QRS dB control)
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { reverbLevel, 1 }, "Reverb Level",
            juce::NormalisableRange<float> (kMinusInfDb, 0.0f, 0.1f, 2.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return formatLevelDb (v); })));

        // 3-Plane Stage Depth Contrast (controls Near / Mid / Far separation)
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { depthSpread, 1 }, "Stage Depth",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 75.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })));

        // 3-Band Decay Contour (QRS signature)
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { lowMult, 1 }, "Low Multiply",
            makeLogRange (0.25f, 4.0f), 1.35f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (v, 2) + "x"; })));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { lowFreq, 1 }, "Low Crossover",
            makeLogRange (60.0f, 1000.0f), 250.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return formatFreq (v); })));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { highMult, 1 }, "High Multiply",
            makeLogRange (0.10f, 2.0f), 0.55f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (v, 2) + "x"; })));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { highFreq, 1 }, "High Crossover",
            makeLogRange (1000.0f, 12000.0f), 4200.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return formatFreq (v); })));

        // Mode & Freeze
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { vintageMode, 1 }, "Vintage '82 Mode", true));

        params.push_back (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { freeze, 1 }, "Freeze", false));

        // Input / Mix / Output
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { inputGain, 1 }, "Input Level",
            juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return (v >= 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; })));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { mix, 1 }, "Dry / Wet",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 35.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { outputGain, 1 }, "Output Level",
            juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return (v >= 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; })));

        return { params.begin(), params.end() };
    }

    //==========================================================================
    struct FactoryPreset
    {
        const char* category;
        const char* name;
        float roomSize;
        float decayTime;
        float preDelay;
        float firstReflDelay;
        float firstReflLevelDb;
        float reverbLevelDb;
        float lowMult;
        float lowFreq;
        float highMult;
        float highFreq;
        bool  vintageMode;
        float inputGain;
        float stereoWidth;
        float depthSpread;
        float mix;
        float outputGain;
    };

    //==========================================================================
    // External XML Preset Manager (established Haba the Jut preset architecture)
    // Storage: ~/.config/Haba the Jut/Modenfeld '82/Presets/
    class PresetManager
    {
    public:
        static constexpr size_t kNumFactoryPresets = 17;
        static constexpr const char* kXmlRootTag   = "Modenfeld82Preset";
        static constexpr const char* kPluginTitle  = "Modenfeld '82";
        static constexpr const char* kCompanyDir   = "Haba the Jut";
        static constexpr const char* kPluginDir    = "Modenfeld '82";
        static constexpr const char* kPresetsDir   = "Presets";
        static constexpr int kFormatVersion        = 2;

        struct PresetEntry
        {
            juce::File file;
            juce::String name;         // Filename without ".xml"
            juce::String relativePath; // e.g. "Halls & Cathedrals/Concert Hall 82"
        };

        struct FolderNode
        {
            juce::String name;
            std::vector<FolderNode> subFolders;
            std::vector<int> presetIndices;
        };

        static juce::File getPluginDataDirectory()
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                .getChildFile (kCompanyDir)
                .getChildFile (kPluginDir);
        }

        static juce::File getPresetsRootDirectory()
        {
            return getPluginDataDirectory().getChildFile (kPresetsDir);
        }

        static juce::File getUserPresetsDirectory()
        {
            return getPresetsRootDirectory().getChildFile ("User");
        }

        static const std::array<FactoryPreset, kNumFactoryPresets>& getFactoryPresets() noexcept
        {
            static const std::array<FactoryPreset, kNumFactoryPresets> presets {{
                // Category,             Name,                   Size(m3), Decay,  PreDly, 1stDly, 1stDb, RevDb,  LoM,   LoHz,   HiM,   HiHz,    Vint,  InDb, Wid,   Depth, Mix,  OutDb
                // Rooms & Booths
                { "Rooms & Booths",      "Pure Early Reflections",  180.0f,  0.50f,  18.0f,   6.0f,   0.0f, -48.0f, 0.85f, 260.0f, 0.55f, 4200.0f, true,  0.0f,  95.0f, 80.0f, 38.0f, 0.0f },
                { "Rooms & Booths",      "Small Wooden Box",         12.0f,  0.32f,   2.0f,   3.0f,  -1.5f,  -3.0f, 0.85f, 320.0f, 0.50f, 3600.0f, true,  1.0f,  85.0f, 65.0f, 35.0f, 0.0f },
                { "Rooms & Booths",      "Tight Broadcast",          45.0f,  0.42f,   4.0f,   5.0f,  -2.5f,  -4.5f, 0.70f, 260.0f, 0.58f, 4000.0f, true,  0.0f,  80.0f, 60.0f, 24.0f, 0.0f },
                { "Rooms & Booths",      "Vocal Studio",            380.0f,  0.95f,  28.0f,  12.0f,  -5.5f,   0.0f, 0.75f, 280.0f, 0.72f, 5500.0f, true,  0.0f,  95.0f, 70.0f, 28.0f, 0.0f },
                { "Rooms & Booths",      "Late Night Jazz Club",    520.0f,  1.05f,  10.0f,   9.0f,  -3.0f,  -1.0f, 1.25f, 280.0f, 0.48f, 3600.0f, true,  1.5f,  90.0f, 75.0f, 30.0f, 0.0f },
                { "Rooms & Booths",      "Drum Live Room",          650.0f,  0.85f,   8.0f,   6.0f,  -2.0f,  -1.5f, 1.15f, 180.0f, 0.60f, 4500.0f, true,  2.5f,  90.0f, 70.0f, 30.0f, 0.0f },

                // Chambers
                { "Chambers",            "Munich Chamber",         1200.0f,  1.35f,  12.0f,   9.0f,  -4.0f,   0.0f, 1.10f, 220.0f, 0.65f, 4800.0f, true,  0.0f, 100.0f, 75.0f, 32.0f, 0.0f },
                { "Chambers",            "Bright Studio Plate",    2400.0f,  2.00f,  20.0f,   8.0f,  -7.5f,   0.0f, 0.45f, 350.0f, 1.15f, 5000.0f, false, 0.0f, 100.0f, 65.0f, 32.0f, 0.0f },
                { "Chambers",            "Piano Recital",          3200.0f,  1.85f,  15.0f,  11.0f,  -4.5f,   0.0f, 1.25f, 210.0f, 0.68f, 5200.0f, false, 0.0f, 100.0f, 80.0f, 33.0f, 0.0f },

                // Halls & Cathedrals
                { "Halls & Cathedrals",  "Scoring Stage",          8500.0f,  2.10f,  18.0f,  16.0f,  -3.5f,   0.0f, 1.20f, 200.0f, 0.75f, 6500.0f, false, 0.0f, 100.0f, 85.0f, 34.0f, 0.0f },
                { "Halls & Cathedrals",  "Concert Hall 82",       12000.0f,  2.30f,  22.0f,  14.0f,  -5.0f,   0.0f, 1.35f, 250.0f, 0.55f, 4200.0f, true,  0.0f, 100.0f, 75.0f, 35.0f, 0.0f },
                { "Halls & Cathedrals",  "Vintage Dark Hall",     18000.0f,  3.40f,  30.0f,  18.0f,  -6.0f,   0.0f, 1.45f, 260.0f, 0.35f, 2800.0f, true,  4.0f, 100.0f, 80.0f, 40.0f, 0.0f },
                { "Halls & Cathedrals",  "Cathedral 65k",         65000.0f,  6.80f,  45.0f,  24.0f,  -7.5f,   0.0f, 1.50f, 200.0f, 0.42f, 3200.0f, true,  0.0f, 100.0f, 90.0f, 42.0f, 0.0f },

                // Creative & Ambient
                { "Creative & Ambient",  "Modern Crystal Space",  25000.0f,  5.50f,  38.0f,  22.0f,  -8.0f,   0.0f, 1.15f, 190.0f, 0.90f, 7500.0f, false, 0.0f, 100.0f, 80.0f, 45.0f, 0.0f },
                { "Creative & Ambient",  "Stone Cistern",         42000.0f,  9.50f,  75.0f,  28.0f,  -4.0f,   0.0f, 1.40f, 240.0f, 0.52f, 4000.0f, true,  0.0f, 100.0f, 85.0f, 44.0f, 0.0f },
                { "Creative & Ambient",  "Ambient Freeze Cloud",  50000.0f, 45.00f,  40.0f,  20.0f, -12.0f,   0.0f, 1.30f, 220.0f, 0.62f, 4500.0f, true,  0.0f, 100.0f, 75.0f, 55.0f, 0.0f },
                { "Creative & Ambient",  "Infinite Hangar",      100000.0f, 18.00f,  55.0f,  32.0f,  -9.0f,   0.0f, 1.65f, 180.0f, 0.48f, 3500.0f, true,  0.0f, 100.0f, 90.0f, 48.0f, 0.0f }
            }};
            return presets;
        }

        void initialize()
        {
            std::lock_guard<std::mutex> lock (mutex_);

            const auto rootDir = getPresetsRootDirectory();
            const bool hadRoot = rootDir.isDirectory();

            rootDir.createDirectory();
            getUserPresetsDirectory().createDirectory();

            rescanLocked();

            // Seed factory presets on first run OR auto-upgrade older v1 factory presets
            // (never overwrites User/ presets)
            if (! hadRoot || presets_.empty() || needsFactoryUpgradeLocked())
            {
                writeFactoryPresetsLocked();
                rescanLocked();
            }

            if (! presets_.empty())
            {
                int defIdx = findIndexByRelativePathLocked ("Halls & Cathedrals/Concert Hall 82");
                if (defIdx < 0)
                    defIdx = 0;
                currentIndex_ = defIdx;
                currentRelativePath_ = presets_[static_cast<size_t> (defIdx)].relativePath;
            }
        }

        void restoreFactoryPresets()
        {
            std::lock_guard<std::mutex> lock (mutex_);
            getPresetsRootDirectory().createDirectory();
            getUserPresetsDirectory().createDirectory();
            writeFactoryPresetsLocked();
            rescanLocked();
        }

        void rescan()
        {
            std::lock_guard<std::mutex> lock (mutex_);
            rescanLocked();
        }

        int getNumPresets() const
        {
            std::lock_guard<std::mutex> lock (mutex_);
            return static_cast<int> (presets_.size());
        }

        int getCurrentPresetIndex() const
        {
            std::lock_guard<std::mutex> lock (mutex_);
            return currentIndex_;
        }

        juce::String getCurrentPresetName() const
        {
            std::lock_guard<std::mutex> lock (mutex_);
            if (currentIndex_ >= 0 && currentIndex_ < static_cast<int> (presets_.size()))
                return presets_[static_cast<size_t> (currentIndex_)].name;
            if (currentRelativePath_.isNotEmpty())
                return currentRelativePath_.fromLastOccurrenceOf ("/", false, false);
            return "Concert Hall 82";
        }

        juce::String getCurrentPresetRelativePath() const
        {
            std::lock_guard<std::mutex> lock (mutex_);
            return currentRelativePath_;
        }

        juce::String getPresetDisplayPath (int index) const
        {
            std::lock_guard<std::mutex> lock (mutex_);
            if (index < 0 || index >= static_cast<int> (presets_.size()))
                return "Init";
            return presets_[static_cast<size_t> (index)].relativePath.replace ("/", " / ");
        }

        void setCurrentPresetByRelativePath (const juce::String& relPath, int fallbackIndex = 0)
        {
            std::lock_guard<std::mutex> lock (mutex_);
            if (relPath.isNotEmpty())
            {
                const int found = findIndexByRelativePathLocked (relPath);
                if (found >= 0)
                {
                    currentIndex_ = found;
                    currentRelativePath_ = presets_[static_cast<size_t> (found)].relativePath;
                    return;
                }
                currentIndex_ = -1;
                currentRelativePath_ = relPath;
                return;
            }

            if (! presets_.empty())
            {
                const int clamped = std::clamp (fallbackIndex, 0, static_cast<int> (presets_.size()) - 1);
                currentIndex_ = clamped;
                currentRelativePath_ = presets_[static_cast<size_t> (clamped)].relativePath;
            }
        }

        bool loadPresetByIndex (juce::AudioProcessorValueTreeState& apvts,
                                int index,
                                bool preserveMix = false)
        {
            juce::File file;
            juce::String relPath;
            {
                std::lock_guard<std::mutex> lock (mutex_);
                if (presets_.empty())
                    return false;
                const int clamped = std::clamp (index, 0, static_cast<int> (presets_.size()) - 1);
                file = presets_[static_cast<size_t> (clamped)].file;
                relPath = presets_[static_cast<size_t> (clamped)].relativePath;
                currentIndex_ = clamped;
                currentRelativePath_ = relPath;
            }

            return loadPresetFromFile (apvts, file, preserveMix);
        }

        bool loadPresetFromFile (juce::AudioProcessorValueTreeState& apvts,
                                 const juce::File& file,
                                 bool preserveMix = false)
        {
            auto xml = juce::XmlDocument::parse (file);
            if (xml == nullptr || ! xml->hasTagName (kXmlRootTag))
                return false;

            const int fmtVer = xml->getIntAttribute ("formatVersion", 1);

            std::map<juce::String, float> loadedValues;
            for (auto* child : xml->getChildWithTagNameIterator ("PARAM"))
            {
                const auto id = child->getStringAttribute ("id");
                if (id.isNotEmpty() && child->hasAttribute ("value"))
                    loadedValues[id] = static_cast<float> (child->getDoubleAttribute ("value"));
            }

            // Migrate legacy v1 percentage firstReflLevel (0..100%) to dB (-48..0 dB)
            if (fmtVer < 2)
            {
                auto it = loadedValues.find (firstReflLevel);
                if (it != loadedValues.end() && it->second > 0.0f)
                {
                    const float lin = juce::jlimit (0.0f, 1.0f, it->second * 0.01f);
                    it->second = (lin <= 0.004f) ? kMinusInfDb : juce::Decibels::gainToDecibels (lin, kMinusInfDb);
                }
            }

            for (const char* paramID : kPresetParams)
            {
                if (preserveMix && std::strcmp (paramID, mix) == 0)
                    continue;

                auto* param = apvts.getParameter (paramID);
                if (param == nullptr)
                    continue;

                const auto it = loadedValues.find (juce::String (paramID));
                if (it != loadedValues.end())
                    param->setValueNotifyingHost (param->convertTo0to1 (it->second));
                else
                    param->setValueNotifyingHost (param->getDefaultValue());
            }

            // Always release Freeze cleanly when switching presets
            if (auto* frz = apvts.getParameter (freeze))
                frz->setValueNotifyingHost (0.0f);

            {
                std::lock_guard<std::mutex> lock (mutex_);
                const int idx = findIndexByFileLocked (file);
                if (idx >= 0)
                {
                    currentIndex_ = idx;
                    currentRelativePath_ = presets_[static_cast<size_t> (idx)].relativePath;
                }
                else
                {
                    currentIndex_ = -1;
                    currentRelativePath_ = makeRelativePath (file);
                }
            }
            return true;
        }

        bool savePresetToFile (const juce::AudioProcessorValueTreeState& apvts,
                               const juce::File& targetFile)
        {
            auto file = targetFile;
            if (! file.hasFileExtension (".xml"))
                file = file.withFileExtension (".xml");

            file.getParentDirectory().createDirectory();

            auto xml = std::make_unique<juce::XmlElement> (kXmlRootTag);
            xml->setAttribute ("formatVersion", kFormatVersion);
            xml->setAttribute ("plugin", kPluginTitle);

            for (const char* paramID : kPresetParams)
            {
                if (auto* rawPtr = apvts.getRawParameterValue (paramID))
                {
                    const float rawVal = rawPtr->load (std::memory_order_relaxed);
                    auto* pElem = xml->createNewChildElement ("PARAM");
                    pElem->setAttribute ("id", paramID);
                    pElem->setAttribute ("value", formatFloat (rawVal));
                }
            }

            if (! xml->writeTo (file))
                return false;

            std::lock_guard<std::mutex> lock (mutex_);
            rescanLocked();
            const int idx = findIndexByFileLocked (file);
            if (idx >= 0)
            {
                currentIndex_ = idx;
                currentRelativePath_ = presets_[static_cast<size_t> (idx)].relativePath;
            }
            else
            {
                currentIndex_ = -1;
                currentRelativePath_ = file.getFileNameWithoutExtension();
            }
            return true;
        }

        void populatePopupMenu (juce::PopupMenu& menu, int presetIdBase = 100) const
        {
            std::lock_guard<std::mutex> lock (mutex_);
            populateMenuRecursive (menu, rootNode_, presetIdBase);
        }

        juce::File getSuggestedSaveDirectory() const
        {
            const auto userDir = getUserPresetsDirectory();
            userDir.createDirectory();

            std::lock_guard<std::mutex> lock (mutex_);
            if (currentIndex_ >= 0 && currentIndex_ < static_cast<int> (presets_.size()))
            {
                const auto parent = presets_[static_cast<size_t> (currentIndex_)].file.getParentDirectory();
                if (parent.isDirectory() && ! isFactoryCategoryName (parent.getFileName()))
                    return parent;
            }
            return userDir;
        }

    private:
        bool needsFactoryUpgradeLocked() const
        {
            const auto checkFile = getPresetsRootDirectory()
                .getChildFile ("Halls & Cathedrals")
                .getChildFile ("Concert Hall 82.xml");
            if (! checkFile.existsAsFile())
                return true;
            if (auto xml = juce::XmlDocument::parse (checkFile))
                return xml->getIntAttribute ("formatVersion", 1) < kFormatVersion;
            return false;
        }

        static bool isFactoryCategoryName (const juce::String& folderName)
        {
            static const juce::StringArray kFactoryCats {
                "Rooms & Booths",
                "Chambers",
                "Halls & Cathedrals",
                "Creative & Ambient"
            };
            return kFactoryCats.contains (folderName, true);
        }

        static juce::String formatFloat (float v)
        {
            if (std::abs (v - std::round (v)) < 1.0e-4f)
                return juce::String (v, 1);
            return juce::String (v, 3).trimCharactersAtEnd ("0");
        }

        static juce::String makeRelativePath (const juce::File& file)
        {
            const auto root = getPresetsRootDirectory();
            if (file.isAChildOf (root))
            {
                auto rel = file.getRelativePathFrom (root).replaceCharacter ('\\', '/');
                if (rel.endsWithIgnoreCase (".xml"))
                    rel = rel.dropLastCharacters (4);
                return rel;
            }
            return file.getFileNameWithoutExtension();
        }

        static bool isValidPresetXmlFile (const juce::File& file)
        {
            if (! file.existsAsFile() || ! file.hasFileExtension (".xml"))
                return false;

            juce::FileInputStream in (file);
            if (! in.openedOk())
                return false;

            char header[256] {};
            const int bytesRead = in.read (header, static_cast<int> (sizeof (header) - 1));
            if (bytesRead <= 0)
                return false;

            return juce::String::fromUTF8 (header, bytesRead).contains (kXmlRootTag);
        }

        static std::unique_ptr<juce::XmlElement> buildXmlFromFactoryPreset (const FactoryPreset& fp)
        {
            auto xml = std::make_unique<juce::XmlElement> (kXmlRootTag);
            xml->setAttribute ("formatVersion", kFormatVersion);
            xml->setAttribute ("plugin", kPluginTitle);

            auto addParam = [&xml] (const char* id, float val)
            {
                auto* e = xml->createNewChildElement ("PARAM");
                e->setAttribute ("id", id);
                e->setAttribute ("value", formatFloat (val));
            };

            addParam (roomSize,       fp.roomSize);
            addParam (decayTime,      fp.decayTime);
            addParam (preDelay,       fp.preDelay);
            addParam (firstReflDelay, fp.firstReflDelay);
            addParam (firstReflLevel, fp.firstReflLevelDb);
            addParam (reverbLevel,    fp.reverbLevelDb);
            addParam (lowMult,        fp.lowMult);
            addParam (lowFreq,        fp.lowFreq);
            addParam (highMult,       fp.highMult);
            addParam (highFreq,       fp.highFreq);
            addParam (vintageMode,    fp.vintageMode ? 1.0f : 0.0f);
            addParam (inputGain,      fp.inputGain);
            addParam (stereoWidth,    fp.stereoWidth);
            addParam (depthSpread,    fp.depthSpread);
            addParam (mix,            fp.mix);
            addParam (outputGain,     fp.outputGain);

            return xml;
        }

        void writeFactoryPresetsLocked()
        {
            const auto root = getPresetsRootDirectory();
            for (const auto& fp : getFactoryPresets())
            {
                const auto catDir = root.getChildFile (fp.category);
                catDir.createDirectory();
                const auto file = catDir.getChildFile (juce::String (fp.name) + ".xml");
                if (auto xml = buildXmlFromFactoryPreset (fp))
                    xml->writeTo (file);
            }
        }

        void rescanLocked()
        {
            const juce::String prevRelPath = currentRelativePath_;

            presets_.clear();
            rootNode_ = FolderNode {};
            rootNode_.name = kPresetsDir;

            const auto root = getPresetsRootDirectory();
            if (root.isDirectory())
                scanDirectoryRecursiveLocked (root, rootNode_, 0);

            if (prevRelPath.isNotEmpty())
                currentIndex_ = findIndexByRelativePathLocked (prevRelPath);
            else
                currentIndex_ = presets_.empty() ? -1 : 0;
        }

        void scanDirectoryRecursiveLocked (const juce::File& dir, FolderNode& node, int depth)
        {
            if (depth > 8)
                return;

            auto childDirs = dir.findChildFiles (juce::File::findDirectories, false);
            std::sort (childDirs.begin(), childDirs.end(),
                       [] (const juce::File& a, const juce::File& b)
                       {
                           return a.getFileName().compareNatural (b.getFileName()) < 0;
                       });

            for (const auto& subDir : childDirs)
            {
                if (subDir.isSymbolicLink() || subDir.getFileName().startsWithChar ('.'))
                    continue;

                FolderNode subNode;
                subNode.name = subDir.getFileName();
                scanDirectoryRecursiveLocked (subDir, subNode, depth + 1);

                if (! subNode.presetIndices.empty() || ! subNode.subFolders.empty())
                    node.subFolders.push_back (std::move (subNode));
            }

            auto childFiles = dir.findChildFiles (juce::File::findFiles, false, "*.xml");
            std::sort (childFiles.begin(), childFiles.end(),
                       [] (const juce::File& a, const juce::File& b)
                       {
                           return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0;
                       });

            for (const auto& f : childFiles)
            {
                if (! isValidPresetXmlFile (f))
                    continue;

                const int idx = static_cast<int> (presets_.size());
                PresetEntry entry;
                entry.file = f;
                entry.name = f.getFileNameWithoutExtension();
                entry.relativePath = makeRelativePath (f);
                presets_.push_back (std::move (entry));
                node.presetIndices.push_back (idx);
            }
        }

        void populateMenuRecursive (juce::PopupMenu& menu, const FolderNode& node, int presetIdBase) const
        {
            for (const auto& sub : node.subFolders)
            {
                juce::PopupMenu subMenu;
                populateMenuRecursive (subMenu, sub, presetIdBase);
                menu.addSubMenu (sub.name, subMenu);
            }

            if (! node.subFolders.empty() && ! node.presetIndices.empty())
                menu.addSeparator();

            for (int idx : node.presetIndices)
            {
                const bool isCurrent = (idx == currentIndex_);
                menu.addItem (presetIdBase + idx,
                              presets_[static_cast<size_t> (idx)].name,
                              true,
                              isCurrent);
            }
        }

        int findIndexByRelativePathLocked (const juce::String& relPath) const
        {
            for (size_t i = 0; i < presets_.size(); ++i)
            {
                if (presets_[i].relativePath.equalsIgnoreCase (relPath))
                    return static_cast<int> (i);
            }
            return -1;
        }

        int findIndexByFileLocked (const juce::File& file) const
        {
            for (size_t i = 0; i < presets_.size(); ++i)
            {
                if (presets_[i].file == file)
                    return static_cast<int> (i);
            }
            return -1;
        }

        mutable std::mutex mutex_;
        std::vector<PresetEntry> presets_;
        FolderNode rootNode_;
        int currentIndex_ = -1;
        juce::String currentRelativePath_;
    };

} // namespace QrsParams
