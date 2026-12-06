# PicoPunk · Web DSP Laboratory

Vocoder digital de 20 bandas com núcleo C11 independente de plataforma e a mesma implementação executada em WebAssembly por um AudioWorklet. O RP2350 a 48 kHz continua como referência para qualificação embarcada futura.

- **L · Legacy** preserva o ganho e o caminho original totalmente wet como referência.
- **A · Calibrated Static** usa pesos de banda calculados a partir da resposta complexa dos filtros.
- **B · Adaptive Energy** usa Static com uma correção suave e limitada baseada na potência do modulador.

Os dois slots do laboratório alternam engines e oferecem compensação de RMS para escuta. Use modulador de teste, microfone ou arquivo local e portadora interna, arquivo independente ou dispositivo externo. O monitor de áudio começa desabilitado. **Use fones de ouvido ao ligar o monitor com entrada ao vivo.** [GitHub Pages](https://ovelhaaa.github.io/picopunk/)

## Desenvolvimento

Use um compilador C11, Make, Python 3, Emscripten 4.0.10 e Node 22 ou posterior. O CI usa o Node fornecido pelo SDK. As tarefas nativas usam apenas bibliotecas padrão. O gráfico opcional de filtros usa matplotlib.

```sh
make test all
bash build_wasm.sh optimized
make parity
bash tools/check_legacy.sh
python3 -m http.server 3000 --directory web
```

O script `check_legacy.sh` lê os arquivos do commit `3f54e35`. Em clones rasos, execute `git fetch --unshallow` ou aprofunde o clone até incluir esse commit antes de executar o script.

Abra `http://localhost:3000/`. A API de áudio exige um contexto seguro (localhost ou HTTPS). Para Windows, a partir de um terminal com `emcc` configurado, use `build_wasm.bat`. Para o perfil IEEE de referência, use `make PROFILE=reference test`, `bash build_wasm.sh reference` e `make PROFILE=reference parity`. O perfil otimizado mantém a semântica IEEE com `-O3 -flto -ffp-contract=off`. Os artefatos WASM são gerados pelo build.

```sh
make benchmark
python3 tools/lab.py compare build/measurements/listening
python3 tools/lab.py render mod.wav carrier.wav output.wav --engine B --seed 42 --metrics build/metrics.json
```

As taxas de 32, 44,1, 48 e 96 kHz foram verificadas. A inicialização verificada aceita taxas intermediárias em 32–96 kHz e rejeita valores fora da faixa. O caminho seco é transparente com a proteção de saída desligada, após a transição de bypass ou após Wet=0 e Dry=1 se estabilizarem.

## Documentação M1

- [Relatório e validação](docs/M1_REPORT.md)
- [Baseline](docs/M1_BASELINE.md) e [arquitetura DSP](docs/M1_DSP_ARCHITECTURE.md)
- [Calibração de ganho](docs/M1_GAIN_CALIBRATION.md) e [análise do banco](docs/M1_FILTER_ANALYSIS.md)
- [Benchmark](docs/M1_BENCHMARK.md) e [guia de escuta](docs/M1_LISTENING_GUIDE.md)
- [Roadmap](docs/ROADMAP.md)

## Licença

MIT License.
