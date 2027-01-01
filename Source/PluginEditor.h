#pragma once
#include <JuceHeader.h>
#include <array>
#include "PluginProcessor.h"

class ZenithAIAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit ZenithAIAudioProcessorEditor (ZenithAIAudioProcessor&);
    ~ZenithAIAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    ZenithAIAudioProcessor& audioProcessor;

    juce::Label titleLabel, subtitleLabel;
    juce::ComboBox genreBox;
    juce::ToggleButton abBypassBtn { juce::String::fromUTF8 ("A/B 바이패스") };
    juce::ToggleButton autoGainBtn { juce::String::fromUTF8 ("Auto Gain") };

    juce::Label lufsValueLabel, tpValueLabel, drValueLabel, corrValueLabel;
    juce::Label adviceLabel, statusLabel;

    juce::Slider inputTrimSlider, outputTrimSlider;
    juce::Label  inputTrimLabel, outputTrimLabel;

    juce::TextButton autoMasterBtn  { juce::String::fromUTF8 ("AI Auto-Master") };
    juce::TextButton resetMasterBtn { juce::String::fromUTF8 ("초기화") };
    juce::TextButton copyReportBtn  { juce::String::fromUTF8 ("리포트 복사") };
    juce::TextButton openZenithBtn  { juce::String::fromUTF8 ("제니스 AI") };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>   bypassAttach, autoGainAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   inputAttach, outputAttach;

    float smPeakL = -96.0f, smPeakR = -96.0f, smCorr = 0.0f;
    std::array<float, ZenithAIAudioProcessor::kNumBands> smBands {};

    static constexpr const char* kZenithUrl = "https://seansun-tamrakok.web.app";

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZenithAIAudioProcessorEditor)
};
