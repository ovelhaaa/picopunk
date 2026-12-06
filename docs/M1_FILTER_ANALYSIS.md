# Banco de filtros M1

Os 20 centros são médias geométricas das bordas originais. Os coeficientes de análise e síntese de cada banda são idênticos. No caminho de análise, o HPF e a pré-ênfase modificam a resposta imediatamente antes do banco. Na síntese, a ponderação de cada banda varia com o modulador. O atraso de grupo de um filtro linear local é uma propriedade diferente do atraso dinâmico do vocoder.

## Medições separadas

`tools/filters.c` avalia a resposta complexa dos coeficientes float com aritmética double em 1.401 frequências logarítmicas entre 40 Hz e 0,49×Fs. A largura efetiva usa os pontos amostrados acima de −3 dB. O atraso de grupo usa a derivada numérica da fase. O passo da malha torna a largura uma estimativa.

1. **Análise.** Curvas por banda incluem HPF de 70 Hz e a pré-ênfase padrão. O agregado da coluna `analysis_gain` é a raiz da soma das magnitudes ao quadrado (RSS). A 48 kHz, o atraso de análise é cerca de 11,28 ms no primeiro centro e 0,148 ms no último, antes do envelope.
2. **Síntese.** Curvas unitárias dos biquads antes da ponderação. O RSS de síntese descreve energia distribuída entre bandas para uma mesma frequência. A 48 kHz, o RSS nos centros extremos é 1,215 e 1,156. Os picos medidos próximos dos 20 centros ficaram a menos de 0,001 em amplitude da unidade.
3. **Condição controlada.** O agregado das colunas `static_weight` e `legacy_weight` estima `|Σ wₖ Hₖ |Aₖ||`, em que `Aₖ` inclui HPF/pré-ênfase e `Hₖ` é complexo. Assume tons coincidentes e envelopes de magnitude em regime, sem sibilância, saturação ou ganho de saída. Os renders de seno em [calibração](M1_GAIN_CALIBRATION.md) medem a resposta real sob outra condição definida. O vocoder é não linear e variante no tempo. Cada curva responde a uma pergunta diferente.

| Fs | Largura a ~101 Hz | Largura a ~8.022 Hz | Atraso síntese ~101 Hz | Atraso síntese ~8.022 Hz |
|---:|---:|---:|---:|---:|
| 32.000 | 33,2 Hz | 1.670 Hz | 9,46 ms | 0,187 ms |
| 44.100 | 33,2 Hz | 2.051 Hz | 9,46 ms | 0,149 ms |
| 48.000 | 33,2 Hz | 2.191 Hz | 9,47 ms | 0,144 ms |
| 96.000 | 32,7 Hz | 2.478 Hz | 9,47 ms | 0,125 ms |

A largura de graves permaneceu próxima entre taxas. A quantização float e o espaçamento da varredura contribuem para a variação residual. O estreitamento de agudos a 32 kHz decorre da discretização próxima de Nyquist. A pré-ênfase de um sample também muda sua inclinação em Hz com Fs. No último centro, o modelo Static passa de 1,215 a 32 kHz para 0,520 a 96 kHz com a pré-ênfase padrão. Isso é uma diferença tonal entre taxas mesmo com a calibração.

Nos pontos geométricos entre centros vizinhos a 48 kHz, o agregado Static ficou entre 0,223 e 0,626 (−13,0 a −4,1 dB) com a pré-ênfase ativa. Os intervalos mais baixos têm atenuação maior. A 70 Hz e 12 kHz o modelo ficou em −27,0 e −17,7 dB, respectivamente. Os pesos compensam a contribuição efetiva da região em torno dos centros. A cobertura de bordas e a ondulação entre bandas permanecem características do layout original.

[32 kHz](measurements/filter-centers-32000.csv) · [44,1 kHz](measurements/filter-centers-44100.csv) · [48 kHz](measurements/filter-centers-48000.csv) · [96 kHz](measurements/filter-centers-96000.csv)

```sh
make all
mkdir -p build/measurements
for rate in 32000 44100 48000 96000; do
  build/optimized/filters "$rate" > "build/measurements/filters-$rate.csv"
done
# O gráfico requer matplotlib. Os CSVs são produzidos sem bibliotecas Python.
python tools/plot_filters.py build/measurements/filters-48000.csv build/measurements/filters-48000.png
```
