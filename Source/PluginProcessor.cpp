#include "PluginProcessor.h"
#include "PluginEditor.h"

const char* const GaiaProcessor::knobIds[5] = { "input", "mix", "repeats", "tone", "wear" };
const char* const GaiaProcessor::headIds[3] = { "echo1", "echo2", "echo3" };
const juce::StringArray GaiaProcessor::soundIds { "input", "mix", "repeats", "tone", "wear", "stereo", "echo1", "echo2", "echo3", "reverb", "fast", "sync", "beat", "time" };
const juce::StringArray GaiaProcessor::stereoNames { "mono", "wide", "ping", "spread" };
const juce::StringArray GaiaProcessor::beatNames { "1/16", "1/8", "1/8.", "1/4" };

//==============================================================================
juce::File Presets::file()
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    d = d.getChildFile ("Application Support");
   #endif
    return d.getChildFile ("Gaia").getChildFile ("presets.json");
}

void Presets::load()
{
    const auto f = file(); const auto t = f.getLastModificationTime();
    if (t == stamp) return;
    stamp = t; list.clear();
    const auto json = juce::JSON::parse (f);
    if (auto* a = json.getProperty ("presets", {}).getArray())
        for (auto& e : *a)
        {
            if ((int) list.size() == MAX) break;
            Item i; i.name = e.getProperty ("name", "sound").toString();
            for (auto& id : GaiaProcessor::soundIds)
                if (e.hasProperty (id)) i.v[id] = (float) e[juce::Identifier (id)];
            if (i.v.count ("time") == 0) i.v["time"] = 228.0f; // presets de antes do tempo livre
            list.push_back (std::move (i));
        }
}

bool Presets::save() const
{
    juce::Array<juce::var> a;
    for (auto& i : list)
    {
        auto* o = new juce::DynamicObject(); o->setProperty ("name", i.name);
        for (auto& [id, v] : i.v) o->setProperty (id, v);
        a.add (juce::var (o));
    }
    auto* root = new juce::DynamicObject(); const juce::var holder (root);
    root->setProperty ("presets", a);
    const auto f = file();
    return f.getParentDirectory().createDirectory().wasOk() && f.replaceWithText (juce::JSON::toString (holder));
}

//==============================================================================
static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    const auto id = [] (const char* s) { return ParameterID { s, 1 }; };
    const auto pct = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; })
        .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; });
    AudioProcessorValueTreeState::ParameterLayout l;
    const char* const names[] = { "Input", "Mix", "Repeats", "Tone", "Wear" };
    const float def[] = { .35f, .35f, .4f, .8f, .3f };
    for (int i = 0; i < 5; ++i)
        l.add (std::make_unique<AudioParameterFloat> (id (GaiaProcessor::knobIds[i]), names[i], NormalisableRange<float> (0, 1), def[i], pct));
    l.add (std::make_unique<AudioParameterChoice> (id ("stereo"), "Stereo", GaiaProcessor::stereoNames, 0));
    for (int i = 0; i < 3; ++i)
        l.add (std::make_unique<AudioParameterBool> (id (GaiaProcessor::headIds[i]), "Echo " + String (i + 1), i == 1));
    l.add (std::make_unique<AudioParameterBool> (id ("reverb"), "Reverb", false));
    l.add (std::make_unique<AudioParameterBool> (id ("fast"), "Fast", false));
    l.add (std::make_unique<AudioParameterBool> (id ("sync"), "Sync", false));
    l.add (std::make_unique<AudioParameterChoice> (id ("beat"), "Beat", GaiaProcessor::beatNames, 1));
    l.add (std::make_unique<AudioParameterBool> (id ("echo"), "Echo", true));
    // tempo do echo 2 no lento, de 60 a 1200 ms, em curva logaritmica
    const NormalisableRange<float> ms (60, 1200, [] (float a, float b, float x) { return std::round (a * std::pow (b / a, x)); },
                                       [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); }, [] (float a, float b, float v) { return jlimit (a, b, std::round (v)); });
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "time", 2 }, "Time", ms, 228.0f, AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; }).withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })));
    return l;
}

GaiaProcessor::GaiaProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "GAIA", makeLayout())
{
    startTimer (200);
}

bool GaiaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto i = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), st = juce::AudioChannelSet::stereo();
    return (i == mono && (o == mono || o == st)) || (i == st && o == st);
}

void GaiaProcessor::prepareToPlay (double fs, int block)
{
    eco.prepare (fs);
    rec.prepare (fs);
    work.setSize (4, juce::jmax (block, 64));
}

double GaiaProcessor::speed() const
{
    if (get ("sync") > .5f) // o echo 2 cai na divisao escolhida
        return juce::jmax (1.5, 22.0 * 228.0 / (60000.0 / bpm.load() * beats[juce::jlimit (0, 3, (int) get ("beat"))]));
    return 22.0 * 228.0 / get ("time") * (get ("fast") > .5f ? 2 : 1);
}

void GaiaProcessor::setParam (const juce::String& id, float v)
{
    if (auto* p = state.getParameter (id))
    {
        const float n = p->convertTo0to1 (v);
        if (juce::approximatelyEqual (n, p->getValue())) return;
        p->beginChangeGesture(); p->setValueNotifyingHost (n); p->endChangeGesture();
    }
}

void GaiaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples(), ins = getTotalNumInputChannels(), outs = getTotalNumOutputChannels(), cap = work.getNumSamples();
    if (total == 0 || cap == 0 || outs == 0 || buffer.getNumChannels() < juce::jmax (ins, outs)) return;

    Gravador::Host h; h.bpm = bpm.load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) if (*b > 1) h.bpm = *b;
            h.playing = pos->getIsPlaying();
            if (auto sig = pos->getTimeSignature()) if (sig->denominator > 0 && sig->numerator > 0) h.beatsPerBar = 4.0 * sig->numerator / sig->denominator;
            if (auto q = pos->getPpqPosition())
            {
                h.hasPpq = true; h.ppq = *q;
                h.bar = pos->getPpqPositionOfLastBarStart().orFallback (std::floor (*q / h.beatsPerBar) * h.beatsPerBar);
            }
        }
    bpm = h.bpm;

    gaia::Params p;
    p.input = get ("input"); p.mix = get ("mix"); p.repeats = get ("repeats"); p.tone = get ("tone"); p.wear = get ("wear");
    p.stereo = (int) get ("stereo"); p.reverb = get ("reverb") > .5f; p.on = get ("echo") > .5f; p.speed = speed();
    for (int i = 0; i < 3; ++i) p.head[i] = get (headIds[i]) > .5f;

    // Alguns hosts mandam blocos maiores que o combinado
    for (int start = 0; start < total; start += cap)
    {
        const int n = juce::jmin (cap, total - start);
        const float* l = buffer.getReadPointer (0, start); const float* r = ins > 1 ? buffer.getReadPointer (1, start) : l;
        eco.process (l, r, work.getWritePointer (0), work.getWritePointer (1), work.getWritePointer (2), work.getWritePointer (3), n, p);
        if (outs > 1) for (int c = 0; c < 2; ++c) buffer.copyFrom (c, start, work, c, 0, n);
        else
        {
            buffer.copyFrom (0, start, work.getReadPointer (0), n, .5f);
            buffer.addFrom (0, start, work, 1, 0, n, .5f);
        }
        if (! isNonRealtime()) { rec.push (work.getArrayOfReadPointers(), n, h); h.ppq += n / getSampleRate() * h.bpm / 60; }
    }

    const juce::SpinLock::ScopedTryLockType lock (takeLock);
    if (lock.isLocked() && takePos.load() >= 0)
    {
        const int at = takePos.load(), n = juce::jmin (total, take.getNumSamples() - at);
        if (n > 0) for (int c = 0; c < juce::jmin (2, outs); ++c) buffer.addFrom (c, 0, take, c, at, n);
        takePos = n < total ? -1 : at + n;
    }
}

void GaiaProcessor::playTake (juce::AudioBuffer<float>&& b)
{
    const juce::SpinLock::ScopedLockType lock (takeLock);
    std::swap (take, b);
    takePos = take.getNumSamples() > 0 ? 0 : -1;
}

void GaiaProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void GaiaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
        {
            state.replaceState (juce::ValueTree::fromXml (*xml));
            rec.enabled = (bool) state.state.getProperty ("recorder", true);
        }
}

juce::AudioProcessorEditor* GaiaProcessor::createEditor() { return new GaiaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GaiaProcessor(); }
