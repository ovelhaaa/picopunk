# Benchmark e memória

Tempos medidos no commit `eba931c`. Medição nativa em AMD EPYC 9V74 80-Core, ambiente Linux compartilhado, GCC 14.2 com `-O3 -flto -ffp-contract=off`. O benchmark inicializa cada modo a 48 kHz, aquece por 256 blocos, processa cerca de 240.000 samples por configuração e cronometra cada chamada com relógio monotônico. Os dados incluem variação por escalonamento do host. RTF é throughput / 48.000.

Cada célula contém média / pior tempo observado em µs, com Rectified e sibilância Legacy.

| Frames | Legacy | Static | Adaptive |
|---:|---:|---:|---:|
| 32 | 6,548 / 123,201 | 7,121 / 95,100 | 7,499 / 385,116 |
| 64 | 14,250 / 268,184 | 14,381 / 220,183 | 14,343 / 201,917 |
| 128 | 28,652 / 209,727 | 28,456 / 137,171 | 28,489 / 325,338 |
| 256 | 62,627 / 1.398,333 | 58,466 / 307,421 | 58,594 / 294,632 |

A 64 samples, Legacy, Static e Adaptive processaram 4,49, 4,45 e 4,46 milhões de samples/s (93,6×, 92,7× e 93,0× real-time). A ordenação variou por tamanho e foi sensível ao ruído de host. Com o perfil de referência, a mesma sonda de 64 frames mediu 7,95 µs no Legacy original e 13,39 µs no Legacy M1 a 48 kHz. As verificações, a automação e a proteção de estado aumentaram o custo.

A 64 samples no Legacy, habilitar RMS passou de 14,25 a 17,88 µs (+25,5%). Habilitar somente Banded passou para 15,18 µs (+6,6%). Ambos deram 19,53 µs (+37%). Em Adaptive, os números correspondentes foram 14,34, 17,63, 18,32 e 19,60 µs. O CSV contém as 48 combinações e os piores observados. [Dados brutos](measurements/benchmark.csv)

- Instância DSP de 2.692 bytes, contra 1.676 no original. Biquad de 28 bytes. Heap do núcleo C durante inicialização e processamento de 0 bytes.
- O bridge WASM aloca uma instância e 3.072 bytes de buffers do worklet na inicialização. Memória linear fixa de 1 MiB. WASM otimizado de 21.772 bytes e referência de 20.839 bytes no Emscripten 4.0.10. O tamanho inclui o bridge e o runtime linkado.
- Caminho normal de 44 biquads por sample, com até mais cinco em Banded. RMS acrescenta 20 seguidores de potência e 20 raízes por sample quando habilitado. Static usa os pesos pré-computados. Adaptive acrescenta o estimador de potência e a correção escalar. A calibração com trigonometria em double ocorre na inicialização.
- RP2350, STM32H743, ESP32-S3 e ESP32-P4 podem usar a API C11 com buffers do chamador. Latência, uso de CPU, consumo, DMA e prazos por bloco ainda precisam ser medidos em cada alvo. A referência funcional é 48 kHz. Nenhum firmware foi compilado ou medido nesta etapa.

Repetição: `make benchmark`, ou `make all && build/optimized/benchmark > build/benchmark.csv` para CSV sem eco do Make.
