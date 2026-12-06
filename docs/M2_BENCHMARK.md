# M2 · Benchmark e orçamento embarcado

Host AMD EPYC 9V74 compartilhado, GCC 14.2, `-O3 -flto -ffp-contract=off`, 48 kHz. `m2_measure benchmark` aquece 128 blocos e mede 1.800 blocos para cada configuração nos tamanhos 32, 64, 128 e 256. O relógio monotônico inclui preempção. A configuração de troca alterna Classic e Precision a cada 4.096 samples e inclui a chamada de controle na medição. A tabela resume blocos de 64.

| Configuração | Média µs | p95 µs | p99 µs | Pior µs | RTF |
|---|---:|---:|---:|---:|---:|
| Classic L | 12,77 | 11,81 | 57,95 | 105,17 | 104,44× |
| Classic A | 12,57 | 11,90 | 55,44 | 231,72 | 106,09× |
| Classic B | 12,98 | 12,22 | 37,56 | 119,64 | 102,76× |
| Vintage A | 7,44 | 7,36 | 19,24 | 266,32 | 179,10× |
| Precision A | 19,98 | 19,11 | 74,46 | 228,37 | 66,73× |
| Classic RMS | 16,70 | 15,32 | 67,05 | 274,81 | 79,84× |
| Classic Banded | 13,61 | 13,23 | 33,81 | 221,25 | 97,96× |
| Classic Articulation | 15,31 | 14,24 | 59,28 | 114,46 | 87,07× |
| Classic Consonant | 13,96 | 13,07 | 59,06 | 232,96 | 95,48× |
| Classic Contrast | 15,39 | 13,79 | 60,50 | 492,11 | 86,66× |
| Classic Dynamics | 13,39 | 12,51 | 54,37 | 236,26 | 99,61× |
| Precision combinado | 29,33 | 43,01 | 78,30 | 236,30 | 45,46× |
| Classic↔Precision | 15,72 | 19,10 | 63,57 | 113,61 | 84,83× |

O CSV inclui throughput e todas as 52 configurações de tamanho. A 64 samples, Vintage A processou ~8,60 milhões de samples/s, Classic A ~5,09 milhões e Precision A ~3,20 milhões. Compare médias junto com os percentis. O p99 e o pior observado variam com o agendamento do host. [Dados de benchmark](measurements/m2-benchmark.csv)

O benchmark da M1 foi também compilado contra ambos os núcleos no mesmo ambiente. A 64 samples, sem RMS nem Banded, as médias M1 de L/A/B foram 12,55 / 13,07 / 14,02 µs. As médias M2 no mesmo programa foram 12,23 / 12,68 / 12,74 µs. Em uma rodada sem afinidade, essas diferenças pequenas não estabelecem uma redução intrínseca de CPU. [M1 executada novamente](measurements/m2-baseline-benchmark.csv) · [M2 com método M1](measurements/m2-benchmark-m1-method.csv)

A instância C cresceu de 2.692 para 7.688 bytes no host. Inclui todos os coeficientes pré-computados e a memória para as seções adicionais. A troca não aloca outra instância. O scratch explícito de envelopes é de 80 bytes, com o restante de pilha dependente do compilador. Heap do núcleo é zero. Os 3.072 bytes de I/O do worklet continuam pré-alocados. O WASM cresceu de 21.772 para 25.082 bytes no perfil otimizado e mede 25.378 bytes no perfil de referência.

Sem opções extras, aproximadamente 24, 44 e 84 biquads por sample em Vintage, Classic e Precision, incluindo os HPFs e a via de ruído Legacy. Uma seção faz cinco multiplicações e quatro adições/subtrações, além das verificações de estado. Banded pode acrescentar 3 ou 5 filtros. Articulation/Consonant acrescenta um passa-banda e estimadores escalares. O caminho RMS acrescenta uma raiz por banda e sample quando ativo. Precision mantém duas seções para cada canal do vocoder. O custo máximo de troca permanece limitado ao banco ativo, mais cópias de estado e atualização dos alvos temporais.

## Configurações candidatas

- **Embedded Economy** usa Vintage, A, Rectified e Banded com Noise amount moderado.
- **Embedded Balanced** usa Classic, A, Rectified, Articulation e contraste moderado conforme o orçamento.
- **Extended Quality** usa Precision, A ou B, RMS e articulação opcional com Consonant Bypass.

Estes dados qualificam a implementação nativa no host, sem medições de DMA, jitter de áudio ou carga no RP2350/STM32/ESP32. Não há garantia de prazo de render nesses dispositivos.
