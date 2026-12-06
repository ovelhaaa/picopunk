# M2 · Dinâmica espectral

## Spectral Contrast

O contraste bipolar em −1 a +1 calcula a média `m` dos envelopes ativos. Cada envelope `e` recebe o fator `1 + 0,65 × controle × (e−m)/(e+m+1e−8)`. Depois, um fator comum restaura a soma original dos envelopes. Bandas dominantes ganham participação em valores positivos. Valores negativos distribuem a soma entre bandas que já têm sinal. Um envelope zero continua zero. A soma preservada é uma aproximação de escala espectral. A energia de saída depende da portadora, das fases, da calibração e do estágio wet.

## Envelope Dynamics

Dynamics usa o nível médio dos envelopes para variar a intensidade total, preservando a distribuição definida por Contrast. O fator é `1 + 0,5 × controle × (m−0,04)/(m+0,04) × m/(m+0,002)`. Positivo expande em torno do nível de referência e negativo comprime. O fator tende a 1 no silêncio e permanece entre 0,5 e 1,5. Contraste e Dynamics em zero mantêm a referência exatamente neutra. Ambos recebem smoothing de 15 ms.

## Envelope Response

O macro multiplica os tempos finos antes de gerar os coeficientes. Os controles detalhados de ataque e release continuam disponíveis.

| Macro | Ataque | Release |
|---|---:|---:|
| Snappy | 0,50× | 0,55× |
| Natural | 1,00× | 1,00× |
| Smooth | 1,60× | 1,45× |
| Sustained | 1,25× | 2,00× |

Vintage aplica ainda 1,25× aos dois tempos. Os fatores permitem combinar resposta rápida com um banco largo ou sustentar um banco seletivo. A troca de macro usa a mesma interpolação de coeficientes da M1.
