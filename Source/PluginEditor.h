#pragma once
#include "Massinha.h"
#include "PluginProcessor.h"

struct GaiaLook : juce::LookAndFeel_V4
{
    GaiaLook();
    juce::Font font (float px) const { return juce::Font (juce::FontOptions (face).withPointHeight (px)); }
    juce::Font getPopupMenuFont() override { return font (17.0f); }
    juce::Typeface::Ptr face;
};

// O pedal inteiro. Desenha num quadro com o dobro do tamanho, so nas partes que mudaram, a 12 poses por segundo.
class Pedal : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 880, FECHADO = 610, ABERTO = 758;
    int height() const { return drawer ? ABERTO : FECHADO; }
    explicit Pedal (GaiaProcessor&);
    ~Pedal() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    void setPalette (int, bool agora = false);
    void frameAt (double ms);                 // usado pelo timer e pelos testes
    const juce::Image& image() const { return frame; }
    void openBoard (bool);
    juce::File writeTake();
    std::function<void (float)> onZoom;
    std::function<void()> onHeight;           // a gaveta abriu ou fechou

private:
    struct Snap { float k[5]; int stereo; bool h[3], rev, fast, sync, on; int beat; };
    enum class Hit { none, hill, prev, sign, next, board, head, slot, knob, stereo, key, play, take, drag, wave, echo, logo, time, tab, bars, color, knobs, dots };
    struct Target { Hit hit = Hit::none; int i = 0; };
    using G = juce::Graphics;
    using C = juce::Colour;

    void timerCallback() override;
    Target find (juce::Point<float>) const;
    juce::Point<float> at (const juce::MouseEvent& e) const { return e.position * ((float) W / (float) juce::jmax (1, getWidth())); }
    juce::Point<float> rawAt (juce::Point<float> p) const { return p * ((float) W / (float) juce::jmax (1, getWidth())); }
    void set (const juce::String& id, float v);
    void show (int knob, int ms);

    // desenho
    void sp (G&, const std::string&, float x = 0, float y = 0, float a = 1, float sx = 1, float sy = 0) const;
    juce::Font fit (const juce::String&, float px, float max) const;
    void put (G&, const juce::Path&, C, float w) const;
    void sText (G&, const juce::String&, float x, float y, float k, float max, C, float dx = 0, float dy = 0, float w = .61f) const;
    void flat (G&, const juce::String&, float x, float y, float size, float max, C, float shadow = .45f) const;
    void tecla (G&, const juce::String&, float x, float y, float k, bool on, float a = 1);
    void marcas (G&, int knob);
    void drawTab (G&), drawDrawer (G&), hz (G&);
    int t2() const { return juce::roundToInt (228 * 22 / proc.speed()); } // ms do echo 2 agora
    void setDrawer (bool);
    void sujar();
    Quadro quadro;               // ativo so quando nao ha transformacao em cima do quadro
    bool direto = false;
    struct Girado { explicit Girado (bool& b) : ref (b), old (b) { b = false; } ~Girado() { ref = old; } bool& ref; bool old; };
    void render (juce::Rectangle<int>, const std::function<void (G&)>&);
    void drawWindow (int T);
    struct Pronta { juce::String key; juce::Image img; };  // pedaco com texto, refeito so quando muda
    void pronta (Pronta&, const juce::String& key, juce::Rectangle<int>, const std::function<void (G&)>&);
    Pronta placa[3], aviso;
    juce::Image nuvem[4]; int nuvemKey = -1;     // ja no tamanho que o tone pede
    void drawSign (G&, int b), drawBoard (G&);
    void drawStrip (G&), drawLogo (G&), drawKeys (G&), drawEcho (G&), drawKnob (G&, int);
    void twoTone (G&, const juce::String&, float x, float y, float k, float max, bool on) const;
    float peak (float x, int span) const;

    // presets
    struct HeadBtn { juce::String t; float x; bool on; };
    std::vector<HeadBtn> boardHead() const;
    const Presets::Item* current() const;
    int currentIndex() const;
    bool dirty() const;
    void setCurrent (const juce::String&);
    void loadPreset (int), step (int), savePreset(), rename(), headAction (const juce::String&), init();
    std::map<juce::String, float> sound() const;
    juce::String about (const Presets::Item&) const;

    // gravador
    juce::Range<juce::int64> takeRange() const;
    double waveTime (float x) const;
    double waveSpan() const { return proc.rec.rate() * 60.0; }
    int prop (const char* id, int def) const { return (int) proc.state.state.getProperty (id, def); }
    void setProp (const char* id, const juce::var& v) { proc.state.state.setProperty (id, v, nullptr); }
    void menu();

    GaiaProcessor& proc;
    GaiaLook look;
    juce::SharedResourcePointer<Massinha> massinha;
    std::shared_ptr<const Paleta> pal;
    int wanted = -1;
    juce::Image frame, vidro;
    std::unique_ptr<juce::TextEditor> namer;

    Snap s {};
    float seen[7] {}, tka[6] {};
    bool first = true;
    int tick = -1, held = 0, naming = -1;
    juce::uint32 heldUntil = 0;
    double sureUntil = 0, noteUntil = 0, nowMs = 0;
    juce::String note;
    float boardY = 0, swing = 0, night = 0, horn = 0, energy[6] {};
    double lastP = 0;
    bool boardOpen = false, down = false, drawer = false;
    juce::String keyLogo, keyKeys, keyEcho, keyStrip, keyTab, keyDrawer, keyKnob[6];

    Target grabbed;
    juce::Point<float> last;
    float grabValue = 0, travelled = 0;
    double waveFrom = 0;
    bool dragging = false;
    juce::Range<double> sel;
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1) };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Pedal)
};

class GaiaEditor : public juce::AudioProcessorEditor
{
public:
    explicit GaiaEditor (GaiaProcessor&);
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0f161c)); }
    void resized() override;
    Pedal pedal;
    void fit (int width);
private:
    GaiaProcessor& proc;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GaiaEditor)
};
