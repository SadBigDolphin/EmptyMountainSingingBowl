#pragma once
#include <array>
#include <cstdint>

namespace mountain
{
enum Parameter { body, mode, hardness, position, decay, breath, pressure, space, width, output, tuning, count };
using Patch = std::array<float, count>;

class Engine
{
public:
    void prepare (double sampleRate);
    void reset();
    void noteOn (int channel, int key, float velocity, const Patch&);
    void noteOff (int channel, int key);
    void controller (int channel, int number, int value);
    void damp();
    uint64_t heldKeys() const;
    void render (float* left, float* right, int length, const Patch&);
private:
    struct Resonance
    {
        double x = 1, y = 0, cs = 1, sn = 0;
        float centre = 0, offset = 0, weight = 0, pan = 0, gain = 0;
        float energy = 0, loss = 0, drive = 0, lifetime = 1;
    };
    struct Voice
    {
        std::array<Resonance, 14> modes {};
        int channel = 0, key = -1;
        bool held = false, rubbing = false, muting = false;
        double reference = 440;
        float targetHz = 440;
        int glideLeft = 0;
        float level = 0, age = 0, force = 0, attack = 0, contact = 0, noise = 0;
        float impact = 0, fade = 1, radius = 0, lastL = 0, lastR = 0, gate = 1;
    };
    void renderVoice (Voice&, float*, float*, int, const Patch&);
    std::array<Voice, 16> voices {};
    std::array<bool, 17> sustain {};
    std::array<float, 17> wheel {};
    uint32_t seed = 1;
    float random();
    double rate = 48000;
    float dt = 0, killLoss = 0, impactLoss = 0, releaseLoss = 0;
    float residualL = 0, residualR = 0;
};
}
