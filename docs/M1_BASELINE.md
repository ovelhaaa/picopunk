# M1.0 · Baseline e auditoria

Referência: `3f54e352dead2cfe8187ab25d599798ceebd4598` (HEAD de `main` no início do trabalho). O teste existente passou com GCC 14.2, C11, `-O2 -ffp-contract=off`, e retornou 1 ao recompilar com `-O3 -ffast-math`. O teste que fornece `NaN` e infinito depende de `isfinite()`; GCC habilita `-ffinite-math-only` em `-ffast-math`. O binário WASM versionado foi instanciado em Node e criou uma instância de 1.676 bytes. A compilação do checkout original com Emscripten 4.0.10 também passou, produzindo 12.114 bytes. O binário que estava versionado tinha 11.861 bytes.

## Topologia e parâmetros originais

- Dois bancos idênticos de 20 band-pass biquad RBJ de pico unitário, forma direta II transposta, float de 32 bits. A distribuição original é aproximadamente logarítmica entre bordas de 90 Hz e 9 kHz. Cada centro é a média geométrica das duas bordas correspondentes. As bordas determinam o espaçamento e o Q determina a largura efetiva.
- Os valores de centro e makeup dos 20 filtros estão no [CSV a 48 kHz](measurements/filter-centers-48000.csv). Para índices 0–3, Q cresce linearmente de 3 a 3,5. Nos índices 4–15, cresce de 3,5 a 4,5. Nos índices 16–19, decresce de 4 a 3. O makeup é `(0,65 + 0,35 × k/19) / 20`, multiplicado por 1,25 nas bandas 10–16.
- O modulador passa por um HPF de 70 Hz (Q 0,707) e pré-ênfase `x[n] − 0,70 x[n−1]`. Cada banda é retificada e recebe ataque de 3 ms, release interpolado de 120 a 50 ms por índice e suavização adicional de ganho de 3 ms.
- A sibilância divide a soma dos cinco envelopes superiores pela soma dos 20 acrescida de `1e-6`. Aplica `clamp(3 × (razão − 0,25), 0, 1)`, amount e suavização de 10 ms. Um xorshift32 passa por HPF de 4 kHz e BPF de 7 kHz (Q 1,2). As cinco bandas superiores recebem a mesma amostra de ruído, com substituição de até 60% da portadora em cada banda.
- As bandas ponderadas são somadas, multiplicadas por 0,8 e filtradas por um HPF de 30 Hz. Depois de somar wet e dry, a curva racional é `x(27+x²)/(27+9x²)`, com x limitado a ±2 e saída assintótica já truncada em ±0,984127.
- A instância mede 1.676 bytes em x86-64 e WASM. O caminho por sample usa 44 biquads, 20 detectores e 20 suavizadores, mais a soma, RNG e saturação. O núcleo usa memória do chamador. A ponte e o AudioWorklet original alocavam buffers separados, e cada quantum criava uma portadora temporária e uma view de saída.

## Sinais processados e desempenho

Sinal de 2 s, AM de 3 Hz, componentes de 180, 720 e 2.400 Hz e portadora saw de 110 Hz. A instrumentação mede somente `vocoder_process_block` em blocos de 64, no AMD EPYC 9V74 compartilhado. O pior observado inclui preempção do processo. A reprodução compila as duas revisões com o mesmo compilador e compara as saídas float antes da conversão WAV.

| Hz | RMS | Pico | Média µs | Pior µs |
|---:|---:|---:|---:|---:|
| 32.000 | 0,000905635 | 0,003612119 | 8,508 | 304,908 |
| 44.100 | 0,000895508 | 0,003309816 | 9,014 | 241,355 |
| 48.000 | 0,000893623 | 0,003245726 | 8,537 | 100,658 |
| 96.000 | 0,000886022 | 0,003001192 | 8,366 | 262,836 |

Execute `bash tools/check_legacy.sh` para repetir a comparação. Para salvar o áudio original, compile `tools/baseline_probe.c` junto com o `vocoder.c` do commit de referência, usando seu cabeçalho no include path. O executável gera `legacy-<Hz>.f32` em ponto flutuante mono. Exemplo de escuta a 48 kHz com FFmpeg: `ffmpeg -f f32le -ar 48000 -ac 1 -i legacy-48000.f32 legacy-48000.wav`. O SHA-256 do F32 de 48 kHz medido foi `bb6d00e6a8032c869cd02ec86a5145e38fae9b111ba373439402215464cf8436`. O script compara os dois executáveis locais para acomodar diferenças de libm entre sistemas.

## Limitações encontradas

O README descrevia latência zero e flags embarcadas. O processamento tem atraso de grupo, tempo de ataque e latência do navegador, e o checkout inclui somente builds WASM e testes nativos. A taxa de amostragem era limitada genericamente a 1–384 kHz e cada filtro podia deslocar o centro silenciosamente para 0,45 da taxa. Amostras inválidas podiam contaminar os biquads. A saturação modificava o caminho totalmente seco. O detector por proporção podia ativar com ruído fraco, inclusive com portadora silenciosa. A inicialização web assumia permissões de microfone e quantum fixo de 128 frames, ignorava status HTTP de WASM, podia perder o loop de visualização antes de `ready` e sobrescrevia mensagens de falha ao parar.
