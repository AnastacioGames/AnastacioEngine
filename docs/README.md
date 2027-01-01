# Documentação

Este índice separa estado atual, procedimentos e histórico. Documentação herdada de dependências em
`source/extern/` e documentação de ferramentas importadas em `tools/` não fazem parte deste conjunto.

## Entender a engine (comece aqui)

Para quem abre o projeto pela primeira vez, ou numa máquina nova, nesta ordem:

0. [Diagramas da arquitetura](diagramas-arquitetura.md): a mesma visão desenhada (repositório, módulos,
   entradas, frame, editor → jogo, plataformas). Bom primeiro contato.
1. [Arquitetura](architecture.md): mapa do repositório, loop do jogo (desktop e Web), módulos do runtime,
   caminho do editor até o jogo, Cycles.
2. [Relatório de melhorias](../relatorio-melhorias-anastacioengine.md): o que a engine já tem e decisões vigentes.
3. [Guia de manutenção](maintenance-guide.md): que arquivos mexer em cada tipo de mudança.
4. [Diretórios de build](build-dirs.md), [build no Windows](build-notes.md) e [no Linux](linux-build.md).
5. Para achar código: [mapa dos arquivos grandes](code-map-gameengine.md), [mapa do `KX_GameObject.cpp`](code-map-kx-gameobject.md)
   e os índices gerados do código em `local-knowledge/index-*.md` (`python tools/build_code_index.py` atualiza).
   `python tools/check_docs.py` confere links, referências `arquivo:linha` e os mapas; `--fix` atualiza as linhas dos mapas.
6. Regras de trabalho e build para agentes: [AGENTS.md](../AGENTS.md).

## Estado atual

- [0.8.0 — atualização no PC Windows e validação do shader da água](release-0.8.0-linux.md#atualização-no-pc-windows)

- [Investigação da exportação de vídeo e Film Grain](plano-exportacao-video-grain.md): medições preliminares e plano para revisão conjunta.

- [Estudo de modernização do processamento](estudo-modernizacao-processamento.md): referências de CPU,
  tarefas, física, animação, SIMD e cooking; candidatos pequenos e migrações a adiar.

- [Análise do DirectX: clusters e PTLAS](analise-directx-clusters-ptlas.md): comparação dos exemplos
  públicos com o renderizador atual; candidatos de instancing parcial, queries sem espera e cache de comandos.

- [Preparar texturas DDS](plano-texturas-dds.md): derivados BC1/BC3, seleção no editor, cache e export desktop preservando originais.

- [Ragdoll: análise e plano](ragdoll-modernization-plan.md): fonte do addon, auditoria dos scripts
  do RolimaRacer, prévia de colisores e núcleo comum para personagem livre ou vinculado a veículo.
  [Guia da autoria](ragdoll-authoring.md): painel de prévia, ajustes por osso e limites da primeira entrega.
  [Componente comum](ragdoll-runtime.md): presets, física, NPCs e recuperação livre/âncora.

- [SSGI nativo experimental](ssgi-native-plan.md): escopo implementado em worktree, configuração,
  medições e validações pendentes.

- [Atualização do RangeArmor](rangearmor-update-plan.md): integração com cooking, fonte recuperado,
  exportação em staging, validação Windows e verificações ainda pendentes.

- [Perfil Web e validação de exportação](web-profile-validation-plan.md): autoria na Range Engine com compatibilidade Web,
  catálogo de avisos/bloqueios, manifesto de capacidades e marcos de implementação; marcos A (painel) e B (núcleo puro) implementados.
- [Empacotamento e hospedagem Web](web-deploy.md): `tools/web/package-web.py` gera pasta/ZIP hospedável a partir
  do build Emscripten; `tools/web/verify-package.cjs` verifica o carregamento por CDP.
- [Plano Android (APK WebView sobre o Web)](android-export-plan.md): plano revisado; prova em APK/aparelho
  real antes do exportador, com critérios de input, persistência, desempenho e ciclo de vida.

- [Game Trace](game-trace.md): log opcional do que o jogo carrega e do que é desenhado, com relatório
  (`tools/debug/abrir_trace.bat`).

- [Roadmap](roadmap.md): somente trabalho aberto ou validação pendente.
- [Relatório de melhorias](../relatorio-melhorias-anastacioengine.md): inventário conciso do que a engine já
  possui e das decisões técnicas vigentes.
- [Modernização dos Logic Bricks](logic-bricks-modernization.md): contrato, marcos implementados e testes
  ainda pendentes dessa frente.
- [Logic Tree](logic-tree-plan.md): plano da lógica por nós como complemento aos bricks, compilada para
  bricks nativos; meta de praticidade, fatias e decisões em aberto.
- [Plano do Vehicle System](vehicle-system-plan-2.md): plano revisado de Smart Components, controle básico
  e assists avançados a reaproveitar do RolimaRacer sobre a física Bullet existente.
- [Asset Browser](asset-browser.md): modo Assets do File Browser, bibliotecas, arrastar para a Vista 3D,
  janela flutuante e miniaturas.
- [Preset físico de veículo v1](vehicle-preset-v1.md): contrato do arquivo, save/load e rebuild explícito.
- [Relatório de bugs silenciosos](relatorio-varredura-bugs-silenciosos.md): candidatos da auditoria estática
  de `source/source/blender`.
- [Auditoria estruturada de performance](performance-audit.md): taxonomia, evidências atuais e roteiro de
  validação para CPU, memória, GPU e ciclo de vida.
- [Levantamento dos módulos críticos](levantamento-modulos-criticos.md): prioridades de análise de código,
  dependências, arquivos de entrada e validação proposta por responsabilidade.
- [Revisão integral de KX_Scene](revisao-kx-scene.md): compreensão por trecho, contratos de ciclo de vida,
  quatro defeitos reproduzidos e problemas adicionais observados por leitura.
- [Revisão do núcleo de KX_GameObject](revisao-kx-gameobject.md): leitura integral do C++ e header,
  três defeitos reproduzidos, contratos de réplica e riscos ainda sem reprodução.
- [Revisão dos bindings de KX_GameObject](revisao-kx-gameobject-python.md): leitura integral dos dois
  arquivos Python/C++, seis problemas reproduzidos e contratos incorretos do parser C.
- [Revisão do helper de argumentos Python](revisao-parser-python.md): cache compartilhado corrigido,
  conferência de 25 usos e regressão com ordens de chamada invertidas.
- [Revisão de SceneGraph e sequência da simulação](revisao-scenegraph-loop.md): propagação de
  transformações, filas e relações de parenting; achados reproduzidos em teste C++ serial.

### Frentes recentes

- [Água](plano-agua-realista.md): material de água nativo, volume submerso, reflexo planar e flutuação.
- Editor de vídeo: [plano em uso](sequencer-plano-clipchamp.md), [plano do Video Properties](sequencer-menu-video-plano.md)
  e [exportação](exportacao-video.md) (8/10 bits, grão, progresso).
- [Tutoriais](plano-tutoriais.md): o que existe e o que falta.
- [UI Tree](ui-tree.md): menus e HUD 2D por nós.
- [Atlas de materiais](material-atlas-plan.md): ferramenta nativa em C++ para materiais PBR opacos, limites, validação e pesquisa de referência.

- [Multiplayer nativo](multiplayer-plan.md): plano da rede integrada à engine, com [protocolo](multiplayer-protocol.md)
  e notas de implementação em `source/source/gameengine/Network/`.
  A implementação atual cobre host/cliente, replicação, RPC, predição, servidor headless, relevância,
  troca de cena e cliente Web; o estado validado e as pendências ficam no [roadmap](roadmap.md).
- [Complemento Steam para multiplayer](steam-multiplayer-plan.md): plano de componente reutilizável
  entregue pela engine, salas, convites e transporte Steam opcional; primeira validação no RolimaRacer.
  [Desenvolvimento do complemento](steam-complement-development.md): build local e API de inicialização.
- [Efeitos de câmera](camera-fx.md): efeitos e integração
- [Efeitos pré-calculados](efeitos-precalculados.md): primeira etapa da Lua e limites de cooking.
- [Filtros 2D custom](2d-filters.md): entradas `bgl_*`, uniforms `u_*`, erros, recompilação e modelos
  com o pipeline de renderização.
- [Materiais de nós](node-material-support.md): estado da compatibilidade e limitações do suporte a node materials.
- [Nós de vertex, geometry e GLSL Script](shader-nodes.md): Vertex Offset, campo Geometry, nós novos e presets.
- Demos de nós revisadas: as 11 receitas, frames explicativos e procedimento de validação no player
  foram mantidos fora da árvore distribuída junto aos projetos de teste.
- [Cutscenes nativas](cutscene-native-integration-plan.md): eventos, integração e [exemplo executável](cutscene-native-example.md).
- [Modernização dos Logic Bricks](logic-bricks-modernization.md), incluindo as notas de
  [eventos de cutscene](notes-cutscene-events.md) e a fase 4 (registrada no [changelog](changelog.md)).
- [Android WebView](android-export-plan.md) e
  [controles de toque](android-touch-controls-plan.md).

## Referência e manutenção

- [Pesquisa de áudio Web](web-audio-analysis.md): Audaspace/SDL2 e OpenAL do Emscripten,
  streaming, codecs e roteiro de validação para integração.
- [Arquitetura](architecture.md): fluxo do runtime e mapa dos módulos.
- [Plano mestre de modernização do Ketsji](ketsji-engine-modernization-plan.md): sequência de correções,
  instrumentação, testes, extrações arquiteturais e otimizações do loop principal.
- [Mapa de código de `KX_GameObject.cpp`](code-map-kx-gameobject.md): onde fica cada domínio do arquivo,
  para navegar sem ler as ~6 mil linhas.
- [Mapa de código dos outros arquivos grandes do gameengine](code-map-gameengine.md): `KX_Scene`,
  `KX_PythonInit`, `CcdPhysicsEnvironment`, `CcdPhysicsController` e `BL_BlenderDataConversion`.
- [Índices de código por área](local-knowledge/index-physics.md): arquivo, linhas e classes de cada área
  (`rendering`, `physics`, `logic-scripting`, `scenegraph-converter`, `dna-blend`), gerados por
  `python tools/build_code_index.py`.
- [Notas de build](build-notes.md): ambiente Windows, alvos e validação.
- [Build no Linux](linux-build.md): presets do runtime/editor, dependências, empacotamento e validações em
  Linux nativo.
- [Guia de manutenção](maintenance-guide.md): arquivos normalmente afetados por cada tipo de mudança.
- [Checklist de bugs silenciosos](checklist-varredura-bugs-silenciosos.md): roteiro reutilizável de auditoria.
- [Atlas de ícones](icon-atlas-notes.md): formato e carregamento do atlas externo.
- [Distribuição 0.1](distribution-0.1.md): estrutura do pacote portátil.
- [Associações de arquivos no Windows](windows-file-associations.md): registro e remoção de `.blend` e `.range`.
- [Licença](licenca.md): resumo e localização do texto legal.

- [Comparação com a Range 1.67](comparacao-range-167.md): o que vale implementar e o que já temos.

## Histórico

- [Changelog](changelog.md): registro detalhado por sessão. Entradas antigas podem conter hipóteses depois
  corrigidas; para decisões vigentes, use o roadmap e o relatório de melhorias. Inclui o diagnóstico de 2026-10-05
  do timeout IPv6 `::1` no Windows (isolado como bug de loopback local, não do ENet/engine).

## Regras de manutenção documental

- Registrar estado aberto no roadmap, sem copiar toda a investigação.
- Registrar decisões vigentes no relatório de melhorias.
- Registrar detalhes de implementação, medições e correções no changelog.
- Remover handoffs e tarefas temporárias quando o trabalho terminar; o Git preserva o histórico.
- Não duplicar regras de build entre arquivos de agentes: `AGENTS.md` é a fonte canônica.
