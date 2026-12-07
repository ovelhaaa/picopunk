# M3 · Benchmark e orçamento

O Ryzen 7 7730U executou o núcleo de `0ed3e52` com GCC 14.2 MinGW, perfil `optimized`, 48 kHz, 128 blocos de aquecimento e 1.800 blocos medidos. O mesmo método e o mesmo host registraram a [referência M2](measurements/m3-baseline-benchmark.csv). Os [dados completos M3](measurements/m3-benchmark.csv) cobrem blocos de 32, 64, 128 e 256. RTF é a taxa de amostras processadas por segundo dividida por 48.000.

| Perfil com bloco de 64 | Média µs | p95 µs | p99 µs | Pior µs | RTF |
|---|---:|---:|---:|---:|---:|
| Synth 1 voz × 1 saw | 2,28 | 2,30 | 3,80 | 6,30 | 585× |
| Synth 2 vozes × 2 osciladores | 4,46 | 7,30 | 8,30 | 16,30 | 299× |
| Synth 4 × 2 | 7,22 | 7,80 | 13,90 | 22,50 | 185× |
| Synth 6 × 2 | 9,98 | 10,50 | 17,50 | 49,60 | 134× |
| Synth 8 × 2 | 12,93 | 13,40 | 19,80 | 96,90 | 103× |
| Ensemble 6 × 3 | 11,61 | 11,90 | 21,60 | 24,20 | 115× |
| Supersaw 4 × 4 | 7,89 | 8,10 | 13,40 | 24,20 | 169× |
| Vintage + 4 × 2 | 16,64 | 26,80 | 33,40 | 91,20 | 80× |
| Vintage + 8 × 2 | 21,06 | 22,50 | 33,50 | 39,70 | 63× |
| Classic + 4 × 2 | 19,51 | 23,70 | 35,20 | 56,20 | 68× |
| Classic + 8 × 2 | 25,88 | 32,30 | 44,70 | 524,80 | 52× |
| Precision + 4 × 2 | 24,62 | 25,80 | 46,90 | 59,00 | 54× |
| Precision + 8 × 2 | 31,72 | 40,50 | 72,90 | 124,80 | 42× |
| Precision Advanced + Ensemble | 35,40 | 35,90 | 41,90 | 71,50 | 38× |

Com uma voz e uma camada, pulse, triangle, sine e white noise tiveram médias de 2,57, 2,75, 2,51 e 2,37 µs respectivamente, incluindo mixer e filtros compartilhados. A referência Classic A isolada ficou em 16,67 µs na mesma máquina. Os percentis e piores valores incluem escalonamento do Windows. Diferenças próximas ao ruído de medição pedem repetição em ambiente com afinidade. Os blocos que dispararam substituição tiveram média de 18,62 µs e p99 de 31,80 µs no perfil Synth Stealing. O fade da voz ocupa 3 ms de áudio, independentemente do tempo de CPU.

## Memória e limites

- O núcleo usa 1.304 bytes por sintetizador no host, com 104 bytes de estado por slot. A instância com eventos e performance usa 5.000 bytes no total. O vocoder permanece em 7.688 bytes.
- O worklet usa 4.120 bytes em I/O e scratch de telemetria. As três alocações ocorrem durante a criação. O processamento C usa heap zero.
- Dual, Ensemble e Supersaw sustentam até 16, 18 e 16 osciladores ativos respectivamente, conforme a combinação de níveis e polifonia. O limite físico durante transições é de 32 fases. O WASM otimizado local do vocoder mais sintetizador mede 55.062 bytes com Emscripten 3.1.62, ante 26.023 bytes da M2.
- GCC ARM 10.3 compilou os quatro módulos C para Cortex-M33 e Cortex-M7 com Thumb, FPU de precisão simples e `-ffp-contract=off`. Os objetos qualificam compilabilidade. A temporização, carga com DMA e estabilidade nos dispositivos dependem de medição física.

| Configuração candidata | Parâmetros compartilhados |
|---|---|
| Embedded Economy | Vintage, Static, até quatro vozes Dual e um ou dois osciladores, detector Peak |
| Embedded Balanced | Classic, Static, quatro a seis vozes Dual com duas camadas |
| Extended | Classic ou Precision, até oito vozes Dual, Articulation conforme a carga |
| Extended Ensemble | Ensemble até seis vozes ou Supersaw até quatro, com voicing escolhido pelo orçamento |

```sh
make PROFILE=optimized all
build/optimized/m3_benchmark > build/m3-benchmark.csv
```
