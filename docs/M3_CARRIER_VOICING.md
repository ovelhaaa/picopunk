# M3 · Portadoras e voicings

A matriz usa a fixture `synthetic-speech.wav` da M2 a 48 kHz com ganho de modulação de −12, 0 e +12 dB. O vocoder usa Static, tempos 3/120/50 ms, Articulation e sibilância 0,4. As portadoras C cobrem sine, triangle, pulse, saw, dual saw, saw + pulse, ensemble, supersaw, saw + noise e acordes em duas oitavas. A guitarra sintética da M2 serve de referência externa.

O [CSV por render](measurements/m3-voicings.csv) inclui RMS, pico, crest factor, headroom, atividade e trim. O [CSV por banda](measurements/m3-carrier-bands.csv) aplica a magnitude medida de cada filtro à potência espectral da portadora em uma janela Hann de 1 s. Uma banda é marcada como pouco excitada quando fica abaixo de −30 dB em relação à banda de maior potência da mesma passagem. A métrica relativa descreve cobertura e a coluna `band_peak_rms` ancora a escala absoluta.

| Portadora a 0 dB | Bandas Precision pouco excitadas | RMS de saída Precision |
|---|---:|---:|
| Sine | 15/20 | 0,000342 |
| Triangle | 12/20 | 0,000296 |
| Saw | 0/20 | 0,000375 |
| Dual Saw | 0/20 | 0,000275 |
| Ensemble | 0/20 | 0,000428 |
| Supersaw | 0/20 | 0,000402 |
| Acorde de saw grave | 0/20 | 0,000714 |
| Mesmo acorde uma oitava acima | 0/20 | 0,000993 |
| Guitarra sintética M2 | 7/20 | 0,001400 |

O acorde agudo saiu cerca de 8,5 dB acima da saw de uma nota em Precision. Seu RMS de entrada também foi cerca de 6 dB maior. Ensemble e Supersaw ampliaram a distribuição harmônica, mas ficaram abaixo do acorde simples nessa fixture. A guitarra teve maior saída apesar de mais bandas fracas. Nível de entrada, coincidência dos parciais com as bandas e conteúdo do modulador influenciam a comparação.

A atividade da articulação na condição nominal foi igual entre portadoras para o mesmo modulador, com pico de aproximadamente 0,346. Isso acompanha o detector, que analisa o modulador. O ruído na portadora pode mudar o sinal wet mesmo com a mesma atividade. A potência projetada por banda descreve excitação estacionária, enquanto os arquivos wet incluem dinâmica, ruído, transientes e fase. A seleção musical depende de escuta.
