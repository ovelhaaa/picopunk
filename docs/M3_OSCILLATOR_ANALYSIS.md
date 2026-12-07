# M3 · Osciladores

Saw usa PolyBLEP no retorno de fase. Pulse corrige as duas bordas, remove a média definida pelo duty cycle e normaliza pela excursão máxima. A largura vai de 5% a 95%. Triangle usa PolyBLAMP nas duas mudanças de inclinação. A expressão depende apenas da fase e do incremento, por isso a onda dispensa integrador e ajuste de drift. Sine dobra a fase para o primeiro quarto de ciclo e usa polinômio ímpar. Os osciladores tonais reduzem amplitude progressivamente de 0,42 a 0,49 da taxa, e o incremento é limitado a 0,5 para frequências fora da faixa.

As fases permanecem contínuas durante pitch bend, afinação, ajuste de pulso e crossfade entre formas. Nível, largura, ajuste de pitch, brilho, unison e blend de forma usam suavização de 8 ms. A fase Reset começa em zero. Deterministic Spread calcula cada fase a partir da seed, da ordem de alocação e do índice do oscilador. Free Running projeta a frequência atual sobre o relógio em samples para escolher a fase inicial. O passa-alta compartilhado reduz DC e também atenua as frequências muito próximas de 5 Hz.

O [CSV](measurements/m3-oscillators.csv) mede um segundo sustentado em A1, A4, A7 e A8 nas quatro taxas. Divide a saída C pelo ganho nominal de 0,11 e calcula fundamental, segundo e terceiro harmônicos, energia fora dos bins harmônicos, DC, RMS, pico e crest factor. O comparador aditivo usa coeficientes de Fourier de uma forma ideal truncada antes de Nyquist. Os casos naive usam as formas sem correção de descontinuidade.

| 48 kHz | Energia não harmônica naive | Energia não harmônica C |
|---|---:|---:|
| Saw, 3.520 Hz | 9,28% | 0,357% |
| Pulse 50%, 3.520 Hz | 6,66% | 0,323% |
| Triangle, 3.520 Hz | 0,0745% | 0,00682% |
| Saw, 7.040 Hz | 17,13% | 0,497% |
| Pulse 50%, 7.040 Hz | 9,86% | 0,0520% |

A energia fora dos bins inclui erro de fase e eventuais transientes. Componentes rebatidos que coincidam com bins harmônicos escapam dessa métrica. A redução de RMS em notas agudas mostra a perda de conteúdo perto do limite, útil para controlar aliasing mas relevante para a escolha de registro. A comparação também mede uma forma por vez. PWM, detune e acordes não têm uma única série harmônica. Os custos medidos por forma estão no [benchmark](M3_BENCHMARK.md).
