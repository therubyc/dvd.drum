#include "DragBar.h"

DragBar::DragBar (DvdDrumProcessor& p)
    : processor (p), font (juce::FontOptions (13.0f, juce::Font::bold))
{
    setOpaque (true);
}

void DragBar::setVoice (int newVoice, const juce::String& newName)
{
    voice = juce::jlimit (0, dvd::kNumVoices - 1, newVoice);
    name = newName;
    message.clear();
    repaint();
}

void DragBar::refresh()
{
    const int now = processor.barsReady();
    if (now != ready)
    {
        ready = now;
        repaint();
    }
}

juce::Rectangle<float> DragBar::button (int index) const
{
    const float s = static_cast<float> (getHeight()) / kHeight;
    return { (250.0f + 104.0f * static_cast<float> (index)) * s, 6.0f * s, 96.0f * s, 26.0f * s };
}

int DragBar::buttonAt (juce::Point<float> at) const
{
    for (int i = 0; i < static_cast<int> (kBars.size()); ++i)
        if (button (i).contains (at))
            return i;
    return -1;
}

juce::String DragBar::hint() const
{
    if (message.isNotEmpty())
        return message;
    if (hot >= 0 && ! usable (hot))
        return "LET THE SONG PLAY " + juce::String (kBars[static_cast<size_t> (hot)]) + (kBars[static_cast<size_t> (hot)] == 1 ? " WHOLE BAR FIRST" : " WHOLE BARS FIRST");
    if (hot == 0)
        return "ONE CLEAN HIT, WITH ITS TAIL";
    if (hot > 0)
        return "WHAT THIS PAD PLAYED IN THE LAST WHOLE BARS";
    return "PULL A BUTTON INTO YOUR SONG";
}

void DragBar::paint (juce::Graphics& g)
{
    const float s = static_cast<float> (getHeight()) / kHeight;
    g.fillAll (juce::Colour (0xff0000aa));
    g.setFont (font.withHeight (14.0f * s));
    g.setColour (juce::Colours::white);
    g.drawText ("DRAG ME", juce::Rectangle<float> (24.0f * s, 6.0f * s, 80.0f * s, 26.0f * s), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff55ffff));
    g.drawText (name, juce::Rectangle<float> (104.0f * s, 6.0f * s, 140.0f * s, 26.0f * s), juce::Justification::centredLeft);

    for (int i = 0; i < static_cast<int> (kBars.size()); ++i)
    {
        const auto b = button (i);
        const bool on = usable (i), lit = on && (hot == i || held == i);
        const int bars = kBars[static_cast<size_t> (i)];
        g.setColour (juce::Colours::black);
        g.fillRect (b);
        const auto in = b.reduced (2.0f * s);
        g.setColour (on ? (lit ? juce::Colours::white : juce::Colour (0xffc4c4c4)) : juce::Colour (0xff000077));
        g.fillRect (in);
        if (on)
        {
            g.setColour (juce::Colours::white);
            g.fillRect (in.withHeight (2.0f * s));
            g.setColour (juce::Colour (0xff777777));
            g.fillRect (in.withTop (in.getBottom() - 2.0f * s));
            for (int k = 0; k < 6; ++k) // the grip
                g.fillRect (in.getX() + (6.0f + 4.0f * static_cast<float> (k % 2)) * s, in.getY() + (6.0f + 4.0f * static_cast<float> (k / 2)) * s, 2.0f * s, 2.0f * s);
        }
        g.setColour (on ? juce::Colours::black : juce::Colour (0xff7777cc));
        g.drawText (bars == 0 ? juce::String ("ONE HIT") : juce::String (bars) + (bars == 1 ? " BAR" : " BARS"),
                    in.withTrimmedLeft (on ? 12.0f * s : 0.0f), juce::Justification::centred);
    }

    g.setFont (font.withHeight (12.0f * s));
    g.setColour (juce::Colour (0xffaaaaff));
    g.drawText (hint(), juce::Rectangle<float> (680.0f * s, 6.0f * s, static_cast<float> (getWidth()) - 704.0f * s, 26.0f * s), juce::Justification::centredRight);
}

void DragBar::mouseMove (const juce::MouseEvent& e)
{
    const int now = buttonAt (e.position);
    if (now != hot)
    {
        hot = now;
        message.clear();
        setMouseCursor (hot >= 0 && usable (hot) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void DragBar::mouseExit (const juce::MouseEvent&)
{
    if (! dragging)
        hot = -1;
    repaint();
}

void DragBar::mouseDown (const juce::MouseEvent& e)
{
    held = buttonAt (e.position);
    hot = held;
    message.clear();
    repaint();
}

void DragBar::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || held < 0 || ! usable (held) || e.getDistanceFromDragStart() < 5)
        return;
    const auto file = processor.exportVoice (voice, kBars[static_cast<size_t> (held)]);
    if (file == juce::File())
    {
        message = "COULD NOT WRITE THE FILE";
        held = -1;
        repaint();
        return;
    }
    dragging = true;
    message = file.getFileNameWithoutExtension().toUpperCase();
    repaint();
    juce::Component::SafePointer<DragBar> self (this);
    const auto finished = [self] {
        if (self != nullptr)
        {
            self->dragging = false;
            self->held = self->hot = -1;
            self->repaint();
        }
    };
    if (! juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, finished))
        finished();
}

void DragBar::mouseUp (const juce::MouseEvent&)
{
    if (! dragging && held >= 0 && usable (held))
        message = "HOLD THE BUTTON AND PULL IT INTO YOUR SONG";
    held = -1;
    repaint();
}
