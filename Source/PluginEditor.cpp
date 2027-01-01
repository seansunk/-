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
            BinaryData::PretendardMedium_otf, BinaryData::PretendardMedium_otfSize);
        return tf;
    }

    static juce::Typeface::Ptr getPretendardSemiBold()
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor (
            BinaryData::PretendardSemiBold_otf, BinaryData::PretendardSemiBold_otfSize);
        return tf;
    }

    static juce::Font uiFont (float h, bool semiBold = false)
    {
        auto tf = semiBold ? getPretendardSemiBold() : getPretendardMedium();
        return juce::Font (juce::FontOptions (tf).withHeight (h));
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
            auto col = bg;
            if (isDown)       col = bg.darker (0.14f);
            else if (isHover) col = bg.brighter (0.09f);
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
            const float ax = (float) w - 18.0f;
            const float ay = (float) h * 0.5f - 2.0f;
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
            g.setFont (uiFont (12.0f, false));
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
    setLookAndFeel (&getZenithLaf());
    setSize (720, 480);

    titleLabel.setText (juce::String::fromUTF8 ("ZENITH AI v3.0  ·  자동 마스터링"), juce::dontSendNotification);
    titleLabel.setFont (uiFont (22.0f, true));
    titleLabel.setColour (juce::Label::textColourId, kGold);
    addAndMakeVisible (titleLabel);

    subtitleLabel.setText (juce::String::fromUTF8 ("sea&sun  ·  3초 분석 EQ · 컴프 · 리미터(-1.0 dBTP) 자동 세팅"), juce::dontSendNotification);
    subtitleLabel.setFont (uiFont (12.0f, false));
    subtitleLabel.setColour (juce::Label::textColourId, kTextSub);
    addAndMakeVisible (subtitleLabel);

    int id = 1;
    for (const auto& g : ZenithAIAudioProcessor::getGenreTargets())
        genreBox.addItem (juce::String::fromUTF8 (g.name), id++);
    genreBox.setColour (juce::ComboBox::backgroundColourId, kCardBg);
    genreBox.setColour (juce::ComboBox::textColourId, kTextMain);
    genreBox.setColour (juce::ComboBox::outlineColourId, kGold.withAlpha (0.45f));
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
        l.setFont (uiFont (23.0f, true));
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
    statusLabel.setFont (uiFont (11.5f, false));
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
        l.setFont (uiFont (12.0f, false));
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
        statusLabel.setText (juce::String::fromUTF8 ("진단 리포트 복사 완료! '제니스 AI' 눌러 붙여넣으세요."), juce::dontSendNotification);
    };
    addAndMakeVisible (copyReportBtn);

    openZenithBtn.setColour (juce::TextButton::buttonColourId, kCardBg);
    openZenithBtn.setColour (juce::TextButton::textColourOffId, kGold);
    openZenithBtn.onClick = [] { juce::URL (kZenithUrl).launchInDefaultBrowser(); };
    addAndMakeVisible (openZenithBtn);

    startTimerHz (20);
}

ZenithAIAudioProcessorEditor::~ZenithAIAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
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
        juce::Rectangle<float> c (20.0f + i * 172.0f, 78.0f, 162.0f, 74.0f);
        g.setColour (kCardBg);
        g.fillRoundedRectangle (c, 10.0f);
        g.setColour (kCardLine);
        g.drawRoundedRectangle (c, 10.0f, 1.0f);
        g.setColour (kTextSub);
        g.setFont (uiFont (11.5f, false));
        g.drawText (labels[i], (int) c.getX(), (int) c.getY() + 10, (int) c.getWidth(), 16, juce::Justification::centred);
    }

    // L/R + 3-Band card
    juce::Rectangle<float> meterCard (20.0f, 164.0f, 680.0f, 134.0f);
    g.setColour (kCardBg);
    g.fillRoundedRectangle (meterCard, 10.0f);
    g.setColour (kCardLine);
    g.drawRoundedRectangle (meterCard, 10.0f, 1.0f);

    auto drawHBar = [&g] (float x, float y, float w, float h, const char* lbl, float db, juce::Colour col)
    {
        g.setColour (kTextSub);
        g.setFont (uiFont (11.5f, true));
        g.drawText (lbl, (int) x, (int) y - 2, 78, 16, juce::Justification::left);

        juce::Rectangle<float> bg (x + 80.0f, y, w - 80.0f, h);
        g.setColour (juce::Colour (0xff061519));
        g.fillRoundedRectangle (bg, 4.0f);
        const float norm = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (db > -1.0f ? kAlert : col);
        g.fillRoundedRectangle (bg.withWidth (bg.getWidth() * norm), 4.0f);
    };

    drawHBar (36, 180, 644, 13, "L PEAK", smPeakL, kTeal);
    drawHBar (36, 202, 644, 13, "R PEAK", smPeakR, kTeal);
    drawHBar (36, 234, 644, 11, "LOW <250", smLow, juce::Colour (0xff4ea8ff));
    drawHBar (36, 254, 644, 11, "MID 250-4k", smMid, kGold);
    drawHBar (36, 274, 644, 11, "HIGH >4k", smHigh, kTeal);

    // Advice / Auto-Master status bar (+ progress fill when learning)
    juce::Rectangle<float> advCard (20.0f, 310.0f, 680.0f, 40.0f);
    g.setColour (kCardBg);
    g.fillRoundedRectangle (advCard, 8.0f);
    if (audioProcessor.isLearning())
    {
        const float p = audioProcessor.getLearnProgress();
        g.setColour (kGold.withAlpha (0.28f));
        g.fillRoundedRectangle (advCard.withWidth (advCard.getWidth() * p), 8.0f);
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
    titleLabel.setBounds (20, 12, 390, 28);
    subtitleLabel.setBounds (20, 42, 430, 20);

    genreBox.setBounds (460, 16, 240, 28);
    abBypassBtn.setBounds (460, 49, 120, 22);
    autoGainBtn.setBounds (584, 49, 116, 22);

    lufsValueLabel.setBounds (20, 106, 162, 34);
    tpValueLabel.setBounds   (192, 106, 162, 34);
    drValueLabel.setBounds   (364, 106, 162, 34);
    corrValueLabel.setBounds (536, 106, 162, 34);

    adviceLabel.setBounds (34, 316, 652, 28);

    inputTrimLabel.setBounds (20, 362, 112, 24);
    inputTrimSlider.setBounds (134, 362, 220, 24);
    outputTrimLabel.setBounds (370, 362, 112, 24);
    outputTrimSlider.setBounds (484, 362, 216, 24);

    autoMasterBtn.setBounds   (20, 398, 224, 42);
    resetMasterBtn.setBounds  (254, 398, 120, 42);
    copyReportBtn.setBounds   (384, 398, 156, 42);
    openZenithBtn.setBounds   (550, 398, 150, 42);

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

    if (audioProcessor.isLearning())
        autoMasterBtn.setButtonText (juce::String::fromUTF8 ("분석 중… ") + juce::String ((int) (audioProcessor.getLearnProgress() * 100.0f)) + "%");
    else if (audioProcessor.isAutoMasterApplied())
        autoMasterBtn.setButtonText (juce::String::fromUTF8 ("Auto-Master 다시 분석"));
    else
        autoMasterBtn.setButtonText (juce::String::fromUTF8 ("AI Auto-Master"));

    repaint();
}
