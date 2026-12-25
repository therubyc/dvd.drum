#include "dvd/Engine.h"

#include <algorithm>
#include <cmath>

namespace dvd
{
//==============================================================================
void Voice::prepare (double sampleRate, uint32_t seed)
{
    sampleRate_ = sampleRate;
    machine_.prepare (sampleRate, seed);
    chain_.prepare (sampleRate);
    machine_.setMachine (params_.machine);
    machine_.setVariant (params_.variant);
    applySynth();
    chain_.setParams (params_.chain);

    tiltCoef_ = std::min (1.0f, static_cast<float> (18850.0 / sampleRate));
    tiltState_ = 0.0f;
    declickCoef_ = decayCoef (0.004f, sampleRate);
    followerCoef_ = decayCoef (0.3f, sampleRate);
    silentLimit_ = static_cast<int> (sampleRate * 0.5);
    silentSamples_ = silentLimit_;
    declick_ = lastMachineOut_ = follower_ = 0.0f;
    pendingDeclick_ = false;
}

void Voice::setParams (const VoiceParams& params)
{
    if (params == params_)
        return;
    params_ = params;
    machine_.setMachine (params.machine);
    machine_.setVariant (params.variant);
    applySynth();
    chain_.setParams (params.chain);
}

/** The machine's knobs, with this hit's decay factor on the DECAY knob (its times are exponential: about e^3 over
    the whole travel). At 127 the knob means "no decay" and stays there. */
void Voice::applySynth()
{
    auto syn = params_.syn;
    const int k = machineInfo (params_.machine).decayIndex;
    if (k >= 0 && shape_.decay != 1.0f && syn[static_cast<size_t> (k)] < 127.0f)
        syn[static_cast<size_t> (k)] = std::clamp (syn[static_cast<size_t> (k)] + 42.0f * std::log (shape_.decay), 0.0f, 126.0f);
    machine_.setParams (syn);
}

void Voice::trigger (float velocity, float semitones, const HitShape& shape)
{
    shape_ = shape;
    applySynth();
    semitones += shape.semitones;
    machine_.trigger (velocity, semitones);
    chain_.trigger (velocity, machine_.pitchHz());
    pendingDeclick_ = true;
    silentSamples_ = 0;
}

float Voice::machineSample()
{
    float y = machine_.process() * shape_.gain;
    if (shape_.tilt != 0.0f)
    {
        tiltState_ += tiltCoef_ * (y - tiltState_);
        y += shape_.tilt * (y - tiltState_);
    }

    if (pendingDeclick_)
    {
        declick_ = lastMachineOut_ - y;
        pendingDeclick_ = false;
    }
    if (declick_ != 0.0f)
    {
        y += declick_;
        declick_ *= declickCoef_;
        if (std::abs (declick_) < 1.0e-6f)
            declick_ = 0.0f;
    }
    lastMachineOut_ = y;
    return y;
}

void Voice::chainSample (float machineOut, const float* sources, float& left, float& right)
{
    float l, r;
    chain_.process (machineOut, sources, l, r);
    left += l;
    right += r;

    const float peak = std::max (std::abs (l), std::abs (r));
    follower_ = (peak > follower_) ? peak : follower_ * followerCoef_;

    if (! machine_.isActive() && declick_ == 0.0f && peak < 1.0e-6f)
        ++silentSamples_;
    else
        silentSamples_ = 0;
}

//==============================================================================
Engine::Engine()
{
    const auto kit = defaultKit();
    for (int v = 0; v < kNumVoices; ++v)
        voices_[static_cast<size_t> (v)].setParams (kit[static_cast<size_t> (v)]);
}

void Engine::prepare (double sampleRate)
{
    for (int v = 0; v < kNumVoices; ++v)
        voices_[static_cast<size_t> (v)].prepare (sampleRate, 0x1234567u + 7919u * static_cast<uint32_t> (v));
    master_.prepare (sampleRate);
    duckAttack_ = 1.0f - std::exp (-1.0f / static_cast<float> (0.002 * sampleRate));
    duckRelease_ = 1.0f - std::exp (-1.0f / static_cast<float> (0.15 * sampleRate));
    chokeStep_ = 1.0f / static_cast<float> (0.004 * sampleRate);
    sampleRate_ = sampleRate;
    linkSmooth_ = 1.0f - std::exp (-1.0f / static_cast<float> (0.001 * sampleRate));
    linkGain_.fill (1.0f);
    prevSource_.fill (0.0f);
    lfoPhase_.fill (0.0);
    lfoInc_.fill (2.0 / sampleRate);
    lastHit_.fill (-1);
    clock_ = 0;
    duckEnv_.fill (0.0f);
    chokeGain_.fill (1.0f);
    choking_.fill (false);
    master_.setParams (masterParams_);
}

void Engine::setVoiceParams (int voice, const VoiceParams& params)
{
    if (voice >= 0 && voice < kNumVoices)
        voices_[static_cast<size_t> (voice)].setParams (params);
}

const VoiceParams& Engine::voiceParams (int voice) const
{
    return voices_[static_cast<size_t> (std::clamp (voice, 0, kNumVoices - 1))].params();
}

int Engine::noteOn (int note, float velocity, float semitones, const HitShape& shape)
{
    const int voice = note - kBaseNote;
    if (voice < 0 || voice >= kNumVoices || velocity <= 0.0f)
        return -1;
    triggerVoice (voice, velocity, semitones, shape);
    return voice;
}

void Engine::triggerVoice (int voice, float velocity, float semitones, const HitShape& shape)
{
    if (voice >= 0 && voice < kNumVoices)
    {
        voices_[static_cast<size_t> (voice)].trigger (velocity, semitones, shape);
        chokeGain_[static_cast<size_t> (voice)] = 1.0f;
        choking_[static_cast<size_t> (voice)] = false;
        // Hit-driven links of this source: SYNC resets the target's phases; LFO restarts its cycle and
        // takes its length from the time since the source's previous hit.
        const auto vi = static_cast<size_t> (voice);
        for (int k = 0; k < kNumLinks; ++k)
        {
            const auto& l = links_[static_cast<size_t> (k)];
            if (l.source != voice || l.target == voice || l.target < 0 || l.target >= kNumVoices || ! l.open)
                continue;
            if (l.type == LinkType::Sync)
                voices_[static_cast<size_t> (l.target)].syncPhase();
            else if (l.type == LinkType::LFO)
            {
                const int64_t gap = lastHit_[vi] >= 0 ? clock_ - lastHit_[vi] : 0;
                if (gap > static_cast<int64_t> (0.02 * sampleRate_) && gap < static_cast<int64_t> (4.0 * sampleRate_))
                    lfoInc_[static_cast<size_t> (k)] = 1.0 / static_cast<double> (gap);
                lfoPhase_[static_cast<size_t> (k)] = 0.0;
            }
        }
        lastHit_[vi] = clock_;
        // both at the same moment: the open one stays
        if (hatCut_ && voice == kClosedHat && lastHit_[kOpenHat] >= 0 && clock_ - lastHit_[kOpenHat] > static_cast<int64_t> (0.002 * sampleRate_))
            chokeVoice (kOpenHat);
    }
}

void Engine::chokeVoice (int voice)
{
    if (voice >= 0 && voice < kNumVoices && voices_[static_cast<size_t> (voice)].isAwake())
        choking_[static_cast<size_t> (voice)] = true;
}

void Engine::render (float* left, float* right, int numSamples, const VoiceOuts* outs)
{
    if (outs != nullptr)
        for (auto* c : outs->channels)
            std::fill (c, c + numSamples, 0.0f);

    std::array<bool, kNumVoices> awake {};
    bool anyAwake = false;
    for (int v = 0; v < kNumVoices; ++v)
    {
        auto& voice = voices_[static_cast<size_t> (v)];
        awake[static_cast<size_t> (v)] = voice.isAwake();
        if (! voice.isAwake())
            voice.sleep();
        anyAwake = anyAwake || voice.isAwake();
    }

    for (const auto& k : links_)
        if (k.type == LinkType::Steal && k.source != k.target && k.source >= 0 && k.source < kNumVoices && k.target >= 0 && k.target < kNumVoices
            && awake[static_cast<size_t> (k.source)])
        {
            awake[static_cast<size_t> (k.target)] = true;
            anyAwake = true;
        }

    std::fill (left, left + numSamples, 0.0f);
    std::fill (right, right + numSamples, 0.0f);
    if (! anyAwake)
        return;

    auto valid = [] (const PatchLink& k) { return k.source != k.target && k.source >= 0 && k.source < kNumVoices && k.target >= 0 && k.target < kNumVoices; };
    bool hasFm = false;
    for (const auto& k : links_)
        hasFm = hasFm || (k.type == LinkType::FM && valid (k));

    std::array<float, kNumVoices> sources {};
    for (int i = 0; i < numSamples; ++i)
    {
        for (size_t k = 0; k < links_.size(); ++k)
            linkGain_[k] += linkSmooth_ * ((! links_[k].open ? 0.0f : links_[k].env >= 0.0f ? links_[k].env : 1.0f) - linkGain_[k]);
        if (hasFm) // FM: the source's previous sample bends the target's pitch
        {
            std::array<float, kNumVoices> fm;
            fm.fill (1.0f);
            for (size_t li = 0; li < links_.size(); ++li)
                if (const auto& k = links_[li]; k.type == LinkType::FM && valid (k))
                    fm[static_cast<size_t> (k.target)] *= std::exp2 (2.0f * linkGain_[li] * std::clamp (k.amount, 0.0f, 1.0f) * std::clamp (prevSource_[static_cast<size_t> (k.source)], -1.0f, 1.0f));
            for (int v = 0; v < kNumVoices; ++v)
                voices_[static_cast<size_t> (v)].setFm (fm[static_cast<size_t> (v)]);
        }
        for (int v = 0; v < kNumVoices; ++v)
            sources[static_cast<size_t> (v)] = awake[static_cast<size_t> (v)] ? voices_[static_cast<size_t> (v)].machineSample() : 0.0f;

        // DUCK: the source's machine envelope pulls the target down
        std::array<float, kNumVoices> gain;
        gain.fill (1.0f);
        for (size_t li = 0; li < links_.size(); ++li)
            if (const auto& k = links_[li]; k.type == LinkType::Duck && valid (k))
            {
                auto& env = duckEnv_[static_cast<size_t> (k.source)];
                const float x = std::min (1.0f, std::abs (sources[static_cast<size_t> (k.source)]));
                env += (x > env ? duckAttack_ : duckRelease_) * (x - env);
                float depth = k.env >= 0.0f ? 1.0f : std::min (1.0f, env * 2.0f); // with an envelope of its own the source's does not matter
                if (k.env < 0.0f && k.shape != 1.0f)
                    depth = std::pow (depth, k.shape);
                gain[static_cast<size_t> (k.target)] *= 1.0f - std::clamp (k.amount, 0.0f, 1.0f) * linkGain_[li] * depth;
            }
        std::array<float, kNumVoices> steal {};
        for (int li = 0; li < kNumLinks; ++li)
        {
            const auto& k = links_[static_cast<size_t> (li)];
            if (! valid (k))
                continue;
            const auto s = static_cast<size_t> (k.source), t = static_cast<size_t> (k.target);
            const float a = std::clamp (k.amount, 0.0f, 1.0f) * (k.type == LinkType::LFO ? 1.0f : linkGain_[static_cast<size_t> (li)]);
            if (k.type == LinkType::XMod)
                gain[t] *= (1.0f - a) + a * std::clamp (3.0f * sources[s], -1.0f, 1.0f);
            else if (k.type == LinkType::Steal)
                steal[t] += a * sources[s];
            else if (k.type == LinkType::LFO)
            {
                auto& ph = lfoPhase_[static_cast<size_t> (li)];
                ph += lfoInc_[static_cast<size_t> (li)];
                ph -= std::floor (ph);
                gain[t] *= 1.0f - 0.9f * a * (0.5f - 0.5f * std::cos (6.2831853f * static_cast<float> (ph)));
            }
        }

        float l = 0.0f, r = 0.0f;
        for (int v = 0; v < kNumVoices; ++v)
            if (awake[static_cast<size_t> (v)])
            {
                float vl = 0.0f, vr = 0.0f;
                voices_[static_cast<size_t> (v)].chainSample (sources[static_cast<size_t> (v)] + steal[static_cast<size_t> (v)], sources.data(), vl, vr);
                float g = gain[static_cast<size_t> (v)];
                if (choking_[static_cast<size_t> (v)])
                {
                    auto& cg = chokeGain_[static_cast<size_t> (v)];
                    cg -= chokeStep_;
                    if (cg <= 0.0f)
                    {
                        cg = 1.0f;
                        choking_[static_cast<size_t> (v)] = false;
                        voices_[static_cast<size_t> (v)].kill();
                        awake[static_cast<size_t> (v)] = false;
                        continue;
                    }
                    g *= cg;
                }
                vl *= g;
                vr *= g;
                if (outs != nullptr)
                {
                    outs->channels[static_cast<size_t> (v * 2)][i] = vl * masterGain_;
                    outs->channels[static_cast<size_t> (v * 2 + 1)][i] = vr * masterGain_;
                    if (outs->own[static_cast<size_t> (v)])
                        continue;
                }
                l += vl;
                r += vr;
            }

        prevSource_ = sources;
        left[i] = l * masterGain_;
        right[i] = r * masterGain_;
    }
    master_.process (left, right, numSamples);
    clock_ += numSamples;
}

float Engine::voiceLevel (int voice) const
{
    return (voice >= 0 && voice < kNumVoices) ? voices_[static_cast<size_t> (voice)].level() : 0.0f;
}

} // namespace dvd
