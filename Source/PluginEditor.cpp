#include "PluginEditor.h"
#include "BinaryData.h"

using juce::Colour; using juce::Path; using juce::String; using juce::Graphics;

//============================================================================== paletas e medidas do prototipo
struct Cores { const char* nome; juce::uint32 painel, ceu, destaque, letra, lado; };
static const Cores PAL[8] = {
    { "Barro",      0xffd9704a, 0xfff2d9a0, 0xfff0ad22, 0xfffff3d2, 0xff6b2f14 },
    { "Mata",       0xff7f9a4f, 0xfff4e3ae, 0xfff0c04a, 0xfffff5d0, 0xff2f3d18 },
    { "Serra fria", 0xff5f8da3, 0xfff3dfc2, 0xfff0c98a, 0xfffff6e2, 0xff1f3a4a },
    { "Sao Joao",   0xff43508a, 0xfff2b272, 0xfff2c24a, 0xffffeec2, 0xff1a1f45 },
    { "Menta",      0xffa9cfae, 0xfff8ecd0, 0xfff3c65a, 0xff17474e, 0xff6fa58a },
    { "Goiaba",     0xffe58f92, 0xfffbe8cb, 0xfff7d27a, 0xff5e1424, 0xffb9606a },
    { "Caju",       0xffeaa63a, 0xffcfe6dc, 0xfffbe3a8, 0xff4a1c0c, 0xffb87420 },
    { "Carvao",     0xff554b48, 0xffead9bf, 0xffefc05a, 0xfffff0d0, 0xff1c1615 } };
static String nomePaleta (int i)
{
    if (i == 3) return String::fromUTF8 ("S\xc3\xa3o Jo\xc3\xa3o");
    if (i == 7) return String::fromUTF8 ("Carv\xc3\xa3o");
    return PAL[i].nome;
}
static constexpr float KX[6] = { 112, 244, 376, 508, 640, 772 }, KY = 423, KEYX[4] = { 344, 420, 496, 572 }, KEYY = 543, KEYS = .77f;
static constexpr float LOGO[3] = { 136, 577, .66f }, ECHO[3] = { 772, 562, .52f }, STRIP[3] = { 458, 591, .77f };
static constexpr float WX = -167, WW = 232, TS = 26, X0 = 88, DX = 118, UC = 22 * .076f;
struct Hill { float x, w, h, t; bool big; int i; };
static const Hill HILL[6] = { { 206, 176, 146, 104, true, 0 }, { 324, 112, 78, 172, false, 0 }, { 442, 196, 180, 70, true, 1 },
                              { 560, 112, 78, 172, false, 1 }, { 678, 184, 172, 78, true, 2 }, { 796, 112, 78, 172, false, 2 } };
static const juce::Rectangle<int> WIN (28, 32, 824, 258);
static constexpr float SLOTY[3] = { 116, 157, 198 };
static float slotX (int i) { return 143.0f + 198.0f * (float) (i % 4); }
static float slotY (int i) { return SLOTY[i / 4]; }

static Colour mixc (Colour a, Colour b, float t) { return a.interpolatedWith (b, t); }
static float lum (Colour c) { return c.getFloatRed() * .3f + c.getFloatGreen() * .6f + c.getFloatBlue() * .1f; }
static const Colour CREAM (0xfff6e7c4), WHITE (0xfffffaf0), RED (0xffc9402a), INK (0xff1d1410), BROWN (0xff2d1109);
static std::string num (const char* a, int i, int j = -1) { auto r = a + std::to_string (i); return j < 0 ? r : r + std::to_string (j); }
static float roundStep (float v, float n) { return std::round (v * n) / n; }

GaiaLook::GaiaLook() : face (juce::Typeface::createSystemTypefaceFor (BinaryData::SnigletRegular_ttf, BinaryData::SnigletRegular_ttfSize))
{
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xff2c2320));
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
// letra em relevo: todas as letras de uma camada antes da proxima
void Pedal::styled (Graphics& g, const std::vector<Path>& ps, float q) const
{
    const Colour face (PAL[pal->index].letra), side (PAL[pal->index].lado);
    const auto all = [&] (Colour c, float x, float y, float w)
    {
        for (auto p : ps) { p.applyTransform (juce::AffineTransform::translation (x * q, y * q)); put (g, p, c, w * q); }
    };
    constexpr float h = 1.2f, w = .61f; const float sh = lum (face) < .5f ? .4f : 1.0f; const Colour dark (25, 8, 4);
    all (dark.withAlpha (.13f * sh), h * 2.6f, h * 2.6f * 1.3f, w + 1.6f);
    all (dark.withAlpha (.2f * sh), h * 2, h * 2 * 1.3f, w + .9f);
    all (dark.withAlpha (.3f * sh), h * 1.45f, h * 1.45f * 1.3f, w + .4f);
    for (int i = 3; i > 0; --i) all (i > 1 ? mixc (side, juce::Colours::black, .25f) : side, h * .85f * (float) i / 3, h * 1.2f * (float) i / 3, w);
    all (mixc (face, juce::Colours::white, .6f), -.35f, -.5f, w);
    all (face, 0, 0, w);
}
void Pedal::arc (Graphics& g, const String& t, float cx, float cy, float r, bool bottom) const
{
    const float gap = bottom ? .9f : 1.5f, mid = bottom ? r - 7 : r + 7;
    const auto f = fit (t, TS, mid * (bottom ? 1.35f : 1.62f) - gap * (float) t.length());
    std::vector<float> w; float tot = 0;
    for (int i = 0; i < t.length(); ++i) { w.push_back (juce::GlyphArrangement::getStringWidth (f, t.substring (i, i + 1)) + gap); tot += w.back(); }
    std::vector<Path> ps; float p = -tot / 2;
    for (int i = 0; i < t.length(); ++i)
    {
        const float an = (p + w[(size_t) i] / 2) / mid * (bottom ? -1.0f : 1.0f); p += w[(size_t) i];
        auto q = glyphs (f, t.substring (i, i + 1), 0, bottom ? r : -r);
        q.applyTransform (juce::AffineTransform::rotation (an).translated (cx, cy)); ps.push_back (q);
    }
    styled (g, ps, TS / 27);
}

//============================================================================== montagem
Pedal::Pedal (GaiaProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    frame  = juce::Image (juce::Image::ARGB, W * 2, H * 2, true, juce::SoftwareImageType());
    { Graphics g (frame); g.fillAll (Colour (0xff22160f)); }

    // sombra de dentro da janela
    const int w = WIN.getWidth() * 2, h = WIN.getHeight() * 2, pad = 80, bw = w + 2 * pad, bh = h + 2 * pad;
    juce::Image m (juce::Image::SingleChannel, bw, bh, true, juce::SoftwareImageType());
    {
        Graphics g (m); g.setColour (juce::Colours::white);
        g.drawRoundedRectangle ((float) pad + (23.0f - 28) * 2 + 18, (float) pad + (27.0f - 32) * 2 + 22, 834 * 2, 262 * 2, 40, 28);
    }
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
    for (int k = 0; k < 3; ++k) { box (a, b, bw, bh, 1, bw, 21); box (b, a, bh, bw, bw, 1, 21); }
    inner = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    { juce::Image::BitmapData d (inner, juce::Image::BitmapData::writeOnly);
      for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
          d.setPixelColour (x, y, Colour (30, 10, 4).withAlpha (juce::jlimit (0.0f, 1.0f, a[(size_t) ((y + pad) * bw + x + pad)]) * .75f)); }

    night = proc.get ("echo") > .5f ? 0.0f : 1.0f;
    setPalette (prop ("palette", 2));
    startTimerHz (30);
}
Pedal::~Pedal() { stopTimer(); pool.removeAllJobs (true, 10000); namer.reset(); setLookAndFeel (nullptr); }

void Pedal::setPalette (int i, bool agora)
{
    i = juce::jlimit (0, 7, i);
    if (i == wanted && ! agora) return;
    wanted = i;
    const auto usa = [this, i] (std::shared_ptr<const Paleta> p)
    {
        if (i != wanted) return;
        pal = p; tick = -1;
        keyLogo = keyKeys = keyEcho = keyStrip = {}; for (auto& k : keyKnob) k = {};
        render ({ 0, 0, W, H }, [this] (Graphics& g) { sp (g, "pframe", 440, 158); });
    };
    if (agora) { usa (massinha->carrega (i)); return; }
    juce::Component::SafePointer<Pedal> self (this);
    pool.addJob ([m = massinha, self, usa, i]() mutable
    {
        auto p = m->carrega (i);
        juce::MessageManager::callAsync ([self, usa, p] { if (self != nullptr) usa (p); });
    });
}

void Pedal::resized() { if (namer) { const float k = (float) getWidth() / W; namer->setBounds (juce::Rectangle<float> (slotX (naming) - 90, slotY (naming) - 17, 180, 34).transformedBy (juce::AffineTransform::scale (k)).toNearestInt()); } }

void Pedal::paint (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (frame, getLocalBounds().toFloat());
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
    r = r.getIntersection ({ 0, 0, W, H });
    {
        Graphics g (frame);
        g.reduceClipRegion (r * 2);
        g.setColour (Colour (0xff22160f)); g.fillRect (r * 2);
        const juce::Image::BitmapData px (frame, juce::Image::BitmapData::readWrite);
        quadro = { px.getLinePointer (0), px.lineStride, r * 2 }; const juce::ScopedValueSetter<bool> liga (direto, true, false);
        quadro.cola (pal->painel, 0, 0, W * 2, H * 2, 1);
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
}
void Pedal::timerCallback() { frameAt (juce::Time::getMillisecondCounterHiRes()); }

void Pedal::frameAt (double ms)
{
    nowMs = ms;
    if (pal == nullptr) return;
    setPalette (prop ("palette", 2));
    for (int i = 0; i < 5; ++i) s.k[i] = proc.get (GaiaProcessor::knobIds[i]);
    for (int i = 0; i < 3; ++i) s.h[i] = proc.get (GaiaProcessor::headIds[i]) > .5f;
    s.stereo = juce::jlimit (0, 3, (int) proc.get ("stereo")); s.beat = juce::jlimit (0, 3, (int) proc.get ("beat"));
    s.rev = proc.get ("reverb") > .5f; s.fast = proc.get ("fast") > .5f; s.sync = proc.get ("sync") > .5f; s.on = proc.get ("echo") > .5f;

    // knob mexido por fora (MIDI ou automacao) tambem mostra o valor
    for (int i = 0; i < 6; ++i)
    {
        const float v = i < 5 ? s.k[i] : (float) s.stereo;
        if (! first && std::abs (v - seen[i]) > .002f && grabbed.hit != Hit::knob && grabbed.hit != Hit::stereo) show (i + 1, 900);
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
        drawWindow (T);
    }
    const int b = (T >> 2) % 2;

    const auto part = [this] (String& old, const String& key, juce::Rectangle<int> r, const std::function<void (Graphics&)>& f)
    {
        if (old == key) return;
        old = key; render (r, f);
    };
    for (int i = 0; i < 6; ++i)
    {
        const String key = (i < 5 ? String (juce::roundToInt (s.k[i] * 40)) : String (s.stereo)) + (held == i + 1 ? "h" + String (i < 5 ? juce::roundToInt (s.k[i] * 100) : s.stereo) : String());
        const int x = (int) KX[i];
        part (keyKnob[i], key, { x - 66, 320, 132, 200 }, [this, i] (Graphics& g) { for (int j = juce::jmax (0, i - 1); j <= juce::jmin (5, i + 1); ++j) drawKnob (g, j); });
    }
    part (keyKeys, String ((int) s.rev) + String ((int) s.fast) + String ((int) s.sync) + String (s.beat), { 305, 520, 306, 48 }, [this] (Graphics& g) { drawKeys (g); });
    part (keyEcho, String ((int) down) + String ((int) s.on), { 706, 520, 140, 110 }, [this] (Graphics& g) { drawEcho (g); });
    { const bool z = ! s.on && night > .5f; const int m = z ? 1 : T % 61 < 2 ? 1 : horn > .62f ? 2 : 0;
      part (keyLogo, String (m) + String (b) + String ((int) z), { 36, 524, 226, 106 }, [this] (Graphics& g) { drawLogo (g); }); }
    { const auto r = takeRange(); const int pos = proc.takePos.load();
      part (keyStrip, String (proc.rec.end() / 8192) + "," + String (r.getStart()) + "," + String (r.getEnd()) + "," + String (prop ("take", 0)) + "," + String (pos < 0 ? -1 : pos / 4096) + String ((int) proc.rec.enabled.load()),
            { 276, 562, 366, 62 }, [this] (Graphics& g) { drawStrip (g); }); }
}

static void thread (Graphics& g, float x, float y) { g.setColour (Colour (60, 34, 22).withAlpha (.6f)); g.drawLine (x, 20, x, y, 1.2f); }

void Pedal::drawWindow (int T)
{
    const int b = (T >> 2) % 2;
    const double viewP = proc.eco.viewPos.load();
    render (WIN.expanded (10), [&] (Graphics& g)
    {
    const auto todo = quadro.clip; quadro.clip = WIN * 2;
    {
        Graphics::ScopedSaveState janela (g); g.reduceClipRegion (WIN);
        sp (g, "sky");
        const float sy = 96 - 150 * juce::jlimit (0.0f, 1.0f, night * 1.4f);
        if (sy > -40) { thread (g, 324, sy - 20); sp (g, num ("sun", b), 324, sy); }
        const int span = juce::jlimit (4, 60, (int) std::lround ((viewP - lastP) * 40)); lastP = viewP;

        for (int j : { 5, 3, 1, 4, 2, 0 })
        {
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
        if (f > .04f) // neblina
            for (int w = 0; w < 2; ++w) for (int k = 0; k < 9; ++k)
            {
                const double q = std::fmod (k * 118 + w * 59 + T * (w ? .8 : -.55), 1062.0);
                sp (g, num ("c", (k + w) % 4), (float) (q < 0 ? q + 1062 : q) - 90, 250 - (w ? 12.0f : 30.0f) * f + (1 - f) * (w ? 22.0f : 30.0f), 1, .85f + .35f * f);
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
        quadro.cola (inner, (float) WIN.getX() * 2, (float) WIN.getY() * 2, (float) inner.getWidth(), (float) inner.getHeight(), 1);
        drawSign (g, b); drawBoard (g);
    }
    quadro.clip = todo;
    sp (g, "pframe", 440, 158);
    });
}

//============================================================================== pecas do painel
void Pedal::drawKnob (Graphics& g, int i)
{
    const float x = KX[i]; const bool st = i == 5; const float v = st ? 0 : roundStep (s.k[i], 40);
    const float a = st ? -.6f + .4f * (float) s.stereo : -.75f + 1.5f * v, f = a * 5.5f;
    if (! st) sp (g, "pticks", x, KY);
    sp (g, num ("r", juce::roundToInt ((f - std::floor (f)) * 5) % 5), x, KY);
    sp (g, st ? num ("q", s.stereo) : num ("k", i) + num ("a", juce::roundToInt (v * 40)), x, KY);
    static const char* const names[] = { "input", "mix", "repeats", "tone", "wear", "stereo" };
    arc (g, names[i], x, KY + 1, 69, false);
    if (held != i + 1) return;
    if (st) { const auto& t = GaiaProcessor::stereoNames[s.stereo]; styled (g, { glyphs (fit (t, TS * .96f, 90), t, x, KY + 81) }, TS / 27); }
    else arc (g, String (juce::roundToInt (s.k[i] * 100)) + "%", x, KY, 82, true);
}
void Pedal::drawKeys (Graphics& g)
{
    const struct { String t; bool on; float a; } K[4] = { { "reverb", s.rev, 1 }, { "fast", s.fast && ! s.sync, s.sync ? .5f : 1.0f }, { "sync", s.sync, 1 }, { GaiaProcessor::beatNames[s.beat], s.sync, 1 } };
    for (int i = 0; i < 4; ++i)
    {
        const Girado gira (direto); Graphics::ScopedSaveState save (g); g.addTransform (juce::AffineTransform::scale (KEYS).translated (KEYX[i], KEYY));
        if (K[i].a < 1) g.beginTransparencyLayer (K[i].a);
        sp (g, num ("b", K[i].on ? 1 : 0)); twoTone (g, K[i].t, 0, 0, .8f, 54, K[i].on);
        if (K[i].a < 1) g.endTransparencyLayer();
    }
}
void Pedal::drawEcho (Graphics& g)
{
    { const Girado gira (direto); Graphics::ScopedSaveState save (g); g.addTransform (juce::AffineTransform::scale (ECHO[2]).translated (ECHO[0], ECHO[1])); sp (g, num ("s", down ? 1 : s.on ? 0 : 2)); }
    styled (g, { glyphs (fit ("echo", TS * .96f * .62f, 90), "echo", ECHO[0], ECHO[1] + 100 * ECHO[2]) }, TS / 27 * .65f);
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
    sp (g, "pshort");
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
            bar (Colour (20, 8, 4).withAlpha (.55f), 4.4f, 1.6f); bar (on ? hot : mixc (Colour (Q.ceu), Colour (0xff5c3020), .45f), 4, 0);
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
    for (auto& [id, v] : p->v) if (std::abs (proc.get (id.toRawUTF8()) - v) > .001f) return true;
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
         + (v ("sync") > .5f ? "sync " + GaiaProcessor::beatNames[(int) v ("beat")] : v ("fast") > .5f ? "fast" : "slow") + ", " + GaiaProcessor::stereoNames[(int) v ("stereo")];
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
    for (int i = 0; i < 6; ++i) if (in (KX[i], KY - 5, 120, 170)) return { i < 5 ? Hit::knob : Hit::stereo, i };
    for (int i = 0; i < 4; ++i) if (in (KEYX[i], 543, 68, 40)) return { Hit::key, i };
    if (in (ECHO[0], ECHO[1] + 14, 92, 92)) return { Hit::echo };
    if (in (LOGO[0], LOGO[1], 190, 90)) return { Hit::logo };
    const auto strip = [&] (float x, float w) { return in (STRIP[0] + (x + w / 2) * STRIP[2], STRIP[1], w * STRIP[2], 52); };
    if (strip (-212, 42)) return { Hit::play }; if (strip (120, 96)) return { Hit::drag }; if (strip (68, 50)) return { Hit::take }; if (strip (WX, WW)) return { Hit::wave };
    return {};
}
void Pedal::mouseMove (const juce::MouseEvent& e)
{
    const auto h = find (at (e)).hit;
    setMouseCursor (h == Hit::none || h == Hit::board ? juce::MouseCursor::NormalCursor : h == Hit::knob || h == Hit::stereo || h == Hit::drag ? juce::MouseCursor::DraggingHandCursor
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
            else { if (proc.get ("sync") > .5f) set ("beat", (float) (((int) proc.get ("beat") + 1) % 4)); set ("sync", 1); }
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
        case Hit::drag: case Hit::board: case Hit::none: break;
    }
}
void Pedal::mouseDrag (const juce::MouseEvent& e)
{
    const auto d = e.position - last; last = e.position; const float t = d.x - d.y; travelled += t;
    if (grabbed.hit == Hit::knob)
    {
        grabValue = juce::jlimit (0.0f, 1.0f, grabValue + t / (e.mods.isShiftDown() ? 900.0f : 220.0f));
        auto* p = proc.state.getParameter (GaiaProcessor::knobIds[grabbed.i]); if (! juce::approximatelyEqual (p->getValue(), grabValue)) p->setValueNotifyingHost (grabValue);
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
    if (grabbed.hit == Hit::stereo) { if (! dragging) set ("stereo", (float) (((int) proc.get ("stereo") + 1) % 4)); show (6, 1200); }
    down = false; grabbed = {};
}
void Pedal::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const auto t = find (at (e)); t.hit == Hit::knob)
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
    juce::PopupMenu m, color, bars, size;
    const int now = prop ("palette", 2);
    for (int i = 0; i < 8; ++i)
    {
        juce::Path dot; dot.addEllipse (0, 0, 20, 20); auto d = std::make_unique<juce::DrawablePath>(); d->setPath (dot); d->setFill (Colour (PAL[i].painel));
        color.addItem (juce::PopupMenu::Item (nomePaleta (i)).setTicked (i == now).setImage (std::move (d)).setAction ([this, i] { setProp ("palette", i); setPalette (i); }));
    }
    for (int b : { 1, 2, 4, 8 }) bars.addItem ("Last " + String (b) + (b == 1 ? " bar" : " bars"), true, prop ("bars", 4) == b, [this, b] { setProp ("bars", b); sel = {}; });
    for (int z : { 75, 100, 125, 150 }) size.addItem (String (z) + "%", true, juce::roundToInt (getWidth() * 100.0f / W) == z, [this, z] { if (onZoom) onZoom ((float) z / 100); });
    m.addSubMenu ("Color", color); m.addSubMenu ("Drag takes the", bars); m.addSubMenu ("Window size", size); m.addSeparator();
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
    const int w = juce::jlimit (440, 1760, (int) proc.state.state.getProperty ("width", Pedal::W));
    addAndMakeVisible (pedal);
    pedal.onZoom = [this] (float z) { setSize (juce::roundToInt (Pedal::W * z), juce::roundToInt (Pedal::H * z)); };
    setResizable (true, true); setResizeLimits (440, 335, 1760, 1340); getConstrainer()->setFixedAspectRatio ((double) Pedal::W / Pedal::H);
    setSize (w, juce::roundToInt (w * (double) Pedal::H / Pedal::W));
}
void GaiaEditor::resized() { pedal.setBounds (getLocalBounds()); proc.state.state.setProperty ("width", getWidth(), nullptr); }
