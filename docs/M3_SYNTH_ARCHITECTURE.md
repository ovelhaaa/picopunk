# M3 · Arquitetura da portadora

`carrier_synth.c` é um núcleo C11 mono com memória do chamador. `carrier_performance.c` acrescenta interpretação de gestos, ownership e eventos com offset. Native, WASM e objetos ARM compilam esses mesmos arquivos. A API declara init, reset, mudança de taxa, seed, parâmetros, presets, eventos de nota, pedal, bend, processamento, telemetria e capacidades.

```mermaid
flowchart LR
    MIDI[Teclado / MIDI / CSV] --> E[Eventos em C]
    E --> V[Até oito vozes]
    V --> M[Soma mono e tratamento de brilho]
    X[WAV / entrada externa / teste / M2] --> C[Carrier]
    M --> C
    C --> W[Vocoder compartilhado]
    A[Modulator] --> W
    C --> S[Monitor Carrier Solo]
    A --> D[Monitor Modulator Solo]
    W --> O[Monitor Vocoder]
```

- Dois osciladores principais por voz, cada um com fase, forma, nível, oitava, semitom, cents e PWM. O mixer normaliza pela soma de níveis quando ela excede a unidade. Use o segundo oscilador uma oitava abaixo para Sub, ou configure uma quinta com +7 semitons.
- Detune é o intervalo em cents entre os principais, distribuído simetricamente. Ensemble acrescenta uma cópia aberta do primeiro. Supersaw acrescenta duas saws abertas, com as duas camadas principais configuráveis. Osciladores extras usam nível relativo de 0,42 e entram com suavização.
- Brightness controla a mistura de uma passagem direta com um único passa-baixa após a soma. Noise Mix mistura PRNG xorshift32 branco ou suavizado por passa-baixa de 1,8 kHz. A quantidade segue a raiz da energia dos envelopes para evitar um piso de ruído durante pausas. Noise na seleção de forma é um oscilador branco por voz. O ruído de articulação do vocoder tem seed e caminho próprios.
- Ganho fixo aplica `0,11 × Carrier gain` depois da normalização dos osciladores. No teste de oito notas, sobraram 2,92 dB de headroom com ganho fixo e 1,36/1,26 dB com as duas compensações. O ganho fixo é o padrão para manter a contribuição de cada nota conforme o acorde cresce. Os modos alternativos permitem até 1,5× de compensação em texturas esparsas, suavizada em 80 ms. O passa-alta DC compartilhado tem frequência de 5 Hz. [Medições](measurements/m3-gain.csv)
- Taxas de 32 a 96 kHz são aceitas. A qualificação usa 32, 44,1, 48 e 96 kHz, com 48 kHz como referência. Mudança de taxa limpa notas e controladores. Reset conserva o patch e a seed, volta ao frame zero e reinicia as fases e a PRNG.

ADSR modifica o espectro disponível para a portadora antes do banco. Attack e Release do vocoder conservam a evolução espectral da fala. Sustain do teclado prolonga as notas após Note Off, enquanto a fala e os detectores continuam evoluindo. Spectral Contrast redistribui o peso entre bandas e Envelope Dynamics altera a resposta aos níveis de modulação. Assim, um release longo da portadora por si só não prolonga uma vogal se o envelope de análise já caiu.

O worklet pré-aloca a instância do sintetizador, a do vocoder e os buffers. As rotas de escuta mudam com suavização de 15 ms. Carrier Solo e Modulator Solo aplicam ganho de 0,5 e limite de magnitude de 0,85 à contribuição direta. O modo Vocoder continua sujeito aos controles de saída M2. Microfone e entrada externa desarmam o monitor na seleção. A sibilância continua disponível sem portadora tonal de acordo com o preset do vocoder.

Uma futura integração AMY/P4my pode entregar seu buffer mono ao mesmo argumento `carrier` de `vocoder_process_block`. O firmware será responsável por sincronizar taxa e relógio e poderá encaminhar eventos de nota ao gerador escolhido. A API do vocoder continua independente do módulo que produziu o buffer.
