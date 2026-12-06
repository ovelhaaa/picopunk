# Calibração de ganho

## Pesos estáticos

Legacy inclui a escala de 1/20, uma redução de graves e um realce de presença. O pico unitário do biquad sozinho não explica a atenuação. A largura dos filtros, a sobreposição com fase, a pré-ênfase e a distribuição de energia do par de sinais determinam quanta energia chega à soma.

Para o centro `fₖ` de cada banda, Static mede a resposta complexa dos 20 biquads de síntese `Hⱼ` e estima a leitura retificada do modulador por `|Hⱼ|`. Calcula o inverso de `abs(Σ |Hⱼ(fₖ)| × Hⱼ(fₖ))` como peso da banda k. Fases entram no somatório. O modelo supõe tons coincidentes e envelopes estáveis, e usa os próprios coeficientes float de cada taxa durante a inicialização. A compensação aproxima a unidade no modelo sem pré-ênfase. Cada peso local é aplicado a uma faixa inteira, portanto a soma ponderada completa só se aproxima da resposta de referência. A 48 kHz os pesos variaram de 0,719 a 0,853. A pré-ênfase permanece audível. Ver [análise do banco](M1_FILTER_ANALYSIS.md).

## Ajuste adaptativo

Adaptive Energy parte dos mesmos pesos. Mede potência do modulador após Input Gain com constante de 80 ms. Para potência P, usa o alvo `1 + 0,30 × P/(P+0,0025) × (0,04−P)/(0,04+P)`, com suavização de 350 ms. A correção matemática está entre 0,70 e 1,30 em amplitude, aproximadamente −3,10 a +2,28 dB. Na medida em que a potência tende a zero o ganho converge a um. O nível nominal de 0,2 RMS também tem ganho unitário. O algoritmo evita rastrear o nível de saída e reduz o custo a dois filtros de um polo e aritmética escalar. A dinâmica original continua presente. Variação audível e adequação a diferentes vozes ainda requerem escuta.

## Medições a 48 kHz

Dois segundos por fixture, PCM16 de entrada, ganho original de saída 0,8, Sibilance Legacy, Rectified, voicing neutro e Soft Clip. RMS em dBFS medido antes de converter para PCM16. O speech usa voz sintética Flite de 5,42 s e a portadora saw do fixture vocal.

| Modulador / portadora | Legacy | Static | Adaptive |
|---|---:|---:|---:|
| Seno 800 Hz / seno 800 Hz | −52,58 | −27,08 | −27,97 |
| Multitone / square | −59,42 | −33,41 | −33,76 |
| Ruído branco / saw | −51,98 | −27,99 | −28,23 |
| Ruído rosa aproximado / duas saws | −62,54 | −38,23 | −37,82 |
| Saw / square | −55,13 | −28,64 | −29,33 |
| Multitone AM / saw | −60,98 | −34,66 | −34,91 |
| Vogal/fricativa sintética / saw | −65,22 | −39,08 | −38,44 |
| Fala sintética / saw | −63,58 | −37,31 | −36,67 |
| Fricativa / silêncio | −49,65 | −25,58 | −25,47 |

O ganho medido de A sobre L foi 24–26,3 dB. Em B, a diferença em relação a A foi de −0,89 a +0,65 dB neste conjunto. Nenhuma amostra chegou a ±1. O maior pico no conjunto Legacy Soft Clip foi aproximadamente −11,26 dBFS, no teste de fricativa com portadora silenciosa. Em Banded com Clean, fricativa com portadora silenciosa deu −33,29 dBFS RMS em A, contra −25,58 dBFS com o padrão Legacy. Como o sinal é baixo, a alteração da curva Soft Clip contribui pouco nessa comparação. O teste automatizado em quatro taxas verificou saída nula para um tom de 6,8 kHz com amplitude de pico 0,001 e portadora silenciosa em Banded, e saída audível em potencial para a versão 350 vezes maior. O limiar é absoluto e depende do ganho de entrada.

Os [dados padrão](measurements/gain-listening.csv), os [dados Banded/Clean](measurements/gain-banded.csv) e o [procedimento de escuta](M1_LISTENING_GUIDE.md) permitem comparar RMS, pico e crest factor. O utilitário exporta também estimativa espectral por oitava e leitura dos envelopes. As diferenças de nível são grandes o bastante para dominar uma troca sem compensação. Os números quantificam ganho e headroom. Preferência sonora permanece em aberto.
