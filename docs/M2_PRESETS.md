# M2 · Presets

O catálogo [presets.json](../web/presets.json) é a fonte usada pelo web e pelo CLI. Cada entrada inclui descrição, fontes recomendadas, posição nominal dos ganhos, orientação de escuta e os 27 campos numéricos de DSP. Os slots A e B guardam configurações independentes. Selecionar um preset substitui só o slot selecionado. Editar ganho, dinâmica, voicing ou outro parâmetro invalida a captura desse slot. Trocar uma fonte compartilhada invalida ambas.

| Preset | Proposta |
|---|---|
| Robot 1978 | Vintage, fala seca e ataques curtos |
| Velvet Choir | Vintage, RMS e sustentação para acorde |
| French Robot | Precision, contraste leve e articulação |
| Ghost Transmission | Vintage difuso com release longo |
| Talking Guitar | Classic, shelf e passagem de consoantes |
| Alien Radio | Precision, médios altos e contraste marcado |
| Percussive Spectra | Macro rápido para transientes rítmicos |
| Industrial Machine | Precision, expansão e contraste alto |
| Clean Speech | Classic, wet limpo e articulação moderada |
| Vintage Ensemble | Vintage, RMS e corpo |
| M1 Reference | Classic + A com os parâmetros da M1 |
| Original Legacy | Classic + L wet com ganho histórico |

O formato de troca é um objeto `version: 1` com `settings` completo, em unidades da interface. Ganhos e voicing tonal usam dB, tempos usam milissegundos e menus são armazenados por seu valor numérico. A importação verifica a versão, as chaves e a faixa ou o passo de cada controle. Microfone, arquivos, dispositivo, frequência e forma da portadora ficam fora do preset. O laboratório mostra **Modified** quando uma configuração de fábrica foi editada, e **Reset** recupera seus valores.

```sh
make all
python3 tools/lab.py render voice.wav carrier.wav out.wav --preset talking-guitar --trace out.csv
python3 tools/lab.py render voice.wav carrier.wav out.wav --preset picopunk-preset.json --metrics out.json
```

Use `--engine`, `--voicing`, `--times` e `--param NAME=VALUE` para substituir campos na renderização. `--times` recebe ataque, release grave e release agudo em milissegundos. `--param` recebe diretamente valores nativos do renderer (não as unidades em dB do preset) e pode ser repetido; os overrides são aplicados depois do preset.

| Parâmetros nativos | Unidade / conversão |
|---|---|
| `mod_gain`, `carrier_gain`, `makeup`, `output_gain` | Ganho linear: `10^(dB/20)`, correspondente a `mod-gain`, `car-gain`, `makeup`, `output` no preset |
| `body`, `presence`, `air` | Coeficiente tonal: `10^(dB/20) - 1` |
| `legacy_drive` | Ganho linear histórico pré-saturação, sem campo equivalente no preset |
| `rms`, `soft_clip`, `bypass`, `protection`, `preemphasis_shelf` | 0 ou 1; correspondem a `detector`, `saturation`, `bypass`, `protection`, `pre-filter` |
| `banded_noise`, `articulation` | 0 ou 1; para `noise-mode` 0 ambos são 0, para 1 somente `banded_noise=1`, para 2 somente `articulation=1` |
| `noise_amount`, `contrast`, `dynamics`, `consonant_bypass`, `envelope_response` | Valores diretos de `noise-amount`, `contrast`, `dynamics`, `consonant`, `response` |
| `wet`, `dry`, `sibilance`, `preemphasis` | Valores diretos dos respectivos campos `slider-*` (`slider-preemph` para pré-ênfase) |

Por exemplo, `--param body=1` usa o coeficiente nativo 1 (ganho 2× no centro da curva tonal, aproximadamente +6,02 dB), enquanto `body: 1` no preset representa +1 dB e equivale a `--param body=0.1220184543`. Engine e voicing são selecionados por `--engine L/A/B` e `--voicing classic/vintage/precision`, não por `--param`.

Presets M2 não requerem sintetizador polifônico. Use portadora de acordes gravada ou sintética carregada como arquivo.
