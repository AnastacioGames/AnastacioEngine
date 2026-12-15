# AnastacioEngine 0.7.4

Versão de refinamento da 0.7.3: prévia de ambiente HDRI na 3D View, Logic Tree e UI Tree com vista em camadas,
materiais e presets de shader refeitos, ferramentas de depuração do jogo e muita limpeza na referência Python.

## Novidades

### 3D View e editores

- **Prévia de ambiente (HDRI):** fundos de jogo, imagem própria e **Use in Game**.
- **Cena explodida** por sistema (colisão, occluders, probes, LOD e luzes), com a geometria guardada na GPU.
- **Quick Material:** Matcap com oito amostras, editável (tinta, matiz, saturação, brilho e imagem própria).
- **Material:** seletor Classic/PBR fora do box; presets de shader e materiais prontos refeitos, com amostras novas.
- **Editor de nós:** tipo de árvore (Shader, Compositing, Logic, UI) em dropdown com ícones planos; o menu **GLSL Library** passa a usar várias colunas e cabe na tela.
- **Editor de nós:** barra flutuante em cápsula com selo colorido por categoria e peças do HUD na faixa de presets.
- **Logic Tree:** vista em camadas (Sensors, Controllers, Actuators), gravador com linha do tempo, contagem de
  disparos, destaque do que nunca disparou e rastro nos fios usados há pouco.
- **UI Tree:** Layers View em 3D (separação Diagonal, Horizontal ou Vertical), profundidade por tela, entrada em
  camadas no jogo, fonte TTF e ajuste de imagem.
- **Logic Editor:** cabeçalho reorganizado (árvore, Convert to Python, realce e cor).
- **Scene Doctor:** avisa ao abrir arquivo de engine antiga ou mais nova, com regras de Auto Static Batch, cápsula e
  Fixed Timestep.
- **Compatibilidade:** religa bibliotecas perdidas e mostra um relatório ao abrir o arquivo.
- **Controle por IA:** começa liberado, com Python livre, Desfazer IA e cópia de segurança.

### Jogo e depuração

- **Frame X-ray** e painel **Frame times** (CPU e GPU por estágio) no overlay de debug.
- `KX_GameObject`: `useLightFlash`, `flashStrength` e `flashDuration` em Python.
- Standalone Player imprime direto no console, como na Range (Windows).
- Web: cache das consultas de estado GL (fim das microtravadas no Firefox) e ritmo escolhido pela taxa da tela.

### Referência Python

- Páginas das 17 classes que faltavam, atuadores, sensores, `KX_GameObject`, `KX_Camera` e `KX_Scene` documentados,
  autocompletar regenerado e conferência da referência contra os bindings C++.
- Traduções (pt_BR, es, ru) das janelas próprias da engine, MeasureIt, Node Wrangler e importadores/exportadores.

## Correções

- Crash ao sair de cena com texto bitmap replicado.
- Shape key com valor salvo vale no carregamento, no `addObject` e na troca de malha.
- Nó Mapping de arquivos antigos mantém Location, Rotation e Scale.
- Partículas GPU voltam a obedecer `particles.enabled`.
- Export: removida a opção inerte "Overwrite 'lib' folder".
- Pilotos sem rosto manchado e com pescoço e maxilar suaves.
- Painel de easing do pincel não dá mais erro de Python.

## Downloads

- Windows: `AnastacioEngine-0.7.4-windows-x64.zip`
- Linux: `AnastacioEngine-0.7.4-linux-x86_64.tar.xz` (Ubuntu 22.04 ou mais novo; inclui o runtime Web)

Use **Export to Desktop** no editor para exportar jogos. Confira os arquivos com `SHA256SUMS.txt`.
