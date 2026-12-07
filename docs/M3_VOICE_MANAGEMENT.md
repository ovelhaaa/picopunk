# M3 · Vozes e envelopes

Cada slot guarda uma voz audível e, durante substituição, uma única nota pendente. A seleção usa primeiro slots livres, então a menor amplitude entre as vozes em release e, por fim, a alocação mais antiga. Empates permanecem estáveis. Slots em substituição são ordenados pela idade da nota pendente. A voz que sai sofre fade de 3 ms e a entrante começa com o ADSR em zero. Um Note Off pode cancelar a substituição antes que a nota comece. Diminuir a polifonia encerra os slots acima do novo limite com o mesmo fade.

O ADSR tem rampa linear em amplitude e fase Q64 para preservar os tempos de estágios longos. Attack vai de zero ao pico, Decay chega ao nível de sustain e Release parte do nível atual. Os tempos podem mudar durante um estágio e passam a controlar o incremento da fase. O piso do ataque e do release é 1 ms. Velocity Amount interpola entre ganho constante e ganho proporcional a velocity/127. Pitch Bend atualiza alvos por canal e os incrementos se aproximam deles em 8 ms.

O proprietário de uma nota é o par canal/ID. Em performance, o ID deriva da raiz e da posição no acorde. Um Note On repetido na mesma tecla e canal substitui o acionamento anterior. Um Note Off fecha todos os membros dessa raiz. Raízes diferentes podem compartilhar um pitch e manter gates independentes. O teclado virtual usa o canal interno 16, além dos 16 canais MIDI numerados internamente de 0 a 15.

CC64 prolonga notas cujo gate foi fechado no canal. All Notes Off fecha gates e respeita o pedal. All Sound Off encerra as vozes e controladores do canal imediatamente. Panic global limpa também fila, captura em curso, memória dos filtros e estados do teclado. A estrutura intervalar salva e o patch continuam disponíveis para retomar a execução.

| Modo | Limite sustentado | Camadas por nota | Osciladores sustentados |
|---|---:|---:|---:|
| Dual | 8 | 2 | 16 |
| Ensemble | 6 | 3 | 18 |
| Supersaw | 4 | 4 | 16 |

O limite de polifonia escolhido pode reduzir esses valores. Camadas com nível zero deixam de gerar amostras. Uma troca de unison pode usar até 32 acumuladores entre as oito vozes durante o fade. A substituição reaproveita o slot em vez de renderizar outra voz em paralelo.
