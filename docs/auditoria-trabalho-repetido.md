# Auditoria de trabalho repetido por frame

## O conceito

O bug do culling corrigido em `98f54d7f` (ver [batching-estatico-e-culling.md](batching-estatico-e-culling.md))
pertence a uma família: **uma marca de "mudou" (dirty flag) que fica sempre ligada**, ou um
laço por frame que refaz trabalho sobre dados parados. Nada quebra visualmente, o
resultado é sempre o certo, só que recalculado à toa. Por isso o bug não aparece em
teste visual nem em revisão de código: só aparece como custo que cresce com o número de
objetos.

Sinais no código:

- marca setada fora do `if` que detecta a mudança (`m_modified = true;` no fim da função);
- `Notify*`/`SetModified`/`SetTransform` chamados por frame sem comparar com o valor anterior;
- laço por frame sobre todos os objetos onde a maioria cai num caminho "nada a fazer",
  mas o laço ainda percorre e toca a memória de cada um.

Regra de ouro: **numa cena parada, o trabalho de atualização por frame deve ser ~0**.

## Os contadores

`source/source/gameengine/Common/CM_WorkCounters.h` conta, por frame, e publica em
`bge.logic.getRenderStats()`:

| Chave | Onde conta | Esperado com tudo parado |
|---|---|---|
| `sceneNodeUpdates` | nós recalculados em `KX_Scene::UpdateParents` | ~0 |
| `transformSyncs` | `KX_GameObject::UpdateTransform` (física + árvore de culling) | ~0 |
| `boundsPushes` | `KX_GameObject::SetBoundsAabb` (AABB para o culling) | 0 |
| `meshMatrixChanges` | `RAS_MeshUser::SetMatrix` com matriz diferente | ~0 |
| `updateNotifies` | `CM_UpdateServer::NotifyUpdate` (malha/material marcados) | ~0 |

Os contadores são atômicos (o culling roda em tarefas TBB) e trocados no início de cada
frame em `KX_KetsjiEngine::BeginFrame`. O custo é um incremento por evento.

## Como rodar o detector

```
build\bin\AnastacioEngine.exe -b jogo.blend --python tools\debug\auditar_trabalho_repetido.py -- copia.blend log.txt
set AUDIT_SECONDS=20
build\bin\AnastacioRuntime.exe copia.blend
```

O script salva uma cópia com um medidor na câmera ativa de cada cena; o original não muda.
O log traz, a cada segundo, o número de objetos e a média por frame de cada contador.
`AUDIT_SECONDS=0` não fecha sozinho (para jogar e observar).

Como ler: fique parado no jogo. Um contador perto do número de objetos, ou que não cai
quando nada se move, é suspeito. Mova a câmera e veja quais contadores sobem: só os que
dependem da câmera deveriam subir.

## Validação

Cena de 1.600 objetos parados: com a correção, todos os contadores ficam em 0 depois do
primeiro segundo (carregamento). Recolocando temporariamente o bug de `98f54d7f`,
`boundsPushes` vai a 1.600 por frame — o detector teria achado o problema sem cronômetros.

## Varredura estática feita junto

- `RAS_MeshBoundingBox::Update`: o caso corrigido.
- `KX_ImpostorAtlasDeformer::SetAtlasCell`: reescreve UVs, mas só quando a célula muda
  (`KX_GameObject::UpdateLod` compara `m_currentAtlasCell`). OK.
- `BL_MeshDeformer::Apply`: protegido por `m_lastDeformUpdate != m_lastFrame`. OK.
- `BL_Shader::setAttrib`: ignora valor repetido. OK.
- Demais `NotifyUpdate` estão em caminhos de edição explícita (Python, deformers, destruição).

## Plano (camadas 1 e 2 feitas em 2026-10-17)

Estado: regra no `AGENTS.md` e `tools/check_trabalho_repetido.py` feitos (`--selftest` acha o bug de
`98f54d7f` na versão anterior do arquivo e não acha na atual). Varredura de 2026-12-13: 6 suspeitos, todos
esperados (laços de culling sobre `m_renderlist` e `RAS_StorageVbo::UpdateSize`; `KX_Scene::UpdateMotionRecord`
só percorre `m_objectlist` na primeira chamada; `KX_Scene::UpdateCharacterPostureProperties` só roda com
personagem que usa propriedade de postura e só grava quando o valor muda, custo de uma busca por objeto;
virar lista própria se aparecer no Game Trace). Falta a camada 3 nos
jogos reais com o usuário jogando: o launcher do Game Trace (**Game > Game Trace...**, módulo `work`): contadores por frame no trace e objetos que mais
geram trabalho (`RANGE_AUDIT_TRANSFORMS`) no relatório.

Objetivo: o padrão não pode voltar. Três camadas, nesta ordem:

1. **Regra no `AGENTS.md`** (seção "Outras regras práticas"): toda marca de mudança só liga
   dentro do ramo que detectou a mudança; laço por frame sobre todos os objetos precisa de
   uma lista só dos que mudam ou de uma checagem barata antes; depois de mexer em
   atualização/culling/transform, rodar o detector numa cena parada.
2. **Verificador estático** em `tools/` (ex.: `check_trabalho_repetido.py`): varrer
   `source/source/gameengine` atrás de marcas ligadas incondicionalmente no fim de funções
   `Update*`, `NotifyUpdate`/`SetModified` sem comparação, e laços sobre
   `m_objectlist`/`m_renderlist`/`m_parentlist` em funções por frame. Listar como suspeitos
   com `arquivo:linha`; não precisa ser perfeito, precisa achar o caso de `98f54d7f`.
3. **Detector em execução** (já existe): rodar nos jogos reais, parado e em movimento, e
   investigar todo contador que não zerar parado. Cada achado: medir antes/depois, corrigir,
   registrar aqui.

Critério de pronto: o verificador estático acha o bug antigo se ele for recolocado, e os
jogos reais ficam com contadores ~0 quando nada se move.

Suspeitos levantados na varredura completa, com classificação por gravidade: [auditoria-suspeitos.md](auditoria-suspeitos.md).

## Deform da armature (2026-10-10)

Revisão dos arquivos mexidos na correção de RanGE Optimized / GPU Skinning:

- `BL_SkinDeformer::UpdateInternal`: skin, paleta e envio ao VBO só quando a pose muda (`PoseContentChanged`, CV4). OK.
- `UseGPUSkinning`: decisão e aviso de fallback uma vez por deformer (antes o aviso saía a cada pose nova). Corrigido.
- `UpdateGroupAabbs`: uma vez, ou quando shape key muda a pose de repouso. `UpdateGPUSkinBounds` só com pose nova e auto update ligado. OK.
- `BL_DeformGroupsWithBone` (busca de ossos por nome): estava em `BL_ConvertDerivedMeshToArray`, que o `BL_ModifierDeformer` chama todo frame; agora só roda se algum material da malha lê os atributos de osso. Corrigido.
- `UpdateTransverts` marca `NORMAL_MODIFIED` mesmo sem normal nova só no caminho sem recálculo de normais, que é o do `BL_ModifierDeformer` (já reconstrói os arrays inteiros). Sem custo extra; mantido.
- `GPU_pass_load_images`: uma vez por material no load. OK.
