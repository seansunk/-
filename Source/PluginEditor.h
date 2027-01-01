#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class ZenithAIAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit ZenithAIAudioProcessorEditor (ZenithAIAudioProcessor&);
    ~ZenithAIAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    ZenithAIAudioProcessor& audioProcessor;

    juce::Label titleLabel, subtitleLabel;
    juce::ComboBox genreBox;
    juce::ToggleButton abBypassBtn { juce::String::fromUTF8 ("A/B 바이패스") };
    juce::ToggleButton autoGainBtn { "Auto Gain" };

    juce::Label lufsValueLabel, tpValueLabel, drValueLabel, corrValueLabel;
    juce::Label adviceLabel;
    juce::Label statusLabel;

    juce::Slider inputTrimSlider, outputTrimSlider;
    juce::Label inputTrimLabel, outputTrimLabel;

    juce::TextButton openZenithBtn { juce::String::fromUTF8 ("제니스 AI 열기") };
    juce::TextButton copyReportBtn { juce::String::fromUTF8 ("진단 리포트 복사") };
    juce::TextButton openSoundLabBtn { "AI Sound Lab" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAttach, outputAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttach, autoGainAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAttach;

    float smPeakL = -96.0f, smPeakR = -96.0f;
    float smLow = -96.0f, smMid = -96.0f, smHigh = -96.0f;
    float smCorr = 0.0f;

    static constexpr const char* kZenithUrl   = "https://seansun-tamrakok.web.app";
    static constexpr const char* kSoundLabUrl = "https://aimusicstudio.store";

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZenithAIAudioProcessorEditor)
};
