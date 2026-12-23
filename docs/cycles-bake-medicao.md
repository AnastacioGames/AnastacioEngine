# Cycles no bake: medição de base (Fase 0)

Plano: deixar o bake de lightmap mais rápido sem mudar o visual (sem transplantar o Cycles 2.79).
Cena controlada: `tools/debug/cenas/medir_bake_cycles.py` (sala 6x6x3, 3 caixas, SUN + POINT). Ruído: `comparar_bake_cycles.py`.
Máquina: Ryzen 9 5900HX + Radeon RX 6800M (sem NVIDIA). Modo STATIC, atlas 1024.

| Execução | Amostras | Denoise | Tempo | Ruído* |
|---|---|---|---|---|
| CPU | 32 | não | 23,0 s | 0,102 |
| CPU | 32 | OIDN | 25,9 s | 0,022 |
| CPU | 80 (padrão) | não | 54,7 s | 0,113 |
| CPU | 80 | OIDN | 53,8 s | 0,017 |
| CPU | 256 | não | 152,2 s | 0,110 |
| CPU | 1024 | não | 581,2 s | 0,056 |
| GPU (OpenCL) | 80 | não | 82,6 s | 0,113 |
| CPU, modo AO | 80 | não | 15,7 s | 0,011 |

\* Resíduo médio contra a mediana 3x3 (irradiância linear). O layout do atlas muda a cada bake (xatlas), então
não dá para comparar texel a texel com uma referência. O piso de ~0,1 vem da quantização RGBM de 8 bits.

## Conclusões
- O bake em GPU (OpenCL) é **mais lento** que a CPU nesta máquina (82,6 s x 54,7 s): preferir CPU quando só houver OpenCL.
- OIDN reduz o ruído cerca de 5x; 32 amostras + OIDN (25,9 s) ficam mais limpas que 256 sem denoise (152 s).
  Candidato da Fase 1: baixar o padrão de 80 para ~32 quando o denoise está ligado (2x mais rápido). Falta conferir o visual no jogo.
- Não há ganho de ruído de 32 para 256 amostras sem denoise porque o piso é a quantização, não o Cycles.
- Não foi medido AO em GPU (bateria interrompida).

## Fase 1 aplicada
- Bake em GPU só com CUDA (OpenCL era mais lento que a CPU).
- Padrão de 32 amostras (com OIDN ligado): ~26 s no lugar de ~54 s.

## Fase 2: amostragem adaptativa no bake (CPU)
Implementada em `device_cpu.cpp` (`thread_shader`): cada texel para quando o erro padrão da média cai abaixo de
`limiar * (média + 0.02)`, depois de no mínimo 16 amostras. Fica **desligada por padrão**; liga com a variável de ambiente `AE_BAKE_ADAPTIVE=<limiar>`.

| Amostras | Adaptativo | Tempo | Ruído |
|---|---|---|---|
| 80 | off | 55,6 s | 0,0175 |
| 80 | 0,05 | 51,2 s | 0,0189 |
| 80 | 0,02 | 48,4 s | 0,0185 |
| 32 | off | 27,8 s | 0,0189 |
| 32 | 0,05 | 24,2 s | 0,0226 |

Ganho de 8–13 % com ruído levemente maior: na cena de teste quase todos os texels têm variância alta (luz direta), então poucos
convergem cedo. Não vale ligar por padrão. Pode compensar em cenas com muita área vazia/AO simples; medir numa cena real antes.
