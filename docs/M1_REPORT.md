# Relatório M1

## Entrega

O núcleo DSP agora disponibiliza Legacy, Calibrated Static e Adaptive Energy. O ganho estático é derivado da resposta complexa do banco, e o adaptativo aplica uma correção estreita por energia de entrada. O detector retificado e a sibilância Legacy são os padrões. RMS e Banded são opções experimentais. A automação de parâmetros, o voicing por banda, a saturação wet e o bypass usam o mesmo núcleo em nativo e WASM. O bypass é transparente após a transição se estabilizar, com a proteção de saída desligada.

O laboratório web suporta fontes sintéticas, arquivos independentes, microfone, entrada externa, dois slots de engine com compensação opcional de RMS, medidores e visualização de envelopes e forma de onda. As ferramentas nativas reproduzem sinais, resposta dos filtros, dinâmica, comparação WAV e benchmark.

## Evidências

| Verificação | Resultado no ambiente de trabalho |
|---|---|
| Baseline nativo original IEEE | Teste original passou. Com `-ffast-math`, retornou 1. |
| Baseline WASM original | Emscripten 4.0.10 compilou. Artefato original versionado instanciado em Node. |
| Teste nativo M1 | Perfis referência e otimizado passaram a 32/44,1/48/96 kHz, com testes originais, blocos de 1 e 113 samples com automação idêntica, reset, silêncio, impulso, sweep, extremos, não finitos, bypass, sibilância, estabilidade e ganho. |
| Legacy | Saída totalmente wet idêntica byte por byte ao original nas quatro taxas no sinal AM/saw. |
| Paridade M1 | Perfis referência e otimizado, mesmos sinais e automação, particionamento nativo de 113 e WASM de 137. Pico/RMS do erro em 32 kHz: 1,42×10⁻⁵ / 2,38×10⁻⁶ e, em 44,1 kHz, 1,16×10⁻⁵ / 3,18×10⁻⁶. Em 48 e 96: zero na máquina medida. |
| Tolerância de paridade | Erro absoluto de pico ≤1×10⁻⁴ e RMS ≤2×10⁻⁵ (−80 e aproximadamente −94 dBFS). A diferença local é compatível com arredondamento nas operações de libm e nos coeficientes acumulados de IIR em float. Os limites acomodam variação de toolchain sem tolerar offsets audíveis ou falha do teste de finitude. |
| Worklet em Node | Quanta de 1 a 1.024 frames, saída estéreo, metering, init repetido e descarte durante init passaram. |
| Chromium 156 | Carregamento, AudioWorklet a 44,1 kHz, telemetria, mudança de engine/detector/sibilância, captura RMS, fontes de arquivo, microfone simulado, start/stop rápido e erro HTTP WASM. |
| Gain staging | Static aumentou 24–26,3 dB RMS nas fixtures. Adaptive variou de −0,89 a +0,65 dB comparado a Static. Nenhuma fixture chegou a full scale. |
| Benchmark | Núcleo de 2.692 bytes, heap do DSP de 0 bytes e WASM otimizado de 21.772 bytes após a revisão. O CSV mantém os tempos medidos no commit `eba931c`. |

O workflow roda os testes críticos nos dois perfis antes de produzir o artefato Pages. O job de publicação roda em `main` após o job de testes. O repositório já usa publicação via GitHub Actions. A publicação desta revisão requer a integração do PR.

## Limites e M2

Os resultados descrevem as fontes determinísticas e uma fala sintética. Escuta comparativa com voz humana, microfone e entrada externa físicos, pumping percebido e aspereza exigem avaliação auditiva. O tom de alta frequência com portadora silenciosa é uma condição controlada de gate. Avaliações de ruído de sala e fala real ajudarão a ajustar esse limiar. Windows tem o script Emscripten atualizado, mas a execução foi verificada no Linux. MCU e prazos de áudio em hardware precisam de qualificação dedicada.

Para M2, priorizar uma sessão com níveis equiparados usando diferentes vozes e portadoras. Documentar onde o RMS prolonga caudas, onde Banded melhora articulação e como a pré-ênfase dependente da taxa interage com Body, Presence e Air. Ver [roadmap](ROADMAP.md).

[Baseline](M1_BASELINE.md) · [Arquitetura](M1_DSP_ARCHITECTURE.md) · [Calibração](M1_GAIN_CALIBRATION.md) · [Filtros](M1_FILTER_ANALYSIS.md) · [Benchmark](M1_BENCHMARK.md) · [Escuta](M1_LISTENING_GUIDE.md)
