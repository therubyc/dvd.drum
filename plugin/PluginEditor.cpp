#include "PluginEditor.h"

#include "BinaryData.h"
#include "dvd/Master.h"

namespace
{
const char* mimeFor (const juce::String& file)
{
    if (file.endsWithIgnoreCase (".html")) return "text/html; charset=utf-8";
    if (file.endsWithIgnoreCase (".js")) return "text/javascript; charset=utf-8";
    if (file.endsWithIgnoreCase (".css")) return "text/css; charset=utf-8";
    if (file.endsWithIgnoreCase (".woff2")) return "font/woff2";
    if (file.endsWithIgnoreCase (".png")) return "image/png";
    if (file.endsWithIgnoreCase (".svg")) return "image/svg+xml";
    return "application/octet-stream";
}

juce::var machineTable()
{
    juce::Array<juce::var> machines;
    for (int m = 0; m < dvd::kNumMachines; ++m)
    {
        const auto type = static_cast<dvd::MachineType> (m);
        const auto& info = dvd::machineInfo (type);
        auto* o = new juce::DynamicObject();
        o->setProperty ("id", info.id);
        o->setProperty ("name", info.name);
        juce::Array<juce::var> names, defaults, variants;
        for (int i = 0; i < dvd::kNumSynParams; ++i)
        {
            names.add (juce::String (info.paramNames[static_cast<size_t> (i)]));
            defaults.add (info.defaults[static_cast<size_t> (i)]);
        }
        for (int v = 0; v < dvd::numVariants (type); ++v)
            variants.add (juce::String (dvd::variantName (type, v)));
        o->setProperty ("params", names);
        o->setProperty ("defaults", defaults);
        o->setProperty ("variants", variants);
        o->setProperty ("pitch", info.pitchIndex);
        o->setProperty ("decay", info.decayIndex);
        o->setProperty ("modify", info.modifyIndex);
        machines.add (juce::var (o));
    }
    return machines;
}
} // namespace

namespace
{
// Windows: WebView2 (the default backend there is the old IE one). macOS/Linux: the system web view.
constexpr auto kBackend =
   #if JUCE_WINDOWS
    juce::WebBrowserComponent::Options::Backend::webview2;
   #else
    juce::WebBrowserComponent::Options::Backend::defaultBackend;
   #endif
} // namespace

bool DvdEditor::isSupported()
{
   #if JUCE_WEB_BROWSER
    return juce::WebBrowserComponent::areOptionsSupported (juce::WebBrowserComponent::Options {}
        .withBackend (kBackend)
        .withNativeIntegrationEnabled());
   #else
    return false;
   #endif
}

juce::WebBrowserComponent::Options DvdEditor::makeOptions (DvdEditor& self)
{
    return juce::WebBrowserComponent::Options {}
        .withBackend (kBackend)
        .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2 {}
                                     .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("dvd.drum-webview"))
                                     .withStatusBarDisabled()
                                     .withBackgroundColour (juce::Colour (0xff0000aa)))
        .withNativeIntegrationEnabled()
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withEventListener ("dvd", [&self] (const juce::var& payload) { self.handleUiEvent (payload); })
        .withResourceProvider ([&self] (const juce::String& url) { return self.getResource (url); });
}

void DvdEditor::status (const juce::String& text)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("text", text);
    browser.emitEventIfBrowserIsVisible ("status", juce::var (o));
}

void DvdEditor::loadSampleFile (int v, const void* data, size_t size, const juce::String& name)
{
    if (! processor.loadSample (v, data, size, name))
    {
        status ("SAMPLE: " + name + " could not be read (WAV, AIFF, FLAC; max 30 s).");
        return;
    }
    if (auto* p = processor.getState().getParameter ("v" + juce::String (v + 1) + "_machine"))
        if (static_cast<int> (p->convertFrom0to1 (p->getValue())) != static_cast<int> (dvd::MachineType::Sample))
            processor.loadMachine (v, static_cast<int> (dvd::MachineType::Sample));
    sendFull();
    status ("SAMPLE: " + name + " -> voice " + juce::String (v + 1));
}

bool DvdEditor::isInterestedInFileDrag (const juce::StringArray&) { return true; }

void DvdEditor::filesDropped (const juce::StringArray& files, int x, int)
{
    // native drop (where the web view lets it through): the voice under the mouse column, else voice 1
    const int v = juce::jlimit (0, dvd::kNumVoices - 1, x * dvd::kNumVoices / juce::jmax (1, getWidth()));
    juce::MemoryBlock mb;
    const juce::File f (files[0]);
    if (f.existsAsFile() && f.loadFileAsData (mb))
        loadSampleFile (v, mb.getData(), mb.getSize(), f.getFileName());
}

DvdEditor::DvdEditor (DvdDrumProcessor& p)
    : AudioProcessorEditor (p), processor (p), browser (makeOptions (*this)), dragBar (p)
{
    for (auto* param : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            params.add (ranged);
            byId[ranged->getParameterID()] = ranged;
        }
    lastSent.assign (static_cast<size_t> (params.size()), std::numeric_limits<float>::quiet_NaN());
    for (int v = 0; v < dvd::kNumVoices; ++v)
        lastHits[static_cast<size_t> (v)] = processor.hitCount (v);

    addAndMakeVisible (browser);
    addAndMakeVisible (dragBar);
    browser.goToURL (juce::WebBrowserComponent::getResourceProviderRoot());

    setResizable (true, true);
    setResizeLimits (kWidth * 6 / 10, kHeight * 6 / 10, kWidth * 3 / 2, kHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (static_cast<double> (kWidth) / kHeight);
    setSize (kWidth, kHeight);
    startTimerHz (30);
}

DvdEditor::~DvdEditor()
{
    stopTimer();
}

void DvdEditor::resized()
{
    auto area = getLocalBounds();
    dragBar.setBounds (area.removeFromBottom (juce::roundToInt (getHeight() * static_cast<double> (DragBar::kHeight) / kHeight)));
    browser.setBounds (area);
}

std::optional<juce::WebBrowserComponent::Resource> DvdEditor::getResource (const juce::String& url) const
{
    auto path = url.upToFirstOccurrenceOf ("?", false, false).fromLastOccurrenceOf ("/", false, false);
    if (path.isEmpty())
        path = "index.html";

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        if (path != BinaryData::originalFilenames[i])
            continue;
        int size = 0;
        const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
        if (data == nullptr)
            return std::nullopt;
        std::vector<std::byte> bytes (static_cast<size_t> (size));
        std::memcpy (bytes.data(), data, static_cast<size_t> (size));
        return juce::WebBrowserComponent::Resource { std::move (bytes), mimeFor (path) };
    }
    return std::nullopt;
}

juce::RangedAudioParameter* DvdEditor::find (const juce::var& id) const
{
    const auto it = byId.find (id.toString());
    return it == byId.end() ? nullptr : it->second;
}

void DvdEditor::handleUiEvent (const juce::var& payload)
{
    const auto op = payload["op"].toString();

    if (op == "ready")
    {
        pageReady = true;
        sendFull();
        return;
    }
    if (op == "sel") { dragBar.setVoice (static_cast<int> (payload["voice"]), payload["name"].toString()); return; }
    if (op == "trig")
    {
        processor.queueTrigger (static_cast<int> (payload["voice"]), payload.hasProperty ("vel") ? static_cast<float> (payload["vel"]) : 0.85f);
        return;
    }
    if (op.startsWith ("sample"))
    {
        // a file for a voice: dropped (base64, whole or in pieces) or picked with LOAD
        const int v = static_cast<int> (payload["voice"]);
        if (v < 0 || v >= dvd::kNumVoices)
            return;
        const auto vi = static_cast<size_t> (v);
        if (op == "sampleBegin") { sampleIn[vi].clear(); sampleInName[vi] = payload["name"].toString(); return; }
        if (op == "sampleChunk") { sampleIn[vi] += payload["data"].toString(); return; }
        juce::String b64;
        juce::String name = payload["name"].toString();
        if (op == "sampleEnd") { b64 = std::move (sampleIn[vi]); sampleIn[vi] = {}; name = sampleInName[vi]; }
        else if (op == "sample") b64 = payload["data"].toString();
        else if (op == "sampleBrowse")
        {
            chooser = std::make_unique<juce::FileChooser> ("Audio file for voice " + juce::String (v + 1), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, v] (const juce::FileChooser& fc) {
                const auto f = fc.getResult();
                juce::MemoryBlock mb;
                if (f.existsAsFile() && f.loadFileAsData (mb))
                    loadSampleFile (v, mb.getData(), mb.getSize(), f.getFileName());
            });
            return;
        }
        else return;
        juce::MemoryBlock mb;
        if (! mb.fromBase64Encoding (b64) || mb.getSize() == 0) { status ("SAMPLE: the file did not arrive (" + juce::String (b64.length()) + " chars)."); return; }
        loadSampleFile (v, mb.getData(), mb.getSize(), name);
        return;
    }
    if (op == "mod")
    {
        DvdDrumProcessor::VoiceMod m;
        const auto steps = payload["steps"], rnd = payload["rnd"], rat = payload["rat"];
        for (int k = 0; k < 8; ++k)
        {
            for (int st = 0; st < 16; ++st)
                m.steps[static_cast<size_t> (k)][static_cast<size_t> (st)] = static_cast<float> (steps[k][st]);
            m.rnd[static_cast<size_t> (k)] = static_cast<float> (rnd[k]);
        }
        for (int st = 0; st < 16; ++st)
            m.rat[static_cast<size_t> (st)] = static_cast<int> (rat[st]);
        processor.setMod (static_cast<int> (payload["voice"]), m);
        return;
    }
    if (op == "roll")
    {
        processor.setRoll (static_cast<int> (payload["voice"]), payload.hasProperty ("div") ? static_cast<float> (payload["div"]) : 1.0f,
                           payload.hasProperty ("vel") ? static_cast<float> (payload["vel"]) : 0.7f);
        return;
    }
    if (op == "folder")
    {
        // SAMPLE folder for a role: picked with the system's folder dialog, kept for every project
        const int role = juce::jlimit (0, DvdDrumProcessor::kNumRoles - 1, static_cast<int> (payload["role"]));
        chooser = std::make_unique<juce::FileChooser> (juce::String ("Folder for ") + DvdDrumProcessor::roleName (role) + " samples", processor.sampleFolder (role));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this, role] (const juce::FileChooser& fc) {
            const auto dir = fc.getResult();
            if (dir.isDirectory())
            {
                processor.setSampleFolder (role, dir);
                sendFull();
                status (juce::String (DvdDrumProcessor::roleName (role)) + " FOLDER: " + dir.getFileName());
            }
        });
        return;
    }
    if (op == "rnd" || op == "rndall")
    {
        // RND: a random file from the voice's role folder; ALL: for every voice that has a folder
        int loaded = 0, tried = 0;
        for (int v = 0; v < dvd::kNumVoices; ++v)
            if (op == "rndall" || v == static_cast<int> (payload["voice"]))
            {
                ++tried;
                loaded += processor.loadRandomSample (v) ? 1 : 0;
            }
        sendFull();
        if (loaded == 0)
            status (tried == 1 ? juce::String ("NO ") + DvdDrumProcessor::roleName (DvdDrumProcessor::voiceRole (static_cast<int> (payload["voice"]))) + " FOLDER SET (SMPL PAGE: FOLDER)" : juce::String ("NO SAMPLE FOLDERS SET"));
        else
            status (juce::String (loaded) + (loaded == 1 ? " SAMPLE LOADED" : " SAMPLES LOADED"));
        return;
    }
    if (op == "style")
    {
        processor.loadStyle (static_cast<int> (payload["k"]), static_cast<uint32_t> (static_cast<int> (payload["var"])));
        sendFull();
        return;
    }
    if (op == "seqstep")
    {
        processor.setSeqStep (static_cast<int> (payload["voice"]), static_cast<int> (payload["step"]), static_cast<int> (payload["vel"]));
        return;
    }
    if (op == "seqlen")
    {
        processor.setSeqLength (static_cast<int> (payload["voice"]), static_cast<int> (payload["len"]));
        return;
    }
    if (op == "seqswing")
    {
        processor.setSeqSwing (static_cast<float> (payload["swing"]));
        return;
    }
    if (op == "seqclear")
    {
        dvd::Pattern empty;
        empty.len = processor.getPattern().len;
        processor.setPattern (empty);
        sendFull();
        return;
    }
    if (op == "move") // a knob that is being recorded: the parameter itself stays where it is
    {
        if (! processor.recordMove (payload["id"].toString(), static_cast<float> (payload["v"]), static_cast<int> (payload["bars"])))
            status ("ALL MOVES ARE USED. X ON A KNOB CLEARS ONE");
        return;
    }
    if (op == "movestop") { processor.stopMove(); return; }
    if (op == "moveclear") // move and LFO of one knob, or of a whole pad (12 = MASTER and TWIST)
    {
        if (payload.hasProperty ("id")) processor.clearMove (payload["id"].toString());
        else processor.clearMoves (static_cast<int> (payload["voice"]));
        return;
    }
    if (op == "moveback") { processor.restoreMove(); return; }
    if (op == "lfo")
    {
        if (! processor.setLfo (payload["id"].toString(), static_cast<int> (payload["s"]), static_cast<float> (payload["d"]), static_cast<int> (payload["r"])))
            status ("ALL LFOS ARE USED. DELETE ONE IN MOTION");
        return;
    }
    if (op == "mutes") { processor.setMutes (static_cast<int> (payload["m"]), static_cast<int> (payload["s"])); return; }
    if (op == "smpcopy") { processor.copySample (static_cast<int> (payload["from"]), static_cast<int> (payload["to"])); sendFull(); return; }
    if (op == "kit")
    {
        processor.loadKit (static_cast<int> (payload["k"]));
        return;
    }
    if (op == "machine")
    {
        processor.loadMachine (static_cast<int> (payload["voice"]), static_cast<int> (payload["m"]));
        return;
    }

    if (op == "sets")
    {
        // everything that moved since the last picture, in one message
        if (auto* all = payload["p"].getDynamicObject())
            for (const auto& e : all->getProperties())
                if (auto* q = find (e.name.toString()))
                    q->setValueNotifyingHost (q->convertTo0to1 (static_cast<float> (e.value)));
        return;
    }

    auto* p = find (payload["id"]);
    if (p == nullptr)
        return;

    if (op == "begin")
        p->beginChangeGesture();
    else if (op == "end")
        p->endChangeGesture();
    else if (op == "set")
    {
        const bool oneShot = static_cast<bool> (payload["g"]);
        if (oneShot)
            p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (payload["v"])));
        if (oneShot)
            p->endChangeGesture();
    }
}

void DvdEditor::sendFull()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("machines", machineTable());

    juce::Array<juce::var> fx, modes, list;
    for (int i = 0; i < dvd::kNumFxTypes; ++i)
        fx.add (juce::String (dvd::fxTypeName (static_cast<dvd::FxType> (i))));
    for (int i = 0; i < dvd::kNumMasterModes; ++i)
        modes.add (juce::String (dvd::masterModeName (static_cast<dvd::MasterMode> (i))));
    o->setProperty ("fxTypes", fx);
    o->setProperty ("masterModes", modes);

    for (size_t i = 0; i < static_cast<size_t> (params.size()); ++i)
    {
        auto* p = params[static_cast<int> (i)];
        const auto& range = p->getNormalisableRange();
        const float value = p->convertFrom0to1 (p->getValue());
        lastSent[i] = value;
        auto* e = new juce::DynamicObject();
        e->setProperty ("id", p->getParameterID());
        e->setProperty ("v", value);
        e->setProperty ("min", range.start);
        e->setProperty ("max", range.end);
        e->setProperty ("def", p->convertFrom0to1 (p->getDefaultValue()));
        list.add (juce::var (e));
    }
    o->setProperty ("params", list);
    o->setProperty ("voices", dvd::kNumVoices);
    {
        juce::Array<juce::var> smp;
        for (int v = 0; v < dvd::kNumVoices; ++v)
        {
            auto* e = new juce::DynamicObject();
            juce::Array<juce::var> pk;
            for (float x : processor.samplePeaks (v, 48)) pk.add (std::round (x * 100.0f) / 100.0f);
            e->setProperty ("name", processor.sampleName (v));
            e->setProperty ("peaks", pk);
            smp.add (juce::var (e));
        }
        o->setProperty ("samples", smp);
    }
    {
        juce::Array<juce::var> mods;
        for (int v = 0; v < dvd::kNumVoices; ++v)
        {
            const auto m = processor.getMod (v);
            auto* e = new juce::DynamicObject();
            juce::Array<juce::var> steps, rnd, rat;
            for (auto& row : m.steps) { juce::Array<juce::var> r; for (float x : row) r.add (x); steps.add (r); }
            for (float x : m.rnd) rnd.add (x);
            for (int r : m.rat) rat.add (juce::jmax (1, r));
            e->setProperty ("steps", steps); e->setProperty ("rnd", rnd); e->setProperty ("rat", rat);
            mods.add (juce::var (e));
        }
        o->setProperty ("mods", mods);
    }
    {
        juce::Array<juce::var> kits;
        for (int k = 0; k < dvd::kNumKits; ++k)
            kits.add (juce::String (dvd::makeKit (k).name));
        o->setProperty ("kits", kits);
        o->setProperty ("kit", processor.kitIndex());
    }
    {
        // SEQUENCER: steps (velocity 0..127), lengths, swing, style and the 4-bar MORPH moves (null = still bar)
        const auto pat = processor.getPattern();
        auto* q = new juce::DynamicObject();
        juce::Array<juce::var> steps, lens, styles, morph;
        for (int v = 0; v < dvd::kNumVoices; ++v)
        {
            juce::Array<juce::var> row;
            for (auto x : pat.vel[static_cast<size_t> (v)]) row.add (static_cast<int> (x));
            steps.add (row);
            lens.add (pat.len[static_cast<size_t> (v)]);
        }
        for (int k = 0; k < dvd::kNumStyles; ++k) styles.add (juce::String (dvd::styleName (k)));
        for (int b = 0; b < 4; ++b)
        {
            if (! pat.morphOn[static_cast<size_t> (b)]) { morph.add (juce::var()); continue; }
            juce::Array<juce::var> pts;
            for (const auto& m : pat.morph[static_cast<size_t> (b)]) pts.add (juce::Array<juce::var> { m[0], m[1] });
            morph.add (pts);
        }
        q->setProperty ("steps", steps); q->setProperty ("len", lens); q->setProperty ("swing", pat.swing);
        q->setProperty ("style", processor.styleIndex()); q->setProperty ("styles", styles); q->setProperty ("morph", morph);
        o->setProperty ("seq", juce::var (q));
    }
    {
        juce::Array<juce::var> folders, roles;
        for (int r = 0; r < DvdDrumProcessor::kNumRoles; ++r)
        {
            auto* f = new juce::DynamicObject();
            const auto dir = processor.sampleFolder (r);
            f->setProperty ("role", DvdDrumProcessor::roleName (r));
            f->setProperty ("name", dir.isDirectory() ? dir.getFileName() : juce::String());
            folders.add (juce::var (f));
        }
        for (int v = 0; v < dvd::kNumVoices; ++v) roles.add (DvdDrumProcessor::voiceRole (v));
        o->setProperty ("folders", folders);
        o->setProperty ("roles", roles);
    }
    browser.emitEventIfBrowserIsVisible ("full", juce::var (o));
}

void DvdEditor::timerCallback()
{
    dragBar.refresh();
    if (! pageReady)
        return;

    juce::DynamicObject::Ptr changed = new juce::DynamicObject();
    bool any = false;
    for (size_t i = 0; i < static_cast<size_t> (params.size()); ++i)
    {
        auto* p = params[static_cast<int> (i)];
        const float value = p->convertFrom0to1 (p->getValue());
        if (! juce::exactlyEqual (value, lastSent[i])) // also true for the NaN start value
        {
            lastSent[i] = value;
            changed->setProperty (p->getParameterID(), value);
            any = true;
        }
    }

    juce::Array<juce::var> hits, levels;
    for (int v = 0; v < dvd::kNumVoices; ++v)
    {
        const uint32_t h = processor.hitCount (v);
        hits.add (static_cast<int> (h - lastHits[static_cast<size_t> (v)]));
        lastHits[static_cast<size_t> (v)] = h;
        levels.add (std::round (processor.uiLevel (v) * 1000.0f) / 1000.0f);
    }

    auto* o = new juce::DynamicObject();
    if (any)
        o->setProperty ("p", juce::var (changed.get()));
    o->setProperty ("hits", hits);
    juce::Array<juce::var> tw;
    for (int k = 0; k < 6; ++k)
    {
        const uint32_t f = processor.twistFired (k);
        tw.add (static_cast<int> (f - lastFired[static_cast<size_t> (k)]));
        lastFired[static_cast<size_t> (k)] = f;
    }
    o->setProperty ("tw", tw);
    o->setProperty ("lv", levels);
    o->setProperty ("st", processor.seqPosition());
    o->setProperty ("kit", processor.kitIndex());
    o->setProperty ("mute", processor.muteMask());
    o->setProperty ("solo", processor.soloMask());
    o->setProperty ("outs", processor.connectedOuts());
    {
        // MOVES: where every lane is right now, and the curves whenever they changed
        const auto& mv = processor.getMoves();
        const bool fresh = mv.changes() != lastMoves;
        juce::Array<juce::var> list;
        for (int l = 0; l < Moves::kLanes; ++l)
        {
            const int target = mv.target (l);
            if (target < 0)
                continue;
            auto* e = new juce::DynamicObject();
            e->setProperty ("id", DvdDrumProcessor::moveId (target));
            e->setProperty ("o", std::round (processor.moveOffsetInUnits (target, mv.offset (l)) * 1000.0f) / 1000.0f);
            if (fresh || mv.recording (l))
            {
                juce::Array<juce::var> c;
                for (int i = 0, n = mv.bars (l) * 16 * Moves::kPerStep; i < 64; ++i)
                    c.add (mv.cell (l, i * n / 64) / 100);
                e->setProperty ("c", c);
            }
            e->setProperty ("b", mv.bars (l));
            list.add (juce::var (e));
        }
        lastMoves = mv.changes();
        o->setProperty ("mv", list);
    }
    {
        const auto& lf = processor.getLfos();
        juce::Array<juce::var> list, links;
        for (int l = 0; l < Lfos::kLanes; ++l)
        {
            const int target = lf.target (l);
            if (target < 0)
                continue;
            auto* e = new juce::DynamicObject();
            e->setProperty ("id", DvdDrumProcessor::moveId (target));
            e->setProperty ("s", lf.source (l));
            e->setProperty ("d", lf.depth (l));
            e->setProperty ("r", lf.rate (l));
            e->setProperty ("o", std::round (processor.moveOffsetInUnits (target, lf.offset (l)) * 1000.0f) / 1000.0f);
            list.add (juce::var (e));
        }
        for (int k = 0; k < dvd::kNumLinks; ++k) // hits seen, and which of the last 16 went through
            links.add (juce::Array<juce::var> { processor.linkHits (k), processor.linkMask (k) });
        o->setProperty ("lf", list);
        o->setProperty ("lk", links);
    }
    browser.emitEventIfBrowserIsVisible ("tick", juce::var (o));
}
