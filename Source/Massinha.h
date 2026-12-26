#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <unordered_map>

// As pecas de massinha ja modeladas, recortadas das folhas webp
struct Peca { juce::Image img; float dx = 0, dy = 0, w = 0, h = 0; };
// Copia direta de pecas para um quadro ARGB, sem rotacao. Bem mais leve que o caminho generico.
struct Quadro
{
    juce::uint8* base = nullptr; int stride = 0; juce::Rectangle<int> clip; // em pixels do quadro
    void cola (const juce::Image&, float x, float y, float w, float h, float alpha) const;
};
using Folha = std::unordered_map<std::string, Peca>;

struct Paleta // uma cor inteira, pronta pra desenhar
{
    std::shared_ptr<const Folha> knobs, pecas, cor, borda, botoes;
    juce::Image painel;                  // 1760 x 1340
    int index = 0;
    const Peca& operator[] (const std::string&) const;
};

// Compartilhado entre todas as janelas abertas: cada folha e lida uma vez so
class Massinha
{
public:
    std::shared_ptr<const Paleta> carrega (int index); // demora ate 1 s; chamar fora da thread de mensagens
private:
    std::shared_ptr<const Folha> folha (const juce::String& arquivo, const juce::String& grupo, juce::Image* inteira = nullptr);
    juce::CriticalSection lock;
    std::map<juce::String, std::weak_ptr<const Folha>> vivas;
    std::map<int, std::weak_ptr<const Paleta>> prontas;
};
