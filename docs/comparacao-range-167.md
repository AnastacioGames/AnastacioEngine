# Comparação com a Range 1.67 (2026-12-25)

Fonte: [notas da Range 1.67](https://rangeengine.org/news/2026_12/merry-christmas-range-engine-167.html). A versão é experimental e não tem código publicado; o que interessar precisa ser reimplementado. A comparação abaixo é por leitura do código, sem comparar imagem ou desempenho com a Range.

## Vale implementar

| Prioridade | Item | Situação aqui | Esforço estimado |
|---|---|---|---|
| 1 | Sombra em Area Lamp | Não existe: `gpu_lamp_wants_shadow` só aceita Sun, Spot e Point | Médio a grande (shader, buffer de sombra, painel, Web) |
| 2 | Textura 3D em filtro 2D (`setTexture3D`) | `KX_2DFilter` só tem `setTexture` 2D | Pequeno |
| 3 | Consultas de estado dos filtros (`isSSREnabled` etc.) | Só há `fxaaEnabled`, `taaEnabled` e `grainEnabled` | Pequeno |
| 4 | Vignette com suavidade e formato | A vignette da cena tem só tamanho e raio | Pequeno; manter `size` para não quebrar projetos |

## Já temos equivalente

- Upscaling: FSR 1 na resolução dinâmica e TAAU com RCAS.
- TAA com velocity.
- Color grading com temperatura, lift, vibrance e sombras/médios/realces.
- Tonemap ACES, AgX e Filmic.
- AO: GTAO, com SSAO espiral como alternativa mais barata (a Range usa Alchemy).
- Céu atmosférico guardado em textura em vez de recalculado por pixel.

## Não avaliado

Subsurface scattering, sombras penumbra, custo do bloom, light scattering, fallback de céu do SSR, flickering de UI no Linux, migração de flags da 1.6 e sliders do modo debug.
