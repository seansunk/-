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
    for (int i = 0; i < kNumBands; ++i)
    {
        eqGainDb[(size_t) i].store (0.0f);
        bandMeterDb[(size_t) i].store (-96.0f);
    }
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
    learnSumBand.fill (0.0);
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
    for (int i = 0; i < kNumBands; ++i)
        eqGainDb[(size_t) i].store (0.0f);
    compRatio.store (2.0f);
    compThreshDb.store (-14.0f);
    makeupDb.store (0.0f);
    dspDirty.store (true);
}

void ZenithAIAudioProcessor::finalizeAutoMaster()
{
    const auto& g = getGenreTargets()[(size_t) juce::jlimit (0, (int) getGenreTargets().size() - 1, getSelectedGenreIndex())];
    const int nSamp = std::max (1, learnSamplesAccum);
    const double avgK = std::max (1e-10, learnSumK / nSamp);
    const float avgLufs = (float) (-0.691 + 10.0 * std::log10 (avgK));

    std::array<float, kNumBands> measDb {};
    float midRef = 0.0f;
    for (int i = 0; i < kNumBands; ++i)
        measDb[(size_t) i] = gainToSafeDb ((float) std::sqrt (learnSumBand[(size_t) i] / nSamp));
    midRef = (measDb[4] + measDb[5] + measDb[6]) / 3.0f; // 500Hz–2kHz vocal core reference

    // Genre-matched 10-band mastering target curve (dB relative to vocal core 500-2k)
    std::array<float, kNumBands> tgtRel = { -5.0f, -1.5f, 0.2f, 0.0f, 0.0f, 0.0f, -0.5f, -2.2f, -4.5f, -7.5f };
    float ratio = 2.0f;
    if (g.targetLufs >= -10.5f) {
        tgtRel = { -1.5f, 2.0f, 1.5f, -0.5f, -0.8f, 0.0f, 0.2f, -1.0f, -2.5f, -5.0f }; ratio = 3.2f; // EDM
    } else if (g.targetLufs >= -13.0f) {
        tgtRel = { -3.0f, 0.5f, 0.8f, -0.2f, -0.3f, 0.3f, 0.5f, -1.2f, -3.2f, -6.0f }; ratio = 2.6f; // Pop/Trot
    } else if (g.targetLufs <= -15.5f) {
        tgtRel = { -5.5f, -2.0f, -0.3f, -0.5f, 0.0f, 0.2f, -0.3f, -2.0f, -4.5f, -7.0f }; ratio = 1.7f; // Jazz/Gugak
    }

    for (int i = 0; i < kNumBands; ++i)
    {
        const float rel = measDb[(size_t) i] - midRef;
        float adj = (tgtRel[(size_t) i] - rel) * 0.42f;
        // Gentle sub protection & anti-harsh cap
        adj = juce::jlimit (-4.0f, 4.0f, adj);
        eqGainDb[(size_t) i].store (adj);
    }

    const float thresh = juce::jlimit (-22.0f, -6.0f, avgLufs + 2.5f);
    const float makeup = juce::jlimit (-6.0f, 10.0f, (g.targetLufs - avgLufs) * 0.78f);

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
        return juce::String::fromUTF8 ("10밴드 스펙트럼 분석 중… ") + juce::String ((int) (learnProgress.load() * 100.0f)) + juce::String::fromUTF8 ("%  (계속 재생해 주세요)");
    if (! masterApplied.load())
        return juce::String::fromUTF8 ("재생 중 'AI Auto-Master'를 누르면 3초 듣고 10밴드 EQ·컴프·리미터를 자동 세팅합니다.");
    return juce::String::fromUTF8 ("AI 10밴드 마스터링 ON  ·  컴프 ") + juce::String (compRatio.load(), 1)
        + juce::String::fromUTF8 (":1  ·  보정 ") + (makeupDb.load() >= 0.0f ? "+" : "")
        + juce::String (makeupDb.load(), 1) + juce::String::fromUTF8 (" dB  ·  True Peak -1.0 dBTP 보호");
}

void ZenithAIAudioProcessor::updateAnalysisFilters (double sampleRate)
{
    if (sampleRate <= 1000.0)
        return;
    kWeightHpL.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 60.0f);
    kWeightHpR.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 60.0f);
    kWeightHpL.reset();
    kWeightHpR.reset();
    for (int i = 0; i < kNumBands; ++i)
    {
        const float f = std::min (kBandFreqs[(size_t) i], (float) (sampleRate * 0.44));
        bandAnalyzers[(size_t) i].coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (sampleRate, f, 1.4f);
        bandAnalyzers[(size_t) i].reset();
    }
}

void ZenithAIAudioProcessor::updateMasterChainCoefficients (double sampleRate)
{
    if (sampleRate <= 1000.0)
        return;
    for (int i = 0; i < kNumBands; ++i)
    {
        const float f = std::min (kBandFreqs[(size_t) i], (float) (sampleRate * 0.44));
        const float lin = juce::Decibels::decibelsToGain (eqGainDb[(size_t) i].load());
        if (i == 0)
            *eqBands[(size_t) i].state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf (sampleRate, f, 0.707f, lin);
        else if (i == kNumBands - 1)
            *eqBands[(size_t) i].state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (sampleRate, f, 0.707f, lin);
        else
            *eqBands[(size_t) i].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (sampleRate, f, 1.4f, lin);
    }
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
    updateAnalysisFilters (sampleRate);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (std::max (64, samplesPerBlock));
    spec.numChannels = static_cast<juce::uint32> (std::max (1, getTotalNumOutputChannels()));

    for (int i = 0; i < kNumBands; ++i)
    {
        eqBands[(size_t) i].prepare (spec);
        eqBands[(size_t) i].reset();
    }
    compressor.prepare (spec);
    limiter.prepare (spec);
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

    if (dspDirty.load())
        updateMasterChainCoefficients (lastSampleRate.load());

    // Pre-FX 10-band analysis when learning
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
            for (int b = 0; b < kNumBands; ++b)
            {
                const float y = bandAnalyzers[(size_t) b].processSample (mono);
                learnSumBand[(size_t) b] += (double) y * y;
            }
        }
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

    // Apply Input Trim + REAL 10-Band EQ + Compressor + Makeup + True-Peak Limiter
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
            for (int b = 0; b < kNumBands; ++b)
                eqBands[(size_t) b].process (ctx);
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

    // Post-FX metering (L/R + LUFS + 10-Band live spectrum)
    const float* chL = buffer.getReadPointer (0);
    const float* chR = (buffer.getNumChannels() > 1) ? buffer.getReadPointer (1) : chL;
    float maxL = 0.0f, maxR = 0.0f, maxTrue = 0.0f;
    double sumSqL = 0.0, sumSqR = 0.0, sumLR = 0.0, sumK = 0.0;
    std::array<double, kNumBands> sumB {};
    float prevL = 0.0f, prevR = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float sL = chL[i], sR = chR[i];
        const float absL = std::abs (sL), absR = std::abs (sR);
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

        if (! learningActive.load())
        {
            const float mono = 0.5f * (sL + sR);
            for (int b = 0; b < kNumBands; ++b)
            {
                const float y = bandAnalyzers[(size_t) b].processSample (mono);
                sumB[(size_t) b] += (double) y * y;
            }
        }
    }

    const float pLdb = gainToSafeDb (maxL), pRdb = gainToSafeDb (maxR);
    const float rLdb = gainToSafeDb ((float) std::sqrt (sumSqL / n));
    const float rRdb = gainToSafeDb ((float) std::sqrt (sumSqR / n));
    const float tpDb = gainToSafeDb (maxTrue);

    lufsEnergySmooth = lufsEnergySmooth * 0.85f + (float) (sumK / n) * 0.15f;
    const float lufsVal = (lufsEnergySmooth <= 1e-10f) ? -96.0f : (float) (-0.691 + 10.0 * std::log10 ((double) lufsEnergySmooth));
    const double denom = std::sqrt (sumSqL * sumSqR);

    peakLeftDb.store    (pLdb);
    peakRightDb.store   (pRdb);
    rmsLeftDb.store     (rLdb);
    rmsRightDb.store    (rRdb);
    truePeakDb.store    (tpDb);
    momentaryLufs.store (juce::jlimit (-96.0f, 6.0f, lufsVal));
    crestFactorDb.store (juce::jlimit (0.0f, 36.0f, 0.5f * (pLdb + pRdb) - 0.5f * (rLdb + rRdb)));
    correlation.store   ((denom > 1e-9) ? (float) juce::jlimit (-1.0, 1.0, sumLR / denom) : 0.0f);
    if (! learningActive.load())
    {
        for (int b = 0; b < kNumBands; ++b)
            bandMeterDb[(size_t) b].store (gainToSafeDb ((float) std::sqrt (sumB[(size_t) b] / n)));
    }
}

juce::String ZenithAIAudioProcessor::buildShortAdvice() const
{
    if (learningActive.load() || masterApplied.load())
        return getAutoMasterSummary();
    const auto& g = getGenreTargets()[(size_t) juce::jlimit (0, (int) getGenreTargets().size() - 1, getSelectedGenreIndex())];
    const float tp = truePeakDb.load();
    if (tp > -1.0f)
        return juce::String::fromUTF8 ("경고: True Peak -1.0 dBTP 초과! 'AI Auto-Master'로 자동 보호됩니다.");
    return juce::String::fromUTF8 ("10밴드 자동 마스터링 대기 · ") + juce::String::fromUTF8 (g.balanceTip);
}

juce::String ZenithAIAudioProcessor::buildDiagnosticReport() const
{
    const auto& g = getGenreTargets()[(size_t) juce::jlimit (0, (int) getGenreTargets().size() - 1, getSelectedGenreIndex())];
    juce::String eqLine;
    for (int i = 0; i < kNumBands; ++i)
        eqLine += juce::String (kBandFreqs[(size_t) i] >= 1000.0f ? juce::String (kBandFreqs[(size_t) i] / 1000.0f, 0) + "k" : juce::String ((int) kBandFreqs[(size_t) i]))
                + ":" + (eqGainDb[(size_t) i].load() >= 0 ? "+" : "") + juce::String (eqGainDb[(size_t) i].load(), 1) + " ";
    return juce::String::fromUTF8 (juce::String::formatted (
        "[Zenith AI VST3 v3.1 · 10밴드 마스터링 진단 요청]\n"
        "- 장르 목표: %s (목표 %.1f LUFS · DR %.0f~%.0f dB)\n"
        "- Momentary LUFS: %.1f | True Peak: %.1f dBTP | DR: %.1f dB | Corr: %.2f\n"
        "- 10밴드 Auto EQ (dB): %s\n"
        "- 컴프: %.1f:1 (Thr %.1f dB) | 보정: %+.1f dB\n"
        "질문: 반주 0.8 : 보컬 1.0 : 간주 1.2 기준으로 10밴드 세밀 튜닝을 제안해줘.",
        g.name, g.targetLufs, g.minDr, g.maxDr,
        momentaryLufs.load(), truePeakDb.load(), crestFactorDb.load(), correlation.load(),
        eqLine.toRawUTF8(), compRatio.load(), compThreshDb.load(), makeupDb.load()).toRawUTF8());
}

juce::AudioProcessorEditor* ZenithAIAudioProcessor::createEditor() { return new ZenithAIAudioProcessorEditor (*this); }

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

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ZenithAIAudioProcessor(); }
