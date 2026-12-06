# Benchmark e memória

Medição nativa em AMD EPYC 9V74 80-Core, ambiente Linux compartilhado, GCC 14.2 com `-O3 -flto -ffp-contract=off`. O benchmark inicializa cada modo a 48 kHz, aquece por 256 blocos, processa cerca de 240.000 samples por configuração e cronometra cada chamada com relógio monotônico. Os dados incluem variação por escalonamento do host. RTF é throughput / 48.000.

Cada célula contém média / pior tempo observado em µs, com Rectified e sibilância Legacy.

| Frames | Legacy | Static | Adaptive |
|---:|---:|---:|---:|
| 32 | 6,772 / 202,578 | 7,159 / 383,002 | 7,635 / 114,148 |
| 64 | 14,174 / 194,616 | 17,189 / 654,871 | 15,012 / 265,250 |
| 128 | 29,376 / 2.181,082 | 28,803 / 234,344 | 29,439 / 163,089 |
| 256 | 55,871 / 282,014 | 60,085 / 343,554 | 58,798 / 311,918 |

A 64 samples, Legacy, Static e Adaptive processaram 4,52, 3,72 e 4,26 milhões de samples/s (94,1×, 77,6× e 88,8× real-time). A inversão entre A e B a 64 é compatível com ruído de host e varia por tamanho. No baseline de 64 frames e compilação de referência, a mesma sonda mediu 8,54 µs no Legacy original e 14,05 µs no Legacy M1 a 48 kHz. As verificações, a automação e a proteção de estado aumentaram o custo.

A 64 samples no Legacy, habilitar RMS passou de 14,17 a 18,19 µs (+28%). Habilitar somente Banded passou para 15,38 µs (+8,5%). Ambos deram 18,83 µs (+33%). Em Adaptive, os números correspondentes foram 15,01, 18,25, 16,04 e 19,62 µs. O CSV contém as 48 combinações e os piores observados. [Dados brutos](measurements/benchmark.csv)

- Instância DSP de 2.520 bytes, contra 1.676 no original. Biquad de 28 bytes. Heap do núcleo C durante inicialização e processamento de 0 bytes.
- O bridge WASM aloca uma instância e 3.072 bytes de buffers do worklet na inicialização. Memória linear fixa de 1 MiB. WASM otimizado de 21.020 bytes e referência de 20.456 bytes no Emscripten 4.0.10. O tamanho inclui o bridge e o runtime linkado.
- Caminho normal de 44 biquads por sample, com até mais cinco em Banded. RMS acrescenta 20 seguidores de potência e 20 raízes por sample quando habilitado. Static usa os pesos pré-computados. Adaptive acrescenta o estimador de potência e a correção escalar. A calibração com trigonometria em double ocorre na inicialização.
- RP2350, STM32H743, ESP32-S3 e ESP32-P4 podem usar a API C11 com buffers do chamador. Latência, uso de CPU, consumo, DMA e prazos por bloco ainda precisam ser medidos em cada alvo. A referência funcional é 48 kHz. Nenhum firmware foi compilado ou medido nesta etapa.

Repetição: `make benchmark`, ou `make all && build/optimized/benchmark > build/benchmark.csv` para CSV sem eco do Make.
