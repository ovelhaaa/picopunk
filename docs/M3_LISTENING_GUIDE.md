# M3 · Guia de escuta

Ligue o engine, use o modulador de teste AM vowel / fricative e selecione Polyphonic synth. Use Carrier Solo para ouvir o material que chega à entrada Carrier. Escolha Vocoder para comparar a mesma frase articulada. Comece com volume baixo. Para voz ou guitarra ao vivo, habilite o monitor deliberadamente depois de selecionar o dispositivo e use fones.

| Proposta | Ponto de partida |
|---|---|
| Vocoder robótico | Analog Robot + Vintage, A2 ou C3, sustain alto e Velocity Amount baixo. Compare com Classic para ouvir mais definição de bandas. |
| Corais sintéticos | Velvet Choir + Classic, sétima aberta ou algumas notas dobradas em oitava. Pressione sustain e compare ataques do banco e do carrier. |
| Ambient | Spectral Pad + Precision, acordes de até quatro notas e Envelope Response Smooth. Ouça também em Vintage com o mesmo patch. |
| String ensemble | Vintage Strings + Vintage, tríades em inversões simples. Alterne Carrier Solo e Vocoder em frases longas. |
| Guitarra externa | External audio input + Talking Guitar. Use a voz no Modulator. Ajuste Carrier Input Gain enquanto acompanha o medidor. |
| Textura industrial | Industrial Buzz + Precision. Compare Noise Mix zero e moderado com igual modulação. Observe a presença de ruído após a frase. |
| Performance com uma tecla | Chord Assist Major 7, Fifth ou Diatonic triad. Experimente inversões e compare as notas com Chord Memory capturado. |
| Acordes sustentados | Drone com Velvet Choir ou sustain físico. Troque Vintage/Classic/Precision durante a frase e use Stop drone ao terminar. |

O A/B web conserva presets independentes do vocoder e usa medição de 3 s quando a rota é Vocoder e a portadora é repetível. Para um gesto musical com a mesma seed, consulte as versões originais em PCM de 24 bits e os pares compensados do laboratório offline. As versões compensadas usam um alvo comum de até −24 dBFS RMS, reduzido se necessário para manter todos os picos em até 0,75 da escala. Compare primeiro em volume equivalente e depois confira níveis e picos originais. A compensação nivela a energia média da passagem e preserva diferenças de ataque e crest factor.

```sh
make all
python3 tools/m3_lab.py fixtures build/m3-events
python3 tools/m3_analysis.py build/m3-listening
python3 tools/m3_lab.py render build/m3-events/progression.json build/m3-listening/progression.wav \
  --modulator build/m3-listening/sources/synthetic-speech.wav --synth-preset velvet-choir \
  --vocoder-preset french-robot --carrier-out build/m3-listening/progression-carrier.wav
```

A análise requer Python 3.9 ou posterior e NumPy. As pastas `original`, `matched`, `carrier`, `events` e `traces` permitem repetir a escuta, conferir a atividade e recriar cada portadora. As orientações acima são propostas de comparação. As tabelas documentam medições de sinais sintéticos.
