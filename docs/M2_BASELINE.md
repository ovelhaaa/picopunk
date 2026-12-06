# M2.0 · Baseline integrado

A M2 parte de `6d70fb53d21c110e77bfe788bfa14f5213ea64d7`, merge do PR #2 em `main`. O último commit individual da M1 era `410c562`. Consultei os 14 comentários inline, dos quais sete ainda tinham âncora de linha na API. Os sete apontavam para correções já presentes no merge, incluindo o estado RMS, o release de 96 kHz, o fallback de taxa, a validação do renderer e a documentação.

Antes de editar o núcleo, executei os dois perfis nativos e WASM, a comparação Legacy e o teste do worklet. Todos passaram. O maior erro de pico nativo/WASM da M1 foi 1,42×10⁻⁵. O WASM otimizado media 21.772 bytes e a instância DSP, 2.692 bytes. Reexecutei o benchmark e o comparador WAV no mesmo host, com GCC 14.2 e Emscripten 4.0.10. O baseline de ganho continua disponível nos [dados da M1](M1_GAIN_CALIBRATION.md).

`bash tools/check_m2_reference.sh` compila o teste e núcleo desse merge com o mesmo compilador usado para compilar a M2. Compara 16.384 frames de automação por taxa. O teste Legacy original continua comparando mais dois segundos de AM/saw em cada taxa. Os arquivos de referência das quatro taxas e a reprodução das fixtures M1 acompanham o pacote de avaliação M2. Para regenerar a M1, use um checkout desse merge e `make test all`, `make parity`, `bash tools/check_legacy.sh` e `python3 tools/lab.py compare build/m2-baseline/listening`.

Os testes M2 verificam reativação de RMS, Banded, Adaptive e Articulation tanto após uma interrupção de 2,5 ms como após silêncio prolongado com portadora ativa. O teste exige saída de qualquer amostra abaixo de 10⁻⁶ na reativação após silêncio e verifica a continuidade local no retorno rápido. A cauda legítima permanece durante o crossfade. O estado volta a repouso quando o detector desliga por completo.
