# Gaia

Eco de fita VST3 e AU para Mac, em massinha, inspirado no comportamento do Dynacord Echocord S65.

## Instalar

1. Na aba **Actions**, abra a última execução verde e baixe `Install-Gaia`.
2. Abra o `Install Gaia.pkg` e siga os passos. Ele instala VST3 e AU em `~/Library/Audio/Plug-Ins`, sem pedir senha.
3. O instalador não é notarizado pela Apple. Se o Mac bloquear, vá em Ajustes do Sistema > Privacidade e Segurança e clique em Abrir Mesmo Assim.
4. No Ableton, faça o rescan em Settings > Plug-Ins.

## Controles

- **input**: volume que entra na válvula. Mais alto, mais sujo.
- **mix**: no começo só o som limpo, no meio os dois inteiros, no fim só o eco.
- **repeats**: realimentação. Acima de 80% o eco se sustenta sozinho.
- **tone** e **wear**: brilho e desgaste da fita.
- **stereo**: mono, wide, ping, spread.
- **Montanhas**: cada uma liga uma cabeça. A 22 cm/s são 76, 228 e 380 ms.
- **reverb**: liga as seis leituras. **fast**: dobra a velocidade da fita. **sync**: o echo 2 cai na divisão escolhida, no andamento da música.
- **Tempo**: com o sync desligado, arraste a última tecla. O echo 2 vai de 60 a 1200 ms e as outras cabeças acompanham.
- **echo**: desligado, para de gravar na fita e a cauda morre sozinha.
- **Placa no céu**: abre os presets. Ficam em `~/Library/Application Support/Gaia/presets.json` e valem para todos os projetos.
- **+more**: abre a gaveta com o gravador, as 8 cores e as skins dos knobs e dos pontinhos. Cada projeto lembra a sua.
- **Logo** ou botão direito: compassos do gravador, tamanho da janela, desligar o gravador.

Arraste um knob para mudar, com Shift para ajuste fino. Dois cliques voltam ao começo.

## Gravador

Guarda os últimos 5 minutos enquanto o projeto está aberto. A onda mostra o último minuto. Arraste em cima dela para escolher um trecho, que gruda nos compassos, e puxe **drag** para a timeline. Os arquivos ficam em `~/Music/Gaia`. O consumo de memória cresce até cerca de 170 MB por instância a 48 kHz; dá para desligar no menu.

## Compilar no Mac

`bash compilar-mac.sh`. Precisa das ferramentas da Apple (`xcode-select --install`) e do CMake (`brew install cmake`).

## O que é do original e o que é estimativa

Os tempos, as velocidades da fita e o filtro do tone saem do esquema elétrico. A distância da segunda cabeça de leitura, a distorção da válvula e da fita, a oscilação e o chiado são estimativas. Stereo, mix, sync e gravador não existem no aparelho.

O motor está em `Source/Eco.h`.

## Licença

Código sob AGPLv3 (veja `LICENSE`). O JUCE também é usado sob a AGPLv3. O libwebp usa a licença BSD. A fonte Sniglet usa a SIL Open Font License (veja `Arte`). Projeto independente, sem ligação com a Dynacord.
