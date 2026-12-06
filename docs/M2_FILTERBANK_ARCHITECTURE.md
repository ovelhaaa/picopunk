# M2 · Arquitetura dos bancos

O layout descreve número de bandas, seções, centros, coeficientes iniciais e pesos. Ao inicializar uma instância, o núcleo prepara os três layouts para a taxa selecionada. Os estados de áudio pertencem a um único banco ativo. O limite de 20 bandas define a capacidade de armazenamento. O loop usa a contagem ativa e a segunda seção só roda no Precision. O worklet recebe centros, contagem e ordem da instância WASM.

| Voicing | Bandas | Ordem | Distribuição e largura |
|---|---:|---:|---|
| Classic | 20 | 2 | Bordas originais de 90 a 9.000 Hz, centro geométrico e Q da M1 |
| Vintage | 10 | 2 | Cada par de regiões Classic vira uma região com centro geométrico e Q 1,55 |
| Precision | 20 | 4 | Centros Classic com duas seções de pico unitário, Q de 0,65× e 0,80× o Q Classic |

Vintage conserva a extensão geométrica e usa uma atenuação de peso progressiva, chegando a 0,65 na banda superior. Ela atua nos ganhos do banco antes da síntese. Em Precision, a cascata reduz a banda passante efetiva. Os dois fatores de Q alargam as seções individuais para controlar esse estreitamento. As curvas e o atraso foram medidos nos coeficientes float usados em tempo real. [Análise](M2_VOICING_ANALYSIS.md)

Em A e B, o peso local resulta do inverso de `|Σ |Hⱼ(fₖ)| Hⱼ(fₖ)|` usando a resposta complexa efetiva de cada layout. Quando existe uma cascata, `H` é o produto das duas seções. A análise usa os mesmos coeficientes da síntese, e a calibração modela tons coincidentes e envelopes estáveis. Ela conserva pré-ênfase, modulação e a fase relativa dos filtros como partes do instrumento. Em L, o ganho original usa o denominador Classic e, nos outros layouts, uma ponderação conservadora ajustada à contagem. **Original Legacy** seleciona explicitamente Classic + L e os parâmetros originais. **M1 Reference** seleciona Classic + A com opções M2 neutras.

A troca de voicing pode receber novas solicitações em qualquer instante. A rampa linear wet reduz o banco corrente a zero em até 12 ms, carrega coeficientes já preparados, zera os estados espectrais, aquece o banco novo por 15 ms e sobe em 12 ms. A sequência nominal dura cerca de 39 ms e contém um mergulho audível de nível em uma nota sustentada. Uma troca pedida enquanto o ganho está em zero pode substituir o banco imediatamente. A proteção e o bypass permanecem depois do caminho wet. Não há interpolação de coeficientes entre topologias, heap nem processamento simultâneo de dois bancos. O pior custo de uma troca inclui as cópias dos arrays e a preparação dos alvos de envelope na chamada de controle. Os coeficientes de ataque e release ainda usam a rampa de 15 ms da M1.

Esse desenho permite usar o mesmo método de troca em plataformas embarcadas. A RAM adicional vem dos coeficientes previamente preparados e dos estados da segunda seção de Precision. O processamento mantém a mesma ordem de amostras para qualquer tamanho de bloco.
