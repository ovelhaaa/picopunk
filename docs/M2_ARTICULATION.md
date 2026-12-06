# M2 · Articulação voiced/unvoiced

Legacy e Banded continuam selecionáveis. Articulation combina potência rápida de 3 ms, potência lenta de 65 ms, energia na via passa-banda de 4,6 kHz (Q 0,72) e fração das bandas superiores do banco. O gate absoluto faz a transição entre potência 0,00016 e 0,001, cerca de −38 a −30 dBFS RMS no modulador após ganho e HPF. O componente de ataque considera a relação rápida/lenta e exige conteúdo na faixa de consoantes. O componente sustentado combina a fração de energia passa-banda e das bandas superiores. A saída do detector passa por subida de 3 ms e descida de 30 ms. A decisão é contínua, com estado de release. A inspeção dos envelopes e a estimativa do fundo usam operações escalares em C.

A via de ruído usa filtros próprios nas bandas superiores e o controle **Noise amount**. **Sibilance** controla a injeção produzida pelo detector. Consonant Bypass escolhe Off, Natural (0,45) ou Enhanced (1,0). Adiciona uma fração limitada do passa-banda da voz ao wet após saturação e antes de trim, mix e proteção. O gate dedicado é o mesmo de Articulation, inclusive quando o ruído estiver em Legacy ou Banded. O filtro atua após o HPF da voz, antes da pré-ênfase. Presence e Air atuam sobre a ressíntese, então podem aumentar a contribuição relativa do vocoder na região compartilhada. Em Wet=0 ou bypass total a via de consoantes não entra na saída.

## Medições de atividade

Abaixo, a atividade está em escala interna 0–1. Os modos têm curvas diferentes. As comparações de nível e forma temporal complementam a telemetria. O primeiro frame acima de 0,1 é observado a cada bloco offline de 256 amostras, aproximadamente 5,33 ms.

| Fixture, Classic A | Legacy pico | Banded pico | Articulation pico |
|---|---:|---:|---:|
| Vogais | 0,007 | 0,000 | 0,094 |
| Fricativa | 1,000 | 1,000 | 0,382 |
| Plosiva | 1,000 | 1,000 | 0,361 |
| Fala sintética em sílabas | 0,998 | 0,986 | 0,346 |
| Ruído de fundo controlado | 1,000 | 0,000 | 0,000 |

Na fricativa, Articulation ultrapassou 0,1 em 282,7 ms, Banded em 298,7 ms e Legacy em 256,0 ms. O ruído começa a 250 ms e cresce suavemente na fixture. Na plosiva, os três passaram de 0,1 no primeiro bloco. Em Articulation, Consonant Bypass Natural elevou a plosiva de −69,50 para −67,24 dBFS RMS e alterou o pico de −44,26 para −41,36 dBFS. A combinação deixou o pico dentro dos primeiros 7 ms. O ruído de fundo nominal permaneceu em −93,43 dBFS de saída para Banded, Articulation e Articulation + Natural, sem ativação do detector. A vogal de teste teve saída de −41,18 dBFS RMS em todos esses modos. A mesma via de gate pode ser sua principal limitação em sussurros abaixo do limiar. Os dados não estabelecem inteligibilidade, preferência ou ausência de pumping em voz real. [Resultados por fixture](measurements/m2-listening.csv)

## Pré-ênfase entre taxas

A opção Legacy usa `x[n]−a x[n−1]`. A alternativa implementa o shelf `(1+a)x−2a LP(x)`, com passa-baixa bilinear de polo analógico em `48000/π` Hz, aproximadamente 15,28 kHz. Em `a=0,7`, o zero é aproximadamente 2,70 kHz. Os ganhos de graves e agudos extremos são −10,46 e +4,61 dB. A 48 kHz, o polo digital vira zero, a média de duas amostras reproduz a FIR e o código executa a mesma expressão Legacy. A resposta analítica a 48 kHz é −9,91 dB em 1 kHz, −5,57 em 4 kHz e −1,02 em 8 kHz.

Entre 32, 44,1, 48 e 96 kHz, a amplitude em 4 kHz variou 5,60 dB com Legacy e aproximadamente 0,26 dB com shelf. Em 8 kHz, 7,30 dB e 1,24 dB, respectivamente. A 12 kHz há mais warping perto de Nyquist. A calibração do banco continua calculada sobre seus filtros e não aplica uma compensação inversa redundante à pré-ênfase. A alternativa usa um polo escalar e aproveita o atraso já existente. [Respostas](measurements/m2-preemphasis.csv)
