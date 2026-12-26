#include "Massinha.h"
#include "BinaryData.h"
#include <webp/decode.h>

static juce::Image decodifica (const juce::String& arquivo)
{
    int size = 0;
    const auto* data = reinterpret_cast<const uint8_t*> (BinaryData::getNamedResource ((arquivo + "_webp").toRawUTF8(), size));
    WebPDecoderConfig c;
    if (data == nullptr || ! WebPInitDecoderConfig (&c) || WebPGetFeatures (data, (size_t) size, &c.input) != VP8_STATUS_OK) { jassertfalse; return {}; }
    juce::Image img (juce::Image::ARGB, c.input.width, c.input.height, true, juce::SoftwareImageType());
    juce::Image::BitmapData px (img, juce::Image::BitmapData::readWrite);
    c.output.colorspace = MODE_bgrA; // mesma ordem do JUCE no Mac, com alfa pre-multiplicado
    c.output.is_external_memory = 1;
    c.output.u.RGBA.rgba = px.data; c.output.u.RGBA.stride = px.lineStride; c.output.u.RGBA.size = (size_t) (px.lineStride * px.height);
    c.options.use_threads = 1;
    WebPDecode (data, (size_t) size, &c);
    return img;
}

static juce::Image recorta (const juce::Image& src, int x, int y, int w, int h)
{
    juce::Image out (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    const juce::Rectangle<int> r = src.getBounds().getIntersection ({ x, y, w, h });
    if (r.isEmpty()) return out;
    const juce::Image::BitmapData a (src, juce::Image::BitmapData::readOnly); juce::Image::BitmapData b (out, juce::Image::BitmapData::writeOnly);
    for (int j = 0; j < r.getHeight(); ++j) std::memcpy (b.getLinePointer (j), a.getPixelPointer (r.getX(), r.getY() + j), (size_t) r.getWidth() * 4);
    return out;
}

// tira a margem transparente
static Peca apara (juce::Image img, float dx, float dy, float w, float h)
{
    int x0 = img.getWidth(), y0 = img.getHeight(), x1 = 0, y1 = 0;
    { const juce::Image::BitmapData d (img, juce::Image::BitmapData::readOnly);
      for (int y = 0; y < d.height; ++y) for (int x = 0; x < d.width; ++x)
          if (d.getPixelPointer (x, y)[3] > 1) { x0 = juce::jmin (x0, x); y0 = juce::jmin (y0, y); x1 = juce::jmax (x1, x + 1); y1 = juce::jmax (y1, y + 1); } }
    if (x1 <= x0) return { img, dx, dy, w, h };
    const float kx = w / (float) img.getWidth(), ky = h / (float) img.getHeight();
    return { recorta (img, x0, y0, x1 - x0, y1 - y0), dx + (float) x0 * kx, dy + (float) y0 * ky, (float) (x1 - x0) * kx, (float) (y1 - y0) * ky };
}

static inline void poe (juce::uint8* d, juce::uint32 b, juce::uint32 g, juce::uint32 r, juce::uint32 a)
{
    const juce::uint32 k = 256 - a - (a >> 7);
    d[0] = (juce::uint8) (b + (d[0] * k >> 8)); d[1] = (juce::uint8) (g + (d[1] * k >> 8)); d[2] = (juce::uint8) (r + (d[2] * k >> 8)); d[3] = 255;
}

void Quadro::cola (const juce::Image& img, float x, float y, float w, float h, float alpha) const
{
    const juce::Image::BitmapData s (img, juce::Image::BitmapData::readOnly);
    const auto al = (juce::uint32) juce::jlimit (0, 256, juce::roundToInt (alpha * 256));
    if (al == 0) return;
    if (std::abs (w - (float) s.width) < .01f && std::abs (h - (float) s.height) < .01f)
    {
        const int X = juce::roundToInt (x), Y = juce::roundToInt (y); const auto r = clip.getIntersection ({ X, Y, s.width, s.height });
        for (int j = r.getY(); j < r.getBottom(); ++j)
        {
            auto* d = base + j * stride + r.getX() * 4; const auto* p = s.getPixelPointer (r.getX() - X, j - Y);
            for (int i = r.getWidth(); --i >= 0; d += 4, p += 4)
            {
                if (al == 256) { if (p[3] == 0) continue; if (p[3] == 255) { std::memcpy (d, p, 4); continue; } poe (d, p[0], p[1], p[2], p[3]); }
                else if (p[3]) poe (d, p[0] * al >> 8, p[1] * al >> 8, p[2] * al >> 8, p[3] * al >> 8);
            }
        }
        return;
    }
    // aumentada ou reduzida: interpola os quatro vizinhos; fora da peca e transparente
    const auto r = clip.getIntersection (juce::Rectangle<float> (x - 1, y - 1, w + 2, h + 2).getSmallestIntegerContainer());
    if (r.isEmpty() || w < 1 || h < 1) return;
    const int fx = juce::roundToInt ((float) s.width / w * 65536), fy = juce::roundToInt ((float) s.height / h * 65536);
    const auto x0 = (juce::int64) std::lround (((double) r.getX() + .5 - x) * s.width / w * 65536 - 32768), y0 = (juce::int64) std::lround (((double) r.getY() + .5 - y) * s.height / h * 65536 - 32768);
    static const juce::uint8 nada[4] {};
    for (int j = 0; j < r.getHeight(); ++j)
    {
        const auto v = y0 + (juce::int64) j * fy; const int sy = (int) (v >> 16); const auto b = (juce::uint32) ((v >> 8) & 255);
        if (sy < -1 || sy >= s.height) continue;
        const auto* l0 = sy >= 0 ? s.getLinePointer (sy) : nullptr; const auto* l1 = sy + 1 < s.height ? s.getLinePointer (sy + 1) : nullptr;
        auto* d = base + (r.getY() + j) * stride + r.getX() * 4; auto u = x0;
        for (int i = r.getWidth(); --i >= 0; d += 4, u += fx)
        {
            const int sx = (int) (u >> 16); if (sx < -1 || sx >= s.width) continue;
            const auto a = (juce::uint32) ((u >> 8) & 255);
            const auto pega = [&] (const juce::uint8* l, int q) { return l != nullptr && q >= 0 && q < s.width ? l + q * 4 : nada; };
            const auto *p0 = pega (l0, sx), *p1 = pega (l0, sx + 1), *p2 = pega (l1, sx), *p3 = pega (l1, sx + 1);
            if ((p0[3] | p1[3] | p2[3] | p3[3]) == 0) continue;
            const juce::uint32 w0 = (256 - a) * (256 - b), w1 = a * (256 - b), w2 = (256 - a) * b, w3 = a * b;
            const auto c = [&] (int k) { return (((p0[k] * w0 + p1[k] * w1 + p2[k] * w2 + p3[k] * w3) >> 16) * al) >> 8; };
            poe (d, c (0), c (1), c (2), c (3));
        }
    }
}

const Peca& Paleta::operator[] (const std::string& n) const
{
    for (auto* f : { &botoes, &cor, &pecas, &knobs, &borda })
    {
        const auto i = (*f)->find (n);
        if (i != (*f)->end()) return i->second;
    }
    jassertfalse; static const Peca nada; return nada;
}

std::shared_ptr<const Folha> Massinha::folha (const juce::String& arquivo, const juce::String& grupo, juce::Image* inteira)
{
    if (inteira == nullptr) if (auto f = vivas[arquivo].lock()) return f;
    static const juce::var indice = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::pecas_json, BinaryData::pecas_jsonSize));
    const auto img = decodifica (arquivo);
    auto f = std::make_shared<Folha>();
    for (auto& p : indice.getDynamicObject()->getProperties())
        if (auto& q = p.value; q[0] == grupo)
            (*f)[p.name.toString().toStdString()] = apara (recorta (img, q[1], q[2], q[3], q[4]), q[5], q[6], q[7], q[8]);
    if (inteira != nullptr) *inteira = img;
    vivas[arquivo] = f;
    return f;
}

std::shared_ptr<const Paleta> Massinha::carrega (int i)
{
    const juce::ScopedLock sl (lock);
    if (auto p = prontas[i].lock()) return p;
    auto p = std::make_shared<Paleta>(); p->index = i;
    const juce::String n (i); juce::Image ed;
    p->knobs = folha ("knobs", "knobs"); p->pecas = folha ("pecas", "pecas");
    p->cor = folha ("cor" + n, "cor"); p->botoes = folha ("bt" + n, "bt"); p->borda = folha ("ed" + n, "ed", &ed);

    // painel: junta o topo com a base, com emenda esfumada
    constexpr int W = 1760, H = 1340, base = 1520, half = 831, fade = 120;
    p->painel = recorta (ed, 0, 0, W, H);
    const juce::Image::BitmapData a (ed, juce::Image::BitmapData::readOnly); juce::Image::BitmapData b (p->painel, juce::Image::BitmapData::readWrite);
    const int top = half - 60, shift = base - H;
    for (int y = top; y < H; ++y)
    {
        const int t = juce::jlimit (0, 256, (y - top) * 256 / fade); auto* d = b.getLinePointer (y); const auto* s = a.getLinePointer (y + shift);
        for (int x = 0; x < W * 4; ++x) d[x] = (juce::uint8) ((d[x] * (256 - t) + s[x] * t) >> 8);
    }
    prontas[i] = p;
    return p;
}
