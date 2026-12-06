# Guia de escuta M1

1. Use fones e mantenha o volume inicial baixo. No laboratório, ligue o engine com ⏻, aguarde LIVE e depois habilite **Enable audio output**. Comece pelo modulador AM vowel / fricative e o carrier Saw. Use Wet 1, Dry 0, pré-ênfase 0,70, Body/Presence/Air 0 dB e o mesmo modo de saturação nos dois slots.
2. Configure **Slot A** para Legacy e **Slot B** para Calibrated Static. Para cada slot, pressione **Measure slot RMS (3 s)** quando as fontes estiverem prontas e aguarde a leitura. O worklet espera 350 ms e mede três segundos de áudio renderizado. Uma captura abaixo de −100 dBFS RMS limpa a leitura anterior do slot. Habilite **Match slot levels**. O monitor atenua só o slot mais alto até o RMS do mais baixo e suaviza a transição. As leituras são gravadas antes do trim de monitor, que preserva a medição de DSP original. Use fontes repetíveis e tonicidade consistente durante a captura. O RMS é uma aproximação do loudness percebido.
3. Alterne os slots procurando sustentação nas vogais, inteligibilidade de consoantes, variações de textura e ruído. Repita com Static e Adaptive. Refaça a medição depois de mudar parâmetros ou fontes. Em **Clean**, observe picos em full scale antes de elevar Makeup ou Output Gain. O bypass encaminha o modulador original e pode soar muito mais alto que a saída Legacy.
4. Em uma passagem separada, compare Rectified e RMS em bursts e em sons baixos. Observe ripple no grave e a cauda após parar de falar. Alterne Legacy e Banded em fricativas, respiradas, silêncio com ruído de fundo e portadora silenciosa. Use Sibilance para dosar a injeção. Banded deixa fricativas passarem com portadora silenciosa quando o modulador abre o gate.
5. Use arquivos locais com voz falada e cantada que você tenha autorização para processar. Alterne portadoras saw, square e sine ou importe seu próprio arquivo de portadora. Registre a fonte, engine, taxa, ajustes e nível equiparado ao descrever uma preferência. Verifique se ela persiste em outro sinal.

## Reproduzir os renders offline

```sh
make all
python tools/lab.py compare build/measurements/listening
python tools/lab.py compare build/measurements/banded --param banded_noise=1 --param soft_clip=0
python tools/lab.py render my-voice.wav my-carrier.wav output.wav --engine B \
  --seed 42 --times 3 120 50 --param banded_noise=1 --param sibilance=0.6 \
  --metrics build/metrics.json
```

O comparador cria WAVs mono para oito sinais, os três engines e JSON com RMS, pico, crest factor, contagem em full scale, energia relativa estimada por bandas de frequência e média dos envelopes observados ao fim dos blocos. O plot do banco é gerado separadamente. O renderer lê PCM de 8, 16, 24 ou 32 bits, faz média dos canais, exige taxas iguais entre 32 e 96 kHz e corta ambas as entradas ao comprimento comum. As métricas são pré-quantização. A saída PCM16 é limitada à faixa representável. Para comparação cega, use a mesma seção de cada arquivo e ajuste o playback pelos valores de RMS do JSON. O CLI rejeita parâmetros que ultrapassariam os limites do DSP. Os ganhos são amplitudes lineares. Use `makeup` para ganho antes da saturação e `output_gain` para ganho wet depois dela. O drive histórico de 0,8 fica disponível como `legacy_drive` no CLI. Os controles tonais usam ganho linear menos um. A interface converte dB por `10^(dB/20)`.

Fala sintética adicional usada na calibração (FFmpeg com libflite):

```sh
ffmpeg -f lavfi -i "flite=text=Six soft voices shift through the spectral filter. Tap the tone and listen for the tail.:voice=slt" \
  -ar 48000 -ac 1 build/measurements/speech-mod.wav
ffmpeg -stream_loop -1 -i build/measurements/listening/voice_like-carrier.wav \
  -t 12 -ar 48000 -ac 1 build/measurements/speech-carrier.wav
for mode in L A B; do
  python tools/lab.py render build/measurements/speech-mod.wav build/measurements/speech-carrier.wav \
    "build/measurements/speech-$mode.wav" --engine "$mode" --metrics "build/measurements/speech-$mode.json"
done
```
