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

void ZenithAIAudioProcessor::prepareToPlay (double sampleRate, int)
{
    lastSampleRate.store (sampleRate);
    updateBandFilters (sampleRate);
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

    // Pre-gain RMS for Auto-Gain matching
    float preRms = buffer.getRMSLevel (0, 0, n);
    if (buffer.getNumChannels() > 1)
        preRms = 0.5f * (preRms + buffer.getRMSLevel (1, 0, n));

    if (! bypassed)
    {
        float targetGainDb = inDb + outDb;
        if (useAutoGain && preRms > 0.0005f)
        {
            // Keep perceived loudness matched around user pre-level
            targetGainDb = juce::jlimit (-12.0f, 12.0f, targetGainDb - (inDb * 0.85f));
        }
        autoGainSmoothDb = autoGainSmoothDb * 0.8f + targetGainDb * 0.2f;
        const float linGain = juce::Decibels::decibelsToGain (autoGainSmoothDb);
        if (std::abs (linGain - 1.0f) > 0.0001f)
            buffer.applyGain (linGain);
    }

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

        // Midpoint linear interpolation overshoot approximation for True Peak alert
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
        const float midRaw = highPass250.processSample (mono);
        const float midS = lowPass4k.processSample (midRaw);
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
    const auto& g = getGenreTargets()[(size_t) juce::jlimit (0, (int) getGenreTargets().size() - 1, getSelectedGenreIndex())];
    const float lufs = momentaryLufs.load();
    const float tp   = truePeakDb.load();
    const float corr = correlation.load();
    const float low  = lowBandDb.load();
    const float mid  = midBandDb.load();
    const float high = highBandDb.load();

    if (tp > -1.0f)
        return juce::String::fromUTF8 ("경고: True Peak -1.0 dBTP 초과! Output Trim을 ") + juce::String (juce::jlimit (-12.0f, -0.5f, -1.2f - tp), 1) + juce::String::fromUTF8 (" dB 줄이세요.");
    if (corr < 0.0f)
        return juce::String::fromUTF8 ("주의: 스테레오 위상 역상 위험(모노 소실). 좌우 폭을 조금 모으세요.");
    if (low > mid + 5.0f)
        return juce::String::fromUTF8 ("진단: 저역(<250Hz)이 두텁습니다. 200~300Hz를 1.5~2dB 정리해 보세요.");
    if (high < mid - 12.0f)
        return juce::String::fromUTF8 ("진단: 고역(>4kHz)이 다소 어둡습니다. 보컬/심벌 에어(8~12kHz)를 +1dB 열어 보세요.");
    if (lufs > -60.0f && lufs < g.targetLufs - 4.0f)
        return juce::String::fromUTF8 ("진단: 목표(") + juce::String (g.targetLufs, 0) + juce::String::fromUTF8 (" LUFS)보다 작습니다. 리미터 여유가 충분해요.");
    if (lufs > g.targetLufs + 2.5f)
        return juce::String::fromUTF8 ("진단: 목표(") + juce::String (g.targetLufs, 0) + juce::String::fromUTF8 (" LUFS)보다 큽니다. 다이내믹 숨결을 살려 보세요.");
    return juce::String::fromUTF8 ("균형 양호 · ") + juce::String::fromUTF8 (g.balanceTip);
}

juce::String ZenithAIAudioProcessor::buildDiagnosticReport() const
{
    const auto& g = getGenreTargets()[(size_t) juce::jlimit (0, (int) getGenreTargets().size() - 1, getSelectedGenreIndex())];
    return juce::String::fromUTF8 (juce::String::formatted (
        "[Zenith AI VST3 v2.0 마스터링 진단 요청]\n"
        "- 장르 목표: %s (목표 %.1f LUFS · DR %.0f~%.0f dB)\n"
        "- 샘플레이트: %.0f Hz\n"
        "- L / R Peak: %.1f / %.1f dB (RMS %.1f / %.1f dB)\n"
        "- Momentary LUFS: %.1f  |  True Peak: %.1f dBTP  |  Crest(DR): %.1f dB\n"
        "- Stereo Correlation: %.2f\n"
        "- 3-Band 밸런스: 저역 %.1f dB / 중역 %.1f dB / 고역 %.1f dB\n"
        "- 자동 한 줄 평: %s\n"
        "질문: 반주 0.8 : 보컬 1.0 : 간주 1.2 기준과 위 수치를 바탕으로 EQ(Hz/dB), 컴프레서(Ratio/Threshold), 리미터 추천 세팅을 알려줘.",
        g.name, g.targetLufs, g.minDr, g.maxDr,
        lastSampleRate.load(),
        peakLeftDb.load(), peakRightDb.load(), rmsLeftDb.load(), rmsRightDb.load(),
        momentaryLufs.load(), truePeakDb.load(), crestFactorDb.load(),
        correlation.load(),
        lowBandDb.load(), midBandDb.load(), highBandDb.load(),
        buildShortAdvice().toRawUTF8()).toRawUTF8());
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
