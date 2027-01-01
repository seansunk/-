#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>

struct GenreTarget
{
    const char* name;
    float targetLufs;
    float minDr;
    float maxDr;
    const char* balanceTip;
};

class ZenithAIAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kNumBands = 10;
    static constexpr std::array<float, kNumBands> kBandFreqs = {
        31.5f, 63.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f
    };

    ZenithAIAudioProcessor();
    ~ZenithAIAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // 10-Band Auto-Master API
    void startAutoMasterLearn();
    void resetAutoMaster();
    bool isLearning() const noexcept              { return learningActive.load(); }
    float getLearnProgress() const noexcept       { return learnProgress.load(); }
    bool isAutoMasterApplied() const noexcept     { return masterApplied.load(); }
    float getBandDb (int i) const noexcept        { return bandMeterDb[(size_t) i].load(); }
    float getBandEqGainDb (int i) const noexcept  { return eqGainDb[(size_t) i].load(); }
    float getCompRatio() const noexcept           { return compRatio.load(); }
    float getCompThreshDb() const noexcept        { return compThreshDb.load(); }
    float getMakeupDb() const noexcept            { return makeupDb.load(); }
    juce::String getAutoMasterSummary() const;

    // Meters
    float getPeakLeftDb() const noexcept          { return peakLeftDb.load(); }
    float getPeakRightDb() const noexcept         { return peakRightDb.load(); }
    float getRmsLeftDb() const noexcept           { return rmsLeftDb.load(); }
    float getRmsRightDb() const noexcept          { return rmsRightDb.load(); }
    float getTruePeakDb() const noexcept          { return truePeakDb.load(); }
    float getMomentaryLufs() const noexcept       { return momentaryLufs.load(); }
    float getCrestFactorDb() const noexcept       { return crestFactorDb.load(); }
    float getCorrelation() const noexcept         { return correlation.load(); }
    double getCurrentSampleRate() const noexcept  { return lastSampleRate.load(); }
    int getSelectedGenreIndex() const noexcept    { return static_cast<int> (apvts.getRawParameterValue ("genre")->load()); }

    static const std::vector<GenreTarget>& getGenreTargets();
    juce::String buildDiagnosticReport() const;
    juce::String buildShortAdvice() const;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateAnalysisFilters (double sampleRate);
    void updateMasterChainCoefficients (double sampleRate);
    void finalizeAutoMaster();

    // 10-band analysis filter bank (mono sum) + K-weight HPF
    std::array<juce::dsp::IIR::Filter<float>, kNumBands> bandAnalyzers;
    juce::dsp::IIR::Filter<float> kWeightHpL, kWeightHpR;

    // REAL 10-Band Stereo Mastering EQ + Compressor + True-Peak Limiter
    using StereoIIR = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
    std::array<StereoIIR, kNumBands> eqBands;
    juce::dsp::Compressor<float> compressor;
    juce::dsp::Limiter<float> limiter;

    // Auto-Master state
    std::atomic<bool>  learningActive { false };
    std::atomic<bool>  masterApplied  { false };
    std::atomic<float> learnProgress  { 0.0f };
    std::array<std::atomic<float>, kNumBands> eqGainDb;
    std::array<std::atomic<float>, kNumBands> bandMeterDb;
    std::atomic<float> compRatio      { 2.0f };
    std::atomic<float> compThreshDb   { -14.0f };
    std::atomic<float> makeupDb       { 0.0f };
    std::atomic<bool>  dspDirty       { true };

    int learnSamplesTarget = 144000;
    int learnSamplesAccum  = 0;
    double learnSumK       = 0.0;
    std::array<double, kNumBands> learnSumBand {};
    double learnSumPeak    = 0.0;
    int learnBlockCount    = 0;

    // Meter atomics
    std::atomic<float> peakLeftDb     { -96.0f };
    std::atomic<float> peakRightDb    { -96.0f };
    std::atomic<float> rmsLeftDb      { -96.0f };
    std::atomic<float> rmsRightDb     { -96.0f };
    std::atomic<float> truePeakDb     { -96.0f };
    std::atomic<float> momentaryLufs  { -96.0f };
    std::atomic<float> crestFactorDb  { 0.0f };
    std::atomic<float> correlation    { 0.0f };
    std::atomic<double> lastSampleRate { 48000.0 };

    float lufsEnergySmooth = 0.0f;
    float autoGainSmoothDb = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZenithAIAudioProcessor)
};
