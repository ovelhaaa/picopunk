# M3 · Presets

Os 12 patches de portadora saem de [carrier_presets.c](../src/dsp/carrier_presets.c). `m3_synth catalog` gera [carrier-presets.json](../web/carrier-presets.json), validado contra o executável na suíte. Cada entrada inclui todos os parâmetros, intenção, voicings, indicação de uso e ganho. A interface mostra a polifonia do patch e o número estimado de osciladores por nota.

| Portadora | Uso inicial | Vozes recomendadas |
|---|---|---:|
| Analog Robot | Saw, fala articulada e registro grave | 8 |
| Warm Ensemble | Saw e triangle em tríades abertas | 6 |
| Velvet Choir | Sétimas sustentadas e brilho moderado | 6 |
| French Electro | Saw e pulse em frases rítmicas | 8 |
| Glass Voices | Triangle e sine em registros separados | 8 |
| Hollow Machine | Pulse estreita com apoio de sine | 8 |
| Industrial Buzz | Quinta com detune e ruído | 4 |
| Vintage Strings | Saw em oitavas e release longo | 6 |
| Subharmonic Robot | Apoio de pulse uma oitava abaixo | 8 |
| Spectral Pad | Ataque lento e Supersaw em acordes espaçados | 4 |
| Noise Choir | Portadora tonal com camada de ruído suavizado | 6 |
| Precision Carrier | Saw, pulse de oitava e um pouco de ruído | 8 |

Carrier preset seleciona um patch da síntese. Vocoder preset continua salvando os controles do slot A/B ativo no formato M2 versão 1. Performance preset combina deliberadamente os dois com modo, tipo de acorde, inversão, tonalidade, escala e memória. A página oferece três combinações de fábrica e exporta o formato completo.

```json
{
  "kind": "picopunk-performance",
  "version": 1,
  "synth": { "parameters": [] },
  "vocoder": { "version": 1, "settings": {} },
  "performance": {
    "mode": 2, "chord": 0, "inversion": 0, "scale": 0, "key": 0,
    "memory": [0, 4, 7, 11, -1, -1, -1, -1]
  }
}
```

O exemplo abrevia os 27 parâmetros de síntese e as configurações completas do vocoder. A importação exige ambos, valida versão, campos, faixas, opções discretas e intervalos ordenados. Uma leitura pendente perde a validade quando o usuário troca de slot, escolhe um preset posterior ou edita parâmetros relevantes. A exportação contém configurações musicais e exclui permissões, streams, dispositivos e o estado do monitor.
