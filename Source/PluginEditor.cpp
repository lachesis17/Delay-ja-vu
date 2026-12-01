#include "PluginProcessor.h"
#include "PluginEditor.h"

void RotaryLookAndFeel::drawRotarySlider(juce::Graphics &g, int x, int y, int width, int height, float currentValue,
float rotaryStartAngle, float rotaryEndAngle, juce::Slider &slider)
{
    using namespace juce;

    auto yOffset = JUCE_LIVE_CONSTANT(10);
    auto bounds = Rectangle<float>(static_cast<float>(x), static_cast<float>(y) + static_cast<float>(yOffset), static_cast<float>(width), static_cast<float>(height));

    // gradient colors
    auto enabled = dynamic_cast<RotarySliderToggle*>(&slider) ? dynamic_cast<RotarySliderToggle*>(&slider)->getSliderState() : true;
    float alpha = dynamic_cast<RotarySliderToggle*>(&slider) ? dynamic_cast<RotarySliderToggle*>(&slider)->getAlpha() : 1.0f;

    ColourGradient enabledGradient = getSliderGradient(width, height, true);
    ColourGradient disabledGradient = getSliderGradient(width, height, false);
    ColourGradient currentGradient = enabled ? enabledGradient : disabledGradient;

    currentGradient.clearColours();
    for (int i = 0; i < enabledGradient.getNumColours(); ++i)
    {
        Colour col = enabledGradient.getColour(i).interpolatedWith(disabledGradient.getColour(i), 1.0f - alpha);
        currentGradient.addColour(enabledGradient.getColourPosition(i), col);
    }

    g.setGradientFill(currentGradient);
    g.fillEllipse(bounds.reduced(JUCE_LIVE_CONSTANT(15.f)));

    // value arcs
    auto endValueAngle = rotaryStartAngle + currentValue * (rotaryEndAngle - rotaryStartAngle); // set the max angle of the value arc to the current value
    auto valueLineWidth = jmin(4.0f, width * 0.05f);
    auto valueArcOuterRadius = (width * 0.55f + valueLineWidth) * JUCE_LIVE_CONSTANT(0.9f); // value arc outside slider bounds, bigger than half the width

    Path backgroundArc;
    backgroundArc.addCentredArc(bounds.getCentreX(), bounds.getCentreY(), valueArcOuterRadius, valueArcOuterRadius,
                                0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(enabled ? Colour(63u, 72u, 204u).withMultipliedAlpha(JUCE_LIVE_CONSTANT(0.35f)) : Colours::black);
    g.strokePath(backgroundArc, PathStrokeType(valueLineWidth, PathStrokeType::curved));

    Path valueArc;
    valueArc.addCentredArc(bounds.getCentreX(), bounds.getCentreY(), valueArcOuterRadius, valueArcOuterRadius,
                           0.0f, rotaryStartAngle, endValueAngle, true);
    g.setColour(enabled ? Colour(250u, 250u, 250u) : Colours::grey);
    g.strokePath(valueArc, PathStrokeType(valueLineWidth, PathStrokeType::curved));


    g.setColour(enabled ? Colour(250u, 250u, 250u) : Colour(Colours::black));
    g.drawEllipse(bounds.reduced(JUCE_LIVE_CONSTANT(15.f)), 2.5f); // white border for all the sliders

    if(auto* rswl = dynamic_cast<RotarySliderWithLabels*>(&slider))
    {
        auto center = bounds.getCentre();
        Path p;

        Rectangle<float> r;
        r.setLeft(center.getX() - 3.5f);
        r.setRight(center.getX() + 3.5f);
        r.setTop((bounds.getY() + yOffset) * JUCE_LIVE_CONSTANT(1.2f)); // adjust to set the value line to fit inside reduced bounds
        r.setBottom(center.getY() - rswl->getTextHeight() * 1.5f);

        p.addRoundedRectangle(r, 2.f);
        jassert(rotaryStartAngle < rotaryEndAngle);

        auto sliderAngRad = jmap(currentValue, 0.f, 1.f, rotaryStartAngle, rotaryEndAngle);

        p.applyTransform(AffineTransform().rotated(sliderAngRad, center.getX(), center.getY()));

        g.fillPath(p);

        g.setFont(rswl->getTextHeight());
        auto text = rswl->getDisplayString();
        juce::TextLayout layout;
        layout.createLayout(juce::AttributedString(text), 200.f);
        auto strWidth = layout.getWidth();

        r.setSize(strWidth + 30.f, (rswl->getTextHeight() + 8.75f));
        r.setCentre(center);

        g.setColour(enabled ? Colours::black : Colours::white);
        g.drawRoundedRectangle(r, 12,1);
        g.fillRoundedRectangle(r, 12);
        //g.fillRect(r);

        g.setColour(enabled ? Colours::white : Colours::black);
        const juce::Typeface::Ptr font = juce::Typeface::createSystemTypefaceFor(BinaryData::Orbitron_ttf, BinaryData::Orbitron_ttfSize);
        float labelFontSize = slider.getProperties()["labelFontSize"]; // use the private member vars of each slider class
        juce::FontOptions fontOptions = juce::FontOptions(font).withHeight(labelFontSize).withStyle("plain");
        g.setFont(juce::Font(fontOptions)); // slider labels
        g.drawFittedText(text, r.toNearestInt(), Justification::centred, 1);
    }
}

juce::ColourGradient RotaryLookAndFeel::getSliderGradient(int width, int height, bool enabled) const
{
    if (enabled)
    {
    return juce::ColourGradient(
    juce::Colour(43u, 52u, 177u), 0.175f * width, 0.175f * height,
    juce::Colour(10u, 12u, 68u), 0.75f * width, 0.75f * height, true);
    }
    else
    {
    return juce::ColourGradient(
    juce::Colour(juce::Colours::lightgrey), 0.175f * width, 0.175f * height,
    juce::Colour(juce::Colours::darkgrey), 0.75f * width, 0.75f * height, true);
    }
}

void RotaryLookAndFeel::drawToggleButton(juce::Graphics &g,
                        juce::ToggleButton &toggleButton,
                        [[maybe_unused]] bool shouldDrawButtonAsHighlighted,
                        [[maybe_unused]] bool shouldDrawButtonAsDown)
{
    using namespace juce;
    Path powerButton, shadowPath;

    auto bounds = toggleButton.getLocalBounds();
    // g.setColour(Colours::yellow);
    // g.drawRect(bounds);

    bool scale = bounds.getWidth() > bounds.getHeight();
    auto size = scale ?  bounds.getHeight() * 0.2f : bounds.getHeight() * JUCE_LIVE_CONSTANT(0.2f); // toggle button size
    auto r = bounds.withSizeKeepingCentre(static_cast<int>(size), static_cast<int>(size)).toFloat();

    float ang = 25.f;
    size -= 7;;

    powerButton.addCentredArc(r.getCentreX(), r.getCentreY(), size * 0.5f, size * 0.5f, 0.f, degreesToRadians(ang), degreesToRadians(360.f - ang), true);
    powerButton.startNewSubPath(r.getCentreX(), r.getY());
    powerButton.lineTo(r.getCentre());

    PathStrokeType pst(2.f, PathStrokeType::JointStyle::curved);

    // auto shadowRadius = size * 0.5f + (size * 0.1f); // make a drop shadow that's slightly larger than the button
    // auto shadowTop = r.getCentre() - juce::Point<float>(shadowRadius, shadowRadius);
    // shadowPath.addEllipse(shadowTop.x, shadowTop.y, shadowRadius * 2, shadowRadius * 2);
    // if (auto *eb = dynamic_cast<EnableButton*>(&toggleButton))  // if you can cast one of the widgets to this class, do this (dynamic_cast)
    // {
    //     DropShadow shadow(Colour(30u, 20u, 75u).withAlpha(eb->getAlpha()), 10, Point<int>(0, 0));
    //     shadow.drawForPath(g, shadowPath);
    // }

    float alpha = (dynamic_cast<EnableButton*>(&toggleButton))->getAlpha();
    Colour blendedColour = Colours::dimgrey.interpolatedWith(Colour(63u, 72u, 204u), alpha);

    g.setColour(blendedColour);
    g.strokePath(powerButton, pst);
    g.drawEllipse(r, 2);
}

void RotarySliderWithLabels::paint(juce::Graphics &g)
{
    using namespace juce;

    auto startAng = degreesToRadians(180.f + 45.f);
    auto endAng = degreesToRadians(180.f - 45.f) + MathConstants<float>::twoPi;

    auto range = getRange();

    auto sliderBounds = getSliderBounds();

    // g.setColour(Colours::red);
    // g.drawRect(getLocalBounds());
    // g.setColour(Colours::yellow);
    // g.drawRect(sliderBounds);

    getLookAndFeel().drawRotarySlider(g, sliderBounds.getX(), sliderBounds.getY(), sliderBounds.getWidth(), sliderBounds.getHeight(),
    static_cast<float>(jmap(getValue(), range.getStart(), range.getEnd(), 0.0, 1.0)), startAng, endAng, *this);
}

juce::Rectangle<int> RotarySliderWithLabels::getSliderBounds() const
{
    auto bounds = getLocalBounds();

    auto size = juce::jmin(bounds.getWidth(), bounds.getHeight());

    size -= static_cast<int>(getTextHeight() * 2);

    juce::Rectangle<int> r;
    r.setSize(size, size);
    r.setCentre(static_cast<int>(bounds.getCentreX()), 0);
    r.setY(2);

    return r;
}

// where knob circle is drawn in editor coords
juce::Rectangle<float> RotarySliderWithLabels::getKnobBounds() const
{
    const auto r = getSliderBounds().toFloat();
    return r.withPosition(static_cast<float>(getX()) + r.getX(), static_cast<float>(getY()) + knobOffsetY);
}

juce::String RotarySliderWithLabels::getDisplayString() const
{
    //return juce::String(getValue());
    if(auto* choiceParam = dynamic_cast<juce::AudioParameterChoice*>(param))
        return choiceParam->getCurrentChoiceName();

    juce::String str;

    if(auto* intParam = dynamic_cast<juce::AudioParameterInt*>(param))
    {
        auto val = getValue();
        str = juce::String(val, 0);
    }
    else if (auto* floatParam = dynamic_cast<juce::AudioParameterFloat*>(param))
    {
        float val = static_cast<float>(getValue());
        str = juce::String(val, 0);
    }
    else
    {
        jassertfalse;
    }

    if(suffix.isNotEmpty())
    {
        str << " ";
        str << suffix;
    }

    return str;
}

//==============================================================================
DelayAudioProcessorEditor::DelayAudioProcessorEditor (DelayAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p),
    delayTimeSliderLeft(*audioProcessor.apvts.getParameter("Delay Left"), "ms"),
    delayTimeSliderAttachmentLeft(audioProcessor.apvts, "Delay Left", delayTimeSliderLeft),
    delayTimeSliderRight(*audioProcessor.apvts.getParameter("Delay Right"), "ms", audioProcessor.apvts, "Dual Delay", 15.5f),
    delayTimeSliderAttachmentRight(audioProcessor.apvts, "Delay Right", delayTimeSliderRight),
    feedbackSlider(*audioProcessor.apvts.getParameter("Feedback"), ""),
    feedbackSliderAttachment(audioProcessor.apvts, "Feedback", feedbackSlider),
    dryWetSlider(*audioProcessor.apvts.getParameter("Dry Wet"), ""),
    dryWetSliderAttachment(audioProcessor.apvts, "Dry Wet", dryWetSlider),
    lowPassSlider(*audioProcessor.apvts.getParameter("Low Pass Freq"), "", audioProcessor.apvts, "Low Pass"),
    lowPassSliderAttachement(audioProcessor.apvts, "Low Pass Freq", lowPassSlider),
    highPassSlider(*audioProcessor.apvts.getParameter("High Pass Freq"), "", audioProcessor.apvts, "High Pass"),
    highPassSliderAttachement(audioProcessor.apvts, "High Pass Freq", highPassSlider),
    reverbSlider(*audioProcessor.apvts.getParameter("Reverb Level"), "", audioProcessor.apvts, "Reverb"),
    reverbSliderAttachement(audioProcessor.apvts, "Reverb Level", reverbSlider),
    chorusSlider(*audioProcessor.apvts.getParameter("Chorus Rate"), "", audioProcessor.apvts, "Chorus"),
    chorusSliderAttachement(audioProcessor.apvts, "Chorus Rate", chorusSlider),
    tapeSlider(*audioProcessor.apvts.getParameter("Tape Drive"), "", audioProcessor.apvts, "Tape"),
    tapeSliderAttachement(audioProcessor.apvts, "Tape Drive", tapeSlider),
    inputVisualiser(p.getInputSignalLevels(), "In"),
    outputVisualiser(p.getOutputSignalLevels(), "Out")
{

    bpmLabel.setText("120 BPM", juce::dontSendNotification);     //bpmLabel.onClick = [this] { this->updateBPMLabel(); };

    bool dualDelayToggled = audioProcessor.apvts.getRawParameterValue("Dual Delay")->load() > 0.5f;
    setSliderState(dualDelayToggled, delayTimeSliderRight);

    bool lowPass = audioProcessor.apvts.getRawParameterValue("Low Pass")->load() > 0.5f;
    setSliderState(lowPass, lowPassSlider);

    bool highPass = audioProcessor.apvts.getRawParameterValue("High Pass")->load() > 0.5f;
    setSliderState(highPass, highPassSlider);

    bool chorus = audioProcessor.apvts.getRawParameterValue("Chorus")->load() > 0.5f;
    setSliderState(chorus, chorusSlider);

    bool reverb = audioProcessor.apvts.getRawParameterValue("Reverb")->load() > 0.5f;
    setSliderState(reverb, reverbSlider);

    bool tape = audioProcessor.apvts.getRawParameterValue("Tape")->load() > 0.5f;
    setSliderState(tape, tapeSlider);

    for( auto* comp: getComps())
    {
        addAndMakeVisible(comp);
    }

    int width = audioProcessor.getAppProperties().getUserSettings()->getIntValue("WindowWidth", defaultWidth);
    int height = audioProcessor.getAppProperties().getUserSettings()->getIntValue("WindowHeight", defaultHeight);

    setSize(width, height);
    setResizable(true,true);
    auto& displays = juce::Desktop::getInstance().getDisplays();
    auto displayOpt = displays.getPrimaryDisplay();

    if (displayOpt) { // Ensure we have a display
        auto& r = *displayOpt;
        int x = r.totalArea.getWidth(); // Use totalArea or userArea depending on your needs
        int y = r.totalArea.getHeight();
        setResizeLimits(800, 550, x, y);
    }

    startTimer(60); // to update bpm
}

DelayAudioProcessorEditor::~DelayAudioProcessorEditor()
{
}

//==============================================================================
void DelayAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill(ColourGradient(Colour(23, 0, 62), 0.125f * (float)getWidth(), 0.125f * (float)getHeight(),
                                     Colour(0, 0, 0), 0.875f * (float)getWidth(), 0.875f * (float)getHeight(), true));
    g.fillAll();

    g.setColour(juce::Colours::white);
    juce::FontOptions fontOptions = juce::FontOptions(typeface).withHeight(15.5f * juce::jmax(0.8f, knobScale)).withStyle("plain");
    g.setFont(juce::Font(fontOptions)); // slider labels, scale with knobs

    // g.setColour(juce::Colours::red);
    // g.drawRect(dryWetSlider.getBounds()); // just used for drawing bbox rects for ui layout

    //== LABELS     (gap from knob edge, at default size)
    drawKnobLabel(g, "Delay Time Left", delayTimeSliderLeft, true, JUCE_LIVE_CONSTANT(42.f));
    drawKnobLabel(g, "Delay Time Right", delayTimeSliderRight, true, JUCE_LIVE_CONSTANT(42.f));
    drawKnobLabel(g, "Feedback", feedbackSlider, false, JUCE_LIVE_CONSTANT(24.f));
    drawKnobLabel(g, "Dry / Wet", dryWetSlider, false, JUCE_LIVE_CONSTANT(24.f));
    drawKnobLabel(g, "Low Pass", lowPassSlider, false, JUCE_LIVE_CONSTANT(8.f));
    drawKnobLabel(g, "High Pass", highPassSlider, false, JUCE_LIVE_CONSTANT(8.f));
    drawKnobLabel(g, "Chorus", chorusSlider, false, JUCE_LIVE_CONSTANT(8.f));
    drawKnobLabel(g, "Tape", tapeSlider, false, JUCE_LIVE_CONSTANT(8.f));
    drawKnobLabel(g, "Reverb", reverbSlider, false, JUCE_LIVE_CONSTANT(8.f));
}

void DelayAudioProcessorEditor::resized()
{
    //== LEVEL VISUALISERS
    const int visualiserMargin = static_cast<int>(getWidth() * visualiserMarginWidth);
    const int visualiserPosY = 100 - LevelVisualiser::topPadding;
    const int visualiserHeight = getHeight() - 200 + LevelVisualiser::topPadding + LevelVisualiser::footerHeight;
    inputVisualiser.setBounds(visualiserMargin, visualiserPosY, LevelVisualiser::preferredWidth, visualiserHeight);
    outputVisualiser.setBounds(getWidth() - visualiserMargin - LevelVisualiser::preferredWidth, visualiserPosY, LevelVisualiser::preferredWidth, visualiserHeight);

    //== KNOB LAYOUT
    // each knob has a spot (centre x, y, size) at default window size
    // knobs move with window resizes, but only grow as much as both width and height allow, so they never overlap
    knobArea = getKnobArea(getWidth(), getHeight());
    defaultKnobArea = getKnobArea(defaultWidth, defaultHeight);
    const float scaleX = knobArea.getWidth() / defaultKnobArea.getWidth();
    const float scaleY = knobArea.getHeight() / defaultKnobArea.getHeight();
    const float maxStretch = JUCE_LIVE_CONSTANT(1.25f);     // 1 = keep default shape, higher = spread knobs further to fill window sizes
    knobScale = juce::jmin(scaleX, scaleY);
    stretchX = juce::jmin(scaleX, knobScale * maxStretch);
    stretchY = juce::jmin(scaleY, knobScale * maxStretch);

    placeKnob(delayTimeSliderLeft, JUCE_LIVE_CONSTANT(200.f), JUCE_LIVE_CONSTANT(221.f), JUCE_LIVE_CONSTANT(222.f));
    placeKnob(delayTimeSliderRight, JUCE_LIVE_CONSTANT(900.f), JUCE_LIVE_CONSTANT(221.f), JUCE_LIVE_CONSTANT(222.f));
    placeKnob(lowPassSlider, JUCE_LIVE_CONSTANT(440.f), JUCE_LIVE_CONSTANT(228.f), JUCE_LIVE_CONSTANT(87.f));
    placeKnob(highPassSlider, JUCE_LIVE_CONSTANT(660.f), JUCE_LIVE_CONSTANT(228.f), JUCE_LIVE_CONSTANT(87.f));
    placeKnob(chorusSlider, JUCE_LIVE_CONSTANT(385.f), JUCE_LIVE_CONSTANT(375.f), JUCE_LIVE_CONSTANT(87.f));     // chorus | tape | reverb row
    placeKnob(tapeSlider, JUCE_LIVE_CONSTANT(550.f), JUCE_LIVE_CONSTANT(375.f), JUCE_LIVE_CONSTANT(87.f));
    placeKnob(reverbSlider, JUCE_LIVE_CONSTANT(715.f), JUCE_LIVE_CONSTANT(375.f), JUCE_LIVE_CONSTANT(87.f));
    placeKnob(feedbackSlider, JUCE_LIVE_CONSTANT(250.f), JUCE_LIVE_CONSTANT(435.f), JUCE_LIVE_CONSTANT(137.f));
    placeKnob(dryWetSlider, JUCE_LIVE_CONSTANT(840.f), JUCE_LIVE_CONSTANT(435.f), JUCE_LIVE_CONSTANT(137.f));

    //== BPM
    bpmLabel.setBounds(juce::Rectangle<int>(100, 30).withCentre(toWindow(550.f, JUCE_LIVE_CONSTANT(127.f)).toInt()));

    int width = getWidth();
    int height = getHeight();
    audioProcessor.getAppProperties().getUserSettings()->setValue("WindowWidth", width);
    audioProcessor.getAppProperties().getUserSettings()->setValue("WindowHeight", height);
}

// space between visualisers, knobs live here
juce::Rectangle<float> DelayAudioProcessorEditor::getKnobArea(int width, int height) const
{
    const int visualiserMargin = static_cast<int>(width * visualiserMarginWidth);
    const float side = static_cast<float>(visualiserMargin + LevelVisualiser::preferredWidth + visualiserGap);
    return { side, 0.f, static_cast<float>(width) - 2.f * side, static_cast<float>(height) };
}

// spot at default size -> spot in current window, stretched out from the middle
juce::Point<float> DelayAudioProcessorEditor::toWindow(float x, float y) const
{
    return { knobArea.getCentreX() + (x - defaultKnobArea.getCentreX()) * stretchX,
             knobArea.getCentreY() + (y - defaultKnobArea.getCentreY()) * stretchY };
}

// x, y = knob centre and size = knob width, all at default size
void DelayAudioProcessorEditor::placeKnob(RotarySliderWithLabels& knob, float x, float y, float size)
{
    const auto centre = toWindow(x, y);
    const float knobSize = size * knobScale;
    const float side = knobSize + knob.getTextHeight() * 2.f;     // getSliderBounds() takes text height off each side

    knob.setBounds(juce::roundToInt(centre.x - side * 0.5f),
                   juce::roundToInt(centre.y - knobSize * 0.5f - RotarySliderWithLabels::knobOffsetY),
                   juce::roundToInt(side), juce::roundToInt(side));
}

void DelayAudioProcessorEditor::drawKnobLabel(juce::Graphics& g, const juce::String& text, const RotarySliderWithLabels& knob, bool above, float gap) const
{
    const auto knobBounds = knob.getKnobBounds();
    const float labelY = above ? knobBounds.getY() - gap * knobScale : knobBounds.getBottom() + gap * knobScale;
    const auto labelBounds = juce::Rectangle<float>(knobBounds.getWidth() + 200.f, g.getCurrentFont().getHeight() * 2.f).withCentre({ knobBounds.getCentreX(), labelY });

    g.drawFittedText(text, labelBounds.toNearestInt(), juce::Justification::centred, 1);
}

void DelayAudioProcessorEditor::setSliderState(bool state, RotarySliderWithLabels &slider)
{
    slider.setSliderEnabled(state);
    slider.animateColor();
    slider.setDoubleClickReturnValue(false, 0);
}

void DelayAudioProcessorEditor::updateBPMLabel()
{
    float currentBPM = audioProcessor.getCurrentBPM();
    if (currentBPM != lastBPM)
    {
        lastBPM = currentBPM;
        bpmLabel.setText(juce::String(currentBPM) + " BPM", juce::dontSendNotification);
    }
}

std::vector<juce::Component*> DelayAudioProcessorEditor::getComps()
{
  return
  {
    &delayTimeSliderLeft,
    &delayTimeSliderRight,
    &feedbackSlider,
    &dryWetSlider,
    &chorusSlider,
    &lowPassSlider,
    &highPassSlider,
    &reverbSlider,
    &tapeSlider,
    &bpmLabel,
    &inputVisualiser,
    &outputVisualiser
  };
}
