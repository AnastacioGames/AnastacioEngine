# Plano: editor de vídeo mais simples (referência Clipchamp)

Análise e inventário: [sequencer-analise-clipchamp.md](sequencer-analise-clipchamp.md). Status: fases 1 a 8 implementadas (2026-12-20); falta o aceite do usuário. Depois dos planos vêm os efeitos de texto.

## Regras do plano

- Só Python até a fase 7. Nada de C antes de o usuário aprovar.
- Visual, ícones e conteúdo próprios. Nada copiado do Clipchamp.
- Projetos já salvos (zoom "AGE zoom ", fades, modificador "AGE cor") continuam abrindo e editáveis.
- Cada fase termina com: teste em segundo plano (cria strips, confere propriedades e renderiza quadros), captura de janela quando houver interface, traduções pt_BR/es/ru, changelog e aceite do usuário.

## Fase 1: ganhos rápidos (sem keyframes)

Implementada e testada em 2026-12-19, também em janela com o mouse (controles, desfazer, zoom, tamanhos); aguarda aceite.

| Entrega | Onde |
|---|---|
| Painel "Ajustar cores": exposição, contraste, saturação, temperatura, transparência, mesclagem, redefinir | `bl_ui/properties_video.py` |
| Efeitos novos sem animação: sépia, vintage, alto contraste, vaporwave | `bl_operators/sequencer_effects.py` |
| Tamanhos prontos: 16:9, 9:16, 1:1, 4:5 | seção Projeto |
| Botões de zoom e "ajustar tudo"; aviso na timeline vazia | `sequencer_float.py` |
| Botão Exportar no topo do Video Properties (desativado sem strips) | `space_properties.py` |

Separar "visual da galeria" de "ajuste manual": hoje `_reset_color` zera saturação e multiplicação ao trocar de efeito e apagaria o ajuste do usuário. O ajuste manual usa modificadores próprios ("AGE ajuste ...").

Aceite: mexer num controle muda o preview; trocar de efeito não apaga o ajuste; redefinir volta ao original.

## Fase 2: base de movimento e animação

Sem isto, zoom, animações e transições com movimento disputam a mesma strip Transform e os mesmos keyframes.

- Começar por um protótipo descartável: texto + zoom + fade + transição juntos, com corte, aparar e exportação.
- Receita por strip em propriedade própria (`seq["age_motion"]`): tamanho, posição, zoom lento, animação de entrada, animação de saída, fade.
- A transição é uma relação entre duas strips (a que entra e a que sai), não um dado de uma só.
- Uma única função reconstrói a camada Transform e as curvas a partir da receita.
- Corte, aparar, duplicar, transição e o handler de sincronização (`sync_zoom`) passam a usar essa função, no lugar de `_bare`/`_dress` separados por recurso.
- Projetos antigos: ler zoom e fade existentes e montar a receita na primeira edição.
- Curva editada à mão pelo usuário: não sobrescrever; avisar.

Protótipo (2026-12-19, em segundo plano, descartado depois): texto como entrada do Transform com zoom e fade; corte copia a receita para as duas metades; aparar e reconstruir põe as chaves nas bordas novas; transição por `blend_alpha` entre duas camadas; o preview não guardou quadro velho ao mudar a curva (no render); salvar e reabrir mantém a receita. Faltam testar: desfazer, meta strips, duplicar em janela e projeto antigo.

Ao trocar o projeto para 9:16, a imagem 16:9 é esticada (já era assim: a strip preenche o quadro). A receita precisa de um modo "caber" ou "preencher sem distorcer".

Implementado em 2026-12-19, aguarda aceite: caminho menor que o descrito acima. A camada Transform continua sendo a fonte de zoom, tamanho e posicao (sem receita duplicada nem migracao); a strip guarda so `age_fit` (manter proporcao), e `zoom_state`/`put_zoom` seguem como o ponto unico de leitura e reconstrucao. Animacoes de entrada e saida (fase 5) entram como novos campos na strip quando forem feitas.

Aceite: testes de corte, aparar, mover, duplicar, desfazer, salvar e reabrir com zoom + fade dão o mesmo resultado de hoje; uma cópia de um projeto real antigo abre igual.

## Fase 3: painel que segue a seleção

Implementada em 2026-12-19, aguarda aceite (testada em segundo plano e em janela). As abas viraram as seções da coluna lateral; "Efeitos" e "Cores" continuam dentro de Aparência; "Animar" espera a fase 5. A seção Mídia nunca troca sozinha; um alfinete trava qualquer outra.

- Abas Texto, Animar, Efeitos, Cores, Áudio, conforme o tipo da strip ativa.
- A aba Animar só aparece quando a fase 5 entregar as animações.
- Ao selecionar uma strip, o Video Properties mostra a aba adequada sem tirar o usuário de Projeto ou Mídia se ele a fixou.
- Aba Áudio: volume, fade, mudo, pitch, pan.

Aceite: texto, imagem, vídeo, som e cor mostram só as abas que fazem sentido.

## Fase 4: galeria de transições

Implementada em 2026-12-19, aguarda aceite. Testada em segundo plano (os 18 tipos renderizados e removidos, zoom, corte, apagar, salvar e reabrir) e em janela (escolher, desfazer, miniaturas). Não testado: vídeo, projeto real, imagem com "manter proporção".

- Miniaturas geradas por nós, em grupos: esmaecer (cruzado, gama, escurecer, clarear, desfocado), apagar (Wipe: direções, íris, relógio), empurrar, zoom e girar.
- Empurrar, zoom e girar usam camada Transform nas duas strips: conferir canais livres antes de alterar.
- Clicar aplica na strip ativa; duração ajustável; trocar e remover.
- Arrastar para entre dois clipes fica para a fase de C.

Aceite: cada transição renderizada em quadros de início, meio e fim; remover devolve a timeline como era.

## Fase 5: animações

Implementada em 2026-12-19, aguarda aceite (detalhes no changelog). A máquina de escrever usa textos em sequência num canal, sem meta. O deslizar do texto também usa a camada Transform. Vídeo exportado conferido em 2026-12-20 (animações de imagem e texto iguais ao preview).

Esmaecer, surgir, deslizar (suave e com salto), escala (suave e com salto), expandir e máquina de escrever, para texto, imagem e vídeo, na entrada e na saída.

Máquina de escrever: uma sequência de strips de texto curtas no mesmo canal (cada uma com mais letras), dentro de uma meta. Não usa script por quadro, então vale igual no preview, no cache e na exportação.

Deslizar usa a posição do texto; escala e giro usam a camada Transform (o tamanho da fonte é inteiro e daria saltos).

Aceite: quadros conferidos em pontos conhecidos e um vídeo exportado; continuam certas após aparar e cortar.

## Fase 6: texto

Implementada em 2026-12-19, aguarda aceite (detalhes no changelog). Sem fontes incluidas.

- Galeria de estilos em miniatura.
- Barrinha sobre o preview: fonte, cor, tamanho.
- Fontes incluídas só com licença que permita redistribuir.

## Fase 7: biblioteca própria

Implementada em 2026-12-20, aguarda aceite (detalhes no changelog). Sem música, fotos nem adesivos.

Formas, setas, círculos, marcações, quadros e fundos gerados por nós, num painel com busca e categorias. Modelos de abertura e encerramento. Música, adesivos e fotos só com licença que permita redistribuir.

## Fase 8: itens que pedem C (só com aprovação)

Miniaturas dentro das strips (feitas: uma em 2026-12-19, fita em 2026-12-20, aguarda aceite), arraste do painel para a timeline (feito em 2026-12-20, aguarda aceite), tela verde, pixelizar, VHS (feitos em 2026-12-20, aguardam aceite).

## Riscos

| Risco | Tratamento |
|---|---|
| Limite de 32 canais; cada camada Transform ocupa um | Uma camada por strip; mensagem clara quando não houver canal |
| Desempenho do preview com Transform e desfoque | Medir com o debug do Sequencer antes e depois |
| Meta strips (hoje zoom não é refeito dentro delas) | Manter a recusa antes de alterar qualquer coisa |
| Handler rodando a cada atualização da cena | Só reconstruir quando as bordas mudarem |
| Cache e pré-carregamento do preview mostrando quadro velho depois de mudar uma curva | Testar nas fases 2, 4 e 5 (não conferido) |
| Versões antigas abrindo o projeto | A receita é ignorada; as strips e curvas continuam normais |

## Pontos conferidos no código (caminhos em `source/source/blender/`)

| Ponto | Resultado |
|---|---|
| Propriedades próprias na strip | São salvas (`blenloader/intern/writefile.c:2826`) e copiadas ao duplicar (`blenkernel/intern/sequencer.c:5698`) |
| Mover pelo `frame_start` | Leva os keyframes junto (`BKE_sequence_translate`, `sequencer.c:4692`) |
| Aparar pelas alças (`frame_final_*`) | Não move keyframes (`makesrna/intern/rna_sequencer.c:232`); precisa reconstruir |
| Keyframes na exportação | Avaliados em cada quadro (`render/intern/source/pipeline.c:2772`) |
| Texto | Sem propriedade de giro; giro só pela camada Transform |
