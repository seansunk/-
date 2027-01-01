#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

static float gainToSafeDb (float linear) noexcept
{
    if (linear <= 0.0000158f)
        return -96.0f;
    return juce::Decibels::gainToDecibels (linear, -96.0f);
}

const std::vector<GenreTarget>& ZenithAIAudioProcessor::getGenreTargets()
{
    static const std::vector<GenreTarget> kGenres = {
        { "재즈 (Jazz)",            -16.0f, 10.0f, 16.0f, "어쿠스틱 숨결 유지 · 반주 0.8 : 보컬 1.0 : 간주 1.2" },
        { "발라드 (Ballad)",        -14.0f,  8.0f, 13.0f, "보컬 숨소리와 중역(1~3kHz) 따뜻함 우선" },
        { "팝 (Pop)",               -12.0f,  6.0f, 10.0f, "단단한 저역 펀치 + 선명한 보컬 프레즌스" },
        { "트로트 (Trot)",          -13.0f,  7.0f, 11.0f, "보컬 1.0 전면 배치 · 브라스/아코디언 간주 1.2" },
        { "찬양·CCM (Praise)",      -14.0f,  8.0f, 13.0f, "넓은 공간감과 가사 명료도 최우선" },
        { "EDM / 댄스",              -9.0f,  4.0f,  8.0f, "저역 60~120Hz 밀도와 스테레오 폭 균형" },
        { "국악·퓨전 (Gugak)",      -15.0f,  9.0f, 15.0f, "자연 잔향과 배음 보호 · 과도한 리미팅 금지" },
        { "유튜브·스트리밍 (YT)",   -14.0f,  7.0f, 12.0f, "플랫폼 표준 -14 LUFS · True Peak -1.0 dBTP 이하" }
    };
    return kGenres;
}

ZenithAIAudioProcessor::ZenithAIAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ZenithAIAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "inputTrim", 1 }, "Input Trim (dB)",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "outputTrim", 1 }, "Output Trim (dB)",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "abBypass", 1 }, "A/B Bypass", false));
    params.push_back (std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "autoGain", 1 }, "Auto Gain Match", false));

    juce::StringArray genreNames;
    for (const auto& g : getGenreTargets())
        genreNames.add (juce::String::fromUTF8 (g.name));

    params.push_back (std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "genre", 1 }, "Genre Target", genreNames, 0));

    return { params.begin(), params.end() };
}

void ZenithAIAudioProcessor::startAutoMasterLearn()
{
    learnSamplesTarget = static_cast<int> (lastSampleRate.load() * 3.0);
    if (learnSamplesTarget < 48000) learnSamplesTarget = 48000;
    learnSamplesAccum = 0;
    learnSumK = 0.0;
    learnSumLow = 0.0;
    learnSumMid = 0.0;
    learnSumHigh = 0.0;
    learnSumPeak = 0.0;
    learnBlockCount = 0;
    learnProgress.store (0.0f);
    learningActive.store (true);
}

void ZenithAIAudioProcessor::resetAutoMaster()
{
    learningActive.store (false);
    masterApplied.store (false);
    learnProgress.store (0.0f);
    eqLowDb.store (0.0f);
    eqMidDb.store (0.0f);
    eqHighDb.store (0.0f);
    compRatio.store (2.0f);
    compThreshDb.store (-14.0f);
    makeupDb.store (0.0f);
    dspDirty.store (true);
}

void ZenithAIAudioProcessor::finalizeAutoMaster()
{
    const auto& g = getGenreTargets()[(size_t) juce::jlimit (0, (int) getGenreTargets().size() - 1, getSelectedGenreIndex())];
    const int blocks = std::max (1, learnBlockCount);
    const double avgK = std::max (1e-10, learnSumK / std::max (1, learnSamplesAccum));
    const float avgLufs = (float) (-0.691 + 10.0 * std::log10 (avgK));
    const float avgLow  = gainToSafeDb ((float) std::sqrt (learnSumLow / std::max (1, learnSamplesAccum)));
    const float avgMid  = gainToSafeDb ((float) std::sqrt (learnSumMid / std::max (1, learnSamplesAccum)));
    const float avgHigh = gainToSafeDb ((float) std::sqrt (learnSumHigh / std::max (1, learnSamplesAccum)));
    const float avgPeak = (float) (learnSumPeak / blocks);
    const float estDr   = juce::jlimit (3.0f, 24.0f, avgPeak - avgLufs);

    // Genre-aware 3-band spectral target curve
    float targetLowRel  = 0.5f;   // dB relative to mid
    float targetHighRel = -6.5f;  // dB relative to mid
    float ratio = 2.0f;
    if (g.targetLufs >= -10.5f) { targetLowRel = 2.2f; targetHighRel = -5.0f; ratio = 3.2f; } // EDM
    else if (g.targetLufs >= -13.0f) { targetLowRel = 1.2f; targetHighRel = -5.8f; ratio = 2.6f; } // Pop/Trot
    else if (g.targetLufs <= -15.5f) { targetLowRel = 0.0f; targetHighRel = -7.2f; ratio = 1.7f; } // Jazz/Gugak

    const float measuredLowRel  = avgLow - avgMid;
    const float measuredHighRel = avgHigh - avgMid;

    const float lowAdj  = juce::jlimit (-3.5f, 3.5f, (targetLowRel - measuredLowRel) * 0.45f);
    const float highAdj = juce::jlimit (-3.0f, 3.8f, (targetHighRel - measuredHighRel) * 0.45f);
    const float midAdj  = (estDr > g.maxDr) ? 0.8f : ((estDr < g.minDr) ? -0.6f : 0.4f);

    const float thresh  = juce::jlimit (-22.0f, -6.0f, avgLufs + 2.5f);
    const float makeup  = juce::jlimit (-6.0f, 10.0f, (g.targetLufs - avgLufs) * 0.78f);

    eqLowDb.store (lowAdj);
    eqMidDb.store (midAdj);
    eqHighDb.store (highAdj);
    compRatio.store (ratio);
    compThreshDb.store (thresh);
    makeupDb.store (makeup);

    dspDirty.store (true);
    masterApplied.store (true);
    learningActive.store (false);
    learnProgress.store (1.0f);
}

juce::String ZenithAIAudioProcessor::getAutoMasterSummary() const
{
    if (learningActive.load())
    {
        const int pct = (int) (learnProgress.load() * 100.0f);
        return juce::String::fromUTF8 ("곡 분석 중… ") + juce::String (pct) + juce::String::fromUTF8 ("%  (계속 재생해 주세요)");
    }
    if (! masterApplied.load())
        return juce::String::fromUTF8 ("재생 중 'Auto-Master' 버튼을 누르면 3초 듣고 EQ·컴프·리미터를 자동 세팅합니다.");

    auto fmt = [] (float v) { return (v >= 0.0f ? "+" : "") + juce::String (v, 1); };
    return juce::String::fromUTF8 ("AI 자동 마스터 ON  ·  저역 ") + fmt (eqLowDb.load())
        + juce::String::fromUTF8 (" / 중역 ") + fmt (eqMidDb.load())
        + juce::String::fromUTF8 (" / 고역 ") + fmt (eqHighDb.load())
        + juce::String::fromUTF8 (" dB  ·  컴프 ") + juce::String (compRatio.load(), 1)
        + juce::String::fromUTF8 (":1  ·  보정 ") + fmt (makeupDb.load()) + juce::String::fromUTF8 (" dB");
}

void ZenithAIAudioProcessor::updateBandFilters (double sampleRate)
{
    if (sampleRate <= 1000.0)
        return;

    auto lp250 = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, 250.0f);
    auto hp250 = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 250.0f);
    auto lp4k  = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, 4000.0f);
    auto hp4k  = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 4000.0f);
    auto kHp   = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 60.0f);

    lowPass250.coefficients  = lp250;
    highPass250.coefficients = hp250;
    lowPass4k.coefficients   = lp4k;
    highPass4k.coefficients  = hp4k;
    kWeightHpL.coefficients  = kHp;
    kWeightHpR.coefficients  = kHp;

    lowPass250.reset();
    highPass250.reset();
    lowPass4k.reset();
    highPass4k.reset();
    kWeightHpL.reset();
    kWeightHpR.reset();
}

void ZenithAIAudioProcessor::updateMasterChainCoefficients (double sampleRate)
{
    if (sampleRate <= 1000.0)
        return;
    *eqLow.state  = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (sampleRate, 120.0f,  0.707f, juce::Decibels::decibelsToGain (eqLowDb.load()));
    *eqMid.state  = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, 1500.0f, 0.85f,  juce::Decibels::decibelsToGain (eqMidDb.load()));
    *eqHigh.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (sampleRate, 7500.0f, 0.707f, juce::Decibels::decibelsToGain (eqHighDb.load()));

    compressor.setThreshold (compThreshDb.load());
    compressor.setRatio (compRatio.load());
    compressor.setAttack (18.0f);
    compressor.setRelease (140.0f);

    limiter.setThreshold (-1.0f);
    limiter.setRelease (80.0f);
    dspDirty.store (false);
}

void ZenithAIAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    lastSampleRate.store (sampleRate);
    updateBandFilters (sampleRate);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (std::max (64, samplesPerBlock));
    spec.numChannels = static_cast<juce::uint32> (std::max (1, getTotalNumOutputChannels()));

    eqLow.prepare (spec);
    eqMid.prepare (spec);
    eqHigh.prepare (spec);
    compressor.prepare (spec);
    limiter.prepare (spec);

    eqLow.reset();
    eqMid.reset();
    eqHigh.reset();
    compressor.reset();
    limiter.reset();
    updateMasterChainCoefficients (sampleRate);

    lufsEnergySmooth = 0.0f;
    autoGainSmoothDb = 0.0f;
}

void ZenithAIAudioProcessor::releaseResources() {}

bool ZenithAIAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void ZenithAIAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int inCh = getTotalNumInputChannels();
    const int outCh = getTotalNumOutputChannels();
    for (int i = inCh; i < outCh; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    const int n = buffer.getNumSamples();
    if (n <= 0 || buffer.getNumChannels() <= 0)
        return;

    const bool bypassed = apvts.getRawParameterValue ("abBypass")->load() > 0.5f;
    const bool useAutoGain = apvts.getRawParameterValue ("autoGain")->load() > 0.5f;
    const float inDb  = apvts.getRawParameterValue ("inputTrim")->load();
    const float outDb = apvts.getRawParameterValue ("outputTrim")->load();

    // Update Auto-Master DSP coefficients safely if changed
    if (dspDirty.load())
        updateMasterChainCoefficients (lastSampleRate.load());

    // During Auto-Master learning, measure raw incoming audio (pre-FX)
    if (learningActive.load())
    {
        const float* rL = buffer.getReadPointer (0);
        const float* rR = (buffer.getNumChannels() > 1) ? buffer.getReadPointer (1) : rL;
        float blkPk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float sL = rL[i], sR = rR[i];
            blkPk = std::max (blkPk, std::max (std::abs (sL), std::abs (sR)));
            const float kL = kWeightHpL.processSample (sL);
            const float kR = kWeightHpR.processSample (sR);
            learnSumK += 0.5 * ((double) kL * kL + (double) kR * kR);
            const float mono = 0.5f * (sL + sR);
            const float lowS = lowPass250.processSample (mono);
            const float midS = lowPass4k.processSample (highPass250.processSample (mono));
            const float hiS  = highPass4k.processSample (mono);
            learnSumLow  += (double) lowS * lowS;
            learnSumMid  += (double) midS * midS;
            learnSumHigh += (double) hiS * hiS;
        }
        // Only count audible audio blocks (skip silence)
        if (blkPk > 0.002f)
        {
            learnSumPeak += (double) gainToSafeDb (blkPk);
            learnBlockCount++;
            learnSamplesAccum += n;
            learnProgress.store (juce::jlimit (0.0f, 1.0f, (float) learnSamplesAccum / (float) learnSamplesTarget));
            if (learnSamplesAccum >= learnSamplesTarget)
                finalizeAutoMaster();
        }
    }

    // Apply Input Trim + REAL Auto-Master DSP Chain + Output Trim
    if (! bypassed)
    {
        float preRms = buffer.getRMSLevel (0, 0, n);
        if (buffer.getNumChannels() > 1)
            preRms = 0.5f * (preRms + buffer.getRMSLevel (1, 0, n));

        const float inputLin = juce::Decibels::decibelsToGain (inDb);
        if (std::abs (inputLin - 1.0f) > 0.0001f)
            buffer.applyGain (inputLin);

        if (masterApplied.load())
        {
            juce::dsp::AudioBlock<float> block (buffer);
            juce::dsp::ProcessContextReplacing<float> ctx (block);
            eqLow.process (ctx);
            eqMid.process (ctx);
            eqHigh.process (ctx);
            compressor.process (ctx);

            const float mkLin = juce::Decibels::decibelsToGain (makeupDb.load());
            if (std::abs (mkLin - 1.0f) > 0.0001f)
                buffer.applyGain (mkLin);

            limiter.process (ctx);
        }

        float targetOutDb = outDb;
        if (useAutoGain && preRms > 0.0005f)
            targetOutDb = juce::jlimit (-12.0f, 12.0f, outDb - (inDb * 0.85f));
        autoGainSmoothDb = autoGainSmoothDb * 0.8f + targetOutDb * 0.2f;
        const float outLin = juce::Decibels::decibelsToGain (autoGainSmoothDb);
        if (std::abs (outLin - 1.0f) > 0.0001f)
            buffer.applyGain (outLin);
    }

    // Post-FX metering
    const float* chL = buffer.getReadPointer (0);
    const float* chR = (buffer.getNumChannels() > 1) ? buffer.getReadPointer (1) : chL;

    float maxL = 0.0f, maxR = 0.0f, maxTrue = 0.0f;
    double sumSqL = 0.0, sumSqR = 0.0, sumLR = 0.0;
    double sumLow = 0.0, sumMid = 0.0, sumHigh = 0.0;
    double sumK = 0.0;
    float prevL = 0.0f, prevR = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float sL = chL[i];
        const float sR = chR[i];
        const float absL = std::abs (sL);
        const float absR = std::abs (sR);
        if (absL > maxL) maxL = absL;
        if (absR > maxR) maxR = absR;

        const float tpL = std::max (absL, std::abs (0.5f * (sL + prevL)));
        const float tpR = std::max (absR, std::abs (0.5f * (sR + prevR)));
        maxTrue = std::max (maxTrue, std::max (tpL, tpR));
        prevL = sL; prevR = sR;

        sumSqL += (double) sL * sL;
        sumSqR += (double) sR * sR;
        sumLR  += (double) sL * sR;

        const float kL = kWeightHpL.processSample (sL);
        const float kR = kWeightHpR.processSample (sR);
        sumK += 0.5 * ((double) kL * kL + (double) kR * kR);

        const float mono = 0.5f * (sL + sR);
        const float lowS = lowPass250.processSample (mono);
        const float midS = lowPass4k.processSample (highPass250.processSample (mono));
        const float highS = highPass4k.processSample (mono);

        sumLow  += (double) lowS * lowS;
        sumMid  += (double) midS * midS;
        sumHigh += (double) highS * highS;
    }

    const float rL = (float) std::sqrt (sumSqL / n);
    const float rR = (float) std::sqrt (sumSqR / n);
    const float pLdb = gainToSafeDb (maxL);
    const float pRdb = gainToSafeDb (maxR);
    const float rLdb = gainToSafeDb (rL);
    const float rRdb = gainToSafeDb (rR);
    const float tpDb = gainToSafeDb (maxTrue);

    const float blockEnergy = (float) (sumK / n);
    lufsEnergySmooth = lufsEnergySmooth * 0.85f + blockEnergy * 0.15f;
    const float lufsVal = (lufsEnergySmooth <= 1e-10f)
        ? -96.0f
        : (float) (-0.691 + 10.0 * std::log10 ((double) lufsEnergySmooth));

    const float avgPeakDb = 0.5f * (pLdb + pRdb);
    const float avgRmsDb  = 0.5f * (rLdb + rRdb);
    const float crestDb   = juce::jlimit (0.0f, 36.0f, avgPeakDb - avgRmsDb);

    const double denom = std::sqrt (sumSqL * sumSqR);
    const float corr = (denom > 1e-9) ? (float) juce::jlimit (-1.0, 1.0, sumLR / denom) : 0.0f;

    peakLeftDb.store    (pLdb);
    peakRightDb.store   (pRdb);
    rmsLeftDb.store     (rLdb);
    rmsRightDb.store    (rRdb);
    truePeakDb.store    (tpDb);
    momentaryLufs.store (juce::jlimit (-96.0f, 6.0f, lufsVal));
    crestFactorDb.store (crestDb);
    correlation.store   (corr);
    lowBandDb.store     (gainToSafeDb ((float) std::sqrt (sumLow / n)));
    midBandDb.store     (gainToSafeDb ((float) std::sqrt (sumMid / n)));
    highBandDb.store    (gainToSafeDb ((float) std::sqrt (sumHigh / n)));
}

juce::String ZenithAIAudioProcessor::buildShortAdvice() const
{
    if (learningActive.load() || masterApplied.load())
        return getAutoMasterSummary();

    const auto& g = getGenreTargets()[(size_t) juce::jlimit (0, (int) getGenreTargets().size() - 1, getSelectedGenreIndex())];
    const float lufs = momentaryLufs.load();
    const float tp   = truePeakDb.load();
    const float corr = correlation.load();
    const float low  = lowBandDb.load();
    const float mid  = midBandDb.load();
    const float high = highBandDb.load();

    if (tp > -1.0f)
        return juce::String::fromUTF8 ("경고: True Peak -1.0 dBTP 초과! 'Auto-Master'를 누르면 -1.0 dBTP로 자동 보호됩니다.");
    if (corr < 0.0f)
        return juce::String::fromUTF8 ("주의: 스테레오 위상 역상 위험(모노 소실). 좌우 폭을 조금 모으세요.");
    if (low > mid + 5.0f)
        return juce::String::fromUTF8 ("진단: 저역(<250Hz)이 두텁습니다. 'Auto-Master'로 자동 정리해 보세요.");
    if (high < mid - 12.0f)
        return juce::String::fromUTF8 ("진단: 고역(>4kHz)이 다소 어둡습니다. 'Auto-Master'로 에어를 열어 보세요.");
    if (lufs > -60.0f && lufs < g.targetLufs - 4.0f)
        return juce::String::fromUTF8 ("진단: 목표(") + juce::String (g.targetLufs, 0) + juce::String::fromUTF8 (" LUFS)보다 작습니다. 'Auto-Master'로 자동 볼륨 보정 가능!");
    if (lufs > g.targetLufs + 2.5f)
        return juce::String::fromUTF8 ("진단: 목표(") + juce::String (g.targetLufs, 0) + juce::String::fromUTF8 (" LUFS)보다 큽니다. 다이내믹 숨결을 살려 보세요.");
    return juce::String::fromUTF8 ("균형 양호 · ") + juce::String::fromUTF8 (g.balanceTip);
}

juce::String ZenithAIAudioProcessor::buildDiagnosticReport() const
{
    const auto& g = getGenreTargets()[(size_t) juce::jlimit (0, (int) getGenreTargets().size() - 1, getSelectedGenreIndex())];
    return juce::String::fromUTF8 (juce::String::formatted (
        "[Zenith AI VST3 v3.0 마스터링 진단 요청]\n"
        "- 장르 목표: %s (목표 %.1f LUFS · DR %.0f~%.0f dB)\n"
        "- 샘플레이트: %.0f Hz\n"
        "- L / R Peak: %.1f / %.1f dB (RMS %.1f / %.1f dB)\n"
        "- Momentary LUFS: %.1f  |  True Peak: %.1f dBTP  |  Crest(DR): %.1f dB\n"
        "- Stereo Correlation: %.2f\n"
        "- 3-Band 밸런스: 저역 %.1f dB / 중역 %.1f dB / 고역 %.1f dB\n"
        "- Auto-Master 적용: 저역 %+.1f / 중역 %+.1f / 고역 %+.1f dB · 컴프 %.1f:1 · 보정 %+.1f dB\n"
        "질문: 반주 0.8 : 보컬 1.0 : 간주 1.2 기준과 위 수치를 바탕으로 추가 세밀 EQ/컴프 제안을 해줘.",
        g.name, g.targetLufs, g.minDr, g.maxDr,
        lastSampleRate.load(),
        peakLeftDb.load(), peakRightDb.load(), rmsLeftDb.load(), rmsRightDb.load(),
        momentaryLufs.load(), truePeakDb.load(), crestFactorDb.load(),
        correlation.load(),
        lowBandDb.load(), midBandDb.load(), highBandDb.load(),
        eqLowDb.load(), eqMidDb.load(), eqHighDb.load(),
        compRatio.load(), makeupDb.load()).toRawUTF8());
}

juce::AudioProcessorEditor* ZenithAIAudioProcessor::createEditor()
{
    return new ZenithAIAudioProcessorEditor (*this);
}

void ZenithAIAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void ZenithAIAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ZenithAIAudioProcessor();
}
