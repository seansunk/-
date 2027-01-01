#include "PluginEditor.h"

namespace
{
    const juce::Colour kBgDark   { 0xff081e22 };
    const juce::Colour kCardBg   { 0xff0e3136 };
    const juce::Colour kGold     { 0xffd4af37 };
    const juce::Colour kTeal     { 0xff2ec4b6 };
    const juce::Colour kAlert    { 0xffff6b35 };
    const juce::Colour kTextMain { 0xfff5f7f8 };
    const juce::Colour kTextSub  { 0xff9ec2c7 };

    static juce::Font uiFont (float h, int style = juce::Font::plain)
    {
       #if JUCE_WINDOWS
        return juce::Font (juce::FontOptions ("Malgun Gothic", h, style));
       #else
        return juce::Font (juce::FontOptions (h, style));
       #endif
    }
}

ZenithAIAudioProcessorEditor::ZenithAIAudioProcessorEditor (ZenithAIAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (720, 480);
   #if JUCE_WINDOWS
    juce::LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypefaceName ("Malgun Gothic");
   #endif

    titleLabel.setText (juce::String::fromUTF8 ("ZENITH AI v2.1  ·  마스터링 비서"), juce::dontSendNotification);
    titleLabel.setFont (uiFont (21.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, kGold);
    addAndMakeVisible (titleLabel);

    subtitleLabel.setText (juce::String::fromUTF8 ("sea&sun · SONAR X3 / Cubase / FL / Ableton / Studio One / Reaper"), juce::dontSendNotification);
    subtitleLabel.setFont (uiFont (11.5f));
    subtitleLabel.setColour (juce::Label::textColourId, kTextSub);
    addAndMakeVisible (subtitleLabel);

    int id = 1;
    for (const auto& g : ZenithAIAudioProcessor::getGenreTargets())
        genreBox.addItem (juce::String::fromUTF8 (g.name), id++);
    genreBox.setColour (juce::ComboBox::backgroundColourId, kCardBg);
    genreBox.setColour (juce::ComboBox::textColourId, kTextMain);
    genreBox.setColour (juce::ComboBox::outlineColourId, kGold.withAlpha (0.5f));
    addAndMakeVisible (genreBox);
    genreAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.apvts, "genre", genreBox);

    for (auto* b : { &abBypassBtn, &autoGainBtn })
    {
        b->setColour (juce::ToggleButton::textColourId, kTextMain);
        b->setColour (juce::ToggleButton::tickColourId, kGold);
        addAndMakeVisible (*b);
    }
    bypassAttach   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.apvts, "abBypass", abBypassBtn);
    autoGainAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.apvts, "autoGain", autoGainBtn);

    auto styleStat = [this] (juce::Label& l, juce::Colour col)
    {
        l.setFont (uiFont (20.0f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, col);
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    };
    styleStat (lufsValueLabel, kGold);
    styleStat (tpValueLabel, kTeal);
    styleStat (drValueLabel, kTextMain);
    styleStat (corrValueLabel, kTeal);

    adviceLabel.setFont (uiFont (13.0f));
    adviceLabel.setColour (juce::Label::textColourId, kTextMain);
    addAndMakeVisible (adviceLabel);

    statusLabel.setText (juce::String::fromUTF8 ("반주 0.8 : 보컬 1.0 : 간주 1.2 · 오디오 무손실 통과 중"), juce::dontSendNotification);
    statusLabel.setFont (uiFont (11.0f));
    statusLabel.setColour (juce::Label::textColourId, kTextSub);
    addAndMakeVisible (statusLabel);

    auto setupSlider = [this] (juce::Slider& s, juce::Label& l, const char* nm)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
        s.setColour (juce::Slider::thumbColourId, kGold);
        s.setColour (juce::Slider::trackColourId, kGold.withAlpha (0.7f));
        s.setColour (juce::Slider::backgroundColourId, kBgDark);
        s.setColour (juce::Slider::textBoxTextColourId, kTextMain);
        addAndMakeVisible (s);
        l.setText (nm, juce::dontSendNotification);
        l.setFont (uiFont (11.5f));
        l.setColour (juce::Label::textColourId, kTextMain);
        addAndMakeVisible (l);
    };
    setupSlider (inputTrimSlider, inputTrimLabel, "Input Trim (dB)");
    setupSlider (outputTrimSlider, outputTrimLabel, "Output Trim (dB)");

    inputAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, "inputTrim", inputTrimSlider);
    outputAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, "outputTrim", outputTrimSlider);

    openZenithBtn.setColour (juce::TextButton::buttonColourId, kGold);
    openZenithBtn.setColour (juce::TextButton::textColourOffId, kBgDark);
    openZenithBtn.onClick = [] { juce::URL (kZenithUrl).launchInDefaultBrowser(); };
    addAndMakeVisible (openZenithBtn);

    copyReportBtn.setColour (juce::TextButton::buttonColourId, kCardBg);
    copyReportBtn.setColour (juce::TextButton::textColourOffId, kTextMain);
    copyReportBtn.onClick = [this] {
        juce::SystemClipboard::copyTextToClipboard (audioProcessor.buildDiagnosticReport());
        statusLabel.setText (juce::String::fromUTF8 ("진단 리포트 복사 완료! '제니스 AI 열기' 눌러 붙여넣으세요."), juce::dontSendNotification);
    };
    addAndMakeVisible (copyReportBtn);

    openSoundLabBtn.setColour (juce::TextButton::buttonColourId, kCardBg);
    openSoundLabBtn.setColour (juce::TextButton::textColourOffId, kGold);
    openSoundLabBtn.onClick = [] { juce::URL (kSoundLabUrl).launchInDefaultBrowser(); };
    addAndMakeVisible (openSoundLabBtn);

    startTimerHz (20);
}

void ZenithAIAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBgDark);
    g.setColour (kGold);
    g.fillRect (0, 0, getWidth(), 3);

    // 4 Stat cards
    const char* labels[4] = { "LUFS (Momentary)", "TRUE PEAK", "DYNAMIC (DR)", "STEREO CORR" };
    for (int i = 0; i < 4; ++i)
    {
        juce::Rectangle<float> c (20.0f + i * 172.0f, 76.0f, 162.0f, 74.0f);
        g.setColour (kCardBg);
        g.fillRoundedRectangle (c, 10.0f);
        g.setColour (kGold.withAlpha (0.3f));
        g.drawRoundedRectangle (c, 10.0f, 1.0f);
        g.setColour (kTextSub);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (labels[i], (int) c.getX(), (int) c.getY() + 8, (int) c.getWidth(), 16, juce::Justification::centred);
    }

    // L/R + 3-Band card
    juce::Rectangle<float> meterCard (20.0f, 164.0f, 680.0f, 134.0f);
    g.setColour (kCardBg);
    g.fillRoundedRectangle (meterCard, 10.0f);
    g.setColour (kGold.withAlpha (0.28f));
    g.drawRoundedRectangle (meterCard, 10.0f, 1.0f);

    auto drawHBar = [&g] (float x, float y, float w, float h, const char* lbl, float db, juce::Colour col)
    {
        g.setColour (kTextSub);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (lbl, (int) x, (int) y - 2, 74, 16, juce::Justification::left);

        juce::Rectangle<float> bg (x + 76.0f, y, w - 76.0f, h);
        g.setColour (kBgDark);
        g.fillRoundedRectangle (bg, 4.0f);
        const float norm = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (db > -1.0f ? kAlert : col);
        g.fillRoundedRectangle (bg.withWidth (bg.getWidth() * norm), 4.0f);
    };

    drawHBar (36, 180, 644, 13, "L PEAK", smPeakL, kTeal);
    drawHBar (36, 202, 644, 13, "R PEAK", smPeakR, kTeal);
    drawHBar (36, 234, 644, 11, "LOW <250", smLow, juce::Colour (0xff3a86ff));
    drawHBar (36, 254, 644, 11, "MID 250-4k", smMid, kGold);
    drawHBar (36, 274, 644, 11, "HIGH >4k", smHigh, kTeal);

    // Advice strip
    juce::Rectangle<float> advCard (20.0f, 310.0f, 680.0f, 40.0f);
    g.setColour (kCardBg);
    g.fillRoundedRectangle (advCard, 8.0f);
    g.setColour (kGold.withAlpha (0.55f));
    g.drawRoundedRectangle (advCard, 8.0f, 1.0f);
}

void ZenithAIAudioProcessorEditor::resized()
{
    titleLabel.setBounds (20, 12, 370, 28);
    subtitleLabel.setBounds (20, 42, 420, 18);

    genreBox.setBounds (460, 16, 240, 28);
    abBypassBtn.setBounds (460, 48, 120, 22);
    autoGainBtn.setBounds (584, 48, 116, 22);

    lufsValueLabel.setBounds (20, 104, 162, 34);
    tpValueLabel.setBounds   (192, 104, 162, 34);
    drValueLabel.setBounds   (364, 104, 162, 34);
    corrValueLabel.setBounds (536, 104, 162, 34);

    adviceLabel.setBounds (34, 316, 652, 28);

    inputTrimLabel.setBounds (20, 362, 112, 22);
    inputTrimSlider.setBounds (134, 362, 220, 22);
    outputTrimLabel.setBounds (370, 362, 112, 22);
    outputTrimSlider.setBounds (484, 362, 216, 22);

    openZenithBtn.setBounds   (20, 398, 220, 42);
    copyReportBtn.setBounds   (250, 398, 220, 42);
    openSoundLabBtn.setBounds (480, 398, 220, 42);

    statusLabel.setBounds (20, 448, 680, 22);
}

void ZenithAIAudioProcessorEditor::timerCallback()
{
    const float pL = audioProcessor.getPeakLeftDb();
    const float pR = audioProcessor.getPeakRightDb();
    const float lufs = audioProcessor.getMomentaryLufs();
    const float tp = audioProcessor.getTruePeakDb();
    const float dr = audioProcessor.getCrestFactorDb();
    const float corr = audioProcessor.getCorrelation();

    smPeakL = (pL > smPeakL) ? pL : (smPeakL * 0.85f + pL * 0.15f);
    smPeakR = (pR > smPeakR) ? pR : (smPeakR * 0.85f + pR * 0.15f);
    smLow   = smLow  * 0.85f + audioProcessor.getLowBandDb()  * 0.15f;
    smMid   = smMid  * 0.85f + audioProcessor.getMidBandDb()  * 0.15f;
    smHigh  = smHigh * 0.85f + audioProcessor.getHighBandDb() * 0.15f;
    smCorr  = smCorr * 0.85f + corr * 0.15f;

    lufsValueLabel.setText (lufs <= -90.0f ? "--" : juce::String (lufs, 1) + " LUFS", juce::dontSendNotification);
    tpValueLabel.setText   (tp   <= -90.0f ? "--" : juce::String (tp, 1) + " dB", juce::dontSendNotification);
    tpValueLabel.setColour (juce::Label::textColourId, tp > -1.0f ? kAlert : kTeal);
    drValueLabel.setText   (juce::String (dr, 1) + " dB", juce::dontSendNotification);
    corrValueLabel.setText (juce::String (smCorr, 2), juce::dontSendNotification);
    corrValueLabel.setColour (juce::Label::textColourId, smCorr < 0.0f ? kAlert : kTeal);

    adviceLabel.setText (audioProcessor.buildShortAdvice(), juce::dontSendNotification);
    repaint();
}
