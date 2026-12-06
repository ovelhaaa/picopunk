# M2 · Medições de voicing

A sonda `m2_measure filters` varre cada banda dos coeficientes de produção. A cobertura mede o filtro mais forte em cada ponto. A sobreposição mede o filtro mais forte no ponto geométrico entre dois centros. Isso descreve os bancos. A saída musical é medida separadamente com modulador e portadora, já que o vocoder é não linear e variante no tempo.

## Comparação a 48 kHz

| Layout | Centro mais perto de 1 kHz | BW −3 dB | Atraso no centro | Rejeição em metade do centro | Amplitude média nos pontos intermediários |
|---|---:|---:|---:|---:|---:|
| Vintage | 1.133 Hz | 721 Hz | 0,44 ms | −8,1 dB | 0,809 |
| Classic | 1.010 Hz | 242 Hz | 1,28 ms | −15,8 dB | 0,756 |
| Precision | 1.010 Hz | 211 Hz | 1,85 ms | −26,1 dB | 0,716 |

Os três filtros ficaram próximos de ganho unitário no centro. Entre 150 Hz e 7 kHz, o menor valor do filtro mais forte foi 0,785 em Vintage, 0,692 em Classic e 0,635 em Precision. Vintage foi escolhido com 10 bandas porque a fusão de pares do layout original preserva a extensão e a medição confirma a maior cobertura entre centros com metade dos pares de filtros. Precision reduz vazamento fora da região, à custa de menor cobertura entre centros e mais atraso no centro. Em Classic e Precision a comparação nesse ponto usa o mesmo centro. [Bandas e calibração](measurements/m2-filter-summary.csv) · [Cobertura](measurements/m2-coverage.csv)

A tabela de saída usa Engine A, Rectified, timbre neutro e sibilância Legacy. RMS pré-quantização em dBFS.

| Fixture | Vintage | Classic | Precision |
|---|---:|---:|---:|
| Vogais sustentadas | −37,57 | −41,18 | −49,55 |
| Fala sintética em sílabas | −42,75 | −44,65 | −48,13 |
| Fala Flite com portadora de guitarra sintética | −39,55 | −41,83 | −45,05 |

Na fala Flite os crest factors foram 5,01, 6,36 e 10,36, respectivamente. No impulso a 500 ms, o maior pico da saída ocorreu entre 17,0 e 27,5 ms depois do impulso, com Vintage no valor mais longo. Esses picos também refletem o macro Vintage, o envelope e a fase da portadora, além do atraso dos biquads. O pacote exporta a saída impulsiva, os CSVs por bloco e a varredura completa. [RMS, crest factor e transientes](measurements/m2-listening.csv)

## Gain staging

Classic + A é o padrão do laboratório M2. Com a fala sintética em sílabas, A deu −44,65 dBFS RMS e B −43,79, ante −69,57 em L. A configuração móvel de referência mantém os ganhos eletrônicos da M1. O Precision pode entregar menos energia RMS dependendo do alinhamento entre a portadora e as bandas. Na mesma fala sintetizada, com RMS, Contrast e Articulation, aumentar simultaneamente as duas entradas em 12 dB empurrou o pico Classic para −5,33 dBFS. O stress deliberado com ganho extremo usa proteção habilitada e está separado dos resultados nominais.

Para configurar microfone e line input, comece com −20 a −12 dBFS RMS por entrada no medidor pré-DSP, com picos confortavelmente abaixo de −6 dBFS. Ajuste o nível da fonte ou o ganho de captura da interface para alcançar essa faixa sem clipping na captura. Em seguida, ajuste separadamente Modulator Input Gain e Carrier Input Gain para calibrar o processamento: esses trims atuam dentro do DSP, não alteram os medidores pré-DSP e não evitam clipping ocorrido na captura. Ajuste Makeup ouvindo a saturação e Output Gain para comparação. Ambos ficam em 0 dB nos presets de referência. Makeup aceita até 8× na API (o laboratório limita a +18 dB). Em Clean, habilite proteção para testes extremos, pois o estágio wet pode exceder full scale. O ganho nominal e o headroom variam com nível, configuração e portadora. Os CSVs incluem sweeps dos inputs, ajustes intermediários e picos observados. [Dados de ganho](measurements/m2-listening.csv)
