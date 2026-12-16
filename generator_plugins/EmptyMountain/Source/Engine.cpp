#include "Engine.h"
#include <cmath>
#include <algorithm>
#include <numbers>

namespace mountain
{
void Engine::prepare (double sampleRate)
{
    rate = sampleRate;
    dt = float (1 / rate);
    killLoss = std::exp (-dt / .003f);
    impactLoss = std::exp (-dt / .009f);
    releaseLoss = std::exp (-dt / .055f);
    reset();
}

void Engine::reset()
{
    voices = {};
    sustain.fill (false);
    wheel.fill (0);
    residualL = residualR = 0;
    seed = 1;
}

float Engine::random()
{
    seed = 1664525u * seed + 1013904223u;
    return float (seed >> 8) / 8388608.f - 1;
}

void Engine::noteOn (int channel, int key, float velocity, const Patch& p)
{
    // Prefer silent voices, then quiet tails, then the oldest held note.
    auto score = [] (const Voice& v)
    {
        if (v.key < 0) return -1.f;
        return v.held && v.rubbing ? 10.f + 1.f / (1.f + v.age) : v.level;
    };
    auto& v = *std::min_element (voices.begin(), voices.end(),
                                 [score] (auto& a, auto& b) { return score (a) < score (b); });
    residualL += v.lastL;
    residualR += v.lastR;
    v = {};
    v.key = key;
    v.channel = channel;
    v.reference = v.targetHz = p[tuning];
    v.held = true;
    v.rubbing = p[mode] != 0;
    bool strike = p[mode] != 1;
    float hard = std::clamp (p[hardness] * .007f + velocity * .45f - .1f, 0.f, 1.f);
    float strength = .32f * velocity * (.55f + .45f * velocity);
    v.level = strength;
    v.impact = strike ? (.08f + hard * .43f) * strength : 0;
    v.contact = 1 - std::exp (-dt * (3300 + hard * 15700));
    v.attack = std::exp (-dt / (.0013f - .001f * hard));
    v.radius = random() * .6f;

    // Paired frequencies from Inacio, Henrique & Antunes, The Dynamics
    // of Tibetan Singing Bowls, Table I, bowl 1. Tune the pair centre to MIDI.
    constexpr float centre[] = { 220.1f, 609.5f, 1137.8f, 1787.75f, 2560, 3427.65f, 4382.85f };
    constexpr float split[] = { 1, .8f, 3.8f, .3f, 9.6f, 1.3f, 13.1f };
    constexpr float life[] = { 1, .67f, .375f, .22f, .15f, .089f, .063f };
    constexpr float soft[] = { 1, .46f, .14f, .042f, .015f, .007f, .003f };
    constexpr float bright[] = { 1, .87f, .45f, .215f, .11f, .061f, .034f };
    constexpr float tilt[] = { 1, .42f, .16f, .052f, .016f, .007f, .003f };
    const bool crystal = p[body] == 1, ancient = p[body] == 2;
    float pitch = 440 * std::exp2 ((key - 69) / 12.f);
    float angle = p[position] * .031416f + .028f * random();
    for (int j = 0; j < 7; ++j)
    {
        float ratio = centre[j] / centre[0];
        if (crystal) ratio = .32f * ratio + .68f * std::round (ratio);
        if (ancient && j > 0) ratio *= 1 + .021f * std::sin (3.6f * j);
        float colour = crystal ? std::pow (.56f, float (j)) : ancient ? (j == 1 ? .78f : 1.f) : 1.f;
        float mix = .4f + .23f * std::cos ((j + 2) * angle + .53f * j);
        float impact = std::lerp (soft[j], bright[j], hard * hard);
        for (int k = 0; k < 2; ++k)
        {
            auto& m = v.modes[j * 2 + k];
            m.centre = pitch * ratio;
            m.offset = (k ? .5f : -.5f) * split[j] * (crystal ? .37f : ancient ? 1.6f : 1.f)
                       * std::sqrt (pitch / 220.f);
            // Keep modes that can move into the audible band at the lowest tuning.
            if (m.centre * (400.0 / 440.0) >= .49 * rate) { m.centre = 0; continue; }
            m.pan = ((j + k) % 2 ? -.21f : .21f) + .13f * v.radius;
            m.lifetime = life[j] * (1 - .095f * k);
            m.weight = strength * colour * (k ? mix : 1.f);
            m.energy = strike ? impact : 0.f;
            m.drive = tilt[j];
            double phase = .16 * j + k * (.25 + .54 * j + v.radius);
            m.x = std::cos (phase);
            m.y = std::sin (phase);
        }
    }
}

void Engine::noteOff (int channel, int key)
{
    for (auto& v : voices)
        if (v.channel == channel && v.key == key && v.held)
        {
            v.held = false;
            if (! sustain[channel]) v.rubbing = false;
        }
}

void Engine::controller (int channel, int number, int value)
{
    if (number == 1) wheel[channel] = value / 127.f;
    if (number == 64) sustain[channel] = value >= 64;
    if (number == 121) { wheel[channel] = 0; sustain[channel] = false; }
    for (auto& v : voices)
    {
        if (v.channel != channel) continue;
        if (number == 120) v.muting = true;
        if (number == 123 || number == 120) v.held = false;
        if (! v.held && (! sustain[channel] || v.muting)) v.rubbing = false;
    }
}

void Engine::damp()
{
    for (auto& v : voices) { v.muting = true; v.rubbing = v.held = false; }
}

uint64_t Engine::heldKeys() const
{
    uint64_t mask = 0;
    for (const auto& v : voices)
        if (v.held && v.key >= 36 && v.key < 84)
            mask |= uint64_t (1) << (v.key - 36);
    return mask;
}

void Engine::render (float* left, float* right, int length, const Patch& p)
{
    for (int i = 0; i < length; ++i)
    {
        left[i] = residualL;
        right[i] = residualR;
        residualL *= killLoss;
        residualR *= killLoss;
    }
    for (auto& v : voices)
    {
        if (v.key < 0) continue;
        if (v.targetHz != p[tuning])
        {
            v.targetHz = p[tuning];
            v.glideLeft = std::max (1, int (rate * .02));
        }
        renderVoice (v, left, right, length, p);
    }
}

void Engine::renderVoice (Voice& v, float* left, float* right, int remaining, const Patch& p)
{
    while (remaining > 0)
    {
        // Only subdivide during a 20 ms retune. Keep phase and energy intact.
        int length = remaining;
        if (v.glideLeft > 0)
        {
            length = std::min ({ remaining, v.glideLeft, 16 });
            v.reference += (v.targetHz - v.reference) * length / v.glideLeft;
            v.glideLeft -= length;
        }
        const double scale = v.reference / 440.0;
        for (auto& m : v.modes)
        {
            if (! m.centre) break;
            const double hz = (m.centre + m.offset * p[breath] / 45.f) * scale;
            const double step = 2 * std::numbers::pi * hz / rate;
            // Fade out the highest partials before they reach Nyquist.
            m.gain = m.weight * float (std::clamp ((.49 - hz / rate) / .02, 0., 1.));
            m.cs = std::cos (step);
            m.sn = std::sin (step);
            m.loss = float (-std::expm1 (-6.907755 / (rate * p[decay] * m.lifetime)));
        }
        float target = std::min (1.f, .01f * p[pressure] + .65f * wheel[v.channel]);
        // Friction supplies energy to the resonances until their amplitudes
        // approach a pressure-dependent limit. After release only losses remain.
        const float rubRate = dt * (.8f + 3.f * target);
        for (int i = 0; i < length; ++i)
        {
            v.force += v.rubbing ? (target - v.force) * dt * 5.f : -v.force * (1 - releaseLoss);
            v.fade *= v.attack;
            if (v.muting) v.gate *= killLoss;
            float mid = 0, side = 0;
            float flow = 0;
            if (v.force > .0001f)
                flow = v.force * (1 + .085f * std::sin (v.radius + v.age * 4.2f));
            for (auto& m : v.modes)
            {
                if (! m.centre) break;
                double x = m.x * m.cs - m.y * m.sn;
                m.y = m.y * m.cs + m.x * m.sn;
                m.x = x;
                m.energy -= m.energy * m.loss;
                if (flow > 0)
                    m.energy += rubRate * (1.58f * flow * m.drive - m.energy * flow);
                float sample = float (m.y) * m.gain * m.energy;
                mid += sample;
                side += sample * m.pan;
            }
            v.noise += (random() - v.noise) * v.contact;
            mid += v.noise * (v.impact + flow * v.modes[0].weight * .014f);
            v.impact *= impactLoss;
            float gain = (1 - v.fade) * v.gate;
            v.lastL = (mid + side) * gain;
            v.lastR = (mid - side) * gain;
            left[i] += v.lastL;
            right[i] += v.lastR;
            v.age += dt;
        }
        left += length;
        right += length;
        remaining -= length;
    }
    v.level = v.modes[0].weight * v.modes[0].energy * v.gate;
    if (v.gate < .00001f || (! v.rubbing && v.force < .0001f && v.level < .000003f)) v = {};
}
}
