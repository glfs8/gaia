#include "PluginEditor.h"
#include <iostream>

static int falhas = 0;
static void checa (bool ok, const juce::String& nome, const juce::String& info = {})
{
    std::cout << (ok ? "ok     " : "FALHOU ") << nome << "  " << info << std::endl;
    if (! ok) ++falhas;
}
struct Head : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120; bool play = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setPpqPositionOfLastBarStart (std::floor (ppq / 4) * 4);
        i.setTimeSignature (TimeSignature { 4, 4 }); i.setIsPlaying (play); return i;
    }
};
struct Saida { std::vector<float> l, r, wl, wr; };
static Saida roda (double fs, gaia::Params p, double seg, const std::function<float (int)>& in)
{
    gaia::Eco e; e.prepare (fs); const int warm = (int) (fs * .3), n = (int) (seg * fs);
    std::vector<float> z ((size_t) warm); Saida t; t.l = t.r = t.wl = t.wr = z;
    e.process (z.data(), z.data(), t.l.data(), t.r.data(), t.wl.data(), t.wr.data(), warm, p);
    std::vector<float> x ((size_t) n); for (int i = 0; i < n; ++i) x[(size_t) i] = in (i);
    Saida s; s.l = s.r = s.wl = s.wr = std::vector<float> ((size_t) n);
    e.process (x.data(), x.data(), s.l.data(), s.r.data(), s.wl.data(), s.wr.data(), n, p);
    return s;
}
static float pico (const std::vector<float>& v, int a, int b) { float m = 0; for (int i = std::max (0, a); i < std::min ((int) v.size(), b); ++i) m = std::max (m, std::abs (v[(size_t) i])); return m; }
static int ondePico (const std::vector<float>& v) { int k = 0; for (int i = 0; i < (int) v.size(); ++i) if (std::abs (v[(size_t) i]) > std::abs (v[(size_t) k])) k = i; return k; }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    using juce::String;
    const auto clique = [] (int i) { return i < 8 ? .8f : 0.0f; };

    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        for (double sp : { 22.0, 44.0 }) for (int h = 0; h < 3; ++h)
        {
            gaia::Params p; p.wear = 0; p.repeats = 0; p.speed = sp; for (int i = 0; i < 3; ++i) p.head[i] = i == h;
            gaia::Eco e; e.prepare (fs); const int warm = (int) (fs * 3), n = (int) fs;
            std::vector<float> x ((size_t) (warm + n)), l (x), r (x), wl (x), wr (x); for (int i = 0; i < 8; ++i) x[(size_t) (warm + i)] = .8f;
            e.process (x.data(), x.data(), l.data(), r.data(), wl.data(), wr.data(), warm + n, p);
            const double ms = (ondePico (wl) - warm) / fs * 1000, quer = 76.0 * (2 * h + 1) * 22 / sp;
            checa (std::abs (ms - quer) < 1, "tempo do echo " + String (h + 1) + " a " + String (sp) + " cm/s, " + String (fs), String (ms, 2) + " ms");
        }
        {
            gaia::Params p; p.mix = 0; p.stereo = 0; const auto a = roda (fs, p, 1, clique);
            checa (pico (a.l, (int) (fs * .1), (int) fs) < 1e-3f, "mix 0 nao deixa eco passar " + String (fs), String (pico (a.l, (int) (fs * .1), (int) fs), 6));
            p.mix = .5f; const auto b = roda (fs, p, 1, clique); float d = 0; for (size_t i = 0; i < b.l.size(); ++i) d = std::max (d, std::abs (b.l[i] - b.r[i]));
            checa (d == 0, "mono igual dos dois lados " + String (fs));
        }
        {
            gaia::Params p; p.stereo = 2; p.wear = 0; p.repeats = .6f; const auto s = roda (fs, p, 2, clique);
            const auto em = [&] (const std::vector<float>& v, double ms) { return pico (v, (int) ((ms - 10) * fs / 1000), (int) ((ms + 25) * fs / 1000)); };
            checa (em (s.wl, 228) > 10 * em (s.wr, 228) && em (s.wr, 456) > 10 * em (s.wl, 456), "ping alterna os lados " + String (fs));
        }
        {   // repeats no talo: sustenta sem explodir, e desligar mata a cauda
            gaia::Eco e; e.prepare (fs); gaia::Params p; p.repeats = 1; p.reverb = true; p.input = 1; p.mix = 1; p.stereo = 3; const int n = (int) fs;
            std::vector<float> x ((size_t) n), l (x), r (x), wl (x), wr (x); float m = 0; bool fin = true;
            for (int k = 0; k < 20; ++k)
            {
                if (k == 10) p.on = false;
                for (int i = 0; i < n; ++i) x[(size_t) i] = k < 5 ? (float) std::sin (i * 2 * gaia::kPi * 220 / fs) : 0.0f;
                e.process (x.data(), x.data(), l.data(), r.data(), wl.data(), wr.data(), n, p);
                m = std::max (m, pico (l, 0, n)); for (auto v : l) fin = fin && std::isfinite (v);
                if (k == 9) checa (pico (l, 0, n) > .1f, "repeats 100% sustenta " + String (fs), String (pico (l, 0, n), 3));
            }
            checa (fin && m < 6, "nao explode " + String (fs), "pico " + String (m, 2));
            checa (pico (l, 0, n) < .01f, "echo desligado: a cauda morre " + String (fs), String (pico (l, 0, n), 5));
        }
    }

    // Presets numa pasta separada
    const auto guardado = Presets::file(); const auto copia = guardado.getSiblingFile ("presets.antes-do-teste"); if (guardado.existsAsFile()) guardado.moveFileTo (copia);
    {
        GaiaProcessor p; p.presets->load(); p.presets->list.clear(); Head head; p.setPlayHead (&head); p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);
        juce::AudioBuffer<float> b (2, 700); juce::MidiBuffer midi; int n = 0;
        const auto toca = [&] (double seg) { for (int k = 0; k < (int) (seg * 48000 / 700); ++k) {
            for (int i = 0; i < 700; ++i, ++n) { const double t = std::fmod (n / 48000.0, .5); const float v = (float) (.5 * std::sin (n * .06) * std::exp (-t * 9)); b.setSample (0, i, v); b.setSample (1, i, v); }
            p.processBlock (b, midi); head.ppq += 700 / 48000.0 * 2; if (k % 8 == 0) p.rec.timer(); } };
        toca (20.3);
        auto r = p.rec.range ({}, 4); checa (std::abs ((double) r.getLength() - 4 * 96000) < 2, "gravador pega 4 compassos", String (r.getLength()) + " amostras de " + String (r.getStart()));
        checa (r.getStart() % 96000 < 3 || r.getStart() % 96000 > 95997, "trecho comeca no compasso", String (r.getStart() % 96000));
        const auto cut = p.rec.cut (r, 0); checa (cut.getMagnitude (0, cut.getNumSamples()) > .2f, "trecho tem som", String (cut.getMagnitude (0, cut.getNumSamples()), 3));
        p.setParam ("sync", 1); p.setParam ("beat", 2); checa (std::abs (228 * 22 / p.speed() - 375) < .01, "sync 1/8. a 120 = 375 ms");
        toca (290); checa (p.rec.end() - p.rec.start() > 290 * 48000, "guarda quase 5 min", String ((p.rec.end() - p.rec.start()) / 48000.0, 1) + " s");
        { const auto t0 = juce::Time::getMillisecondCounterHiRes(); toca (10); std::cout << "       processador: " << (juce::Time::getMillisecondCounterHiRes() - t0) / 100 << "% de um nucleo\n"; }

        // Janela
        GaiaEditor ed (p); auto& P = ed.pedal; juce::File dir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File());
        const auto foto = [&] (const String& nome) { if (argc > 1) { dir.createDirectory(); auto f = dir.getChildFile (nome + ".png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (P.image(), o); } };
        { const auto t0 = juce::Time::getMillisecondCounterHiRes(); P.setPalette (2, true); std::cout << "       abrir a massinha: " << juce::Time::getMillisecondCounterHiRes() - t0 << " ms\n"; }
        double ms = 1000; const auto anda = [&] (int q) { for (int i = 0; i < q; ++i) { toca (.083); P.frameAt (ms += 83.4); } };
        anda (20); foto ("1-tocando");
        { const auto t0 = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < 48; ++i) P.frameAt (ms += 83.4); std::cout << "       desenho: " << (juce::Time::getMillisecondCounterHiRes() - t0) / 48 << " ms por quadro (12 por segundo)\n"; }

        const auto src = juce::Desktop::getInstance().getMainMouseSource();
        const auto ev = [&] (float x, float y, float x0, float y0, int c = 1) { const auto t = juce::Time::getCurrentTime();
            return juce::MouseEvent (src, { x, y }, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &P, &P, t, { x0, y0 }, t, c, false); };
        const auto clica = [&] (float x, float y) { P.mouseDown (ev (x, y, x, y)); P.mouseUp (ev (x, y, x, y)); anda (1); };
        checa (P.getWidth() == 880 && P.getHeight() == 610, "janela abre no tamanho certo");
        const float antes = p.get ("repeats"); clica (374, 362); checa (p.get ("repeats") == antes, "clicar no knob nao muda o valor");
        P.mouseDown (ev (374, 362, 374, 362)); P.mouseDrag (ev (474, 362, 374, 362)); checa (std::abs (p.get ("repeats") - antes - 100 / 220.0f) < .01f, "arrastar muda", String (p.get ("repeats"), 3)); anda (14); foto ("2-arrastando");
        P.mouseUp (ev (474, 362, 374, 362)); P.mouseDoubleClick (ev (374, 362, 374, 362, 2)); checa (std::abs (p.get ("repeats") - .4f) < .001f, "dois cliques voltam ao comeco");
        clica (767, 362); checa (p.get ("stereo") == 1, "stereo passa pro proximo");
        clica (206, 160); checa (p.get ("echo1") > .5f, "montanha liga a cabeca"); clica (330, 508); checa (p.get ("reverb") > .5f, "reverb"); clica (422, 508); checa (p.get ("fast") > .5f && p.get ("sync") < .5f, "fast desliga sync");
        clica (561, 67); anda (6); foto ("3-quadro-vazio"); clica (143, 116); checa (p.presets->list.size() == 1, "salva preset"); anda (3); foto ("4-nomeando"); clica (143, 230);
        P.mouseDown (ev (112, 362, 112, 362)); P.mouseDrag (ev (150, 362, 112, 362)); P.mouseUp (ev (150, 362, 112, 362)); clica (341, 116); clica (440, 235); checa (p.presets->list.size() == 2, "salva o segundo"); anda (12); foto ("5-quadro");
        const auto g0 = p.get ("input"); clica (143, 116); checa (p.get ("input") != g0, "carrega preset");
        { Presets outra; checa (outra.list.size() == 2 && outra.list[1].v.at ("input") == g0, "presets no arquivo"); }
        clica (590, 69); checa (p.get ("input") == .35f && p.get ("reverb") < .5f && p.get ("stereo") == 0 && p.get ("echo2") > .5f && p.presets->list.size() == 2, "init zera o som e guarda os presets");
        clica (341, 116); clica (494, 69); checa (p.presets->list.size() == 2, "delete pergunta antes"); clica (494, 69); checa (p.presets->list.size() == 1, "delete");
        clica (782, 69); anda (6); clica (772, 490); checa (p.get ("echo") < .5f, "echo desliga"); anda (14); foto ("6-noite"); clica (772, 490);
        // tempo livre
        p.setParam ("sync", 0); p.setParam ("fast", 0); anda (1);
        clica (606, 508); checa (p.get ("time") == 228 && p.get ("sync") < .5f, "clicar no tempo nao muda nada");
        P.mouseDown (ev (606, 508, 606, 508)); P.mouseDrag (ev (666, 508, 606, 508)); anda (2); foto ("8-tempo"); P.mouseUp (ev (666, 508, 606, 508));
        checa (p.get ("time") == 516, "arrastar muda o tempo", String (p.get ("time")) + " ms"); checa (std::abs (228 * 22 / p.speed() - 516) < .01, "fita na velocidade certa");
        p.setParam ("fast", 1); checa (std::abs (228 * 22 / p.speed() - 258) < .01, "fast corta pela metade"); p.setParam ("fast", 0);
        P.mouseDoubleClick (ev (606, 508, 606, 508, 2)); checa (p.get ("time") == 228, "dois cliques voltam pra 228");
        clica (514, 508); { const float a = p.get ("beat"); clica (606, 508); checa (p.get ("sync") > .5f && p.get ("beat") != a, "com sync, troca a divisao"); } clica (514, 508);
        // gaveta e skins
        clica (440, 584); checa (ed.getHeight() == 758 && ed.getWidth() == 880, "gaveta abre a janela", String (ed.getWidth()) + "x" + String (ed.getHeight()));
        clica (650, 615); checa ((int) p.state.state.getProperty ("bars") == 8, "compassos"); clica (650, 615); clica (650, 615); clica (650, 615); checa ((int) p.state.state.getProperty ("bars") == 4, "compassos dao a volta");
        for (int k = 1; k < 5; ++k) { clica (688, 680); P.mouseDown (ev (374, 362, 374, 362)); P.mouseDrag (ev (404, 362, 374, 362)); anda (6); foto ("dots-" + String (k)); P.mouseUp (ev (404, 362, 374, 362)); anda (12); } clica (688, 680);
        clica (526, 680); anda (2); foto ("knobs-1"); clica (560, 680); P.setPalette (2, true); anda (2); foto ("knobs-2"); clica (492, 680); P.setPalette (2, true); anda (1); checa ((int) p.state.state.getProperty ("knobs") == 0 && (int) p.state.state.getProperty ("dots") == 0, "skins voltam ao padrao");
        P.mouseDown (ev (330, 615, 330, 615)); P.mouseDrag (ev (400, 615, 330, 615)); P.mouseUp (ev (400, 615, 330, 615)); anda (1); foto ("7-trecho");
        const auto w = P.writeTake(); checa (w.existsAsFile() && w.getSize() > 100000, "escreve o WAV", w.getFileName() + " " + String (w.getSize() / 1024) + " KB");
        if (auto rd = std::unique_ptr<juce::AudioFormatReader> (juce::WavAudioFormat().createReaderFor (w.createInputStream().release(), true))) checa (std::abs ((double) (rd->lengthInSamples % 96000)) < 4 || rd->lengthInSamples % 96000 > 95996, "WAV em compassos inteiros", String (rd->lengthInSamples / 48000.0, 3) + " s, " + String (rd->bitsPerSample) + " bits"); else checa (false, "WAV abre");
        w.deleteFile();
        for (int c = 0; c < 8; ++c) { p.state.state.setProperty ("palette", c, nullptr); P.setPalette (c, true); P.frameAt (ms += 83.4); foto ("cor-" + String (c)); }

        { GaiaEditor e2 (p); checa (e2.getHeight() == 758 && e2.getWidth() == 880, "janela reabre com a gaveta"); e2.fit (1320); checa (e2.getWidth() == 1320 && e2.getHeight() == 1137, "tamanho da janela", String (e2.getHeight())); }
        clica (440, 732); checa (ed.getHeight() == 610, "gaveta fecha"); clica (440, 584);
        { Presets::file().replaceWithText (R"({"presets":[{"name":"antigo","input":0.5,"fast":1}]})"); Presets v; checa (v.list.size() == 1 && v.list[0].v.at ("time") == 228, "preset antigo ganha 228 ms"); }
        juce::MemoryBlock st; p.setParam ("tone", .33f); p.getStateInformation (st); GaiaProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
        checa (std::abs (q.get ("tone") - .33f) < 1e-4 && (int) q.state.state.getProperty ("palette") == 7 && (int) q.state.state.getProperty ("drawer") == 1, "projeto lembra som, cor e gaveta");
    }
    guardado.deleteFile(); if (copia.existsAsFile()) copia.moveFileTo (guardado);
    std::cout << (falhas ? String (falhas) + " falhas" : String ("tudo certo")) << std::endl;
    return falhas ? 1 : 0;
}
