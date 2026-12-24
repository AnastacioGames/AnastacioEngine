# Web — empacotamento e hospedagem

Estado em 2026-09-20: empacotador, verificador e integração ao editor (Exportar Web) implementados; deploy no GitHub Pages
aceito em Chrome, Edge, Firefox e celular. Fluxo do editor (Validar, Exportar e Abrir no navegador) aceito pelo
usuário em 2026-09-20 (ver [web-profile-validation-plan.md](web-profile-validation-plan.md)). O runtime tem preset de release (`web-runtime-release`).

## Pré-voo no navegador

Na janela **Export to Web**, problemas achados pelo pré-voo (depois do export, no botão de teste ou importados de um
JSON) aparecem numa tela própria, um por página, com o log do compilador ou o traceback e **Copiar log**.

Abrir o pacote com `?preflight=1` mostra e expõe (`window.rangePreflight()`) o relatório `range-web-preflight` v1:
isolamento de origem, WebGL, status/MIME/SHA-256 de cada arquivo contra o `manifest.json`, perda de contexto e
erros de shader/Python extraídos do log. `PREFLIGHT_OUT=pf.json node tools/web/verify-package.cjs <url>` grava o
relatório; `range_web.preflight.check_preflight` o converte em resultados. A extração de shader/Python é heurística.

## Gerar o pacote

Pré-requisito: `RangeRuntime.{js,wasm,data}` gerados (a partir de `source/`, com o emsdk ativo) por
`cmake --preset web-runtime-release && cmake --build --preset web-runtime-release` (saída em `build-web-release/bin`,
use `--runtime-dir build-web-release/bin`) ou, para depuração, pelo preset `web-runtime` (`build-web/bin`).

```
python tools/web/package-web.py --game caminho/jogo.range --name meu-jogo --version 0.1.0 --zip
```

- A página tem botão "Tela cheia" (aparece depois de "Jogar"; no Android tenta travar em paisagem; oculto no
  iPhone, que não tem Fullscreen API para páginas).
- Nome do `.range` com espaço, acento ou caractere inválido é ajustado sozinho para o FS virtual (`Meu Jogo Ação.range`
  → `Meu_Jogo_Acao.range`; nome só com caracteres não ASCII vira `game.range`). O arquivo original não é alterado.
- `--extra arquivo.py` (repetível) coloca módulos ao lado do `.range` no FS virtual `/` (mesmo diretório
  do jogo, que entra no `sys.path`). Dependências dinâmicas não são descobertas: declare-as.
- Saída em `build-web/dist/<name>/` (troca o pacote anterior só depois de o novo estar completo) e, com `--zip`,
  `<name>-<version>-web.zip` (ou o caminho de `--zip-out`) + `.sha256`. O ZIP tem `index.html` na raiz, sem
  `serve.py` e `HOSTING.md`, com `manifest.json` e `SHA256SUMS.txt` próprios; serve direto como jogo HTML no
  itch.io, e o empacotador avisa (`ITCH <código> <valor>`) se passar dos limites de lá.
- Tela de carregamento: `--title` (aba e tela), `--splash imagem` (fundo; PNG, JPG, WebP ou GIF) e
  `--accent #rrggbb` (botão Jogar e barra; o texto do botão fica preto ou branco pelo contraste).
- **Browser Test > Test on phone (Wi-Fi)** serve o pacote exportado para a rede local (porta 8765, ou outra
  livre) e mostra o endereço para digitar no celular. Só saem os arquivos do pacote (sem `serve.py` e
  `HOSTING.md`); qualquer aparelho da rede pode baixá-los até **Stop server**, abrir outro arquivo ou fechar o
  editor. Libere o editor no firewall do Windows. Como é `http`, o navegador não dá microfone, sensores de
  inclinação nem tela sempre acesa; para isso use o cabo (`adb reverse`, endereço `localhost`).
- No editor, as mesmas opções estão em **Loading Screen** e em **Export > Create ZIP (itch.io)**; o ZIP sai
  como `<jogo>-web.zip` ao lado da pasta de destino. Título vazio usa o nome do arquivo.
- O pacote contém `index.html` (página de produção), `RangeRuntime.*`, `game/`, `manifest.json` (hashes,
  requisitos, avisos), `SHA256SUMS.txt`, `serve.py` e `HOSTING.md`.

## Janela Export to Web

**File > Export Game To Web...** (ou o botão **Export to Web...** no topo do painel Web) abre as mesmas opções do
painel em cinco passos: Jogo, Controles, Opções, Exportar e Testar. "Save and export" salva o `.range` antes.
Os textos seguem o idioma do editor.

## Janela Export to Android

**File > Export Game To Android...** (ou o botão **Export to Android...** no topo do painel Android) abre as mesmas
opções do painel em cinco passos: App, Build, Assinatura, Ferramentas e Instalar. O Gradle roda numa thread e a
janela mostra o andamento; se o pacote Web estiver desatualizado, ele é gerado de novo antes (o editor para por
alguns segundos). O painel Android virou **Export Window** + **Classic Menu** (caixas recolhíveis).

## Testar localmente

**No editor (recomendado):** em Properties > Export Game > Web (Range), **Abrir no navegador** sobe um servidor local numa
porta livre e abre o jogo no navegador padrão (clique em **Jogar**). O botão só fica ativo com o pacote exportado e
atualizado em relação ao `.range` salvo; caso contrário o painel mostra o motivo. **Parar servidor** encerra
(o servidor também morre com o editor). A opção **Abrir após exportar** faz isso ao fim do Exportar Web.
**Testar pacote no navegador** (pré-voo) também só libera com pacote e Chrome/Edge disponíveis.

Na linha de comando:

```
cd build-web/dist/meu-jogo && python serve.py 8080
```

Abra http://localhost:8080/, espere o botão **Jogar** e clique (dá foco ao canvas). `?debug=1` mostra o log do runtime.

Controle na tela: aparece sozinho em tela de toque (`pointer: coarse`) e vira o gamepad 0 do jogo (`logic.joysticks[0]`,
sensor Joystick, Input System), somado a um controle físico. `?touch=1` mostra no PC (clique e arraste com o mouse),
`?touch=0` esconde; `?touchlayout=` e `?touchstick=dynamic|fixed` trocam o layout só nessa visita.
Com um layout ativo, o botão **Controles: ligados/desligados** fica no canto superior direito, disponível
também em tela cheia. Desligue para tocar nos menus do jogo: direcionais, botões e suas áreas invisíveis
são removidos, e as entradas virtuais são zeradas. Ligue novamente para jogar; o layout atual é preservado.
A troca é manual, começa ligada e não altera o tamanho do canvas. `none` e `?touch=0` não mostram esse botão.
Pacotes já publicados precisam ser exportados novamente para receber a mudança; o APK herda o mesmo HTML.
Layouts `stick`, `dpad` e `twin` viram o gamepad 0; `wasd` (stick = W/A/S/D, botão = espaço) e `arrows` (d-pad = setas,
espaço e Enter) apertam teclas, para jogos que leem teclado — somadas às do teclado físico sem uma soltar a outra.
`fps` é para primeira pessoa com teclado e mouse: stick esquerdo = W/A/S/D, stick direito move o mouse (olhar em volta,
só com o cursor escondido, como no mouse-look), botões = espaço e botão esquerdo do mouse.
Com a página escondida (app em segundo plano, outra aba) o áudio é suspenso e volta ao reabrir.

**Controles personalizados:** o botão **Edit touch controls** (caixa Touch Controls) abre no navegador um editor
visual: arrastar, escolher o que cada controle aperta (gamepad, tecla ou mouse), tamanho e texto, adicionar e remover,
prévia em proporções de celular e tablet (com o jogo ao fundo, se já foi exportado) e avisos de sobreposição ou
controle fora da tela. Ele salva `touch_layout.json` ao lado do `.range` e seleciona **Custom**; exporte de novo para
aplicar (o APK herda). O servidor do editor só atende este computador, nunca a rede, e o editor não entra no jogo
publicado. Pela linha de comando: `package-web.py --touch-file touch_layout.json`. Formato (versão 1):
`{"version": 1, "controls": [...]}`, com `stick` (`side`, `pos`, um de `axes`/`keys`/`look`), `dpad` (`anchor`, `pos`,
`keys` opcional), `button` (`anchor`, `pos`, um de `bit`/`axis`+`value`/`key`; `size`, `label` opcionais) e `tilt`
(`axis`, `full`). `pos` é o centro, em unidades do tamanho de botão, a partir do canto `anchor` (`bl`, `br`, `tl`,
`tr`; no topo conta abaixo dos botões da página). Arquivo ausente ou inválido interrompe o export com o motivo.
O botão de troca do layout de corrida não existe no personalizado.
O layout do pacote é escolhido no editor em Properties > Export Game > Web (Range) > **Controle na tela** (o export Android
usa o mesmo, porque embute este pacote) ou, na linha de comando, por `package-web.py --touch-layout` (`none` desliga)
e `--touch-stick`; fica registrado em `manifest.json` (`touch_controls`). O Validar Web avisa (WEB-INPUT-001) sensor
Keyboard/Joystick ou ação do Input System que o layout escolhido não aperta; teclado lido direto em Python não é
detectado. Os mapas do Input System (`KeyMapping/*.json` ao lado do `.range`) vão no pacote pelo export do editor.

Verificação automatizada (só logs/estado, **não** julga o visual): com um Chrome aberto com
`--remote-debugging-port=9333`, rode `node tools/web/verify-package.cjs http://127.0.0.1:8080/ 9333`.
Sai com 0 se o botão liberar, sem erro visível, aborto ou exceção.
Se `node` não estiver no PATH, use o do emsdk (ex.: `D:/emsdk/node/24.19.0_64bit/node.exe`).
`node tools/web/verify-persistence.cjs <url> 9333` testa a persistência: grava um token em `/saves`, faz `syncfs`, recarrega
e confere que o arquivo voltou do IndexedDB (usa `Module.FS`, exposto pelo pre-js). Cobre a camada IDBFS.
`node tools/web/verify-touch.cjs <url> 9333` testa o controle na tela com dois dedos emulados (stick + botão A juntos,
dois botões juntos, dedo arrastado para fora do stick, soltura em `touchcancel`, ao perder o foco e com a página
escondida, toque fora dos controles) e o layout `wasd` (W e espaço no jogo, W do teclado físico mantido
quando o toque solta) e uma ação do `KeyMapping/Pad.json` pelo toque (empacote com
`--extra projects-teste/pad/KeyMapping/Pad.json --extra-root projects-teste/pad`); `verify-pad.cjs` testa só a ponte `Module.rangePad`, sem controle
físico ligado. Os dois esperam a cena de `tools/tests/web_profile/make_pad_project.py`.
`node tools/web/verify-save.cjs <url> 9333` testa `saveGlobalDict`/`loadGlobalDict` de ponta a ponta num pacote gerado de
`tools/create_web_save_scene.py` (`RangeEngine -b --python ...`): grava numa sessão, recarrega e confere a leitura. Não use `--virtual-time-budget` com
`--dump-dom`: trava o `syncfs` do IndexedDB e o runtime fica esperando `idbfs-initial-sync`.

## Requisitos de hospedagem

### Teste auditivo de Reverb Area

`RangeEngine -b --python tools/create_web_reverb_ab_scene.py` gera
`build-web/reverb-ab/reverb-ab.range`, com WAV empacotado e som harmônico contínuo.
Exporte com `package-web.py --game build-web/reverb-ab/reverb-ab.range --name reverb-ab
--version 0.1.1 --runtime-dir build-web-release/bin`. Para mostrar o estado, inclua
`tools/web/reverb-ab-status.js` no fim do HTML; a indicação acompanha o log real da engine.
Reverb solicitado: gain 1, decaimento 10 s, reflexões 3 e cauda 10 (versão 0.1.1).
O listener fica fixo e a área CAVERN entra/sai a cada dois segundos, preservando a fonte e seu volume.
`node tools/web/verify-reverb-ab.cjs <url>` verifica estados, intervalos e saída AudioWorklet;
requer Edge e a instalação local de playwright-core em `debug-logs/atlas-browser/node_modules/`.
EFX não está disponível no backend Web SDL: alternar os parâmetros não comprova efeito no som.
A confirmação auditiva deve distinguir reprodução do som de aplicação real do reverb.

- Servidor estático com `.wasm` como `application/wasm`; habilitar gzip/brotli em `.wasm`/`.js`/`.data`.
- Compressão medida (gzip nível 6): `.wasm` 20,3 → 8,0 MiB, `.data` 24,8 → 8,4 MiB, `.js` 0,9 → 0,2 MiB; o download
  cai de ~46 para ~17 MiB. Receitas por host (Netlify, GitHub Pages, itch.io, nginx, Apache) e o `curl -sI` de conferência
  estão no `HOSTING.md` gerado em cada pacote.
- **COOP/COEP não são necessários**: o preset atual não usa pthreads (o `TaskScheduler` loga
  "failed to launch thread" e segue serial).
- Piso gráfico: WebGL 2 (o preset fixa `MIN/MAX_WEBGL_VERSION=2`).
- Saves ficam no IndexedDB, por origem; trocar de domínio ou limpar dados do site apaga o save.
- Ao publicar nova versão, mude `--version`: os arquivos são pedidos com `?v=<versao>`.

## Limitações conhecidas do pacote atual

- O `.data` do runtime embute a stdlib do Python e `release/scripts`; o jogo vem de `game/`. O preload `untitled.range` (TEMP) foi removido.
- Release (`-O2`, sem `SAFE_HEAP`/`ASSERTIONS`): `.wasm` 19,9 MB (debug 25,4 MB), `.js` 0,9 MB (debug 2,1 MB); pacote ~44,8 MiB
  (zip 16,3 MB). O `.data` (~25 MB) domina e ainda é candidato a enxugar.
- Áudio: Audaspace + SDL2 (Web Audio), WAV, MP3 e OGG (dr_mp3 e stb_vorbis, domínio público; sem efeitos OpenAL, módulo Python `aud` sem numpy (`Sound.data()`/`buffer()` indisponíveis); erros de `aud` como arquivo inexistente/corrompido viram exceção Python e não derrubam o jogo); o navegador só libera o som após um gesto do usuário (botão Jogar). Toque vira clique de mouse (emulação do SDL); não há API multitouch.
- Aceite manual do usuário (2026-09-18): entrada, filtros 2D, gamepad e save (`SAVED`/`LOADED` após recarregar) OK. Persistência IDBFS verificada.
