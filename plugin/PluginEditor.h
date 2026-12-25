#pragma once

#include "DragBar.h"
#include "PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

/** The dvd.drum interface: an HTML/JS front panel (plugin/ui) in the system web view
    (WebView2 on Windows, WKWebView on macOS, WebKitGTK on Linux).

    JS -> C++: events "dvd" with { op: "set" | "begin" | "end" | "machine" | "trig" | "ready" | "size", ... }
    C++ -> JS: "full" (machine table + every parameter), "tick" (changed parameters, hits, levels). */
class DvdEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit DvdEditor (DvdDrumProcessor&);
    ~DvdEditor() override;

    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    /** False when the system has no usable web view; the processor then falls back to the generic editor. */
    static bool isSupported();

    static constexpr int kWidth = 1120, kPanel = 900, kHeight = kPanel + DragBar::kHeight; // the device is 640 x 514 logical pixels

private:
    static juce::WebBrowserComponent::Options makeOptions (DvdEditor& self);
    std::optional<juce::WebBrowserComponent::Resource> getResource (const juce::String& url) const;
    void handleUiEvent (const juce::var& payload);
    void sendFull();
    void timerCallback() override;
    juce::RangedAudioParameter* find (const juce::var& id) const;

    DvdDrumProcessor& processor;
    juce::Array<juce::RangedAudioParameter*> params;
    std::map<juce::String, juce::RangedAudioParameter*> byId;
    std::vector<float> lastSent;
    std::array<juce::String, dvd::kNumVoices> sampleIn, sampleInName; // a dropped file arriving in base64 pieces
    std::unique_ptr<juce::FileChooser> chooser;
    void loadSampleFile (int voice, const void* data, size_t size, const juce::String& name);
    void status (const juce::String& text);
    std::array<uint32_t, dvd::kNumVoices> lastHits {};
    std::array<uint32_t, 6> lastFired {};
    uint32_t lastMoves = 0xffffffffu;
    bool pageReady = false;
    juce::WebBrowserComponent browser;
    DragBar dragBar;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DvdEditor)
};
