#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

/** The strip under the device: buttons that are dragged into the host as audio files.

    It is a native component and not part of the web page, because a drag out of the plugin has to start from a
    mouse event of the window system itself; the web view keeps those for itself. */
class DragBar : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragBar (DvdDrumProcessor&);

    void setVoice (int newVoice, const juce::String& newName);
    /** Called by the editor's timer: which bars can be dragged. */
    void refresh();

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    static constexpr int kHeight = 40; // at the editor's normal size

private:
    static constexpr std::array<int, 4> kBars { 0, 1, 2, 4 }; // 0 = one hit
    juce::Rectangle<float> button (int index) const;
    int buttonAt (juce::Point<float>) const;
    bool usable (int index) const { return kBars[static_cast<size_t> (index)] <= ready; }
    juce::String hint() const;

    DvdDrumProcessor& processor;
    juce::Font font;
    int voice = 0, ready = 0, hot = -1, held = -1;
    bool dragging = false;
    juce::String name { "01" }, message;
};
