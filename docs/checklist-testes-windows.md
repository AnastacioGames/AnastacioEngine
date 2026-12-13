# Checklist de testes no Windows

Roteiro para quando houver um Windows à mão. A parte automática roda com um comando; a parte manual são poucos cliques.
Tudo aqui foi escrito e testado no Linux. O que depende do Windows está marcado como **só Windows**.

## 1. Automático (um comando)

Na raiz do repositório, com um build (`build\bin`) ou o pacote extraído:

```
python tools\check_windows.py --bin D:\caminho\build\bin
```

Cada passo imprime `PASSOU`, `FALHOU` ou `PULOU`. O código de saída é 1 se algo falhar. Para rodar só alguns passos: `--so-passos player_log,traducoes`.

| Passo | O que confere | Testado no Linux |
|---|---|---|
| `docs` | `tools/check_api_docs.py`: referência Python × tabelas C++ | sim |
| `cascata` | `tools/check_cascata.py` | sim |
| `traducoes` | `check_traducoes_editor.py` no editor: pt_BR, es e ru | sim |
| `api_runtime` | `check_api_runtime.py` no runtime: limites, erros e tipos da API | sim |
| `player_log` | Roda o `AnastacioRuntime.exe` com a saída capturada e confere que cada `print()` chega ao `stdout` | sim (Windows) |

Resultado esperado no Linux 0.7.3: `traducoes` com 0 sem tradução nas tabelas novas; `api_runtime` com 0 divergências (as velocidades sem física são ignoradas pelo script).

Se `player_log` falhar, copie a linha do relatório (linhas recebidas e código de saída).

## 2. Manual: Standalone Player e console (só Windows)

1. Abra o editor, `Window > Toggle System Console`.
2. Numa cena com um script que faz `print("TESTE")`, escolha **Standalone Player** e aperte Start.
3. Esperado no console do editor: as linhas do jogo aparecem direto, na hora, como na Range.
4. Abra o editor sem o console visível, aperte Start, feche o jogo e só então abra o console: o texto está lá.
5. Teste com o botão de console ao lado do Start ligado: o painel dentro do jogo continua mostrando o `print()`.
6. Teste com muito texto (um `print()` por frame por 30 s): o editor não deve travar.
7. Duplo clique no `AnastacioRuntime.exe` ou jogo exportado: o console não fica aberto e o log vai para `%TEMP%\range_runtime.log.txt`.
8. Embedded Player: o `print()` continua saindo no console do sistema, como antes.

## 3. Manual: C++ ainda não compilado

Mudança em `KX_GameObject_Python.cpp`: a mensagem de erro de `localAngularVelocity` e `worldAngularVelocity` sem física agora cita o nome certo (antes citava `localLinearVelocity` e `worldLinearVelocity`).

1. Compile (`build-anastacio`) ou rode o workflow `linux-build` na branch.
2. Num objeto sem física, leia `obj.localAngularVelocity`. Esperado: `AttributeError` com `localAngularVelocity` na mensagem.
3. Idem `worldAngularVelocity`.

### Cena de física, veículo e destruição

Gerador: `tools/debug/cenas/criar_cena_fisica_destruicao.py`. No Linux 0.7.3 todos os itens do `veredito` deram `true` e os três atributos do clarão deram `ausente`. Com o build novo (Windows) devem dar `ok`.

```
build\bin\AnastacioEngine.exe -b --factory-startup --python tools\debug\cenas\criar_cena_fisica_destruicao.py -- D:\temp\fd\cena.range
build\bin\AnastacioRuntime.exe D:\temp\fd\cena.range
```

Abra `D:\temp\fd\result_fisica_destruicao.json`: `veredito` com tudo `true` e `flash_attrs` com `useLightFlash`, `flashStrength` e `flashDuration` = `ok`. Tem janela, então vale olhar também o clarão da bomba, que o teste não mede.

### Cena de shape keys (CV5 e CV6)

Gerador: `tools/debug/cenas/criar_cena_shape_keys.py`. Mede pelos screenshots da própria cena, então precisa de janela com desenho; no Linux headless (Xvfb) é inconclusivo.

```
build\bin\AnastacioEngine.exe -b --factory-startup --python tools\debug\cenas\criar_cena_shape_keys.py -- D:\temp\sk\cena.range
build\bin\AnastacioRuntime.exe D:\temp\sk\cena.range
```

Abra `D:\temp\sk\result_shape_keys.json`: `veredito.anim_deforma` e `veredito.const_altura_1_25` e `veredito.fixo_altura_1_25` devem ser `true`. O cubo amarelo (`Fixo`, key em 0.5 e sem ação) também fica 1,25 vez mais alto que o verde; isso exige o build com a correção de 2026-12-13. O cubo vermelho (`Anim`) estica durante a ação; o azul (`Const`, ação parada em 0.5) fica 1,25 vez mais alto que o verde (`Ref`).

## 4. Pendências conhecidas (não são testes)

- `obj.useLightFlash`, `obj.flashStrength` e `obj.flashDuration` (novos em `KX_GameObject::Attributes[]`): ler e gravar um valor, e ver o clarão numa explosão.
- `slot.primitive` de um slot criado com `addSlot(material, 1)` deve devolver `1` (antes devolvia um booleano).
