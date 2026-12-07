# M3 · Relatório técnico

A portadora polifônica, a interpretação de gestos e o agendamento agora usam módulos C11 comuns ao laboratório web e aos executáveis nativos. O vocoder recebe uma única soma mono. O oscilador M2, arquivos, entrada externa e sinais de teste continuam disponíveis.

- [Baseline e release Vintage](M3_BASELINE.md)
- [Arquitetura](M3_SYNTH_ARCHITECTURE.md), [oscilações](M3_OSCILLATOR_ANALYSIS.md) e [vozes](M3_VOICE_MANAGEMENT.md)
- [MIDI e performance](M3_MIDI_PERFORMANCE.md), [presets](M3_PRESETS.md) e [guia de escuta](M3_LISTENING_GUIDE.md)
- [Matriz de portadoras](M3_CARRIER_VOICING.md) e [benchmark](M3_BENCHMARK.md)

A suíte verifica alocação, retrigger, release durante substituição, pedal por canal, owners sobrepostos, memória, inversão diatônica, Panic, contagem de eventos descartados e retomada com uma nova nota após overflow (teste nativo). A sequência de paridade usa offsets fora de ordem e combina mudanças de preset, parâmetros e notas em todos os bancos. A verificação local obteve erro zero na sequência M3 para 32, 44,1, 48 e 96 kHz nos perfis de referência e otimizado. O teste usa tolerâncias de pico 8 × 10⁻⁵ e RMS 9 × 10⁻⁶ para acomodar diferenças de toolchain. A fragmentação da sequência em blocos variados é comparada byte a byte dentro do executável nativo.

A M3 mediu redução de componentes não harmônicos nas formas corrigidas e revelou que os acordes de saw podem elevar a energia em Precision na voz sintética. Os arquivos de escuta mantêm pares originais e compensados. Avaliação auditiva, desempenho em hardware e comportamento com controladores físicos são validações distintas da suíte automatizada.

O teste em Chromium carrega o AudioWorklet e o WASM reais. Cobre teclado físico, cancelamento do ponteiro, eventos MIDI simulados, reconexão, captura de acorde, importação obsoleta, medição do slot B com portadora repetível e mute ao selecionar microfone.

## Próxima etapa

A M4 pode aplicar Freeze, Hold, Morph e mudanças de formantes ao estado de análise, preservando o contrato mono da portadora. Use a referência integrada da M3 para verificar a entrada e saída de estados espectrais, incluindo transições sem acúmulo de nível quando o pedal e o congelamento coexistirem. O [roadmap](ROADMAP.md) registra as etapas posteriores.
