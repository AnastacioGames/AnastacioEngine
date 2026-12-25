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

## Fase 3: só os texels do objeto, e HIP (AMD)
O Cycles mandava o atlas inteiro ao dispositivo para cada objeto, quase todo vazio. Agora manda só os texels que o objeto cobre
(`render/bake.cpp`, vale para CPU, CUDA e HIP). O `device_hip.cpp` leva o bake às placas AMD com o mesmo kernel da CUDA (`kernel.cu`).

Medição de 2026-12-24, máquina sem outra carga pesada, perfil de energia "Silent", variantes intercaladas, atlas 1024 com denoise:

| Modo | Amostras | Rodadas | CPU antes | CPU agora | HIP (RX 6800M) |
|---|---|---|---|---|---|
| STATIC | 32 | 3 (média) | 27,3 s | 18,1 s | 10,6 s |
| STATIC | 80 | 1 | 58,3 s | 35,9 s | 17,1 s |
| INDIRECT | 32 | 1 | 39,0 s | 24,3 s | 16,2 s |
| AO | 32 | 1 | 10,5 s | 7,2 s | 7,6 s |

Em bakes muito pequenos (AO em 256) a CPU foi mais rápida: a GPU perde tempo na preparação.

O visual foi comparado em pontos fixos de cada face (`<rotulo>_faces.npy`), que não dependem do layout do atlas. A correlação fica em
0,9996–0,9999 em STATIC e INDIRECT e 0,999 em AO; em STATIC, na média de 6 bakes de cada em 512, HIP e CPU diferem 0,04 % por face
(mediana; máximo 3,3 % numa face quase preta).
Essa comparação substitui o "ruído" das tabelas acima, que era um resíduo contra a mediana e só serve como indicação.

### Como ligar o HIP
Fica desligado por padrão e fora da próxima release (decidido em 2026-12-25; travas em [releases.md](releases.md)). Precisa do HIP SDK 7.2 para compilar e da `amdhip64_7.dll` para rodar (procurada no PATH e em `HIP_PATH\bin`).
1. CMake com `WITH_CYCLES_DEVICE_HIP=ON` e `HIP_SDK_ROOT` apontando para o SDK.
2. Compilar o kernel da placa com `tools/debug/hip/compilar_kernel_hip.ps1` e pôr os dois `.hipfb` em `2.79/scripts/addons/cycles/lib/`.

Sem a DLL ou sem o kernel da placa, o HIP não aparece na lista e o bake usa a CPU (testado).

### Texturas de imagem em HIP (testado)
`tools/debug/cenas/testar_bake_texturas.py` compara CPU e GPU texel a texel: PNG 8/16 bits, cinza, JPG, EXR half/float, imagem gerada,
filtros Closest/Linear/Cubic, extensões Repeat/Clip/Extend, projeção BOX, alfa e ambiente com imagem. Diferença máxima de 0,0034.
Lightmap INDIRECT 1024 com quatro texturas 2048 (2 rodadas): CPU 29,9 s, HIP 19,0 s; a diferença entre os dois é a mesma que há entre dois bakes na CPU.

### Render F12 em HIP (testado)
`tools/debug/cenas/testar_render_gpu.py` compara CPU e GPU com a mesma semente em 15 casos: difuso, textura, metal, vidro, Principled, SSS,
volume, transparência, emissão, cabelo, borrão de movimento, desfoque de lente, tiles de 64, Branched Path e denoise. O erro ficou em
0,0000–0,0033, contra 0,006–0,063 de ruído entre dois renders de CPU com sementes diferentes.
Render 1920x1080, 64 amostras (cena pequena): CPU 25,5 s (2 rodadas, tile 32), HIP 4,4 s (3 rodadas, tile 256).

O teste achou duas falhas, corrigidas: o F12 não rodava (blocos de 512 num kernel compilado para 256) e o denoise derrubava o editor.
O denoise do render usa um segundo arquivo, `filter_<gfx>.hipfb`; sem ele, o render com Denoising para com uma mensagem.

### Não testado
Outras placas AMD, Linux, e o ganho dos texels em CUDA (sem NVIDIA nesta máquina).

## Prévia Rendered da 3D View em HIP (2026-12-24)

Na primeira versão, trocar a prévia da CPU para HIP travou o editor, e pouco depois o Windows caiu com tela azul no driver `amdkmdag`.
Causa provável: sem ligação com o OpenGL, a memória da imagem não era alocada e o kernel escrevia num endereço nulo.
Agora a imagem da prévia fica em memória comum da placa e é copiada para a tela, e `film_convert` recusa endereço nulo.

Teste: `python tools/debug/cenas/testar_previa_gpu.py <pasta> difuso 4` (janela pequena, 4 amostras). Resultado: 2 execuções sem erro;
na comparação com a CPU, 21 de 96600 pixels diferentes, no máximo 1 nível em 255.

Depois rodaram os 11 casos (materiais, exposição, fundo transparente, mover objeto, trocar material, girar e redimensionar a vista),
em janela pequena com 4 amostras e em janela normal (1137x635) com 64 ou 16. Todos OK, sem erro novo do driver.

Tempo até a imagem parar, 64 amostras, uma medida cada: difuso 23,7 s na CPU e 3,8 s em HIP; textura 33,9 e 4,3;
vidro 20,2 e 4,2; Principled 17,7 e 3,9; volume 23,4 e 3,9.

Cena de jogo grande (`testar_previa_cena.py`, cópia de uma pista com 2.747 malhas e 2,58 milhões de triângulos, vista 1090x628):
abrir a prévia, girar, mover objeto e religar 3 vezes, sem erro. Com as texturas convertidas para nós do Cycles e 32 amostras,
9,4 a 10,6 s em HIP e 14,6 s na CPU, contando a montagem da cena; pico de 406 MB; RMSE CPU x HIP 0,0008.
Sem converter os materiais, o terreno saiu preto em HIP; deve ser por usar nós do jogo, que o Cycles não lê (não comparado com a CPU).

Sem teste: uso prolongado e cena que passe da memória da placa.

## Bake de vários objetos: cena montada uma vez (2026-12-24)

O bake criava a sessão do Cycles, sincronizava a cena e montava o BVH de novo para cada objeto. Numa cena pesada isso era quase todo o tempo:
2,8 a 4 s de preparo contra cerca de 0,03 s de cálculo de luz por objeto pequeno. Agora a sessão fica viva durante o lote
(`RE_bake_engine` com `is_batch`, `RenderEngine.is_bake_batch`, `BlenderSession::bake_scene_ready`) e os objetos seguintes reaproveitam a cena.

`tools/debug/cenas/testar_bake_lote.py`, cena gerada de 1,49 milhão de faces, atlas 512, 32 amostras, caixas pequenas, uma medida cada:

| Objetos | Dispositivo | Um por vez (como era) | Em lote |
|---|---|---|---|
| 8 | CPU | 27,2 s | 3,6 s |
| 8 | HIP (RX 6800M) | 23,3 s | 3,0 s |
| 200 | CPU | não medido | 10,8 s |
| 200 | HIP (RX 6800M) | não medido | 11,7 s |

Com 8 objetos a imagem do lote é idêntica à de um por vez, texel a texel, na CPU e em HIP. Objetos que ocupam mais texels ganham menos,
porque o cálculo da luz pesa mais.

A cena continua sendo remontada a cada objeto quando assar um pode mudar o que o próximo vê: objeto oculto no render, shader que lê uma imagem
que está sendo assada, normal map em espaço tangente e "Selected to Active".

Medida anterior à mudança numa pista de jogo com 2.745 objetos (`testar_bake_cena.py`, operador de lightmap, atlas 1024, 32 amostras, denoise):
2 e 8 objetos em 21,1 e 41,4 s na CPU, 19,3 e 40,6 s em HIP. Valores aproximados: a máquina podia estar em uso.

### Cancelar com Esc

`tools/debug/cenas/testar_bake_cancelar.py` cancela o bake no editor (janela invisível, Esc simulado) ao montar a cena, no começo, no meio e perto do fim.
O teste achou uma falha antiga: depois do Esc o bake passava por todos os objetos restantes e gravava vazio por cima do que a imagem já tinha.
Agora ele para no objeto atual e não grava resultado cancelado. Na CPU, os 5 cancelamentos deixaram a imagem anterior intacta, e o bake
completo feito em seguida saiu idêntico ao de referência.

### Botão "Bake Scene" em segundo plano

O botão (`scene.ae_lightmap_bake`, invoke) roda cada etapa do Cycles como job: a janela responde, há uma barra única no topo e o Esc cancela.
Cancelar mantém o lightmap anterior e devolve os UVs `Lightmap` que combinam com ele. Scripts e `-b` (execute) continuam esperando o fim.
O Python acompanha o job por `WindowManager.object_bake_status` e `object_bake_progress`.

`tools/debug/cenas/testar_bake_botao.py`, 112 objetos, CPU, STATIC, INDIRECT e AO, com volume de luz nos dois primeiros: bake completo, Esc em cada
etapa e fechar o editor no meio (STATIC e INDIRECT). Tudo OK; UVs, lâmpadas, materiais e ajustes voltaram ao que eram, e o editor respondeu em até
0,5 s durante o cálculo da luz.

Limites: o preparo dos UVs e o denoise ainda travam a janela; só a janela do botão bloqueia cliques durante o bake, uma segunda janela não.

Em HIP (RX 6800M, 2026-12-25), sem erro do driver: os 5 cancelamentos com 40 objetos deram o mesmo resultado da CPU, e o botão passou em STATIC
sem volume (bake completo, Esc nas duas etapas, fechar o editor no meio). O log confirma que os objetos foram calculados na placa. Nos Esc do
botão a cena ainda estava sendo montada; o Esc no meio do lote foi coberto pelo teste de cancelar.

O botão em HIP também passou em AO sem volume (113 objetos calculados, todos na placa) e em INDIRECT com volume de luz (114, todos na placa).

Sem teste: o botão em HIP em STATIC com volume de luz, e a pista inteira com a mudança.
