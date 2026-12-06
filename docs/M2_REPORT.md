# Relatório M2 · Musical Voicing & Articulation

A M2 usa o merge da M1 `6d70fb5`. Acrescenta Vintage de 10 bandas, Classic de 20 e Precision de 20 em quarta ordem. O engine de ganho continua independente do banco. Os pesos consideram a resposta complexa efetiva, as trocas se fazem com apenas um banco ativo e as referências Legacy e Classic foram preservadas nas fixtures verificadas. [Baseline](M2_BASELINE.md) · [Arquitetura](M2_FILTERBANK_ARCHITECTURE.md)

O núcleo oferece contraste normalizado, dinâmica de envelope, macro temporal, Articulation Engine, Consonant Bypass e pré-ênfase de shelf com comportamento original a 48 kHz. O laboratório oferece 12 presets, exportação/importação JSON e dois slots completos com fontes compartilhadas e compensação por RMS. As métricas, os envelopes e as respostas espectrais acompanham 60 renders, incluindo casos de extremos e WAVs RMS-compensados por grupo. [Análise](M2_VOICING_ANALYSIS.md) · [Articulação](M2_ARTICULATION.md) · [Escuta](M2_LISTENING_GUIDE.md)

## Verificações

| Verificação | Resultado |
|---|---|
| Nativo, referência e otimizado | Passaram os testes existentes e a suíte M2 em 32, 44,1, 48 e 96 kHz. Matriz de 9 combinações, controle neutro, precisão, proteção, transientes, trocas rápidas e reativação de detectores. |
| Legacy e M1 | Comparações byte a byte passaram nas quatro taxas para as fixtures wet de referência e a automação M1. |
| Nativo/WASM M2 | Maior erro de pico 2,58×10⁻⁵ e maior RMS 6,58×10⁻⁶, abaixo dos limites de 1×10⁻⁴ e 2×10⁻⁵. Saídas idênticas no host a 48 e 96 kHz. |
| Worklet | Quanta diferentes, captura contada em samples, metadados dos três bancos, saída nula nas trocas sem entradas e ciclo de vida passaram. |
| Chromium | Presets, ida e volta de JSON com rejeição de arquivo inválido, visualização por ordem/contagem, troca de slots completos e retenção das medições independentes passaram. |
| Ganho e articulação | Vintage reuniu mais bandas nos intervalos e Precision obteve maior rejeição fora do centro. Articulation e Banded ficaram em repouso no ruído controlado, enquanto Legacy ativou. Consonant Natural aumentou o pico da plosiva em 2,90 dB com Articulation. |
| Benchmark | Com blocos de 64, Vintage A ≈7,44 µs, Classic A ≈12,57 µs, Precision A ≈19,98 µs. Instância de 7.688 bytes, zero heap do DSP, binário otimizado de 25.082 bytes. |

Os limites de paridade preservam o orçamento de erro da M1 e acomodam diferenças de libm e da resposta IIR de quarta ordem. A publicação Pages continua condicionada à integração em `main` e aos testes. [Benchmark](M2_BENCHMARK.md) · [Otimização](M2_OPTIMIZATION.md)

## Limites e M3

A troca de banco produz um mergulho breve de wet e reinicia as caudas espectrais. Precision pode reduzir o RMS de certas portadoras, o que exige comparação com nível ajustado. O shelf ainda varia perto de Nyquist e a articulação pode fechar para sussurros abaixo do limiar. A avaliação de control rate foi uma simulação de erro de envelopes. Ela ainda não mediu a economia de CPU de um modo alternativo. A avaliação foi feita com fontes sintéticas e Chromium em Linux. Falta escuta humana controlada, validação física do RP2350 e dos demais alvos e execução do build Windows.

A M3 pode usar acordes offline e as fixtures de fala como referências para comparar osciladores, unison e envelopes do futuro sintetizador. A qualificação embarcada deve medir custo com o sintetizador e o banco simultâneos. [Roadmap](ROADMAP.md)
