// Minimal DSP tests, no framework needed. Run: ctest, or ./dvd-tests

#include "dvd/Engine.h"
#include "dvd/Factory.h"
#include "dvd/Sequencer.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace
{
int failures = 0;

void check (bool ok, const std::string& what)
{
    std::printf ("  [%s] %s\n", ok ? "ok" : "FAIL", what.c_str());
    if (! ok)
        ++failures;
}

constexpr double kSr = 48000.0;

struct Render
{
    std::vector<float> l, r;
};

/** Renders `seconds` of a single voice (voice 0) configured by `setup`, triggered at t = 0. */
Render renderVoice (const std::function<void (dvd::VoiceParams&)>& setup, double seconds, float velocity = 1.0f, float semitones = 0.0f)
{
    dvd::Engine engine;
    engine.setMasterGain (1.0f); // test the voice itself, not the mix headroom
    dvd::VoiceParams p;
    setup (p);
    engine.setVoiceParams (0, p);
    engine.prepare (kSr);
    engine.triggerVoice (0, velocity, semitones);

    const int n = static_cast<int> (seconds * kSr);
    Render out { std::vector<float> (static_cast<size_t> (n)), std::vector<float> (static_cast<size_t> (n)) };
    for (int pos = 0; pos < n; pos += 512)
    {
        const int len = std::min (512, n - pos);
        engine.render (out.l.data() + pos, out.r.data() + pos, len);
    }
    return out;
}

float peakAbs (const std::vector<float>& x, size_t from = 0, size_t to = SIZE_MAX)
{
    float p = 0.0f;
    for (size_t i = from; i < std::min (to, x.size()); ++i)
        p = std::max (p, std::abs (x[i]));
    return p;
}

double rms (const std::vector<float>& x, size_t from, size_t to)
{
    double s = 0.0;
    for (size_t i = from; i < to; ++i)
        s += static_cast<double> (x[i]) * x[i];
    return std::sqrt (s / static_cast<double> (std::max<size_t> (1, to - from)));
}

/** Frequency estimate from rising zero crossings in [from, to). */
double zeroCrossingHz (const std::vector<float>& x, size_t from, size_t to)
{
    int crossings = 0;
    size_t first = 0, last = 0;
    for (size_t i = from + 1; i < to; ++i)
    {
        if (x[i - 1] < 0.0f && x[i] >= 0.0f)
        {
            if (crossings == 0)
                first = i;
            last = i;
            ++crossings;
        }
    }
    if (crossings < 2)
        return 0.0;
    return (crossings - 1) * kSr / static_cast<double> (last - first);
}

bool allFinite (const Render& r)
{
    for (size_t i = 0; i < r.l.size(); ++i)
        if (! std::isfinite (r.l[i]) || ! std::isfinite (r.r[i]))
            return false;
    return true;
}
} // namespace

int main()
{
    std::printf ("dvd.drum DSP tests\n");

    {
        dvd::Engine engine;
        engine.prepare (kSr);
        std::vector<float> l (4800), r (4800);
        engine.render (l.data(), r.data(), 4800);
        check (peakAbs (l) == 0.0f && peakAbs (r) == 0.0f, "silence without a trigger");
    }

    {
        dvd::Engine engine;
        engine.prepare (kSr);
        check (engine.noteOn (36, 1.0f) == 0, "note 36 (C1) triggers voice 1");
        check (engine.noteOn (43, 1.0f) == 7, "note 43 (G1) triggers voice 8");
        check (engine.noteOn (47, 1.0f) == 11, "note 47 (B1) triggers voice 12");
        check (engine.noteOn (48, 1.0f) == -1 && engine.noteOn (35, 1.0f) == -1, "notes outside C1..B1 are ignored");
        check (engine.noteOn (36, 0.0f) == -1, "velocity 0 is not a trigger");
    }

    {
        // PULSE BD without pitch ramp/noise/clip: a pure sine at the base pitch.
        const auto r = renderVoice ([] (dvd::VoiceParams& p) {
            p.setMachine (dvd::MachineType::PulseKick);
            dvd::setParamByName (p, "ptch", 40);
            dvd::setParamByName (p, "ramp", 0);
            dvd::setParamByName (p, "nois", 0);
            dvd::setParamByName (p, "clip", 0);
            dvd::setParamByName (p, "dec", 127);
        }, 0.5);
        const double expected = dvd::expMap (40, 20.0f, 400.0f);
        const double measured = zeroCrossingHz (r.l, 0, r.l.size());
        check (std::abs (measured - expected) / expected < 0.01,
               "PULSE BD pitch: expected " + std::to_string (expected) + " Hz, measured " + std::to_string (measured));
    }

    {
        // With a pitch ramp the start is much higher than the end.
        const auto r = renderVoice ([] (dvd::VoiceParams& p) {
            p.setMachine (dvd::MachineType::PulseKick);
            dvd::setParamByName (p, "ramp", 90);
            dvd::setParamByName (p, "rdec", 70);
            dvd::setParamByName (p, "nois", 0);
            dvd::setParamByName (p, "dec", 127);
        }, 0.6);
        const double early = zeroCrossingHz (r.l, 0, static_cast<size_t> (0.02 * kSr));
        const double late = zeroCrossingHz (r.l, static_cast<size_t> (0.3 * kSr), static_cast<size_t> (0.6 * kSr));
        check (early > 2.0 * late, "PULSE BD ramp: first 20 ms " + std::to_string (early) + " Hz > 2x tail " + std::to_string (late) + " Hz");
    }

    {
        // DEEP BD: slow sweep from BEND x PTCH down to PTCH, still clearly above the end pitch at 30 ms.
        const auto r = renderVoice ([] (dvd::VoiceParams& p) {
            p.setMachine (dvd::MachineType::DeepKick);
            dvd::setParamByName (p, "dec", 127);
            dvd::setParamByName (p, "clik", 0);
            dvd::setParamByName (p, "driv", 0);
            dvd::setParamByName (p, "tone", 127);
        }, 1.0);
        const double endHz = dvd::expMap (39, 25.0f, 200.0f);
        const double at30 = zeroCrossingHz (r.l, static_cast<size_t> (0.02 * kSr), static_cast<size_t> (0.04 * kSr));
        const double tail = zeroCrossingHz (r.l, static_cast<size_t> (0.5 * kSr), static_cast<size_t> (1.0 * kSr));
        check (std::abs (tail - endHz) / endHz < 0.02, "DEEP BD settles on PTCH (" + std::to_string (tail) + " Hz)");
        check (at30 > 1.8 * endHz, "DEEP BD is still sweeping at 30 ms (" + std::to_string (at30) + " Hz)");
    }

    {
        // SKIN without bend: once the damped upper modes are gone, it rings at PTCH.
        const auto r = renderVoice ([] (dvd::VoiceParams& p) {
            p.setMachine (dvd::MachineType::Skin);
            dvd::setParamByName (p, "bend", 0);
            dvd::setParamByName (p, "damp", 127);
            dvd::setParamByName (p, "dec", 110);
            dvd::setParamByName (p, "pos", 0);
        }, 1.0);
        const double expected = dvd::expMap (40, 30.0f, 1200.0f);
        const double measured = zeroCrossingHz (r.l, static_cast<size_t> (0.4 * kSr), static_cast<size_t> (0.9 * kSr));
        check (std::abs (measured - expected) / expected < 0.02,
               "SKIN rings at PTCH: expected " + std::to_string (expected) + " Hz, measured " + std::to_string (measured));
    }

    {
        // METAL with SWEP > 64 rises, < 64 falls (first 20 ms vs 100-200 ms; plain sine carrier).
        auto sweepRatio = [] (float swep) {
            const auto r = renderVoice ([swep] (dvd::VoiceParams& p) {
                p.setMachine (dvd::MachineType::Metal);
                dvd::setParamByName (p, "indx", 0);
                dvd::setParamByName (p, "ptch", 40);
                dvd::setParamByName (p, "dec", 110);
                dvd::setParamByName (p, "idec", 50);
                dvd::setParamByName (p, "swep", swep);
            }, 0.3);
            return zeroCrossingHz (r.l, 0, static_cast<size_t> (0.02 * kSr))
                 / zeroCrossingHz (r.l, static_cast<size_t> (0.1 * kSr), static_cast<size_t> (0.2 * kSr));
        };
        const double up = sweepRatio (127), down = sweepRatio (0);
        check (up < 0.95 && down > 1.25, "METAL sweep: rising " + std::to_string (up) + ", falling " + std::to_string (down));
    }

    {
        const auto r = renderVoice ([] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::PulseKick); }, 1.0);
        const size_t n = r.l.size();
        check (rms (r.l, n * 9 / 10, n) < 0.01 * rms (r.l, 0, n / 10), "PULSE BD decays (last 10% at least 40 dB below first 10%)");
        check (allFinite (r), "PULSE BD output is finite");
    }

    {
        // Every machine and variant, everything at 0 and at 127: finite, bounded, and it makes a sound.
        bool ok = true, sounds = true;
        std::string bad;
        for (int m = 1; m < dvd::kNumMachines; ++m)
            for (int var = 0; var < dvd::numVariants (static_cast<dvd::MachineType> (m)); ++var)
                for (const float val : { 0.0f, 64.0f, 127.0f })
                {
                    const auto r = renderVoice ([m, var, val] (dvd::VoiceParams& p) {
                        p.setMachine (static_cast<dvd::MachineType> (m));
                        p.variant = var;
                        if (val != 64.0f) { p.syn.fill (val); p.chain.fill (val); }
                    }, 0.5);
                    const bool fine = allFinite (r) && peakAbs (r.l) < 4.0f && peakAbs (r.r) < 4.0f;
                    ok = ok && fine;
                    if (val == 64.0f && peakAbs (r.l) < 0.01f && m != static_cast<int> (dvd::MachineType::Sample)) { /* SAMPLE stays silent until a sample is loaded */ sounds = false; bad += std::string (" ") + dvd::machineInfo (static_cast<dvd::MachineType> (m)).id + "/" + dvd::variantName (static_cast<dvd::MachineType> (m), var); }
                    if (! fine) bad += std::string (" !") + dvd::machineInfo (static_cast<dvd::MachineType> (m)).id + "/" + dvd::variantName (static_cast<dvd::MachineType> (m), var);
                }
        check (ok, "all machines and variants stay finite and below +12 dBFS" + bad);
        check (sounds, "every machine and variant makes a sound at default settings" + bad);
    }

    {
        // Every FX type in both slots, at extreme settings, on a loud kick: finite and bounded.
        bool ok = true;
        std::string failed;
        for (int f = 1; f < dvd::kNumFxTypes; ++f)
            for (const float a : { 0.0f, 127.0f })
                for (const float b : { 0.0f, 127.0f })
                {
                    const auto type = static_cast<dvd::FxType> (f);
                    const auto r = renderVoice ([&] (dvd::VoiceParams& p) {
                        p.setMachine (dvd::MachineType::DeepKick);
                        dvd::setParamByName (p, "fx1t", dvd::fxTypeToValue (type));
                        dvd::setParamByName (p, "fx1a", a);
                        dvd::setParamByName (p, "fx1b", b);
                        dvd::setParamByName (p, "fx2t", dvd::fxTypeToValue (type));
                        dvd::setParamByName (p, "fx2a", a);
                        dvd::setParamByName (p, "fx2b", b);
                    }, 0.5);
                    if (! allFinite (r) || peakAbs (r.l) > 4.0f)
                    {
                        ok = false;
                        failed += std::string (" ") + dvd::fxTypeName (type);
                    }
                }
        check (ok, "all FX types stay finite and below +12 dBFS" + failed);

        ok = true;
        for (int f = 0; f < dvd::kNumFxTypes; ++f)
        {
            const auto type = static_cast<dvd::FxType> (f);
            ok = ok && dvd::fxTypeFromValue (dvd::fxTypeToValue (type)) == type;
        }
        check (ok, "FX type value mapping round-trips");
    }

    {
        // A neutral chain must pass the machine signal unchanged.
        const auto plain = renderVoice ([] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::GndSine); }, 0.2);
        bool same = true;
        dvd::Chain chain;
        chain.prepare (kSr);
        dvd::VoiceParams neutral;
        chain.setParams (neutral.chain);
        dvd::MachineVoice machine;
        machine.prepare (kSr, 1);
        machine.setMachine (dvd::MachineType::GndSine);
        machine.setParams (dvd::machineInfo (dvd::MachineType::GndSine).defaults);
        machine.trigger (1.0f);
        for (size_t i = 0; i < plain.l.size(); ++i)
        {
            float l, r;
            chain.process (machine.process(), nullptr, l, r);
            same = same && std::abs (l - plain.l[i]) < 1.0e-6f;
        }
        check (same, "neutral chain is transparent");
    }

    {
        // Identical input -> identical output.
        const auto setup = [] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::GndNoise); };
        const auto a = renderVoice (setup, 0.3);
        const auto b = renderVoice (setup, 0.3);
        check (a.l == b.l && a.r == b.r, "rendering is deterministic");
    }

    {
        // Retriggering mid-cycle must not cause a hard step.
        dvd::Engine engine;
        engine.setMasterGain (1.0f);
        dvd::VoiceParams p;
        p.setMachine (dvd::MachineType::GndSine);
        dvd::setParamByName (p, "dec", 127);
        dvd::setParamByName (p, "ptch", 40);
        engine.setVoiceParams (0, p);
        engine.prepare (kSr);
        engine.triggerVoice (0, 1.0f);

        std::vector<float> l (2000), r (2000);
        engine.render (l.data(), r.data(), 1000);
        engine.triggerVoice (0, 1.0f);
        engine.render (l.data() + 1000, r.data() + 1000, 1000);

        float maxStep = 0.0f;
        for (size_t i = 1; i < l.size(); ++i)
            maxStep = std::max (maxStep, std::abs (l[i] - l[i - 1]));
        check (maxStep < 0.1f, "retrigger is declicked (max step " + std::to_string (maxStep) + ")");
    }

    {
        const auto r = renderVoice ([] (dvd::VoiceParams& p) {
            p.setMachine (dvd::MachineType::GndSine);
            dvd::setParamByName (p, "pan", 0);
        }, 0.1);
        check (peakAbs (r.r) < 1.0e-6f && peakAbs (r.l) > 0.5f, "PAN 0 is hard left");
    }

    {
        // MASTER: neutral passes through unchanged; every mode stays finite and under the ceiling.
        dvd::Master master;
        master.prepare (kSr);
        std::vector<float> l (4800), r (4800), l0, r0;
        for (size_t i = 0; i < l.size(); ++i) { l[i] = 0.5f * std::sin (static_cast<float> (i) * 0.05f); r[i] = 0.4f * std::sin (static_cast<float> (i) * 0.031f); }
        l0 = l; r0 = r;
        master.process (l.data(), r.data(), static_cast<int> (l.size()));
        check (l == l0 && r == r0, "MASTER neutral (CLEAN, POLISH 0) is bit-transparent");

        bool ok = true;
        for (int m = 0; m < dvd::kNumMasterModes; ++m)
            for (const float pol : { 0.0f, 1.0f })
            {
                dvd::Master mm;
                mm.prepare (kSr);
                dvd::MasterParams mp;
                mp.mode = static_cast<dvd::MasterMode> (m);
                mp.polish = pol;
                mp.drive = 1.0f;
                mp.glue = 1.0f;
                mp.air = 1.0f;
                mp.width = 1.0f;
                mm.setParams (mp);
                std::vector<float> a (9600), b (9600);
                for (size_t i = 0; i < a.size(); ++i) { a[i] = 3.0f * std::sin (static_cast<float> (i) * 0.02f); b[i] = -a[i]; }
                mm.process (a.data(), b.data(), static_cast<int> (a.size()));
                for (size_t i = 0; i < a.size(); ++i)
                    ok = ok && std::isfinite (a[i]) && std::isfinite (b[i]) && std::abs (a[i]) <= 1.0f && std::abs (b[i]) <= 1.0f;
            }
        check (ok, "MASTER: every mode with everything at max stays finite and under 0 dBFS");

        // BUS FILTER (dvd.bass ladder): closes the top, stays stable at full resonance, in every mode, 2x and 4x
        bool busOk = true;
        float openRms = 0.0f, closedRms = 0.0f;
        for (int os : { 2, 4 })
            for (int m = 0; m < dvd::kNumMasterModes; ++m)
                for (const float cut : { 1.0f, 0.35f, 0.0f })
                {
                    dvd::Master mm;
                    mm.prepare (kSr);
                    dvd::MasterParams mp;
                    mp.mode = static_cast<dvd::MasterMode> (m);
                    mp.cutoff = cut;
                    mp.resonance = 1.0f;
                    mp.drive = 1.0f;
                    mp.oversampling = os;
                    mm.setParams (mp);
                    std::vector<float> a (9600), b (9600);
                    for (size_t i = 0; i < a.size(); ++i) { a[i] = 0.6f * std::sin (static_cast<float> (i) * 0.6f); b[i] = a[i]; }
                    a[0] = b[0] = 1.0f;
                    mm.process (a.data(), b.data(), static_cast<int> (a.size()));
                    double e = 0.0;
                    for (size_t i = 0; i < a.size(); ++i)
                    {
                        busOk = busOk && std::isfinite (a[i]) && std::abs (a[i]) <= 1.0f;
                        if (i > 4800) e += static_cast<double> (a[i]) * a[i];
                    }
                    if (os == 2 && m == 0 && cut > 0.9f) openRms = static_cast<float> (e);
                    if (os == 2 && m == 0 && cut < 0.4f && cut > 0.3f) closedRms = static_cast<float> (e);
                }
        check (busOk, "BUS FILTER: every mode, full resonance, 2x and 4x stays finite and under 0 dBFS");
        check (closedRms < openRms * 0.1f, "BUS FILTER closed takes the top off (a 4.6 kHz tone drops by > 10 dB)");
    }

    {
        auto setup = [] (dvd::VoiceParams& p) { p.machine = dvd::MachineType::GndSine; p.syn[0] = 80.0f; };
        const auto base = renderVoice (setup, 0.3);
        const auto up = renderVoice (setup, 0.3, 1.0f, 12.0f);
        const auto down = renderVoice (setup, 0.3, 1.0f, -12.0f);
        const double f0 = zeroCrossingHz (base.l, 1000, 6000), f1 = zeroCrossingHz (up.l, 1000, 6000), f2 = zeroCrossingHz (down.l, 1000, 6000);
        check (f0 > 0.0 && std::abs (f1 / f0 - 2.0) < 0.15 && std::abs (f2 / f0 - 0.5) < 0.1, "PITCH per hit: +12 st doubles, -12 st halves the frequency");
    }

    {
        // SKIN SYNTH: tonal body near the set pitch plus noise; decays to silence
        auto setup = [] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::Skin); p.variant = 7; p.syn[1] = 40.0f; p.syn[4] = 0.0f; p.syn[5] = 0.0f; p.syn[7] = 0.0f; };
        const auto r = renderVoice (setup, 1.5);
        bool finite = true; for (float v : r.l) finite = finite && std::isfinite (v);
        const double f = zeroCrossingHz (r.l, 9600, 14400); // after the noise has gone
        check (finite && peakAbs (r.l) > 0.1f && peakAbs (r.l, 60000) < 1.0e-3f, "SKIN SYNTH plays and decays");
        check (f > 120.0 && f < 260.0, "SKIN SYNTH body sits at its pitch (" + std::to_string (f) + " Hz)");
    }

    {
        // PATCH audio links: voice 2 (sine, muted in the mix) acts on voice 1 (sine). Each link must change voice 1.
        auto run = [] (dvd::LinkType type)
        {
            dvd::Engine engine;
            engine.setMasterGain (1.0f);
            dvd::VoiceParams a, b;
            a.setMachine (dvd::MachineType::GndSine); a.syn[0] = 60.0f; a.syn[1] = 127.0f;
            b.setMachine (dvd::MachineType::GndSine); b.syn[0] = 90.0f; b[dvd::ChainParam::Vol] = 0.0f;
            engine.setVoiceParams (0, a);
            engine.setVoiceParams (1, b);
            for (int v = 2; v < dvd::kNumVoices; ++v) { dvd::VoiceParams off; off.setMachine (dvd::MachineType::Off); engine.setVoiceParams (v, off); }
            dvd::PatchLinks links {};
            links[0] = { 1, 0, type, 1.0f };
            engine.setLinks (links);
            engine.prepare (kSr);
            engine.triggerVoice (1, 1.0f);
            engine.triggerVoice (0, 1.0f);
            std::vector<float> l (24000), r (24000);
            for (size_t pos = 0; pos < l.size(); pos += 512)
                engine.render (l.data() + pos, r.data() + pos, static_cast<int> (std::min<size_t> (512, l.size() - pos)));
            return l;
        };
        const auto plain = run (dvd::LinkType::Off);
        for (auto [t, name] : { std::pair { dvd::LinkType::XMod, "XMOD" }, { dvd::LinkType::FM, "FM" }, { dvd::LinkType::LFO, "LFO" }, { dvd::LinkType::Steal, "STEAL" } })
        {
            const auto x = run (t);
            double diff = 0.0; bool finite = true;
            for (size_t i = 0; i < x.size(); ++i) { diff = std::max (diff, static_cast<double> (std::abs (x[i] - plain[i]))); finite = finite && std::isfinite (x[i]); }
            check (finite && diff > 0.05, std::string ("PATCH ") + name + " changes the target");
        }
        // SYNC: a source hit in the middle of the target's tone resets its phase
        {
            dvd::Engine engine; engine.setMasterGain (1.0f);
            dvd::VoiceParams a; a.setMachine (dvd::MachineType::GndSine); a.syn[0] = 60.0f; a.syn[1] = 127.0f;
            dvd::VoiceParams b; b.setMachine (dvd::MachineType::GndSine); b[dvd::ChainParam::Vol] = 0.0f;
            engine.setVoiceParams (0, a); engine.setVoiceParams (1, b);
            for (int v = 2; v < dvd::kNumVoices; ++v) { dvd::VoiceParams off; off.setMachine (dvd::MachineType::Off); engine.setVoiceParams (v, off); }
            auto run = [&] (dvd::LinkType type) {
                dvd::PatchLinks links {}; links[0] = { 1, 0, type, 1.0f }; engine.setLinks (links); engine.prepare (kSr);
                std::vector<float> l (4800), r (4800);
                engine.triggerVoice (0, 1.0f); engine.render (l.data(), r.data(), 1237);
                engine.triggerVoice (1, 1.0f); engine.render (l.data() + 1237, r.data() + 1237, 4800 - 1237);
                return l;
            };
            const auto plain = run (dvd::LinkType::Off), synced = run (dvd::LinkType::Sync);
            check (std::abs (synced[1240] - plain[1240]) > 0.05f, "PATCH SYNC: a source hit resets the target's phase");
        }
        // STEAL: a silent target (machine OFF) sounds once the source is sent through its chain
        {
            dvd::Engine engine; engine.setMasterGain (1.0f);
            dvd::VoiceParams src; src.setMachine (dvd::MachineType::GndSine); src[dvd::ChainParam::Vol] = 0.0f;
            dvd::VoiceParams dst; dst.setMachine (dvd::MachineType::Off);
            engine.setVoiceParams (0, dst); engine.setVoiceParams (1, src);
            for (int v = 2; v < dvd::kNumVoices; ++v) { dvd::VoiceParams off; off.setMachine (dvd::MachineType::Off); engine.setVoiceParams (v, off); }
            auto run = [&] (dvd::LinkType type) {
                dvd::PatchLinks links {}; links[0] = { 1, 0, type, 1.0f }; engine.setLinks (links); engine.prepare (kSr);
                engine.triggerVoice (1, 1.0f); std::vector<float> l (4800), r (4800); engine.render (l.data(), r.data(), 4800); return peakAbs (l);
            };
            check (run (dvd::LinkType::Off) < 1.0e-5f && run (dvd::LinkType::Steal) > 0.05f, "PATCH STEAL: the source runs through the target's chain");
        }
    }

    {
        int bad = 0;
        for (int k = 0; k < dvd::kNumKits; ++k) bad += dvd::makeKit (k).badKeys;
        check (bad == 0, "kits use only existing parameter names (" + std::to_string (bad) + " unknown)");
    }

    {
        // SIX classic hats: bright, short when closed, longer when open, stays in range
        auto run = [] (int variant) { return renderVoice ([variant] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::Six); p.variant = variant; }, 1.5); };
        const auto c = run (3), o = run (4);
        bool fin = true; for (float v : c.l) fin = fin && std::isfinite (v) && std::abs (v) <= 1.5f;
        const double fc = zeroCrossingHz (c.l, 0, 1200);
        check (fin && peakAbs (c.l) > 0.05f && fc > 3000.0, "SIX CL CLOSED is bright (" + std::to_string (fc) + " Hz, peak " + std::to_string (peakAbs (c.l)) + (fin ? "" : ", NOT FINITE") + ")");
        check (rms (o.l, 9600, 24000) > 4.0 * rms (c.l, 9600, 24000) + 1.0e-6, "SIX CL OPEN rings longer than CL CLOSED");
    }

    {
        // classic kick: pitch falls fast to its end pitch; classic cymbals ring and stay in range
        const auto k = renderVoice ([] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::DeepKick); p.variant = 5; }, 1.0);
        const double early = zeroCrossingHz (k.l, 0, 1200), late = zeroCrossingHz (k.l, 4800, 9600);
        check (early > late * 1.3 && late > 30.0 && late < 120.0, "DEEP CL: fast pitch drop (" + std::to_string (early) + " -> " + std::to_string (late) + " Hz)");
        for (int v : { 3, 4 })
        {
            const auto c = renderVoice ([v] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::Cym); p.variant = v; }, 2.0);
            bool fin = true; for (float x : c.l) fin = fin && std::isfinite (x);
            check (fin && peakAbs (c.l) < 1.5f && rms (c.l, 24000, 48000) > 1.0e-3, std::string ("CYM ") + (v == 3 ? "CL RIDE" : "CL CRASH") + " rings and stays in range");
        }
    }

    {
        // TIN hats: play, stay in range, open longer than closed
        auto run = [] (int variant) { return renderVoice ([variant] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::Tin); p.variant = variant; }, 1.5); };
        const auto c = run (0), o = run (1);
        bool fin = true; for (float v : c.l) fin = fin && std::isfinite (v);
        check (fin && peakAbs (c.l) > 0.05f && peakAbs (c.l) < 1.5f, "TIN CLOSED plays (peak " + std::to_string (peakAbs (c.l)) + ")");
        check (rms (o.l, 9600, 24000) > 4.0 * rms (c.l, 9600, 24000) + 1.0e-6, "TIN OPEN rings longer than CLOSED");
    }

    {
        // SAMPLE: a 440 Hz sine at 44.1 kHz plays at 440 Hz, +12 semitones doubles, REVERSE plays too, swap is safe
        dvd::SampleData sd; sd.rate = 44100.0; sd.data.resize (44100);
        for (size_t i = 0; i < sd.data.size(); ++i) sd.data[i] = 0.5f * static_cast<float> (std::sin (2.0 * 3.14159265358979 * 440.0 * static_cast<double> (i) / 44100.0));
        auto run = [&sd] (int variant, float ptch) {
            dvd::Engine engine; engine.setMasterGain (1.0f);
            dvd::VoiceParams p; p.setMachine (dvd::MachineType::Sample); p.variant = variant; p.syn[0] = ptch;
            engine.setVoiceParams (0, p);
            for (int v = 1; v < dvd::kNumVoices; ++v) { dvd::VoiceParams o; o.setMachine (dvd::MachineType::Off); engine.setVoiceParams (v, o); }
            engine.prepare (kSr); engine.setSample (0, &sd); engine.triggerVoice (0, 1.0f);
            std::vector<float> l (24000), r (24000); engine.render (l.data(), r.data(), 24000); return l;
        };
        const auto fwd = run (0, 64.0f), up = run (0, 96.0f), rev = run (1, 64.0f);
        const double f0 = zeroCrossingHz (fwd, 2000, 20000), f1 = zeroCrossingHz (up, 2000, 20000);
        check (std::abs (f0 - 440.0) < 5.0 && std::abs (f1 / f0 - 2.0) < 0.05, "SAMPLE plays at the right pitch (" + std::to_string (f0) + " Hz, +12 st x" + std::to_string (f1 / f0) + ")");
        check (peakAbs (rev) > 0.2f, "SAMPLE REVERSE plays");
    }

    {
        // GAIN STAGING: at DRIVE 0 the character modes stay clean; SPACE amount 0 = no reverb tail
        auto run = [] (dvd::MasterMode m, float space, bool burst) {
            dvd::Master ms; ms.prepare (kSr); dvd::MasterParams mp; mp.mode = m; mp.space = space; ms.setParams (mp);
            std::vector<float> l (48000), r (48000);
            for (int i = 0; i < 48000; ++i) l[static_cast<size_t> (i)] = r[static_cast<size_t> (i)] = (burst && i > 2400) ? 0.0f : 0.25f * static_cast<float> (std::sin (2.0 * 3.14159265358979 * 100.0 * i / kSr));
            ms.process (l.data(), r.data(), 48000); return l;
        };
        for (auto m : { dvd::MasterMode::Tape, dvd::MasterMode::Console, dvd::MasterMode::Riot })
        {
            const auto y = run (m, 0.5f, false);
            double c = 0, s = 0, tot = 0;
            for (int i = 24000; i < 48000; ++i) { const double ph = 2.0 * 3.14159265358979 * 100.0 * i / kSr; c += y[static_cast<size_t> (i)] * std::cos (ph); s += y[static_cast<size_t> (i)] * std::sin (ph); tot += y[static_cast<size_t> (i)] * y[static_cast<size_t> (i)]; }
            const double fund = 2.0 * (c * c + s * s) / 24000.0, thd = std::sqrt (std::max (0.0, tot - fund) / fund);
            check (thd < 0.01, std::string ("master ") + dvd::masterModeName (m) + " is clean at DRIVE 0 (THD " + std::to_string (thd) + ")");
        }
        check (rms (run (dvd::MasterMode::Space, 0.0f, true), 12000, 36000) < 1.0e-4 && rms (run (dvd::MasterMode::Space, 1.0f, true), 12000, 36000) > 1.0e-3, "SPACE amount controls the reverb");
    }

    {
        // CYM: each cymbal has its own colour - the crash is much brighter than the ride, the splash is short
        auto hiShare = [] (const std::vector<float>& x) {
            double y = 0, xp = 0, eh = 0, et = 0; const double c = std::exp (-2.0 * 3.14159265358979 * 9000.0 / kSr);
            for (size_t i = 0; i < 9600 && i < x.size(); ++i) { const double yy = c * (y + x[i] - xp); xp = x[i]; y = yy; eh += y * y; et += static_cast<double> (x[i]) * x[i]; }
            return eh / (et + 1e-12); };
        auto run = [] (int variant) { return renderVoice ([variant] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::Cym); p.variant = variant; }, 2.0); };
        const auto ride = run (0), crash = run (1);
        const auto splash = renderVoice ([] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::Cym); p.variant = 1; dvd::setParamByName (p, "chok", 110.0f); dvd::setParamByName (p, "ptch", 90.0f); }, 2.0);
        check (hiShare (crash.l) > 2.0 * hiShare (ride.l), "CYM: CRASH is brighter than RIDE (" + std::to_string (hiShare (crash.l)) + " vs " + std::to_string (hiShare (ride.l)) + ")");
        check (rms (splash.l, 48000, 72000) < 0.2 * rms (crash.l, 48000, 72000), "CYM: a choked, high CRASH (splash) is gone when the CRASH still rings");
        check (peakAbs (ride.l) < 1.5f && peakAbs (crash.l) < 1.5f, "CYM: levels stay in range");
    }

    {
        // SEQUENCER styles: every style plays, lengths stay in 1..64, the morph moves leave some bars still
        bool allPlay = true, lensOk = true, stillAndMoving = true, namesOk = true;
        for (int k = 0; k < dvd::kNumStyles; ++k)
        {
            const auto pat = dvd::makeStyle (k);
            int hits = 0, moving = 0;
            for (int v = 0; v < dvd::kNumVoices; ++v)
            {
                lensOk = lensOk && pat.len[static_cast<size_t> (v)] >= 1 && pat.len[static_cast<size_t> (v)] <= dvd::kMaxSteps;
                for (int st = 0; st < pat.len[static_cast<size_t> (v)]; ++st) hits += pat.vel[static_cast<size_t> (v)][static_cast<size_t> (st)] > 0 ? 1 : 0;
            }
            for (bool b : pat.morphOn) moving += b ? 1 : 0;
            allPlay = allPlay && hits >= 8;
            stillAndMoving = stillAndMoving && moving >= 1 && moving <= 3;
            namesOk = namesOk && std::string (dvd::styleName (k)).size() > 2;
        }
        check (allPlay && namesOk, "SEQ: every style has hits and a name");
        check (lensOk, "SEQ: voice lengths stay within 1..64");
        check (stillAndMoving, "SEQ: each style moves the joystick in some bars and leaves others still");
        const auto a = dvd::makeStyle (1, 0), b = dvd::makeStyle (1, 7);
        check (a.vel != b.vel || a.morphOn != b.morphOn, "SEQ: a variation changes details");
        const auto poly = dvd::makeStyle (6);
        check (dvd::stepAt (poly, 0, 7) == 1 && dvd::stepAt (poly, 0, -1) == 2, "SEQ: a voice loops over its own length");
    }


    {
        // LIFE / DNA: off = every hit the same; on = hits differ, stay small, and the same place sounds the same again
        auto run = [] (float life, float dna) {
            dvd::Life l;
            l.prepare (48000.0);
            l.set (life, dna);
            std::vector<dvd::HitShape> out;
            for (int k = 0; k < 64; ++k)
                out.push_back (l.hit (2, 1.0f, k, true, k * 5806));
            return out;
        };
        auto spread = [] (const std::vector<dvd::HitShape>& h) {
            float lo = 9.0f, hi = 0.0f, cents = 0.0f;
            for (const auto& s : h) { lo = std::min (lo, s.gain); hi = std::max (hi, s.gain); cents = std::max (cents, std::abs (s.semitones) * 100.0f); }
            return std::array<float, 2> { 20.0f * std::log10 (hi / lo), cents };
        };
        const auto off = run (0.0f, 0.0f), life = run (0.4f, 0.0f), again = run (0.4f, 0.0f), dna = run (0.0f, 0.2f), full = run (1.0f, 1.0f);
        bool same = true, still = true, sane = true;
        for (size_t k = 0; k < off.size(); ++k)
        {
            still = still && off[k].gain == 1.0f && off[k].semitones == 0.0f && off[k].decay == 1.0f && off[k].tilt == 0.0f;
            same = same && life[k].gain == again[k].gain && life[k].semitones == again[k].semitones;
            sane = sane && full[k].gain > 0.1f && full[k].gain < 3.0f && std::abs (full[k].semitones) <= 0.75f && full[k].decay >= 0.35f && full[k].decay <= 2.2f;
        }
        check (still, "LIFE and DNA at 0 leave every hit untouched");
        check (same, "LIFE: the same song position gives the same hit");
        check (spread (life)[0] > 1.0f && spread (life)[0] < 6.0f && spread (dna)[1] > 2.0f && spread (dna)[1] < 20.0f, "LIFE moves the level, DNA the tuning, both by a little");
        check (sane, "LIFE and DNA at full stay in range");
    }

    {
        // SAMPLE: every slot has a built-in recording, so the SMPL kit plays before a file is loaded
        bool ok = true;
        for (int v = 0; v < dvd::kNumVoices; ++v)
        {
            const auto& s = dvd::factorySample (v);
            ok = ok && s.data.size() > 4800 && peakAbs (s.data) > 0.8f && peakAbs (s.data) <= 1.0f;
        }
        check (ok, "SAMPLE: twelve built-in recordings");
    }

    {
        // FAMILIES: no hat, ride or cymbal of a kit whistles - the strongest single line between 2 and 12 kHz stays
        // a small part of that band (a bare sine, as FM RIDE used to leave behind, is nearly all of it)
        std::string bad;
        for (int k = 0; k < dvd::kNumKits; ++k)
            for (int v = 6; v < 10; ++v)
            {
                const auto kit = dvd::makeKit (k);
                const auto& vp = kit.voices[static_cast<size_t> (v)];
                if (vp.machine == dvd::MachineType::Sample)
                    continue; // needs a file
                const auto r = renderVoice ([&vp] (dvd::VoiceParams& p) { p = vp; }, 0.2);
                constexpr int n = 4096, at = 480; // past the attack
                double sum = 0.0, top = 0.0;
                for (int bin = 171; bin < 1024; ++bin) // 11.7 Hz per bin
                {
                    const double w = 6.283185307179586 * bin / n, c = 2.0 * std::cos (w);
                    double s1 = 0.0, s2 = 0.0;
                    for (int i = 0; i < n; ++i)
                    {
                        const double hann = 0.5 - 0.5 * std::cos (6.283185307179586 * i / n);
                        const double s0 = static_cast<double> (r.l[static_cast<size_t> (at + i)]) * hann + c * s1 - s2;
                        s2 = s1; s1 = s0;
                    }
                    const double e = s1 * s1 + s2 * s2 - c * s1 * s2;
                    sum += e; top = std::max (top, e);
                }
                if (sum > 1.0e-9 && top > 0.35 * sum)
                    bad += std::string (" ") + kit.name + "/" + dvd::roleName (v);
            }
        check (bad.empty(), "FAMILIES: no hat or cymbal is a bare whistling tone" + bad);
    }

    {
        // FAMILIES: every variant of the new machines plays, stays finite and in range, and ends
        bool ok = true;
        std::string bad;
        for (auto m : { dvd::MachineType::FmDrum, dvd::MachineType::Plate, dvd::MachineType::Rom12, dvd::MachineType::Disc, dvd::MachineType::Mod, dvd::MachineType::HatRide })
            for (int v = 0; v < dvd::numVariants (m); ++v)
            {
                const auto r = renderVoice ([m, v] (dvd::VoiceParams& p) { p.setMachine (m); p.variant = v; }, 2.0);
                bool fin = true;
                for (float x : r.l) fin = fin && std::isfinite (x) && std::abs (x) <= 4.0f;
                const float pk = peakAbs (r.l);
                if (! fin || pk < 0.01f)
                {
                    ok = false;
                    bad += std::string (" ") + dvd::machineInfo (m).name + "/" + dvd::variantName (m, v);
                }
            }
        check (ok, "FAMILIES: every FM DRUM, PLATE, ROM12, DISC, MOD and HAT RIDE variant plays and stays finite" + bad);
        check (dvd::familyOf (dvd::MachineType::Six, 0) == dvd::Family::Anlg && dvd::familyOf (dvd::MachineType::Skin, 7) == dvd::Family::Anlg
                   && dvd::familyOf (dvd::MachineType::Skin, 0) == dvd::Family::Phys && dvd::familyOf (dvd::MachineType::Tin, 0) == dvd::Family::Bit
                   && std::string (dvd::roleName (6)) == "CH" && std::string (dvd::familyName (dvd::Family::Disc)) == "DISC",
               "FAMILIES: machines map to families, slots to roles");
        bool kitsOneFamily = true;
        for (int k = 0; k < dvd::kNumKits; ++k)
        {
            const auto kit = dvd::makeKit (k);
            const auto f = dvd::familyOf (kit.voices[0].machine, kit.voices[0].variant);
            for (const auto& v : kit.voices)
                kitsOneFamily = kitsOneFamily && (v.machine == dvd::MachineType::HatRide // the recorded metal is a guest in several kits
                                                  || dvd::familyOf (v.machine, v.variant) == f);
            kitsOneFamily = kitsOneFamily && std::string (kit.name) == dvd::familyName (f);
        }
        check (kitsOneFamily, "FAMILIES: every kit is one family and carries its name");
    }

    {
        // ANALOG section: bypassed by default, the filter darkens, noise adds a tail of its own, the VCA cuts
        auto pulse = [] (std::function<void (dvd::VoiceParams&)> extra) {
            return renderVoice ([extra] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::GndNoise); p.syn[1] = 50; extra (p); }, 0.6);
        };
        const auto dry = pulse ([] (dvd::VoiceParams&) {});
        const auto lp = pulse ([] (dvd::VoiceParams& p) { p[dvd::ChainParam::Acut] = 50; });
        const auto svf = pulse ([] (dvd::VoiceParams& p) { p[dvd::ChainParam::Acut] = 50; p[dvd::ChainParam::Amdl] = 32; });
        const double fDry = zeroCrossingHz (dry.l, 0, 4800), fLp = zeroCrossingHz (lp.l, 0, 4800), fSvf = zeroCrossingHz (svf.l, 0, 4800);
        check (fLp < fDry * 0.5 && fSvf < fDry * 0.5, "ANALOG: the ladder and the state-variable filter both darken the voice");
        const auto env = pulse ([] (dvd::VoiceParams& p) { p[dvd::ChainParam::Acut] = 30; p[dvd::ChainParam::Aenv] = 127; p[dvd::ChainParam::Adec] = 60; });
        check (zeroCrossingHz (env.l, 0, 960) > zeroCrossingHz (env.l, 9600, 14400) * 2.0, "ANALOG: the filter envelope opens the start of the hit");
        const auto sine = [] (std::function<void (dvd::VoiceParams&)> extra) {
            return renderVoice ([extra] (dvd::VoiceParams& p) { p.setMachine (dvd::MachineType::GndSine); p.syn[1] = 10; extra (p); }, 0.6);
        };
        const auto plain = sine ([] (dvd::VoiceParams&) {});
        const auto noisy = sine ([] (dvd::VoiceParams& p) { p[dvd::ChainParam::Nois] = 100; p[dvd::ChainParam::Ndec] = 90; });
        check (rms (noisy.l, 9600, 14400) > rms (plain.l, 9600, 14400) * 3.0 + 1.0e-4, "ANALOG: NOISE mixes noise in with its own envelope");
        const auto cut = sine ([] (dvd::VoiceParams& p) { p.syn[1] = 90; p[dvd::ChainParam::Vdec] = 10; });
        const auto full = sine ([] (dvd::VoiceParams& p) { p.syn[1] = 90; });
        check (rms (cut.l, 9600, 14400) < rms (full.l, 9600, 14400) * 0.2, "ANALOG: the VCA decay shortens the hit");
        const auto same = sine ([] (dvd::VoiceParams& p) { p[dvd::ChainParam::Acut] = 127; p[dvd::ChainParam::Ares] = 0; p[dvd::ChainParam::Aenv] = 64; });
        check (same.l == plain.l, "ANALOG: with the defaults the section changes nothing");
    }

    {
        // HATS: the closed one ends the open one, unless both start together or the switch is off
        const auto ring = [] (bool cut, int gap) {
            dvd::Engine engine;
            engine.prepare (48000.0);
            auto kit = dvd::makeKit (0);
            kit.voices[dvd::Engine::kClosedHat][dvd::ChainParam::Vol] = 0.0f; // only the open hat is heard
            for (int v = 0; v < dvd::kNumVoices; ++v)
                engine.setVoiceParams (v, kit.voices[static_cast<size_t> (v)]);
            engine.setHatCut (cut);
            std::vector<float> l (9600), r (9600);
            const auto run = [&] (int from, int to) {
                for (int i = from; i < to; i += 480)
                    engine.render (l.data() + i, r.data() + i, 480);
            };
            engine.triggerVoice (dvd::Engine::kOpenHat, 1.0f);
            run (0, gap);
            engine.triggerVoice (dvd::Engine::kClosedHat, 1.0f);
            run (gap, 9600);
            return rms (l, 6000, 9600);
        };
        check (ring (true, 4800) < ring (false, 4800) * 0.05, "HATS: the closed hat ends the open one");
        check (ring (true, 0) > ring (false, 0) * 0.9, "HATS: struck together, the open one stays");
    }

    std::printf (failures == 0 ? "all tests passed\n" : "%d test(s) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
