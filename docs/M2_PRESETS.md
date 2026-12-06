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

Use `--engine`, `--voicing`, `--times` e `--param NAME=VALUE` para substituir campos na renderização. Presets M2 não requerem sintetizador polifônico. Use portadora de acordes gravada ou sintética carregada como arquivo.
