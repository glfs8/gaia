#include "PluginEditor.h"
#include "BinaryData.h"

using juce::Colour; using juce::Path; using juce::String; using juce::Graphics;

//============================================================================== paletas e medidas do prototipo
struct Cores { juce::uint32 modulo, ponteiro, claro, ceu[3], onda, destaque; };
static const Cores PAL[8] = { // Barro, Mata, Serra fria, Sao Joao, Menta, Goiaba, Caju, Carvao
    { 0xff96533a, 0xfff3c869, 0xffffdc93, { 0xffa8706a, 0xffcf9f84, 0xffefd3a8 }, 0xfff2d9a0, 0xfff0ad22 },
    { 0xff5f7040, 0xfff2b064, 0xffffd08f, { 0xff6f9a90, 0xffa9bf9c, 0xffecdca8 }, 0xfff4e3ae, 0xfff0c04a },
    { 0xff4c6474, 0xfff2a469, 0xffffc592, { 0xff5d83a0, 0xff8fa6b0, 0xffecd3b4 }, 0xfff3dfc2, 0xfff0c98a },
    { 0xff434d80, 0xfff5bd62, 0xffffd891, { 0xff4a4f8c, 0xffa3708c, 0xfff0b27a }, 0xfff2b272, 0xfff2c24a },
    { 0xff4f7d6c, 0xfff59a7c, 0xffffc0a8, { 0xff6fb0a8, 0xffb0d0b8, 0xfff3e6c8 }, 0xfff8ecd0, 0xfff3c65a },
    { 0xff9a5560, 0xfff7cd80, 0xffffe0a8, { 0xffa8627c, 0xffd99a94, 0xfff6dcc0 }, 0xfffbe8cb, 0xfff7d27a },
    { 0xff96682c, 0xffffb98c, 0xffffd5b8, { 0xff5fa0a0, 0xffa9cbb8, 0xffe9dcae }, 0xffcfe6dc, 0xfffbe3a8 },
    { 0xff4a4543, 0xfff0a468, 0xffffc896, { 0xff5b5a66, 0xff9a8c88, 0xffe2cdb0 }, 0xffead9bf, 0xffefc05a } };
static constexpr float KX[6] = { 112, 243, 374, 505, 636, 767 }, KY = 362, KEYX[4] = { 330, 422, 514, 606 }, KEYY = 508;
static constexpr float LOGO[3] = { 132, 508, .62f }, ECHO[3] = { 772, 494, .5f }, STRIP[3] = { 366, 615, .92f }, SKY = 680, BARX = 650, BARY = 615;
static const char* const DOTS[5] = { "on touch", "subtle", "line", "dance", "none" };
static constexpr float WX = -167, WW = 232, TS = 26, X0 = 88, DX = 118, UC = 22 * .076f;
struct Hill { float x, w, h, t; bool big; int i; };
static const Hill HILL[6] = { { 206, 176, 146, 104, true, 0 }, { 324, 112, 78, 172, false, 0 }, { 442, 196, 180, 70, true, 1 },
                              { 560, 112, 78, 172, false, 1 }, { 678, 184, 172, 78, true, 2 }, { 796, 112, 78, 172, false, 2 } };
static const juce::Rectangle<int> WIN (30, 30, 820, 248);
static constexpr float SLOTY[3] = { 116, 157, 198 };
static float slotX (int i) { return 143.0f + 198.0f * (float) (i % 4); }
static float slotY (int i) { return SLOTY[i / 4]; }

static Colour mixc (Colour a, Colour b, float t) { return a.interpolatedWith (b, t); }
static const Colour CREAM (0xfff6e7c4), WHITE (0xfffffaf0), RED (0xffc9402a), INK (0xff1d1410), BROWN (0xff2d1109), CLARO (0xfff6f0e2), TINTA (0xff263039);
static const juce::uint32 SEIS[6] = { 0xffd9a441, 0xff8a9c5a, 0xffc25f49, 0xff7fa3ae, 0xffb3a48f, 0xff8a759f };
static std::string num (const char* a, int i, int j = -1) { auto r = a + std::to_string (i); return j < 0 ? r : r + std::to_string (j); }
static float roundStep (float v, float n) { return std::round (v * n) / n; }

GaiaLook::GaiaLook() : face (juce::Typeface::createSystemTypefaceFor (BinaryData::SnigletRegular_ttf, BinaryData::SnigletRegular_ttfSize))
{
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xff1f2a33));
    setColour (juce::PopupMenu::textColourId, CREAM);
    setColour (juce::PopupMenu::headerTextColourId, CREAM.withAlpha (.7f));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, RED);
    setColour (juce::PopupMenu::highlightedTextColourId, WHITE);
}

//============================================================================== letras
static Path glyphs (const juce::Font& f, const String& t, float x, float y) // centrado em x, base em y
{
    juce::GlyphArrangement a; a.addLineOfText (f, t, 0, 0);
    Path p; a.createPath (p);
    p.applyTransform (juce::AffineTransform::translation (x - juce::GlyphArrangement::getStringWidth (f, t) * .5f, y));
    return p;
}
juce::Font Pedal::fit (const String& t, float px, float max) const
{
    auto f = look.font (px); const float w = juce::GlyphArrangement::getStringWidth (f, t);
    return w > max ? look.font (px * max / w) : f;
}
void Pedal::put (Graphics& g, const Path& p, Colour c, float w) const
{
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.fillPath (p);
}
void Pedal::sText (Graphics& g, const String& t, float x, float y, float k, float max, Colour c, float dx, float dy, float w) const
{
    put (g, glyphs (fit (t, TS * k, max), t, x + dx, y + dy), c, w);
}
void Pedal::twoTone (Graphics& g, const String& t, float x, float y, float k, float max, bool on) const
{
    const float yy = y + TS * k * .3f + (on ? 2.0f : 0.0f), w = 6.0f / 14 + .01f;
    if (on) { sText (g, t, x, yy, k, max, Colour (50, 8, 2).withAlpha (.55f), .6f, 1.2f, w); sText (g, t, x, yy, k, max, Colour (0xfffff3d2), 0, 0, w); }
    else    { sText (g, t, x, yy, k, max, juce::Colours::white.withAlpha (.7f), .5f, 1, w); sText (g, t, x, yy, k, max, Colour (0xff3a2218), 0, 0, w); }
}
void Pedal::flat (Graphics& g, const String& t, float x, float y, float size, float max, Colour c, float shadow) const
{
    const auto f = fit (t, size, max);
    if (shadow > 0) put (g, glyphs (f, t, x + .4f, y + 1.3f), Colour (10, 18, 26).withAlpha (shadow), .35f);
    put (g, glyphs (f, t, x, y), c, .35f);
}

//============================================================================== montagem
Pedal::Pedal (GaiaProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    frame  = juce::Image (juce::Image::ARGB, W * 2, ABERTO * 2, true, juce::SoftwareImageType());
    { Graphics g (frame); g.fillAll (Colour (0xff0f161c)); }

    // vidro: sombra de dentro, brilho em cima e reflexo na diagonal
    const int w = WIN.getWidth() * 2, h = WIN.getHeight() * 2, pad = 80, bw = w + 2 * pad, bh = h + 2 * pad;
    juce::Image m (juce::Image::SingleChannel, bw, bh, true, juce::SoftwareImageType());
    { Graphics g (m); g.setColour (juce::Colours::white); g.drawRoundedRectangle ((float) pad - 14 + 8, (float) pad - 14 + 16, 834 * 2, 262 * 2, 48, 28); }
    std::vector<float> a ((size_t) (bw * bh)), b (a.size());
    { const juce::Image::BitmapData d (m, juce::Image::BitmapData::readOnly);
      for (int y = 0; y < bh; ++y) for (int x = 0; x < bw; ++x) a[(size_t) (y * bw + x)] = *d.getPixelPointer (x, y) / 255.0f; }
    const auto box = [] (const std::vector<float>& s, std::vector<float>& d, int n, int lines, int stepN, int stepL, int r)
    {
        for (int l = 0; l < lines; ++l)
        {
            float acc = 0; const auto id = [&] (int i) { return (size_t) (l * stepL + i * stepN); };
            for (int i = -r; i < n; ++i) { if (i + r < n) acc += s[id (i + r)]; if (i - r - 1 >= 0) acc -= s[id (i - r - 1)]; if (i >= 0) d[id (i)] = acc / (float) (2 * r + 1); }
        }
    };
    for (int k = 0; k < 3; ++k) { box (a, b, bw, bh, 1, bw, 19); box (b, a, bh, bw, bw, 1, 19); }
    vidro = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    { juce::Image::BitmapData d (vidro, juce::Image::BitmapData::writeOnly);
      for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
          d.setPixelColour (x, y, Colour (8, 14, 22).withAlpha (juce::jlimit (0.0f, 1.0f, a[(size_t) ((y + pad) * bw + x + pad)]) * .85f)); }
    {
        Graphics g (vidro); g.addTransform (juce::AffineTransform::translation (-30, -30).scaled (2)); const auto br = juce::Colours::white, es = Colour (10, 20, 34);
        g.setGradientFill (juce::ColourGradient::vertical (br.withAlpha (.2f), 30, br.withAlpha (0.0f), 120)); g.fillRect (30, 30, 820, 90);
        g.setGradientFill (juce::ColourGradient::vertical (es.withAlpha (0.0f), 200, es.withAlpha (.34f), 278)); g.fillRect (30, 200, 820, 78);
        g.setGradientFill (juce::ColourGradient::vertical (br.withAlpha (.2f), 30, br.withAlpha (0.0f), 241));
        for (auto [p, q] : { std::pair (.5f, .68f), std::pair (.72f, .76f) })
        { Path f; f.startNewSubPath (454 + 396 * p, 30); f.lineTo (454 + 396 * q, 30); f.lineTo (454 + 396 * (q - .42f), 278); f.lineTo (454 + 396 * (p - .42f), 278); f.closeSubPath(); g.fillPath (f); }
    }

    night = proc.get ("echo") > .5f ? 0.0f : 1.0f;
    drawer = prop ("drawer", 0) != 0;
    setPalette (prop ("palette", 2));
    startTimerHz (30);
}
Pedal::~Pedal() { stopTimer(); pool.removeAllJobs (true, 10000); namer.reset(); setLookAndFeel (nullptr); }

void Pedal::setPalette (int i, bool agora)
{
    i = juce::jlimit (0, 7, i);
    const bool seis = prop ("knobs", 0) == 2; const int quero = i * 2 + (seis ? 1 : 0);
    if (quero == wanted && ! agora) return;
    wanted = quero;
    const auto usa = [this, quero] (std::shared_ptr<const Paleta> p) { if (quero == wanted) { pal = p; sujar(); } };
    if (agora) { usa (massinha->carrega (i, seis)); return; }
    juce::Component::SafePointer<Pedal> self (this);
    pool.addJob ([m = massinha, self, usa, i, seis]() mutable
    {
        auto p = m->carrega (i, seis);
        juce::MessageManager::callAsync ([self, usa, p] { if (self != nullptr) usa (p); });
    });
}

void Pedal::sujar() // refaz tudo no proximo quadro
{
    tick = -1; keyLogo = keyKeys = keyEcho = keyStrip = keyTab = keyDrawer = {}; for (auto& k : keyKnob) k = {};
    if (pal != nullptr) render ({ 0, 0, W, height() }, [] (Graphics&) {});
}
void Pedal::setDrawer (bool o)
{
    if (o == drawer) return;
    drawer = o; setProp ("drawer", o ? 1 : 0); sujar();
    if (onHeight) onHeight();
}

void Pedal::resized() { if (namer) { const float k = (float) getWidth() / W; namer->setBounds (juce::Rectangle<float> (slotX (naming) - 90, slotY (naming) - 17, 180, 34).transformedBy (juce::AffineTransform::scale (k)).toNearestInt()); } }

void Pedal::paint (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (frame, 0, 0, getWidth(), getHeight(), 0, 0, W * 2, height() * 2);
}

void Pedal::sp (Graphics& g, const std::string& n, float x, float y, float a, float sx, float sy) const
{
    if (sy == 0) sy = sx;
    const auto& p = (*pal)[n];
    if (a <= 0 || p.img.isNull()) return;
    if (direto) { quadro.cola (p.img, (x + p.dx * sx) * 2, (y + p.dy * sy) * 2, p.w * sx * 2, p.h * sy * 2, juce::jmin (1.0f, a)); return; }
    g.setOpacity (juce::jmin (1.0f, a));
    g.drawImageTransformed (p.img, juce::AffineTransform::scale (p.w * sx / (float) p.img.getWidth(), p.h * sy / (float) p.img.getHeight()).translated (x + p.dx * sx, y + p.dy * sy));
    g.setOpacity (1);
}

// repinta um pedaco do quadro: primeiro o painel, depois o que vai por cima
void Pedal::render (juce::Rectangle<int> r, const std::function<void (Graphics&)>& f)
{
    r = r.getIntersection ({ 0, 0, W, height() });
    {
        Graphics g (frame);
        g.reduceClipRegion (r * 2);
        g.setColour (Colour (0xff0f161c)); g.fillRect (r * 2);
        const juce::Image::BitmapData px (frame, juce::Image::BitmapData::readWrite);
        quadro = { px.getLinePointer (0), px.lineStride, r * 2 }; const juce::ScopedValueSetter<bool> liga (direto, true, false);
        { const auto& p = pal->painel[drawer ? 1 : 0]; quadro.cola (p, 0, 0, (float) p.getWidth(), (float) p.getHeight(), 1); }
        g.addTransform (juce::AffineTransform::scale (2));
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        f (g);
    }
    const float k = (float) getWidth() / W;
    repaint (r.toFloat().transformedBy (juce::AffineTransform::scale (k)).getSmallestIntegerContainer().expanded (1));
}

void Pedal::pronta (Pronta& c, const String& key, juce::Rectangle<int> r, const std::function<void (Graphics&)>& f)
{
    const auto k = key + "/" + String (pal->index);
    if (c.key != k)
    {
        const Girado gira (direto);
        c.key = k; c.img = juce::Image (juce::Image::ARGB, r.getWidth() * 2, r.getHeight() * 2, true, juce::SoftwareImageType());
        Graphics g (c.img); g.addTransform (juce::AffineTransform::translation ((float) -r.getX(), (float) -r.getY()).scaled (2));
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality); f (g);
    }
    quadro.cola (c.img, (float) r.getX() * 2, (float) r.getY() * 2, (float) c.img.getWidth(), (float) c.img.getHeight(), 1);
}

float Pedal::peak (float x, int span) const
{
    const auto b = (juce::int64) std::floor ((proc.eco.viewPos.load() - (x - X0) / DX * UC) * 40);
    float e = 0;
    for (int k = 0; k <= span; ++k) if (b - k > 0) e = juce::jmax (e, proc.eco.env[(b - k) & 1023].load (std::memory_order_relaxed));
    return e;
}

//============================================================================== a cada quadro
void Pedal::show (int knob, int ms) { held = knob; heldUntil = ms < 0 ? 0 : juce::Time::getMillisecondCounter() + (juce::uint32) ms; }
void Pedal::set (const String& id, float v)
{
    proc.setParam (id, v);
    for (int i = 0; i < 5; ++i) if (id == GaiaProcessor::knobIds[i]) seen[i] = proc.get (id.toRawUTF8());
    if (id == "stereo") seen[5] = proc.get ("stereo");
    if (id == "time") seen[6] = proc.get ("time");
}
void Pedal::timerCallback() { frameAt (juce::Time::getMillisecondCounterHiRes()); }

void Pedal::frameAt (double ms)
{
    nowMs = ms;
    if (pal == nullptr) return;
    setDrawer (prop ("drawer", 0) != 0);
    setPalette (prop ("palette", 2));
    for (int i = 0; i < 5; ++i) s.k[i] = proc.get (GaiaProcessor::knobIds[i]);
    for (int i = 0; i < 3; ++i) s.h[i] = proc.get (GaiaProcessor::headIds[i]) > .5f;
    s.stereo = juce::jlimit (0, 3, (int) proc.get ("stereo")); s.beat = juce::jlimit (0, 3, (int) proc.get ("beat"));
    s.rev = proc.get ("reverb") > .5f; s.fast = proc.get ("fast") > .5f; s.sync = proc.get ("sync") > .5f; s.on = proc.get ("echo") > .5f;

    // knob mexido por fora (MIDI ou automacao) tambem mostra o valor
    for (int i = 0; i < 7; ++i)
    {
        const float v = i < 5 ? s.k[i] : i == 5 ? (float) s.stereo : proc.get ("time");
        if (! first && std::abs (v - seen[i]) > .002f && grabbed.hit != Hit::knob && grabbed.hit != Hit::stereo && grabbed.hit != Hit::time) show (i + 1, 900);
        seen[i] = v;
    }
    first = false;
    if (held && heldUntil && juce::Time::getMillisecondCounter() > heldUntil) held = 0;

    const int T = (int) ((juce::int64) std::floor (ms / 1000 * 12) & 0xffffff); const bool step = T != tick;
    if (step)
    {
        tick = T;
        boardY = juce::jlimit (0.0f, 1.0f, boardY + (boardOpen ? .25f : -.25f));
        swing = swing > .06f ? swing * .72f : 0;
        night += juce::jlimit (-.13f, .13f, (s.on ? 0.0f : 1.0f) - night);
        horn = juce::jmax (juce::jmin (1.0f, std::sqrt (proc.eco.viewLevel.load())), horn * .6f);
        for (int i = 0; i < 6; ++i) tka[i] = juce::jlimit (0.0f, 1.0f, tka[i] + (held == i + 1 ? .5f : -.25f));
        drawWindow (T);
    }
    const int b = (T >> 2) % 2;

    const auto part = [this] (String& old, const String& key, juce::Rectangle<int> r, const std::function<void (Graphics&)>& f)
    {
        if (old == key) return;
        old = key; render (r, f);
    };
    const int dots = juce::jlimit (0, 4, prop ("dots", 0)), skin = juce::jlimit (0, 2, prop ("knobs", 0));
    for (int i = 0; i < 6; ++i)
    {
        const String key = String (i < 5 ? juce::roundToInt (s.k[i] * 40) : s.stereo) + "/" + String (skin) + String (dots) + "/" + String (juce::roundToInt (tka[i] * 100))
                         + (held == i + 1 ? "h" + String (i < 5 ? juce::roundToInt (s.k[i] * 1000) : s.stereo) : String()) + (dots == 3 ? "t" + String (T) : String());
        part (keyKnob[i], key, { (int) KX[i] - 65, 298, 130, 146 }, [this, i] (Graphics& g) { drawKnob (g, i); });
    }
    part (keyKeys, String ((int) s.rev) + String ((int) s.fast) + String ((int) s.sync) + String (s.beat) + "/" + String (t2()) + (held == 7 ? "h" : ""), { 283, 456, 372, 78 }, [this] (Graphics& g) { drawKeys (g); });
    part (keyEcho, String ((int) down) + String ((int) s.on), { 700, 452, 144, 112 }, [this] (Graphics& g) { drawEcho (g); });
    { const bool z = ! s.on && night > .5f; const int m = z ? 1 : T % 61 < 2 ? 1 : horn > .62f ? 2 : 0;
      part (keyLogo, String (m) + String (b) + String ((int) z), { 30, 458, 226, 100 }, [this] (Graphics& g) { drawLogo (g); }); }
    part (keyTab, String ((int) drawer), { 380, drawer ? 706 : 558, 120, 52 }, [this] (Graphics& g) { drawTab (g); });
    if (! drawer) return;
    part (keyDrawer, String (prop ("bars", 4)) + "/" + String (pal->index) + String (skin) + String (dots), { 130, 580, 620, 122 }, [this] (Graphics& g) { drawDrawer (g); drawStrip (g); });
    { const auto r = takeRange(); const int pos = proc.takePos.load();
      part (keyStrip, String (proc.rec.end() / 8192) + "," + String (r.getStart()) + "," + String (r.getEnd()) + "," + String (prop ("take", 0)) + "," + String (pos < 0 ? -1 : pos / 4096) + String ((int) proc.rec.enabled.load()),
            { 154, 580, 422, 70 }, [this] (Graphics& g) { drawStrip (g); }); }
}

static void thread (Graphics& g, float x, float y) { g.setColour (Colour (60, 34, 22).withAlpha (.6f)); g.drawLine (x, 20, x, y, 1.2f); }

void Pedal::drawWindow (int T)
{
    const int b = (T >> 2) % 2;
    const double viewP = proc.eco.viewPos.load();
    render (WIN.expanded (22), [&] (Graphics& g)
    {
    const auto todo = quadro.clip; quadro.clip = WIN * 2;
    {
        Graphics::ScopedSaveState janela (g); g.reduceClipRegion (WIN);
        sp (g, "sky");
        const auto& X = PAL[pal->index];
        quadro.degrade (30, 205, { { Colour (X.ceu[0]), .92f }, { Colour (X.ceu[1]), .5f }, { Colour (X.ceu[2]), 0.0f } });
        const float sy = 96 - 150 * juce::jlimit (0.0f, 1.0f, night * 1.4f);
        if (sy > -40) { thread (g, 324, sy - 20); sp (g, num ("sun", b), 324, sy); }
        const int span = juce::jlimit (4, 60, (int) std::lround ((viewP - lastP) * 40)); lastP = viewP;

        for (int j : { 5, 3, 1, 4, 2, 0 })
        {
            if (j == 4) quadro.degrade (120, 280, { { Colour (X.ceu[2]), 0.0f }, { Colour (X.ceu[2]), .34f }, { Colour (X.ceu[2]), .42f } }); // nevoa entre os planos
            const auto& m = HILL[j];
            const bool chosen = s.rev || (m.big && s.h[m.i]);
            const float e = chosen ? juce::jmin (1.0f, 1.15f * std::sqrt (peak (m.x, span))) : 0.0f;
            energy[j] = juce::jmax (e, energy[j] * .55f);
            const float v = energy[j]; const bool act = chosen && (s.on || v > .1f);
            const int q = juce::jmin (4, juce::roundToInt (v * 4.6f)); const bool blink = act && q == 0 && (T + j * 17) % 53 < 2;
            const std::string n = num (m.big ? "m" : "h", m.i);
            {
                const float ex = 1 - v * .03f, ey = 1 + v * .045f;
                sp (g, n + (! act || blink ? num ("c", b) : num ("", m.big ? q : juce::jmin (4, 2 * juce::roundToInt ((float) q / 2)), b)), m.x, 266 * (1 - ey), 1, v < .01f ? 1 : ex, v < .01f ? 1 : ey);
                if (m.big)
                {
                    Graphics::ScopedSaveState save (g); g.addTransform (juce::AffineTransform::scale (ex, ey, m.x, 266));
                    static constexpr float CR[5][3] = { { -34, 70, 1 }, { 40, 96, -1 }, { -52, 118, 1 }, { 56, 136, -1 }, { -16, 140, 1 } };
                    for (int k = 0; k < juce::roundToInt (s.k[4] * 5); ++k)
                    {
                        const float x = m.x + CR[k][0] * (m.w / 184), y = m.t + CR[k][1] * (m.h / 180) + m.h * .12f, d = CR[k][2];
                        if (y > 238) continue;
                        const auto crack = [&] (float o, float w, Colour c)
                        {
                            Path p; p.startNewSubPath (x + o, y - 15 + o); p.lineTo (x + 7 * d + o, y - 6 + o); p.lineTo (x - 3 * d + o, y + 3 + o); p.lineTo (x + 5 * d + o, y + 14 + o);
                            g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                        };
                        crack (1.3f, 3.4f, Colour (255, 240, 205).withAlpha (.5f)); crack (0, 3, Colour (48, 22, 14).withAlpha (.88f));
                    }
                }
            }
            if (! act && m.big) { sp (g, num ("z", b), m.x + 42, m.t + m.h * .36f, 1, .55f); sp (g, num ("z", 1 - b), m.x + 56, m.t + m.h * .27f, 1, .8f); }
        }
        const auto& m = HILL[4]; const float r = s.k[2];
        if (r >= .6f && (s.on || night < .5f)) // vulcao
        {
            const bool hot = r >= .8f;
            if (hot) sp (g, num ("l", (T >> 1) % 3), m.x + 2, m.t + 14);
            for (int k = 0; k < 5; ++k)
            {
                const float u = (float) std::fmod (T * .03 + k / 5.0, 1.0);
                sp (g, num (hot ? "x" : "w", k % 2), m.x + 4 + 12 * std::sin (u * 5 + (float) k) + 20 * u, m.t - 6 - 52 * u, juce::jlimit (0.0f, 1.0f, (1 - u) * 2.2f), (.4f + .75f * u) * (hot ? 1.1f : .85f));
            }
        }
        const float f = 1 - s.k[3];
        const float fs = .85f + .35f * f;
        if (const int key = pal->index * 1000 + juce::roundToInt (f * 200); key != nuvemKey)
        {
            nuvemKey = key;
            for (int k = 0; k < 4; ++k)
            {
                const auto& p = (*pal)[num ("c", k)]; if (p.img.isNull()) continue;
                nuvem[k] = p.img.rescaled (juce::jmax (1, juce::roundToInt (p.w * fs * 2)), juce::jmax (1, juce::roundToInt (p.h * fs * 2)), Graphics::mediumResamplingQuality);
            }
        }
        if (f > .04f) // neblina
            for (int w = 0; w < 2; ++w) for (int k = 0; k < 9; ++k)
            {
                const double q = std::fmod (k * 118 + w * 59 + T * (w ? .8 : -.55), 1062.0);
                const int c = (k + w) % 4; if (nuvem[c].isNull()) continue;
                const auto& p = (*pal)[num ("c", c)]; const float x = (float) (q < 0 ? q + 1062 : q) - 90, y = 250 - (w ? 12.0f : 30.0f) * f + (1 - f) * (w ? 22.0f : 30.0f);
                quadro.cola (nuvem[c], (x + p.dx * fs) * 2, (y + p.dy * fs) * 2, (float) nuvem[c].getWidth(), (float) nuvem[c].getHeight(), 1);
            }
        sp (g, num ("o", juce::roundToInt (horn * 3), b), 10, 2);
        sp (g, "road", 0, -6);
        const double L = 8 * UC / DX; // a gravacao andando na fita
        for (auto k = (juce::int64) std::floor (viewP / L);; --k)
        {
            const float x = (float) (X0 + 16 + (viewP - (double) k * L) / UC * DX);
            if (x > 856) break;
            float e = 0; const auto q = (juce::int64) std::floor (((double) k * L - 16 * UC / DX) * 40);
            for (int i = 0; i < 5; ++i) if (q - i > 0) e = juce::jmax (e, proc.eco.env[(q - i) & 1023].load (std::memory_order_relaxed));
            if (e > .0025f) sp (g, num ("t", juce::jmin (5, juce::roundToInt (6.2f * std::sqrt (e))), (int) (k & 1)), x, 265 + 2.5f * std::sin (x * .021f));
        }
        const double unit = 76.0 * 22.0 / proc.speed();
        for (int i = 0; i < 3; ++i) // placas com o tempo
        {
            const float x = HILL[i * 2].x + 4; static constexpr float rot[3] = { -.05f, .04f, -.03f };
            const auto t = String (juce::roundToInt (unit * (2 * i + 1))) + " ms"; const bool lit = s.rev || s.h[i];
            pronta (placa[i], t + String ((int) lit), { (int) x - 64, 198, 128, 64 }, [&] (Graphics& q)
            {
                sp (q, num ("p", i, lit ? 1 : 0), x, 230);
                q.addTransform (juce::AffineTransform::rotation (rot[i]).translated (x, 230));
                sText (q, t, 0, 8, .88f, 82, juce::Colours::white.withAlpha (.4f), .6f, 1.1f); sText (q, t, 0, 8, .88f, 82, BROWN);
            });
        }
    }
    if (night > .01f)
    {
        { // multiplica pela cor da noite
          const int mr = juce::roundToInt (256 - 176 * night), mg = juce::roundToInt (256 - 156 * night), mb = juce::roundToInt (256 - 86 * night);
          for (int y = WIN.getY() * 2; y < WIN.getBottom() * 2; ++y) for (auto* p = quadro.base + y * quadro.stride + WIN.getX() * 8, *e = p + WIN.getWidth() * 8; p != e; p += 4)
          { p[0] = (juce::uint8) (p[0] * mb >> 8); p[1] = (juce::uint8) (p[1] * mg >> 8); p[2] = (juce::uint8) (p[2] * mr >> 8); } }
        Graphics::ScopedSaveState janela (g); g.reduceClipRegion (WIN);
        const float my = -50 + 136 * night; thread (g, 324, my - 24); sp (g, "moon", 324, my);
        static constexpr float ST[7][3] = { { 92, 82, 0 }, { 140, 58, 1 }, { 262, 66, 1 }, { 500, 60, 0 }, { 620, 112, 1 }, { 776, 60, 1 }, { 818, 92, 0 } };
        for (auto& q : ST) { const float Y = q[1] - 130 * (1 - night); thread (g, q[0], Y - 8); sp (g, num ("star", (int) q[2]), q[0], Y); }
    }
    {
        Graphics::ScopedSaveState janela (g); g.reduceClipRegion (WIN);
        quadro.cola (vidro, (float) WIN.getX() * 2, (float) WIN.getY() * 2, (float) vidro.getWidth(), (float) vidro.getHeight(), 1);
    }
    quadro.clip = todo;
    sp (g, "nwa", 440, 154);
    const juce::Rectangle<int> placa2 (24, 24, 832, 260); quadro.clip = placa2 * 2; g.reduceClipRegion (placa2);
    drawSign (g, b); drawBoard (g);
    });
}

//============================================================================== pecas do painel
// marcas em volta do knob: 0 so ao mexer, 1 discretas, 2 risco, 3 dancam com o som, 4 nada
void Pedal::marcas (Graphics& g, int i)
{
    const int modo = prop ("dots", 0); if (modo == 4) return;
    const bool st = i == 5; const float x = KX[i], v = st ? (float) s.stereo / 3 : s.k[i], f = tka[i]; const int n = st ? 4 : 11;
    const Colour pt (PAL[pal->index].ponteiro);
    const auto A = [st] (float u) { return (st ? -.6f + 1.2f * u : -.75f + 1.5f * u) * juce::MathConstants<float>::pi; };
    const auto dot = [&] (float a, float R, float r, Colour c, float al)
    {
        if (al <= .01f || r <= 0) return;
        const float X = x + R * std::sin (a), Y = KY - R * std::cos (a); const auto bola = [&] (float cx, float cy, float q) { g.fillEllipse (cx - q, cy - q, 2 * q, 2 * q); };
        g.setColour (Colour (12, 20, 28).withAlpha (.5f * al)); bola (X + .7f, Y + 1.2f, r); g.setColour (c.withAlpha (juce::jmin (1.0f, al))); bola (X, Y, r);
        if (r > 2) { g.setColour (juce::Colours::white.withAlpha (.3f * al)); bola (X - r * .3f, Y - r * .35f, r * .35f); }
    };
    if (modo == 2)
    {
        const auto linha = [&] (float a, float b, Colour c, float w) { Path p; p.addCentredArc (x, KY, 50, 50, 0, a, b, true); g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); };
        linha (A (0), A (1), Colour (22, 34, 44).withAlpha (.42f), 2);
        const float a = st ? A (v) - .13f : A (0), b = st ? A (v) + .13f : A (v);
        if (b > a + .01f) linha (a, b, pt.withAlpha (.62f + .38f * f), 2 + 1.4f * f);
        return;
    }
    const double viewP = proc.eco.viewPos.load();
    for (int k = 0; k < n; ++k)
    {
        const float u = (float) k / (float) (n - 1), a = A (u); const bool o = st ? k == s.stereo : u <= v + .004f;
        if (modo == 1) dot (a, 50, o && f > 0 ? 1.6f + .8f * f : 1.6f, o && f > 0 ? pt : Colour (0xff1d2b36), .42f + (o ? .58f * f : 0));
        else if (modo == 3)
        {
            const auto b = (juce::int64) std::floor (viewP * 40) - k * 24; float e = 0;
            for (int z = 0; z < 5; ++z) if (b - z > 0) e = juce::jmax (e, proc.eco.env[(b - z) & 1023].load (std::memory_order_relaxed));
            const float w = o ? juce::jmin (1.0f, 1.7f * std::sqrt (e)) : 0;
            dot (a, 49 + 5.5f * w, 1.4f + 2 * w, o ? pt : Colour (0xff1d2b36), o ? .55f + .45f * juce::jmax (w, f) : .38f);
        }
        else { const float q = juce::jlimit (0.0f, 1.0f, f * 1.6f - u * .6f); dot (a, 38 + 13 * q, o ? 2.9f : 2.0f, o ? pt : Colour (0xff22303a), q * (o ? 1.0f : .6f)); }
    }
}
void Pedal::drawKnob (Graphics& g, int i)
{
    static constexpr int ST[4] = { 4, 15, 25, 36 }; static const char* const names[] = { "input", "mix", "repeats", "tone", "wear", "stereo" };
    const int f = i == 5 ? ST[s.stereo] : juce::roundToInt (s.k[i] * 40), skin = prop ("knobs", 0);
    marcas (g, i);
    const bool seis = skin == 2 && pal->seis != nullptr;
    sp (g, seis ? num ("s", i) + num ("_", f) : num (skin == 1 ? "u" : "d", f), KX[i], KY);
    const bool h = held == i + 1;
    flat (g, ! h ? String (names[i]) : i < 5 ? String (juce::roundToInt (s.k[i] * 100)) + "%" : GaiaProcessor::stereoNames[s.stereo], KX[i], KY + 72, 21, 108, h ? Colour (PAL[pal->index].claro) : CLARO);
}
void Pedal::tecla (Graphics& g, const String& t, float x, float y, float k, bool on, float a)
{
    sp (g, num ("nk", on ? 1 : 0), x, y, a, k);
    flat (g, t, x, y + 6 * k + (on ? 1.0f : 0.0f), 18 * k, 68 * k, (on ? Colour (0xff2a160b) : TINTA).withAlpha (a), 0);
}
void Pedal::drawKeys (Graphics& g)
{
    tecla (g, "reverb", KEYX[0], KEYY, 1, s.rev); tecla (g, "fast", KEYX[1], KEYY, 1, s.fast && ! s.sync, s.sync ? .5f : 1.0f); tecla (g, "sync", KEYX[2], KEYY, 1, s.sync);
    tecla (g, s.sync ? GaiaProcessor::beatNames[s.beat] : String (t2()) + " ms", KEYX[3], KEYY, 1, s.sync);
    if (held != 7 || s.sync) return;
    const float hz = 1000.0f / (float) t2();
    g.setColour (Colour (18, 27, 35).withAlpha (.92f)); g.fillRoundedRectangle (KEYX[3] - 36, KEYY - 47, 72, 26, 9);
    flat (g, String (hz, hz < 10 ? 1 : 0) + " Hz", KEYX[3], KEYY - 28, 17, 68, Colour (PAL[pal->index].claro), 0);
}
void Pedal::drawTab (Graphics& g) { tecla (g, drawer ? "close" : "+more", 440, drawer ? 732.0f : 584.0f, 1.1f, false); }
void Pedal::drawDrawer (Graphics& g)
{
    const int skin = prop ("knobs", 0), n = prop ("bars", 4);
    flat (g, "color", 157, SKY + 6, 17, 60, CLARO); flat (g, "knobs", 441, SKY + 6, 17, 60, CLARO); flat (g, "dots", 616, SKY + 6, 17, 60, CLARO);
    tecla (g, String (n) + (n > 1 ? " bars" : " bar"), BARX, BARY, 1, false);
    const auto bola = [&g] (float x, float y, float r, Colour c) { g.setColour (c); g.fillEllipse (x - r, y - r, 2 * r, 2 * r); };
    const auto anel = [&g] (float x, float r) { g.setColour (CLARO); g.drawEllipse (x - r, SKY - r, 2 * r, 2 * r, 2); };
    const auto fatia = [&g] (float x, float r, float a, float b, Colour c) { Path p; p.addPieSegment (x - r, SKY - r, 2 * r, 2 * r, a, b, 0); g.setColour (c); g.fillPath (p); };
    const Colour sombra = Colour (8, 14, 20).withAlpha (.45f); constexpr float pi = juce::MathConstants<float>::pi;
    for (int i = 0; i < 8; ++i)
    {
        const float x = 196 + 27.0f * (float) i; bola (x + 1, SKY + 2, 9.5f, sombra); bola (x, SKY, 9.5f, Colour (PAL[i].modulo)); fatia (x, 9.5f, pi * .245f, pi * 1.245f, Colour (PAL[i].ponteiro));
        if (i == pal->index) anel (x, 12.5f);
    }
    for (int i = 0; i < 3; ++i)
    {
        const float x = 492 + 34.0f * (float) i;
        if (i < 2) sp (g, i ? "u14" : "d14", x, SKY, 1, .34f);
        else { bola (x + 1, SKY + 2, 12, sombra); for (int k = 0; k < 6; ++k) fatia (x, 12, (float) k * pi / 3, (float) (k + 1) * pi / 3 + .02f, Colour (SEIS[k])); }
        if (skin == i) anel (x, 16);
    }
    tecla (g, DOTS[juce::jlimit (0, 4, prop ("dots", 0))], 688, SKY, .95f, false);
}
void Pedal::drawEcho (Graphics& g)
{
    sp (g, num ("s", down ? 1 : s.on ? 0 : 2), ECHO[0], ECHO[1], 1, ECHO[2]);
    flat (g, "echo", ECHO[0], ECHO[1] + 57, 18, 90, CLARO);
}
void Pedal::drawLogo (Graphics& g)
{
    const int b = (tick >> 2) % 2; const bool z = ! s.on && night > .5f; const int m = z ? 1 : tick % 61 < 2 ? 1 : horn > .62f ? 2 : 0;
    const Girado gira (direto); g.addTransform (juce::AffineTransform::scale (LOGO[2]).translated (LOGO[0], LOGO[1]));
    sp (g, "plogo", -175, -580); sp (g, num ("e", m, b), -7, 8); sp (g, "pmoon", 126, -31);
    if (z) { sp (g, num ("z", b), -3, -26, 1, .5f); sp (g, num ("z", 1 - b), 9, -39, 1, .7f); }
}
juce::Range<juce::int64> Pedal::takeRange() const { return proc.rec.range (sel, prop ("bars", 4)); }
double Pedal::waveTime (float x) const { return (double) proc.rec.end() - waveSpan() + (((double) x - STRIP[0]) / STRIP[2] - WX) / WW * waveSpan(); }

void Pedal::drawStrip (Graphics& g)
{
    const auto& Q = PAL[pal->index]; const Colour hot (Q.destaque); const bool rec = proc.rec.enabled; const int take = prop ("take", 0);
    const auto r = takeRange(); const double end = (double) proc.rec.end(), span = waveSpan();
    const auto xs = [&] (double t) { return (float) (WX + (t - (end - span)) / span * WW); };
    const Girado gira (direto); g.addTransform (juce::AffineTransform::scale (STRIP[2]).translated (STRIP[0], STRIP[1]));
    sp (g, "nst");
    {
        Graphics::ScopedSaveState save (g); g.reduceClipRegion (juce::Rectangle<int> ((int) WX - 2, -28, (int) WW + 4, 56)); g.addTransform (juce::AffineTransform::scale (1, .86f));
        if (! r.isEmpty()) { const float a = xs ((double) r.getStart()), b = xs ((double) r.getEnd()); g.setColour (Colour (255, 240, 200).withAlpha (.16f)); g.fillRoundedRectangle (a, -25, b - a, 50, 6); }
        const double bw = span / 38; const auto k0 = (juce::int64) std::floor ((end - span) / bw), oldest = proc.rec.start() / Gravador::CH, newest = proc.rec.end() / Gravador::CH;
        for (auto k = k0; k <= k0 + 38; ++k)
        {
            const double a = (double) k * bw; if (a + bw <= 0 || a >= end) continue;
            float e = 0; for (auto q = juce::jmax (oldest, (juce::int64) std::floor (a / Gravador::CH)); q < juce::jmin (newest, (juce::int64) std::ceil ((a + bw) / Gravador::CH)); ++q) e = juce::jmax (e, proc.rec.peak (take, q));
            const double c = a + bw / 2; const float x = xs (c), h = 2 + 21 * juce::jmin (1.0f, std::sqrt (e)); const bool on = c >= (double) r.getStart() && c < (double) r.getEnd();
            const auto bar = [&] (Colour col, float w, float d) { g.setColour (col); g.fillRoundedRectangle (x + d - w / 2, d - h - w / 2, w, 2 * h + w, w / 2); };
            bar (Colour (20, 8, 4).withAlpha (.55f), 4.4f, 1.6f); bar (on ? hot : mixc (Colour (Q.onda), Colour (0xff5c3020), .45f), 4, 0);
            bar (juce::Colours::white.withAlpha (.28f), 1.2f, -.8f);
        }
        if (! r.isEmpty())
        {
            for (double t : { (double) r.getStart(), (double) r.getEnd() })
            {
                const float x = juce::jlimit (WX + 2, WX + WW - 2, xs (t));
                g.setColour (INK); g.fillRoundedRectangle (x - 3, -27, 6, 54, 3); g.setColour (WHITE); g.fillRoundedRectangle (x - 1.8f, -26, 3.6f, 52, 2);
            }
            if (const int p = proc.takePos.load(); p >= 0) { g.setColour (RED); g.fillRect (xs ((double) (r.getStart() + p)) - 1.5f, -27.0f, 3.0f, 54.0f); }
        }
    }
    const bool playing = proc.takePos.load() >= 0;
    g.setColour (INK); g.fillEllipse (-207, -19, 38, 38); g.setColour (playing ? RED : hot); g.fillEllipse (-204.5f, -17.5f, 33, 33); g.setColour (INK);
    if (playing) g.fillRect (-194, -7, 12, 12); else { Path p; p.addTriangle (-193, -9, -179, -1, -193, 7); g.fillPath (p); }
    const String label = ! rec ? "off" : take ? "echo" : "full";
    g.setColour (CREAM); g.fillPath (glyphs (fit (label, TS * .85f, 44), label, 90, 7));
    g.addTransform (juce::AffineTransform::scale (.82f).translated (160, 0));
    sp (g, "p01"); g.setColour (BROWN); g.fillPath (glyphs (fit ("drag", TS * .95f, 76), "drag", 0, 8));
}

//============================================================================== presets
const Presets::Item* Pedal::current() const { const int i = currentIndex(); return i < 0 ? nullptr : &proc.presets->list[(size_t) i]; }
int Pedal::currentIndex() const
{
    const auto n = proc.state.state.getProperty ("preset").toString(); if (n.isEmpty()) return -1;
    auto& l = proc.presets->list; for (size_t i = 0; i < l.size(); ++i) if (l[i].name == n) return (int) i;
    return -1;
}
void Pedal::setCurrent (const String& n) { setProp ("preset", n); }
std::map<String, float> Pedal::sound() const { std::map<String, float> m; for (auto& id : GaiaProcessor::soundIds) m[id] = proc.get (id.toRawUTF8()); return m; }
bool Pedal::dirty() const
{
    auto* p = current(); if (p == nullptr) return false;
    for (auto& [id, v] : p->v) if (std::abs (proc.get (id.toRawUTF8()) - v) > (id == "time" ? .6f : .001f)) return true;
    return false;
}
void Pedal::loadPreset (int i)
{
    auto& l = proc.presets->list; if (i < 0 || i >= (int) l.size()) return;
    const auto p = l[(size_t) i];
    for (auto& [id, v] : p.v) set (id, v);
    setCurrent (p.name); sureUntil = 0; swing = 1;
}
void Pedal::step (int d)
{
    const int n = (int) proc.presets->list.size(), i = currentIndex();
    if (n == 0) openBoard (true); else loadPreset (i < 0 ? (d > 0 ? 0 : n - 1) : (i + d + n) % n);
}
void Pedal::init()
{
    for (auto& id : GaiaProcessor::soundIds) if (auto* p = proc.state.getParameter (id)) set (id, p->convertFrom0to1 (p->getDefaultValue()));
    setCurrent ({}); sureUntil = 0; swing = 1;
}
static String uniqueName (const std::vector<Presets::Item>& l, String n, int except)
{
    const auto used = [&] (const String& q) { for (int i = 0; i < (int) l.size(); ++i) if (i != except && l[(size_t) i].name == q) return true; return false; };
    if (! used (n)) return n;
    for (int k = 2;; ++k) { const auto q = n.substring (0, 15) + " " + String (k); if (! used (q)) return q; }
}
void Pedal::savePreset()
{
    auto& P = *proc.presets; P.load();
    if ((int) P.list.size() >= Presets::MAX) { note = "the board is full. delete one first"; noteUntil = nowMs + 3000; return; }
    P.list.push_back ({ uniqueName (P.list, "sound " + String (P.list.size() + 1), -1), sound() });
    setCurrent (P.list.back().name);
    if (! P.save()) { note = "could not write the presets file"; noteUntil = nowMs + 4000; }
    rename();
}
void Pedal::rename()
{
    naming = currentIndex(); if (naming < 0) return;
    namer = std::make_unique<juce::TextEditor>(); auto& e = *namer;
    e.setInputRestrictions (18); e.setJustification (juce::Justification::centred); e.setFont (look.font (18.0f * (float) getWidth() / W));
    e.setColour (juce::TextEditor::backgroundColourId, Colour (0xfffff6e0)); e.setColour (juce::TextEditor::textColourId, Colour (0xff3a2218));
    e.setColour (juce::TextEditor::outlineColourId, Colour (0xfff2b632)); e.setColour (juce::TextEditor::focusedOutlineColourId, Colour (0xfff2b632));
    e.setColour (juce::CaretComponent::caretColourId, RED); e.setColour (juce::TextEditor::highlightColourId, Colour (0xfff2b632).withAlpha (.5f));
    e.setText (proc.presets->list[(size_t) naming].name, false);
    const auto finish = [this] (bool ok)
    {
        if (naming < 0 || namer == nullptr) return;
        auto& l = proc.presets->list; const int i = naming; naming = -1;
        const auto t = namer->getText().trim();
        if (ok && t.isNotEmpty() && i < (int) l.size()) { const auto n = uniqueName (l, t, i); l[(size_t) i].name = n; setCurrent (n); proc.presets->save(); }
        juce::Component::SafePointer<Pedal> self (this); // apagar a caixa de dentro dela mesma derruba o host
        namer->setVisible (false);
        juce::MessageManager::callAsync ([self] { if (self != nullptr && self->naming < 0) self->namer.reset(); });
    };
    e.onReturnKey = [finish] { finish (true); }; e.onFocusLost = [finish] { finish (true); }; e.onEscapeKey = [finish] { finish (false); };
    addAndMakeVisible (e); resized(); e.grabKeyboardFocus(); e.selectAll();
}
void Pedal::headAction (const String& t)
{
    auto& P = *proc.presets; const int i = currentIndex();
    if (t == "init") init();
    else if (t == "save") savePreset();
    else if (t == "close") openBoard (false);
    else if (i < 0) return;
    else if (t == "rename") rename();
    else if (t == "delete") sureUntil = nowMs + 2500;
    else if (t == "sure?") { P.list.erase (P.list.begin() + i); P.save(); setCurrent ({}); sureUntil = 0; }
    else if (t == "update") { P.list[(size_t) i].v = sound(); P.save(); }
}
void Pedal::openBoard (bool o) { boardOpen = o; sureUntil = 0; if (o) proc.presets->load(); }
std::vector<Pedal::HeadBtn> Pedal::boardHead() const
{
    std::vector<HeadBtn> l; const bool sure = sureUntil > nowMs;
    if (current() != nullptr)
    {
        if (dirty()) l.push_back ({ "update", 302, false });
        l.push_back ({ "rename", 398, false }); l.push_back ({ sure ? "sure?" : "delete", 494, sure });
    }
    l.push_back ({ "init", 590, false }); l.push_back ({ "save", 686, false }); l.push_back ({ "close", 782, false });
    return l;
}
String Pedal::about (const Presets::Item& p) const
{
    const auto v = [&] (const char* id) { const auto i = p.v.find (id); return i == p.v.end() ? proc.get (id) : i->second; };
    juce::StringArray h; for (int i = 0; i < 3; ++i) if (v (GaiaProcessor::headIds[i]) > .5f) h.add ("echo " + String (i + 1));
    return (v ("reverb") > .5f ? "reverb" : h.isEmpty() ? "no echo" : h.joinIntoString (" + ")) + ", "
         + (v ("sync") > .5f ? "sync " + GaiaProcessor::beatNames[(int) v ("beat")] : String (juce::roundToInt (v ("time") / (v ("fast") > .5f ? 2 : 1))) + " ms") + ", " + GaiaProcessor::stereoNames[(int) v ("stereo")];
}
void Pedal::drawSign (Graphics& g, int b)
{
    if (boardY >= 1) return;
    auto* c = current(); const String n = c ? c->name + (dirty() ? " *" : "") : String ("presets");
    const auto pinta = [&] (Graphics& g)
    {
        Graphics::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::translation (0, 46 - 140 * boardY).rotated (.05f * swing * (b ? 1.0f : -1.0f)).translated (561, 20));
    g.setColour (Colour (60, 34, 22).withAlpha (.6f)); for (float x : { -52.0f, 52.0f }) g.drawLine (x, -14, x * .9f, -190, 1.2f);
    sp (g, "psign");
    if (! proc.presets->list.empty()) for (float k : { -1.0f, 1.0f }) { Path p; p.addTriangle (k * 63, 0, k * 54, -6, k * 54, 6); g.setColour (BROWN); g.fillPath (p); }
    sText (g, n, 0, 6.5f, .76f, 98, juce::Colours::white.withAlpha (.4f), .6f, 1.1f); sText (g, n, 0, 6.5f, .76f, 98, BROWN);
    };
    if (boardY <= 0 && swing <= 0) pronta (aviso, n + (proc.presets->list.empty() ? "0" : "1"), { 474, 0, 174, 100 }, pinta);
    else { const Girado gira (direto); pinta (g); }
}
void Pedal::drawBoard (Graphics& g)
{
    if (boardY <= 0) return;
    const Girado gira (direto); if (boardY >= 1) direto = true;
    Graphics::ScopedSaveState save (g); g.addTransform (juce::AffineTransform::translation (0, -270 * (1 - boardY)));
    g.setColour (Colour (60, 34, 22).withAlpha (.6f)); for (float x : { 120.0f, 760.0f }) g.drawLine (x, 60, x, -280, 1.4f);
    sp (g, "pboard", 440, 158);
    put (g, glyphs (look.font (TS), "presets", 62 + juce::GlyphArrangement::getStringWidth (look.font (TS), "presets") / 2, 78), CREAM, .4f);
    for (auto& h : boardHead()) { sp (g, num ("ks", h.on ? 1 : 0), h.x, 69, 1, .86f); twoTone (g, h.t, h.x, 69, .72f, 72, h.on); }
    auto& l = proc.presets->list; const int cur = currentIndex(); const bool d = dirty();
    for (int i = 0; i < Presets::MAX; ++i)
    {
        const float x = slotX (i), y = slotY (i);
        if (i < (int) l.size()) { sp (g, num ("kb", i == cur ? 1 : 0), x, y); if (naming != i) twoTone (g, l[(size_t) i].name + (i == cur && d ? " *" : ""), x, y, .8f, 160, i == cur); continue; }
        Path p, q; p.addRoundedRectangle (x - 87, y - 14, 174, 28, 10); const float dash[] = { 7, 6 };
        juce::PathStrokeType (2).createDashedStroke (q, p, dash, 2); g.setColour (CREAM.withAlpha (.38f)); g.fillPath (q);
        if (i == (int) l.size()) sText (g, "+ save here", x, y + 6, .68f, 150, CREAM.withAlpha (.8f));
    }
    auto* c = current();
    sText (g, noteUntil > nowMs ? note : l.empty() ? String ("nothing saved yet. dial a sound and hit save") : c ? (d ? c->name + ", edited" : about (*c)) : String ("pick one or keep tweaking"), 440, 246, .74f, 740, CREAM);
}

//============================================================================== mouse
Pedal::Target Pedal::find (juce::Point<float> p) const
{
    const auto in = [p] (float cx, float cy, float w, float h) { return std::abs (p.x - cx) <= w / 2 && std::abs (p.y - cy) <= h / 2; };
    if (p.y < 298 && in (440, 160, 824, 260))
    {
        if (boardOpen)
        {
            const auto h = boardHead(); for (int i = 0; i < (int) h.size(); ++i) if (in (h[(size_t) i].x, 69, 82, 34)) return { Hit::head, i };
            for (int i = 0; i < juce::jmin (Presets::MAX, (int) proc.presets->list.size() + 1); ++i) if (in (slotX (i), slotY (i), 184, 36)) return { Hit::slot, i };
            return { Hit::board };
        }
        if (in (499, 67, 34, 46)) return { Hit::prev }; if (in (561, 67, 90, 46)) return { Hit::sign }; if (in (623, 67, 34, 46)) return { Hit::next };
        for (int i = 0; i < 3; ++i) if (in (HILL[i * 2].x, 162, 144, 204)) return { Hit::hill, i };
        return {};
    }
    for (int i = 0; i < 6; ++i) if (in (KX[i], KY + 12, 112, 140)) return { i < 5 ? Hit::knob : Hit::stereo, i };
    for (int i = 0; i < 4; ++i) if (in (KEYX[i], KEYY, 88, 42)) return { Hit::key, i };
    if (in (ECHO[0], ECHO[1] + 14, 92, 92)) return { Hit::echo };
    if (in (LOGO[0], LOGO[1], 190, 80)) return { Hit::logo };
    if (in (440, drawer ? 732.0f : 584.0f, 100, 42)) return { Hit::tab };
    if (! drawer) return {};
    const auto strip = [&] (float x, float w) { return in (STRIP[0] + (x + w / 2) * STRIP[2], STRIP[1], w * STRIP[2], 54); };
    if (strip (-212, 42)) return { Hit::play }; if (strip (120, 96)) return { Hit::drag }; if (strip (68, 50)) return { Hit::take }; if (strip (WX, WW)) return { Hit::wave };
    if (in (BARX, BARY, 88, 42)) return { Hit::bars }; if (in (688, SKY, 86, 42)) return { Hit::dots };
    for (int i = 0; i < 8; ++i) if (in (196 + 27.0f * (float) i, SKY, 27, 40)) return { Hit::color, i };
    for (int i = 0; i < 3; ++i) if (in (492 + 34.0f * (float) i, SKY, 34, 40)) return { Hit::knobs, i };
    return {};
}
void Pedal::mouseMove (const juce::MouseEvent& e)
{
    const auto alvo = find (at (e)); const auto h = alvo.hit == Hit::key && alvo.i == 3 && proc.get ("sync") < .5f ? Hit::time : alvo.hit;
    setMouseCursor (h == Hit::none || h == Hit::board ? juce::MouseCursor::NormalCursor : h == Hit::knob || h == Hit::time || h == Hit::stereo || h == Hit::drag ? juce::MouseCursor::DraggingHandCursor
                    : h == Hit::wave ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::PointingHandCursor);
}
void Pedal::mouseDown (const juce::MouseEvent& e)
{
    if (naming >= 0 && namer) namer->onReturnKey();
    if (e.mods.isPopupMenu()) { menu(); return; }
    const auto p = at (e); const auto t = find (p); grabbed = t; last = e.position; travelled = 0; dragging = false;
    const auto flip = [this] (const char* id) { set (id, proc.get (id) > .5f ? 0.0f : 1.0f); };
    switch (t.hit)
    {
        case Hit::knob: grabValue = proc.get (GaiaProcessor::knobIds[t.i]); proc.state.getParameter (GaiaProcessor::knobIds[t.i])->beginChangeGesture(); show (t.i + 1, -1); break;
        case Hit::stereo: grabValue = proc.get ("stereo"); show (6, -1); break;
        case Hit::hill:
            if (proc.get ("reverb") > .5f) { set ("reverb", 0); for (int i = 0; i < 3; ++i) set (GaiaProcessor::headIds[i], i == t.i ? 1.0f : 0.0f); }
            else flip (GaiaProcessor::headIds[t.i]);
            break;
        case Hit::prev: step (-1); break;
        case Hit::next: step (1); break;
        case Hit::sign: openBoard (true); break;
        case Hit::head: { const auto h = boardHead(); if (t.i < (int) h.size()) headAction (h[(size_t) t.i].t); break; }
        case Hit::slot: if (t.i < (int) proc.presets->list.size()) loadPreset (t.i); else savePreset(); break;
        case Hit::key:
            if (t.i == 0) flip ("reverb");
            else if (t.i == 1) { const bool sync = proc.get ("sync") > .5f; set ("fast", sync || proc.get ("fast") < .5f ? 1.0f : 0.0f); set ("sync", 0); }
            else if (t.i == 2) flip ("sync");
            else if (proc.get ("sync") > .5f) set ("beat", (float) (((int) proc.get ("beat") + 1) % 4));
            else { auto* q = proc.state.getParameter ("time"); grabbed.hit = Hit::time; grabValue = q->getValue(); q->beginChangeGesture(); show (7, -1); }
            break;
        case Hit::echo: down = true; flip ("echo"); break;
        case Hit::play:
            if (proc.takePos.load() >= 0) proc.stopTake();
            else if (const auto r = takeRange(); ! r.isEmpty()) { sel = { (double) r.getStart(), (double) r.getEnd() }; proc.playTake (proc.rec.cut (r, prop ("take", 0))); }
            break;
        case Hit::take:
            if (! proc.rec.enabled) { proc.rec.enabled = true; setProp ("recorder", true); }
            else setProp ("take", 1 - prop ("take", 0));
            break;
        case Hit::wave: waveFrom = waveTime (p.x); sel = {}; break;
        case Hit::logo: menu(); break;
        case Hit::tab: setDrawer (! drawer); break;
        case Hit::bars: { const int n = prop ("bars", 4); setProp ("bars", n >= 8 ? 1 : n * 2); sel = {}; break; }
        case Hit::color: setProp ("palette", t.i); break;
        case Hit::knobs: setProp ("knobs", t.i); break;
        case Hit::dots: setProp ("dots", (prop ("dots", 0) + 1) % 5); break;
        case Hit::time: break;
        case Hit::drag: case Hit::board: case Hit::none: break;
    }
}
void Pedal::mouseDrag (const juce::MouseEvent& e)
{
    const auto d = e.position - last; last = e.position; const float t = d.x - d.y; travelled += t;
    if (grabbed.hit == Hit::knob || grabbed.hit == Hit::time)
    {
        grabValue = juce::jlimit (0.0f, 1.0f, grabValue + t / (e.mods.isShiftDown() ? 900.0f : 220.0f));
        auto* p = proc.state.getParameter (grabbed.hit == Hit::time ? "time" : GaiaProcessor::knobIds[grabbed.i]); if (! juce::approximatelyEqual (p->getValue(), grabValue)) p->setValueNotifyingHost (grabValue);
    }
    else if (grabbed.hit == Hit::stereo) { if (std::abs (travelled) > 8) dragging = true; if (dragging) set ("stereo", (float) juce::jlimit (0, 3, juce::roundToInt (grabValue + travelled / 45))); }
    else if (grabbed.hit == Hit::wave)
    {
        const double a = waveFrom, b = juce::jlimit (0.0, (double) proc.rec.end(), waveTime (at (e).x));
        if (std::abs (b - a) > proc.rec.barLength() * .15) sel = { proc.rec.snap (juce::jmin (a, b), false), proc.rec.snap (juce::jmax (a, b), true) };
    }
    else if (grabbed.hit == Hit::drag && ! dragging && e.getDistanceFromDragStart() > 6)
    {
        dragging = true; const auto f = writeTake();
        if (f != juce::File()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }
}
void Pedal::mouseUp (const juce::MouseEvent&)
{
    if (grabbed.hit == Hit::knob) { proc.state.getParameter (GaiaProcessor::knobIds[grabbed.i])->endChangeGesture(); show (grabbed.i + 1, 900); }
    if (grabbed.hit == Hit::time) { proc.state.getParameter ("time")->endChangeGesture(); show (7, 900); }
    if (grabbed.hit == Hit::stereo) { if (! dragging) set ("stereo", (float) (((int) proc.get ("stereo") + 1) % 4)); show (6, 1200); }
    down = false; grabbed = {};
}
void Pedal::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const auto t = find (at (e)); t.hit == Hit::key && t.i == 3 && proc.get ("sync") < .5f) { set ("time", 228); grabValue = proc.state.getParameter ("time")->getValue(); show (7, 900); }
    else if (t.hit == Hit::knob)
    {
        auto* p = proc.state.getParameter (GaiaProcessor::knobIds[t.i]); set (GaiaProcessor::knobIds[t.i], grabValue = p->convertFrom0to1 (p->getDefaultValue())); show (t.i + 1, 900);
    }
}

//============================================================================== gravador e menu
static juce::File recordings() { return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Gaia"); }
juce::File Pedal::writeTake()
{
    const auto r = takeRange(); if (r.isEmpty()) return {};
    const auto a = proc.rec.cut (r, prop ("take", 0));
    const auto dir = recordings(); dir.createDirectory();
    const auto f = dir.getNonexistentChildFile ("Gaia " + String (prop ("take", 0) ? "echo" : "full") + " " + String (juce::roundToInt (proc.bpm.load())) + "bpm "
                                                + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S"), ".wav", false);
    const int bits = a.getMagnitude (0, a.getNumSamples()) > .9999f ? 32 : 24; // acima de 0 dB vai em 32 float, sem cortar
    std::unique_ptr<juce::OutputStream> out = f.createOutputStream(); if (out == nullptr) return {};
    auto w = juce::WavAudioFormat().createWriterFor (out, juce::AudioFormatWriterOptions{}.withSampleRate (proc.rec.rate()).withNumChannels (2).withBitsPerSample (bits)
                 .withSampleFormat (bits == 32 ? juce::AudioFormatWriterOptions::SampleFormat::floatingPoint : juce::AudioFormatWriterOptions::SampleFormat::automatic));
    if (w == nullptr || ! w->writeFromAudioSampleBuffer (a, 0, a.getNumSamples())) return {};
    w.reset();
    return f;
}
void Pedal::menu()
{
    juce::PopupMenu m, bars, size;
    for (int b : { 1, 2, 4, 8 }) bars.addItem ("Last " + String (b) + (b == 1 ? " bar" : " bars"), true, prop ("bars", 4) == b, [this, b] { setProp ("bars", b); sel = {}; });
    for (int z : { 75, 100, 125, 150 }) size.addItem (String (z) + "%", true, juce::roundToInt (getWidth() * 100.0f / W) == z, [this, z] { if (onZoom) onZoom ((float) z / 100); });
    m.addSubMenu ("Drag takes the", bars); m.addSubMenu ("Window size", size); m.addSeparator();
    const bool on = proc.rec.enabled;
    m.addItem ("Recorder on", true, on, [this, on] { proc.rec.enabled = ! on; setProp ("recorder", ! on); });
    m.addItem ("Open recordings folder", [] { recordings().createDirectory(); recordings().revealToUser(); });
    m.setLookAndFeel (&look);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (getParentComponent()).withMousePosition().withDeletionCheck (*this));
}

//==============================================================================
GaiaEditor::GaiaEditor (GaiaProcessor& p) : AudioProcessorEditor (p), pedal (p), proc (p)
{
    // antes dos limites: eles ja redimensionam e apagariam a largura guardada
    const int w = (int) proc.state.state.getProperty ("width", Pedal::W);
    addAndMakeVisible (pedal);
    pedal.onZoom = [this] (float z) { fit (juce::roundToInt (Pedal::W * z)); };
    pedal.onHeight = [this] { fit (getWidth()); };
    setResizable (true, true);
    fit (w);
}
void GaiaEditor::fit (int w)
{
    w = juce::jlimit (440, 1760, w); const int h = pedal.height(); auto* c = getConstrainer();
    c->setFixedAspectRatio ((double) Pedal::W / h); c->setSizeLimits (440, h / 2, 1760, h * 2);
    setSize (w, juce::roundToInt (w * (double) h / Pedal::W));
}
void GaiaEditor::resized() { pedal.setBounds (getLocalBounds()); proc.state.state.setProperty ("width", getWidth(), nullptr); }
