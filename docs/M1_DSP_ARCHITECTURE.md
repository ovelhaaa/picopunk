# Arquitetura DSP M1

O núcleo C11 recebe blocos mono de tamanho variável com modulador e portadora de mesma extensão. A aplicação fornece os buffers e uma instância `Vocoder`. Os mesmos arquivos são compilados no nativo e WASM. O layout encapsula bordas e função de Q internamente. O único layout disponível conserva os 20 filtros do baseline.

## Caminhos de áudio

1. Os ganhos de entrada atuam antes da pré-ênfase e dos bancos. A análise usa ganho do modulador, HPF, pré-ênfase e detector por banda. A síntese filtra a portadora e, nas cinco últimas bandas, aplica a opção de sibilância.
2. Os pesos Legacy ou calibrados multiplicam os envelopes. Body, Presence e Air atuam sobre o ganho dessas bandas antes da suavização de 3 ms. As três curvas gaussianas têm centros em 220, 1.800 e 6.200 Hz e desvio de uma oitava em log₂(f). São interpoladas em amplitude em torno de 0 dB. A UI limita cada controle a ±6 dB no centro quando isolado. A sobreposição soma as contribuições e pode alterar a resposta produzida pela pré-ênfase. Com todos em 0 dB os pesos ficam inalterados.
3. A soma recebe Makeup Gain, ganho adaptativo se aplicável, o drive histórico de 0,8, HPF de 30 Hz e saturação wet. A seguir, Output Gain ajusta o nível wet depois da saturação. Isso permite usar Makeup para mudar o drive e Output para compensar o nível. Clean mantém o nível do caminho wet. Legacy Soft Clip usa a curva racional original.
4. A mistura soma wet e modulador original com coeficientes independentes. O bypass interpola da mistura ao modulador original. O caminho completamente seco preserva PCM válido na unidade e ignora ganhos do caminho wet. A proteção opcional pós-mistura limita a ±1. A saturação Legacy após a mistura do baseline foi movida para o wet, de modo que misturas com componente seca têm comportamento diferente.

## Automação e robustez

O alvo e o estado corrente dos controles são separados. Ganhos, tom, mix, bypass, pré-ênfase, sibilância, detectores, saturação, engine e coeficientes de ataque/release interpolam a cada sample com constante de 15 ms. O caminho L↔A varia os pesos e A↔B varia a correção adaptativa. Uma mudança direta L↔B percorre esse contínuo. Os bancos continuam processando durante bypass e durante a troca de engine. Os detectores de potência são calculados quando participam do mix. Ao reativar um detector totalmente desligado, o controle inicializa seus estados antigos para evitar que a medição anterior volte durante a rampa. O preço da separação dos estados é 20 acumuladores adicionais no modo RMS. `vocoder_reset` preserva alvos e seed, aplica os alvos imediatamente e zera os estados de sinal. Deve ser usado fora de transições audíveis.

`vocoder_init_checked` e a ponte WASM aceitam 32–96 kHz inclusive e rejeitam taxas inválidas. A API histórica `vocoder_init` usa 48 kHz como fallback explícito. A referência embarcada permanece 48 kHz. Setters históricos voltam a defaults para valores não finitos, e os novos ignoram comandos não finitos. PCM fora de ±64 ou não finito é tratado como amostra ausente. Em estados não finitos os biquads descartam a amostra e zeram seu estado. Estados recorrentes muito pequenos são zerados abaixo de `1e-30` para evitar denormals em caudas. O núcleo rejeita em compilação modos que desabilitam a semântica de `isfinite()`.

## Envelopes

O detector Rectified retém a assimetria original de ataque/release. RMS usa a mesma recorrência sobre o quadrado e extrai a raiz. É um seguidor de potência assimétrico. Os tempos especificados são constantes de polo, que diferem dos tempos de subida medidos em um tom filtrado. A redução de ripple do RMS veio com caudas mais longas.

Medição a 48 kHz, seno de amplitude 0,5 por 300 ms, amostragem a cada 0,5 ms. Referência de amplitude em regime nos 50 ms finais.

| Banda | Detector | Subida 10–90% ms | Subida do ganho ms | Caída 90–10% ms | Ripple pico a pico |
|---:|---|---:|---:|---:|---:|
| 0 | Rectified | 30,5 | 33,5 | 265,0 | 1,38% |
| 0 | RMS | 31,0 | 34,5 | 527,5 | 0,96% |
| 9 | Rectified | 16,5 | 18,0 | 191,0 | 0,25% |
| 9 | RMS | 15,0 | 17,0 | 381,5 | 0,17% |
| 19 | Rectified | 14,0 | 16,0 | 109,5 | 1,57% |
| 19 | RMS | 11,0 | 15,0 | 220,0 | 1,19% |

Na banda 0, o impulso unitário atingiu o pico após 8,5 ms em ambos os detectores. O burst de 5 ms atingiu o pico após 11 ms. Com 1/500 da amplitude do tom principal, os tempos e ripple variaram dentro da resolução da medição. Veja o [CSV de envelopes](measurements/envelopes.csv), com cenários 0 tom, 1 impulso, 2 burst e 3 tom fraco. Gere o traço completo com `build/optimized/envelopes`.

## Sibilância experimental

Banded usa a razão das bandas superiores, com transição cúbica entre 0,28 e 0,60, e potência alisada do modulador após o ganho de entrada (80 ms). A abertura absoluta começa em −40 dBFS RMS e completa em cerca de −30,46 dBFS RMS. A interpolação cúbica e a suavização de 15 ms evitam chaveamento binário. O controle Sibilance escala a injeção, limitada a 0,5 na amplitude de ruído antes de aplicar o envelope. Cada uma das cinco bandas filtra a mesma fonte branca determinística com seu próprio biquad. Os sinais são distintos por banda e podem permanecer correlacionados na sobreposição. O ruído é aditivo neste modo e permanece ativo com portadora silenciosa quando o modulador abre os dois limiares. Isso permite produzir fricativas mesmo durante pausas da portadora. Para silenciar esse caminho, ajuste Sibilance a zero.

## Web e ciclo de vida

A thread principal busca os arquivos e compila o módulo. O worklet instancia o módulo compilado, verifica os ponteiros e reserva uma única área de 3 × 256 floats. Processa quanta maiores em fatias e escreve a portadora diretamente no heap fixo. Array e views são pré-alocados, com telemetria copiada pela porta a cerca de 20 Hz. O controlador agrupa atualizações de parâmetros por quadro visual. A sessão mantém identidade própria para descartar respostas atrasadas, aborta fetches, libera dispositivos de mídia e fecha o contexto ao parar. O monitor começa desativado e é desarmado ao solicitar entrada ao vivo.
