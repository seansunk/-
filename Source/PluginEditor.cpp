#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const juce::Colour kBgDark    { 0xff091f24 };
    const juce::Colour kCardBg    { 0xff0f2e34 };
    const juce::Colour kCardLine  { 0xff1e4d55 };
    const juce::Colour kGold      { 0xffdfb854 };
    const juce::Colour kTeal      { 0xff34d1bf };
    const juce::Colour kAlert     { 0xffff7347 };
    const juce::Colour kTextMain  { 0xfff8fafb };
    const juce::Colour kTextSub   { 0xffb3cbd0 };

    static juce::Typeface::Ptr getPretendardMedium()
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor (
            BinaryData::NotoSansKR_Med_ttf, BinaryData::NotoSansKR_Med_ttfSize);
        return tf;
    }

    static juce::Typeface::Ptr getPretendardSemiBold()
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor (
            BinaryData::NotoSansKR_Bold_ttf, BinaryData::NotoSansKR_Bold_ttfSize);
        return tf;
    }

    static juce::Font uiFont (float h, bool semiBold = false)
    {
        auto tf = semiBold ? getPretendardSemiBold() : getPretendardMedium();
        return juce::Font (juce::FontOptions (tf).withHeight (h)).withExtraKerningFactor (0.018f);
    }

    class ZenithLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        juce::Font getTextButtonFont (juce::TextButton&, int) override { return uiFont (13.5f, true); }
        juce::Font getComboBoxFont (juce::ComboBox&) override          { return uiFont (13.0f, false); }
        juce::Font getPopupMenuFont() override                         { return uiFont (13.0f, false); }
        juce::Font getLabelFont (juce::Label& l) override              { return l.getFont(); }

        void drawButtonBackground (juce::Graphics& g, juce::Button& btn,
                                   const juce::Colour& bg, bool isHover, bool isDown) override
        {
            auto r = btn.getLocalBounds().toFloat().reduced (0.5f);
            auto col = isDown ? bg.darker (0.14f) : (isHover ? bg.brighter (0.09f) : bg);
            g.setColour (col);
            g.fillRoundedRectangle (r, 8.0f);
            if (bg == kCardBg)
            {
                g.setColour (isHover ? kGold.withAlpha (0.85f) : kGold.withAlpha (0.38f));
                g.drawRoundedRectangle (r, 8.0f, 1.0f);
            }
        }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            juce::Rectangle<float> r (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f);
            g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (kGold.withAlpha (0.45f));
            g.drawRoundedRectangle (r, 7.0f, 1.0f);
            juce::Path arrow;
            const float ax = (float) w - 18.0f, ay = (float) h * 0.5f - 2.0f;
            arrow.startNewSubPath (ax, ay);
            arrow.lineTo (ax + 4.5f, ay + 4.5f);
            arrow.lineTo (ax + 9.0f, ay);
            g.setColour (kGold);
            g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
        {
            const float sz = 14.0f;
            juce::Rectangle<float> box (2.0f, ((float) b.getHeight() - sz) * 0.5f, sz, sz);
            g.setColour (b.getToggleState() ? kGold : kCardBg);
            g.fillRoundedRectangle (box, 3.5f);
            g.setColour (b.getToggleState() ? kGold : kGold.withAlpha (0.5f));
            g.drawRoundedRectangle (box, 3.5f, 1.1f);
            if (b.getToggleState())
            {
                juce::Path p;
                p.startNewSubPath (box.getX() + 3.0f, box.getCentreY());
                p.lineTo (box.getX() + 5.8f, box.getBottom() - 3.5f);
                p.lineTo (box.getRight() - 2.8f, box.getY() + 3.5f);
                g.setColour (kBgDark);
                g.strokePath (p, juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour (kTextMain);
            g.setFont (uiFont (12.5f, false));
            g.drawText (b.getButtonText(), 22, 0, b.getWidth() - 22, b.getHeight(), juce::Justification::centredLeft, true);
        }
    };

    static ZenithLookAndFeel& getZenithLaf()
    {
        static ZenithLookAndFeel laf;
        return laf;
    }
}

ZenithAIAudioProcessorEditor::ZenithAIAudioProcessorEditor (ZenithAIAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    smBands.fill (-96.0f);
    setLookAndFeel (&getZenithLaf());
    setSize (760, 520);

    titleLabel.setText (juce::String::fromUTF8 ("ZENITH AI v3.2  ·  10밴드 자동 마스터링"), juce::dontSendNotification);
    titleLabel.setFont (uiFont (21.5f, true));
    titleLabel.setColour (juce::Label::textColourId, kGold);
    addAndMakeVisible (titleLabel);

    subtitleLabel.setText (juce::String::fromUTF8 ("sea&sun  ·  3초 분석 10밴드 EQ · 컴프 · 리미터(-1.0 dBTP) 자동 세팅"), juce::dontSendNotification);
    subtitleLabel.setFont (uiFont (12.5f, false));
    subtitleLabel.setColour (juce::Label::textColourId, kTextSub);
    addAndMakeVisible (subtitleLabel);

    int id = 1;
    for (const auto& g : ZenithAIAudioProcessor::getGenreTargets())
        genreBox.addItem (juce::String::fromUTF8 (g.name), id++);
    genreBox.setColour (juce::ComboBox::backgroundColourId, kCardBg);
    genreBox.setColour (juce::ComboBox::textColourId, kTextMain);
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
        l.setFont (uiFont (22.0f, true));
        l.setColour (juce::Label::textColourId, col);
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    };
    styleStat (lufsValueLabel, kGold);
    styleStat (tpValueLabel, kTeal);
    styleStat (drValueLabel, kTextMain);
    styleStat (corrValueLabel, kTeal);

    adviceLabel.setFont (uiFont (12.5f, false));
    adviceLabel.setColour (juce::Label::textColourId, kTextMain);
    addAndMakeVisible (adviceLabel);

    statusLabel.setText (juce::String::fromUTF8 ("반주 0.8 : 보컬 1.0 : 간주 1.2  ·  SONAR X3 / Cubase / FL / Ableton / Studio One / Reaper"), juce::dontSendNotification);
    statusLabel.setFont (uiFont (12.5f, false));
    statusLabel.setColour (juce::Label::textColourId, kTextSub);
    addAndMakeVisible (statusLabel);

    auto setupSlider = [this] (juce::Slider& s, juce::Label& l, const char* nm)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 24);
        s.setColour (juce::Slider::thumbColourId, kGold);
        s.setColour (juce::Slider::trackColourId, kGold.withAlpha (0.8f));
        s.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff061519));
        s.setColour (juce::Slider::textBoxTextColourId, kTextMain);
        s.setColour (juce::Slider::textBoxOutlineColourId, kCardLine);
        s.setColour (juce::Slider::textBoxBackgroundColourId, kCardBg);
        addAndMakeVisible (s);
        l.setText (nm, juce::dontSendNotification);
        l.setFont (uiFont (12.5f, false));
        l.setColour (juce::Label::textColourId, kTextSub);
        addAndMakeVisible (l);
    };
    setupSlider (inputTrimSlider, inputTrimLabel, "Input Trim (dB)");
    setupSlider (outputTrimSlider, outputTrimLabel, "Output Trim (dB)");

    inputAttach  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, "inputTrim", inputTrimSlider);
    outputAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, "outputTrim", outputTrimSlider);

    autoMasterBtn.setColour (juce::TextButton::buttonColourId, kGold);
    autoMasterBtn.setColour (juce::TextButton::textColourOffId, kBgDark);
    autoMasterBtn.onClick = [this] { audioProcessor.startAutoMasterLearn(); };
    addAndMakeVisible (autoMasterBtn);

    resetMasterBtn.setColour (juce::TextButton::buttonColourId, kCardBg);
    resetMasterBtn.setColour (juce::TextButton::textColourOffId, kTextSub);
    resetMasterBtn.onClick = [this] { audioProcessor.resetAutoMaster(); };
    addAndMakeVisible (resetMasterBtn);

    copyReportBtn.setColour (juce::TextButton::buttonColourId, kCardBg);
    copyReportBtn.setColour (juce::TextButton::textColourOffId, kTextMain);
    copyReportBtn.onClick = [this] {
        juce::SystemClipboard::copyTextToClipboard (audioProcessor.buildDiagnosticReport());
        statusLabel.setText (juce::String::fromUTF8 ("10밴드 진단 리포트 복사 완료! '제니스 AI' 눌러 붙여넣으세요."), juce::dontSendNotification);
    };
    addAndMakeVisible (copyReportBtn);

    openZenithBtn.setColour (juce::TextButton::buttonColourId, kCardBg);
    openZenithBtn.setColour (juce::TextButton::textColourOffId, kGold);
    openZenithBtn.onClick = [] { juce::URL (kZenithUrl).launchInDefaultBrowser(); };
    addAndMakeVisible (openZenithBtn);

    startTimerHz (20);
}

ZenithAIAudioProcessorEditor::~ZenithAIAudioProcessorEditor() { setLookAndFeel (nullptr); }

void ZenithAIAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBgDark);
    g.setColour (kGold);
    g.fillRect (0, 0, getWidth(), 3);

    // 4 Stat cards
    const char* labels[4] = { "LUFS (Momentary)", "TRUE PEAK", "DYNAMIC (DR)", "STEREO CORR" };
    for (int i = 0; i < 4; ++i)
    {
        juce::Rectangle<float> c (20.0f + i * 182.0f, 76.0f, 174.0f, 70.0f);
        g.setColour (kCardBg);
        g.fillRoundedRectangle (c, 10.0f);
        g.setColour (kCardLine);
        g.drawRoundedRectangle (c, 10.0f, 1.0f);
        g.setColour (kTextSub);
        g.setFont (uiFont (12.5f, false));
        g.drawText (labels[i], (int) c.getX(), (int) c.getY() + 8, (int) c.getWidth(), 16, juce::Justification::centred);
    }

    // 10-Band Spectrum + Auto-EQ Card
    juce::Rectangle<float> specCard (20.0f, 158.0f, 720.0f, 180.0f);
    g.setColour (kCardBg);
    g.fillRoundedRectangle (specCard, 10.0f);
    g.setColour (kCardLine);
    g.drawRoundedRectangle (specCard, 10.0f, 1.0f);

    static const char* bandLbl[10] = { "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k" };
    const float barAreaX = 36.0f, barAreaY = 178.0f, barAreaW = 688.0f, barMaxH = 104.0f;
    const float slotW = barAreaW / 10.0f;

    // Subtle 0dB reference line for EQ curve
    const float eqMidY = barAreaY + barMaxH * 0.5f;
    g.setColour (kCardLine.withAlpha (0.7f));
    g.drawHorizontalLine ((int) eqMidY, barAreaX, barAreaX + barAreaW);

    juce::Path eqCurve;
    for (int i = 0; i < 10; ++i)
    {
        const float bx = barAreaX + i * slotW + 10.0f;
        const float bw = slotW - 20.0f;
        const float norm = juce::jlimit (0.0f, 1.0f, (smBands[(size_t) i] + 62.0f) / 56.0f);
        const float bh = barMaxH * norm;

        juce::Rectangle<float> bg (bx, barAreaY, bw, barMaxH);
        g.setColour (juce::Colour (0xff061519));
        g.fillRoundedRectangle (bg, 4.0f);

        juce::Colour barCol = (i < 3) ? juce::Colour (0xff4ea8ff) : ((i < 7) ? kGold : kTeal);
        g.setColour (barCol.withAlpha (0.85f));
        g.fillRoundedRectangle (bx, barAreaY + barMaxH - bh, bw, bh, 4.0f);

        // Freq label
        g.setColour (kTextSub);
        g.setFont (uiFont (12.0f, true));
        g.drawText (bandLbl[i], (int) (barAreaX + i * slotW), (int) (barAreaY + barMaxH + 5), (int) slotW, 16, juce::Justification::centred);

        // Applied EQ Gain readout (+1.2 / -0.8)
        const float eqg = audioProcessor.getBandEqGainDb (i);
        g.setColour (audioProcessor.isAutoMasterApplied() ? (eqg >= 0.0f ? kGold : kTeal) : kTextSub.withAlpha (0.45f));
        g.setFont (uiFont (12.5f, false));
        const juce::String gtxt = (eqg >= 0.05f ? "+" : "") + juce::String (eqg, 1);
        g.drawText (gtxt, (int) (barAreaX + i * slotW), (int) (barAreaY + barMaxH + 22), (int) slotW, 14, juce::Justification::centred);

        const float cx = bx + bw * 0.5f;
        const float cy = eqMidY - juce::jlimit (-4.0f, 4.0f, eqg) * 10.0f;
        if (i == 0) eqCurve.startNewSubPath (cx, cy);
        else        eqCurve.lineTo (cx, cy);
    }

    if (audioProcessor.isAutoMasterApplied())
    {
        g.setColour (kGold);
        g.strokePath (eqCurve, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Advice / Progress bar
    juce::Rectangle<float> advCard (20.0f, 350.0f, 720.0f, 38.0f);
    g.setColour (kCardBg);
    g.fillRoundedRectangle (advCard, 8.0f);
    if (audioProcessor.isLearning())
    {
        g.setColour (kGold.withAlpha (0.30f));
        g.fillRoundedRectangle (advCard.withWidth (advCard.getWidth() * audioProcessor.getLearnProgress()), 8.0f);
    }
    else if (audioProcessor.isAutoMasterApplied())
    {
        g.setColour (kTeal.withAlpha (0.14f));
        g.fillRoundedRectangle (advCard, 8.0f);
    }
    g.setColour (audioProcessor.isAutoMasterApplied() ? kTeal.withAlpha (0.75f) : kGold.withAlpha (0.55f));
    g.drawRoundedRectangle (advCard, 8.0f, 1.0f);
}

void ZenithAIAudioProcessorEditor::resized()
{
    titleLabel.setBounds (20, 12, 430, 28);
    subtitleLabel.setBounds (20, 42, 460, 20);

    genreBox.setBounds (500, 14, 240, 28);
    abBypassBtn.setBounds (500, 47, 120, 22);
    autoGainBtn.setBounds (624, 47, 116, 22);

    lufsValueLabel.setBounds (20, 102, 174, 34);
    tpValueLabel.setBounds   (202, 102, 174, 34);
    drValueLabel.setBounds   (384, 102, 174, 34);
    corrValueLabel.setBounds (566, 102, 174, 34);

    adviceLabel.setBounds (34, 355, 692, 28);

    inputTrimLabel.setBounds (20, 400, 112, 24);
    inputTrimSlider.setBounds (134, 400, 234, 24);
    outputTrimLabel.setBounds (392, 400, 112, 24);
    outputTrimSlider.setBounds (506, 400, 234, 24);

    autoMasterBtn.setBounds  (20, 436, 240, 42);
    resetMasterBtn.setBounds (270, 436, 120, 42);
    copyReportBtn.setBounds  (400, 436, 170, 42);
    openZenithBtn.setBounds  (580, 436, 160, 42);

    statusLabel.setBounds (20, 488, 720, 22);
}

void ZenithAIAudioProcessorEditor::timerCallback()
{
    const float lufs = audioProcessor.getMomentaryLufs();
    const float tp   = audioProcessor.getTruePeakDb();
    const float dr   = audioProcessor.getCrestFactorDb();
    const float corr = audioProcessor.getCorrelation();
    smCorr = smCorr * 0.85f + corr * 0.15f;

    for (int i = 0; i < ZenithAIAudioProcessor::kNumBands; ++i)
    {
        const float v = audioProcessor.getBandDb (i);
        smBands[(size_t) i] = (v > smBands[(size_t) i]) ? v : (smBands[(size_t) i] * 0.82f + v * 0.18f);
    }

    lufsValueLabel.setText (lufs <= -90.0f ? "--" : juce::String (lufs, 1) + " LUFS", juce::dontSendNotification);
    tpValueLabel.setText   (tp   <= -90.0f ? "--" : juce::String (tp, 1) + " dB", juce::dontSendNotification);
    tpValueLabel.setColour (juce::Label::textColourId, tp > -1.0f ? kAlert : kTeal);
    drValueLabel.setText   (juce::String (dr, 1) + " dB", juce::dontSendNotification);
    corrValueLabel.setText (juce::String (smCorr, 2), juce::dontSendNotification);
    corrValueLabel.setColour (juce::Label::textColourId, smCorr < 0.0f ? kAlert : kTeal);

    adviceLabel.setText (audioProcessor.buildShortAdvice(), juce::dontSendNotification);

    if (audioProcessor.isLearning())
        autoMasterBtn.setButtonText (juce::String::fromUTF8 ("분석 중… ") + juce::String ((int) (audioProcessor.getLearnProgress() * 100.0f)) + "%");
    else if (audioProcessor.isAutoMasterApplied())
        autoMasterBtn.setButtonText (juce::String::fromUTF8 ("10밴드 다시 분석"));
    else
        autoMasterBtn.setButtonText (juce::String::fromUTF8 ("AI Auto-Master"));

    repaint();
}
