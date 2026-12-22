#include "Tele.h"
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Identity.h"
#include "Sprak.h"

// Utseende: MASKINHALLEN-temat (Tele.h) — krämvita paneler, kolgrå tryck och BETONGs stålblå signalfärg.
namespace BetongColours
{
const juce::Colour ground   = tema::chassis;
const juce::Colour panel    = tema::paper;
const juce::Colour raised   = tema::knob;
const juce::Colour line     { 0xffcfc6b5 };
const juce::Colour line2    { 0xff9b9486 };
const juce::Colour text     = tema::ink;
const juce::Colour muted    = tema::inkSoft;
// accentfärgen: natriumorange i BETONG, glödande smidesrött i SMIDET
const juce::Colour sodium   = tema::accent;
const juce::Colour sodiumDk = tema::accentDk;
const juce::Colour cold     { 0xff3c6e9e };
const juce::Colour coldDk   { 0xff2d5479 };
const juce::Colour concrete { 0xffb89b3a };

inline juce::Colour lane (int i)
{
    static const juce::Colour c[] = { sodium, sodiumDk, concrete, cold, coldDk, concrete.darker (0.3f), juce::Colour (0xffc0704a), juce::Colour (0xff3f8f7a) };
    return c[(size_t) juce::jlimit (0, 7, i)];
}
} // namespace BetongColours

// All svensk text går genom utf8(): den blir engelsk när EN är valt.
inline juce::String utf8 (const char* s) { return sprak::tr (juce::String::fromUTF8 (s)); }

class BetongLnF : public juce::LookAndFeel_V4
{
public:
    BetongLnF()
    {
        using namespace BetongColours;
        setColour (juce::ResizableWindow::backgroundColourId, ground);
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff393330));
        setColour (juce::TextButton::buttonOnColourId, sodium);
        setColour (juce::TextButton::textColourOffId, tema::paperHi);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff3f3934));
        setColour (juce::ComboBox::textColourId, tema::paperHi);
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff63574d));
        setColour (juce::ComboBox::arrowColourId, sodium);
        setColour (juce::PopupMenu::backgroundColourId, tema::paperHi);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, sodium);
        setColour (juce::PopupMenu::highlightedTextColourId, tema::paperHi);
        setColour (juce::PopupMenu::headerTextColourId, muted);
        setColour (juce::Slider::rotarySliderFillColourId, sodium);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxBackgroundColourId, tema::paperHi);
        setColour (juce::Slider::backgroundColourId, line);
        setColour (juce::Slider::textBoxOutlineColourId, line2);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ListBox::backgroundColourId, panel);
        setColour (juce::ScrollBar::thumbColourId, line2);
        setColour (juce::ToggleButton::textColourId, text);
        setColour (juce::ToggleButton::tickColourId, sodium);
    }

    void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float a0,float a1,juce::Slider& s)override{
        using namespace juce;
        const auto accent=s.findColour(Slider::rotarySliderFillColourId);
        const float d=std::max(8.f,std::min(68.f,std::min(float(w),float(h))-16));
        Rectangle<float> b(float(x)+(w-d)*.5f,float(y)+(h-d)*.5f,d,d);
        g.setGradientFill(ColourGradient(Colour(0xffe1d7bc),b.getX(),b.getY(),Colour(0xff716451),b.getRight(),b.getBottom(),false));g.fillEllipse(b.expanded(4));
        g.setColour(Colour(0xff302923));g.drawEllipse(b.expanded(3),1.2f);g.setColour(Colour(0xff4a4139));
        for(int i=0;i<13;++i){const float a=a0+(a1-a0)*float(i)/12.f;auto c=b.getCentre();auto q=Point<float>(std::sin(a),-std::cos(a));g.drawLine(Line<float>(c+q*(d*.5f+6.f),c+q*(d*.5f+9.f)),1.f);}
        Path track;track.addCentredArc(b.getCentreX(),b.getCentreY(),d*.5f+3,d*.5f+3,0,a0,a1,true);g.setColour(Colour(0xff6e6556));g.strokePath(track,PathStrokeType(2.f));
        Path arc;arc.addCentredArc(b.getCentreX(),b.getCentreY(),d*.5f+3,d*.5f+3,0,a0,a0+(a1-a0)*pos,true);
        g.setColour(accent.brighter(.12f));g.strokePath(arc,PathStrokeType(3.1f));
        g.setGradientFill(ColourGradient(Colour(0xff6a6865),b.getX(),b.getY(),Colour(0xff26282a),b.getRight(),b.getBottom(),false));g.fillEllipse(b);g.setColour(Colour(0xffb3a99b));g.drawEllipse(b.reduced(.7f),.8f);
        g.setColour(Colour(0xff151719));g.drawEllipse(b.reduced(3.0f),1.3f);g.setColour(Colour(0xff85817a).withAlpha(.55f));g.drawEllipse(b.reduced(4.5f),.7f);
        float a=a0+(a1-a0)*pos;auto c=b.getCentre();g.setColour(tema::paperHi);
        g.drawLine(Line<float>(c+Point<float>(std::sin(a),-std::cos(a))*d*.17f,c+Point<float>(std::sin(a),-std::cos(a))*d*.40f),2.2f);
    }

    void drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour& bg,bool over,bool down)override{
        using namespace juce;
        auto r=b.getLocalBounds().toFloat().reduced(1);
        auto accent=b.findColour(TextButton::buttonOnColourId);
        const bool custom=bg!=Colour(0xff393330);
        auto top=b.getToggleState()?accent:(custom?bg.brighter(.12f):Colour(0xff4b4842));auto bottom=b.getToggleState()?accent.darker(.5f):(custom?bg.darker(.3f):Colour(0xff222424));
        if(over)top=top.brighter(.12f);if(down)top=top.darker(.25f);
        g.setGradientFill(ColourGradient(top,r.getX(),r.getY(),bottom,r.getX(),r.getBottom(),false));g.fillRoundedRectangle(r,4);
        g.setColour(Colour(0xff17181a));g.drawRoundedRectangle(r,4,1.2f);
        g.setColour(Colours::white.withAlpha(.17f));g.drawRoundedRectangle(r.reduced(1.3f),3,0.7f);
    }
    void drawToggleButton(juce::Graphics& g,juce::ToggleButton& b,bool over,bool down)override{
        using namespace juce;
        const auto accent=tema::accent;
        auto r=b.getLocalBounds().reduced(2);auto tick=r.removeFromLeft(18).withSizeKeepingCentre(15,15).toFloat();
        g.setColour(b.getToggleState()?accent:Colour(0xff35332f));g.fillRoundedRectangle(tick,2.5f);
        g.setColour(Colour(0xff171719));g.drawRoundedRectangle(tick,2.5f,1);
        if(b.getToggleState()){Path p;p.startNewSubPath(tick.getX()+3,tick.getCentreY());p.lineTo(tick.getX()+6,tick.getBottom()-3);p.lineTo(tick.getRight()-2,tick.getY()+3);g.setColour(tema::paperHi);g.strokePath(p,PathStrokeType(1.8f));}
        g.setFont(FontOptions(13,Font::bold));g.setColour(b.findColour(ToggleButton::textColourId));g.drawFittedText(b.getButtonText(),r.reduced(2,0),Justification::centredLeft,1);
        juce::ignoreUnused(over,down);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return juce::FontOptions (juce::jmin (14.0f, h * 0.56f), juce::Font::bold); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (13.0f, juce::Font::bold); }
    juce::Font getPopupMenuFont() override { return juce::FontOptions (14.0f); }


};

// Ratt med namn under och värde som visas när man skruvar.
class Knob : public juce::Component
{
public:
    Knob()
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.onValueChange = [this] { repaint(); };
        slider.setDoubleClickReturnValue (false, 0.0);
        addAndMakeVisible (slider);
    }

    void attach (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& label)
    {
        attachment.reset();
        name = label;
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
        if (auto* p = state.getParameter (id))
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        repaint();
    }

    void setAccent (juce::Colour c) { slider.setColour (juce::Slider::rotarySliderFillColourId, c); }

    void paint (juce::Graphics& g) override
    {
        using namespace BetongColours;
        auto r = getLocalBounds();
        auto bottom = r.removeFromBottom (28);
        g.setColour (muted);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (sprak::tr (name), bottom.removeFromTop (13), juce::Justification::centred, true);
        g.setColour (text);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText (slider.getTextFromValue (slider.getValue()), bottom, juce::Justification::centred, true);
    }

    void resized() override { slider.setBounds(getLocalBounds().withTrimmedBottom(juce::jmin(28,juce::jmax(0,getHeight()-26)))); }

    juce::Slider slider;

private:
    juce::String name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Liggande reglage med namn framför värdet, t.ex. "SVAJ  20 %".
class BarSlider : public juce::Slider
{
public:
    explicit BarSlider (const juce::String& label) : prefix (label)
    {
        setSliderStyle (juce::Slider::LinearBar);
        setTextBoxStyle (juce::Slider::TextBoxAbove, false, 0, 0);
    }
    juce::String getTextFromValue (double v) override { return sprak::tr (prefix) + "  " + juce::Slider::getTextFromValue (v); }
    juce::String prefix;
};

// Rubrik + mörk ruta, återanvänds för alla paneler.
inline void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, const juce::String& sub = {})
{
    using namespace BetongColours;
    tele::enamel(g,r.toFloat());
    g.setColour(juce::Colour(0xff171719).withAlpha(.40f));g.drawRoundedRectangle(r.toFloat().reduced(.6f),5,1.1f);
    if (title.isNotEmpty())
    {
        auto t = r.reduced (17, 8).removeFromTop (16);
        g.setColour (text);
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawText (sprak::tr (title), t, juce::Justification::centredLeft, true);
        if (sub.isNotEmpty())
        {
            g.setColour (muted);
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (sprak::tr (sub), t, juce::Justification::centredRight, true);
        }
    }
}
