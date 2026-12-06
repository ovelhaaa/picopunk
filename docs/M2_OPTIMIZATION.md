# M2 · Otimização

Centros, calibração, voicing tonal e coeficientes são calculados na inicialização. As trocas copiam apenas o banco escolhido. Os IIRs, os seguidores de envelope e a transição são executados à taxa de áudio. O contraste usa uma divisão por banda ativa e um denominador comum para normalização. Dynamics usa duas razões escalares. Não há FFT, `powf()` por banda por sample nem alocação dinâmica no núcleo. O compilador mantém checagens IEEE, com `-ffp-contract=off` e sem `-ffast-math`.

A segunda seção só roda no Precision. O ramo RMS evita raiz quadrada quando seu mix não está ativo. O processamento do shelf é evitado a 48 kHz, onde a resposta coincide com a FIR. O estimador rápido de articulação e seu filtro não rodam quando Articulation e Consonant Bypass estão desligados. O voicing tonal pula as multiplicações quando os três controles tonais estão em zero. A calibração complexa e o preparo de três layouts aumentam o custo de inicialização, fora do loop de processamento.

Modelei uma opção de control rate retendo os pesos de contraste entre atualizações, com a mesma trajetória de 20 envelopes e transientes de ataque idealizado. A métrica compara envelopes já ponderados à versão a 48 kHz.

| Taxa | Erro relativo RMS | Erro de pico do envelope |
|---:|---:|---:|
| 750 Hz | 2,49% | 0,113 |
| 1.500 Hz | 1,77% | 0,113 |
| 3.000 Hz | 1,24% | 0,113 |
| 48.000 Hz | 0% | 0 |

O teste é uma simulação do remapeamento, sem benchmark de CPU nem conclusão auditiva sobre as variantes de baixa taxa. O pior caso captura um ataque que cai logo após uma atualização. Manter a implementação por amostra preserva a normalização no transiente. O benchmark registra separadamente o custo dessa escolha. Uma futura variante em control rate pode comparar retenção mais interpolação, incluindo latência e erro de saída. [Dados](measurements/m2-control-rate.csv)
