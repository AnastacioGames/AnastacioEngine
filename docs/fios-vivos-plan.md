# Fios de lógica vivos: plano

Estado: fase 1 implementada e testada no editor, aceita. Fase 2 (rastro) aceita. Fase 3 (gravador) aceita.

## O que já existe

- Highlight Active no Logic Editor e na Logic Tree: brick aceso, fio aceso e um pulso correndo até a ação.
- Apagamento suave de 0,4 s, também na vista em camadas da Logic Tree.
- Só no jogo embutido (tecla P).

## O que falta

Um pulso rápido (colisão, tecla) some em menos de meio segundo. Depois do jogo não sobra nada: não dá para
saber o que disparou, quantas vezes, em que ordem, nem o que nunca disparou.

## Fases

Cada uma liga e desliga, e é entregue e aceita antes da seguinte.

### 1. Contagem e "nunca disparou"
- `wm_event_system.c`: além da hora do último pulso, contar cada vez que o brick acende.
- A contagem continua depois de sair do jogo, até o próximo início, abrir outro arquivo ou desfazer.
- Sensor conta as vezes que passou a positivo: um Always com pulso fica positivo o tempo todo e conta 1,
  enquanto o atuador ligado a ele conta cada execução.
- Só conta com o Logic Editor ou a Logic Tree visível durante o jogo (mesma regra do Highlight Active).
- Logic Tree: selo `×12` no nó; nós e fios que nunca dispararam ficam apagados.

### 2. Rastro
- Fio usado há pouco guarda um brilho fraco que some em alguns segundos.
- Várias contas de luz no lugar de um ponto, mais juntas quanto mais frequente o disparo.
- Só Python (`range_logic_tree.py`).

### 3. Gravador
- O motor guarda (instante, brick) a cada vez que um brick acende, num buffer circular (cerca de 60 s).
- Ao sair do jogo, a Logic Tree mostra uma linha do tempo: arrastar ou tocar em câmera lenta, e os fios
  acendem como no momento gravado.
- Botões "anterior" e "próximo" disparo do nó selecionado.

## Cuidados

- A chave é o ponteiro do brick: apagar brick ou desfazer depois do jogo precisa descartar a gravação.
- Objetos criados em jogo usam os mesmos bricks do original: as contagens somam.
- Desligado, o custo deve ser zero; ligado, medir com muitos sensores em pulso.
- Textos novos em en, pt_BR, es e ru.
- Mudança em C: recompilar editor e player (stubs) e conferir o build Web.

## Fora deste plano

Jogo no player separado (Alt+P): exigiria comunicação entre processos.

## Testes

Cena controlada com um sensor de tecla, um de colisão e um nó que nunca dispara; `controle.py` invisível,
conferindo contagens e capturas.
