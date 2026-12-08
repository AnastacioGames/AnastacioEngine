# AnastacioEngine 0.7.3

Versão com janelas de export passo a passo (Desktop, Web e Android), prévia do jogo na 3D View, materiais PBR e
Classic na mesma cena, Impostor de Caixa, física com campos de força e uma 3D View bem mais rápida.

## Novidades

### Export

- **Export to Desktop:** janela dentro do editor que substitui o painel RangeArmor.
- **Export to Web e Android** em passos, com prévia dos controles de toque e idiomas PT/EN/ES.
- Web: ZIP pronto para o itch.io, tela de carregamento personalizável, editor visual dos controles de toque e teste
  no celular pela rede local.
- O editor e o relatório avisam o que fica desligado ou diferente na Web e no Android.

### Prévia na 3D View

- Sem apertar P: lente da câmera, DOF, motion blur, TAA, SSGI, Compositing, Custom 2D Filters, partículas, reflexo
  em tempo real, Probe Volume, lightmap, LOD/HLOD, HUD da UI Tree com Minimap e Video Player.
- HUDs de câmera, luz e empty direto na 3D View.

### Gráficos

- **PBR e Classic juntos:** escolha por material, com SSGI, Probe Volume e lightmap em cena Classic.
- **Impostor de Caixa:** objeto distante num card com volume, luz, sombra e normal map, usado como nível de LOD.
- **Coordenada Interior** (interior mapping) para janelas de prédios, com Bake Room.
- **Tessellation** de material, também na 3D View.
- **Grama e partículas:** Build Grass em células e partículas Hair de objeto no jogo.
- Texture Array no GLSL Script, Depth Pre-Pass opcional, perfil de material Simple e presets de Color Grading.

### Física, lógica e jogo

- **Campos de força no jogo** (Force, Wind, Vortex, Turbulence), preset Cloth com pinos e painel Rigid Body Joints.
- **Transições de cena** com efeitos de tela (`logic.transitionScene` ou atuador Scene), inclusive GLSL próprio.
- Veículo arcade com drift, boost e estabilização opcionais; CCD por objeto; vibração no celular.
- Cutscene: transição de câmera e ação Object Animation.

### Editor

- **Painel de material:** escolha Classic ou PBR em cada material, converta de um para o outro com um botão e veja
  prévias maiores na busca de materiais.
- **Text Editor:** autocompletar, erros ao vivo, outline, snippets e abrir em editor externo (VS Code) com recarga
  automática.
- **Controle por IA:** addon que conecta um assistente ao editor aberto, em modo só observar até você liberar. Vem desligado (Preferences > Add-ons) e, por
  enquanto, não tem muitas utilidades significativas.
- **Tutoriais:** nova janela com categorias e a trilha "Meu primeiro jogo completo".
- Draw Call Debugger e tempo de GPU por passe.
- A pasta de configuração passa a ser própria da AnastacioEngine, com cópia única da configuração antiga.

### Desempenho

- 3D View: na cena de teste (demo da Range 1.8), o quadro caiu de 80 ms para cerca de 22 ms.
- Menos CPU por objeto em cenas grandes; menu de materiais abre mais rápido; shaders preparados sem reiniciar.

### Compatibilidade com a Range 1.8

- Foram criados alguns métodos e funções equivalentes aos da Range 1.8, pensando numa compatibilidade futura. Sem o
  código-fonte da Range, porém, a compatibilidade completa ainda não é possível.

## Correções

- AA 16x não dá mais tela preta em placas AMD.
- Web reinicia e troca de jogo sem congelar; ritmo da lógica estável.
- Bolas não atravessam mais plataforma girando.
- Add Object aplica Linear Velocity como velocidade, não como força.
- Vários travamentos em LibLoad/LibFree, cutscene, log assíncrono e fechamento de cenas grandes.
- Player no Windows avisa quando o caminho do jogo é longo demais, em vez de travar.

## Downloads

- Windows: `AnastacioEngine-0.7.3-windows-x64.zip`
- Linux: `AnastacioEngine-0.7.3-linux-x86_64.tar.xz` (Ubuntu 22.04 ou mais novo; inclui o runtime Web)

O pacote separado RangeArmor deixa de ser publicado: use **Export to Desktop** no editor.
Confira os arquivos com `SHA256SUMS.txt`.
