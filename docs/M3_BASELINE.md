# M3.0 · Referência integrada

A M3 parte de `3f24f7a304ea706aa4cdf56e5497fd26d91cce30`, merge do [PR #3](https://github.com/ovelhaaa/picopunk/pull/3) e ponta de `origin/main` na verificação. O ajuste de interpolação Vintage está em `98a5a55` e as correções de revisão em `c71eafe`.

| Verificação na M2 integrada | Resultado |
|---|---|
| Suíte nativa e build `reference` e `optimized` | Passaram |
| Paridade M1 Native/WASM, ambos os perfis | Pico de erro máximo de 2,10 × 10⁻⁵ em 44,1 kHz |
| Paridade M2 Native/WASM, ambos os perfis | Erro zero nas quatro taxas verificadas |
| Legacy wet e Classic M1 automatizado | Iguais byte a byte nas quatro taxas |
| Worklet, renderer e ida e volta dos 12 presets M2 | Passaram |
| Interpolação de releases | `release_layout` verifica os alvos por banda e as trocas de layout |

Ambiente local Windows, Ryzen 7 7730U, GCC 14.2 MinGW e Emscripten 3.1.62. O WASM media 26.826 bytes em `reference` e 26.023 em `optimized`. Nos testes de paridade locais, o stdout binário dos emissores M2 foi habilitado por um include de compilação externo. Para o laboratório M2, o caminho do renderer foi resolvido com a extensão `.exe`.

Os comentários de revisão foram conferidos contra o merge. O release usa o número de bandas ativas, as edições cancelam a captura do slot e o importador rejeita conclusões obsoletas. A validação dos presets e o script de medição contêm as correções indicadas.

A tabela histórica de escuta M2 antecede `98a5a55`. A [repetição das linhas Vintage](measurements/m3-baseline-vintage-listening.csv) usa o merge acima, 48 kHz, seed 305419896, perfis otimizados, fixtures M2 e tempos padrão de 3/120/50 ms. Na fixture de vogais, o RMS de saída passou de 0,013221 para 0,012998. Os filtros e suas frequências centrais independem dos releases. O [benchmark M2 no mesmo host](measurements/m3-baseline-benchmark.csv) registra as distribuições por tamanho de bloco para comparação com a M3.
