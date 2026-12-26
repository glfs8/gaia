#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// Guarda os ultimos 5 minutos: canais 0 e 1 = som inteiro, 2 e 3 = so o eco.
// A memoria cresce conforme grava e fica fora da thread de audio.
class Gravador
{
public:
    static constexpr int CH = 1024, CHUNK = 64;  // amostras por bloco, blocos por pedaco
    static constexpr double SECS = 300.0;
    static constexpr float HEAD = 4.0f;          // folga de 12 dB

    ~Gravador() { release(); }

    void prepare (double sampleRate)             // chamado com o audio parado
    {
        if (juce::approximatelyEqual (sampleRate, fs) && ! chunks.empty()) return;
        release();
        fs = sampleRate;
        chunks = std::vector<std::atomic<juce::uint8*>> ((size_t) std::ceil (SECS * fs / (CH * CHUNK)));
        blocks = (juce::int64) chunks.size() * CHUNK;
        for (auto& pk : peaks) pk = std::vector<std::atomic<float>> ((size_t) blocks);
        block.setSize (4, CH);
        fill = 0; quiet = 0; rw = 0; origin = 0; spb = fs / 2; barBeats = 4;
        grow();
    }

    struct Host { bool playing = false, hasPpq = false; double bpm = 120, ppq = 0, bar = 0, beatsPerBar = 4; };

    void push (const float* const* in, int n, const Host& h) // thread de audio
    {
        if (! enabled.load() || chunks.empty()) return;
        spb.store (fs * 60.0 / h.bpm); barBeats.store (h.beatsPerBar);
        if (h.playing && h.hasPpq) origin.store ((double) (rw.load() * CH + fill) - (h.ppq - h.bar) * spb.load());
        for (int i = 0; i < n;)
        {
            const int m = juce::jmin (n - i, CH - fill);
            for (int c = 0; c < 4; ++c) juce::FloatVectorOperations::copy (block.getWritePointer (c, fill), in[c] + i, m);
            fill += m; i += m;
            if (fill == CH) { fill = 0; commit (h.playing); }
        }
    }

    void timer()                                  // thread de mensagens
    {
        if (enabled.load()) { offSince = 0; grow(); }
        else if (offSince == 0) offSince = juce::Time::getMillisecondCounter();
        else if (juce::Time::getMillisecondCounter() - offSince > 10000 && rw.load() > 0) { release (false); rw = 0; }
    }

    juce::int64 end() const    { return rw.load() * CH; }
    juce::int64 start() const  { return juce::jmax ((juce::int64) 0, end() - (blocks - 4) * CH); }
    double barLength() const   { return spb.load() * barBeats.load(); }
    double gridOrigin() const  { return origin.load(); }
    double rate() const        { return fs; }
    float peak (int take, juce::int64 b) const { return peaks[take][(size_t) (b % blocks)].load (std::memory_order_relaxed); }

    // Sem selecao: os ultimos compassos inteiros
    juce::Range<juce::int64> range (juce::Range<double> sel, int bars) const
    {
        const auto hi = end(), lo = start(); const double B = barLength();
        if (hi < CH) return {};
        if (! sel.isEmpty())
        {
            const juce::Range<juce::int64> r ((juce::int64) std::llround (juce::jmax ((double) lo, sel.getStart())),
                                              (juce::int64) std::llround (juce::jmin ((double) hi, sel.getEnd())));
            if ((double) r.getLength() > B * .2) return r;
        }
        const double last = snap ((double) hi, false), first = juce::jmax ((double) lo, last - bars * B);
        if (last - (double) lo < B * .999) return { lo, hi };
        // so compassos inteiros
        const double whole = snap (first - 1, true);
        return { (juce::int64) std::llround (whole), (juce::int64) std::llround (last) };
    }
    double snap (double t, bool up) const
    {
        const double B = barLength(), o = origin.load(), q = (t - o) / B;
        return o + (up ? std::ceil (q - 1e-9) : std::floor (q + 1e-9)) * B;
    }

    juce::AudioBuffer<float> cut (juce::Range<juce::int64> r, int take) const
    {
        const int n = (int) r.getLength();
        juce::AudioBuffer<float> out (2, n); out.clear();
        for (int i = 0; i < n;)
        {
            const auto t = r.getStart() + i, b = (t / CH) % blocks; const int o = (int) (t % CH), m = juce::jmin (n - i, CH - o);
            if (auto* d = chunks[(size_t) (b / CHUNK)].load())
                for (int c = 0; c < 2; ++c)
                {
                    auto* s = d + bytesAt ((int) (b % CHUNK), take * 2 + c) + o * 3; auto* w = out.getWritePointer (c, i);
                    for (int k = 0; k < m; ++k, s += 3) w[k] = (float) juce::ByteOrder::littleEndian24Bit (s) * (HEAD / 8388608.0f);
                }
            i += m;
        }
        return out;
    }

    std::atomic<bool> enabled { true };

private:
    static int bytesAt (int b, int c) { return (b * 4 + c) * CH * 3; }

    void commit (bool playing)
    {
        float pk[2] = {};
        for (int c = 0; c < 4; ++c) pk[c / 2] = juce::jmax (pk[c / 2], block.getMagnitude (c, 0, CH));
        quiet = juce::jmax (pk[0], pk[1]) < .002f ? quiet + 1 : 0;
        if (! playing && quiet > fs / CH) return;            // silencio nao gasta memoria
        const auto b = rw.load() % blocks;
        auto* d = chunks[(size_t) (b / CHUNK)].load();
        if (d == nullptr) return;
        for (int c = 0; c < 4; ++c)
        {
            auto* w = d + bytesAt ((int) (b % CHUNK), c); auto* s = block.getReadPointer (c);
            for (int i = 0; i < CH; ++i, w += 3)
                juce::ByteOrder::littleEndian24BitToChars (juce::jlimit (-8388607, 8388607, (int) (s[i] * (8388608.0f / HEAD))), w);
        }
        for (int t = 0; t < 2; ++t) peaks[t][(size_t) b].store (pk[t], std::memory_order_relaxed);
        rw.fetch_add (1);
    }
    void grow()
    {
        const auto now = (rw.load() % juce::jmax ((juce::int64) 1, blocks)) / CHUNK;
        for (int k = 0; k < 5; ++k)
        {
            auto& c = chunks[(size_t) ((now + k) % (juce::int64) chunks.size())];
            if (c.load() == nullptr) c.store (new juce::uint8[(size_t) (CHUNK * CH * 4 * 3)]());
        }
    }
    void release (bool all = true)
    {
        for (auto& c : chunks) delete[] c.exchange (nullptr);
        if (all) chunks.clear();
    }

    double fs = 0;
    juce::int64 blocks = 1;
    std::vector<std::atomic<juce::uint8*>> chunks;
    std::vector<std::atomic<float>> peaks[2];
    std::atomic<juce::int64> rw { 0 };
    std::atomic<double> origin { 0 }, spb { 24000 }, barBeats { 4 };
    juce::AudioBuffer<float> block;
    int fill = 0, quiet = 0;
    juce::uint32 offSince = 0;
};
