// Reinicio e troca de .range no Web, num pacote de tools/create_web_restart_scene.py
// (a.range como jogo, b.range como --extra; ver tools/web/test-restart.py). So le o console.
//
// Uso: node tools/web/verify-restart.cjs http://127.0.0.1:8791/ [porta-cdp=9333] [segundos=40] [restart|pyloop|stress]
// Se o alvo nao deixa abrir aba (Chrome do Android, WebView do APK), usa a pagina que ja existe.
const url = process.argv[2];
const port = process.argv[3] || '9333';
const seconds = Number(process.argv[4] || 40);
const mode = process.argv[5] || 'restart';
const A = [1, 2, 3].map(n => 'BOOT A n=' + n);
const EXPECTED = {
  restart: [...A, 'BOOT B n=4', 'QUIT'],
  // restartGame() sempre recarrega o arquivo com que o jogo foi aberto, mesmo chamado de b.range.
  pyloop: [...A, 'BOOT B n=4', 'BOOT A n=5', 'BOOT B n=6', 'QUIT'],
  stress: [...Array.from({ length: 30 }, (_, i) => 'BOOT S n=' + (i + 1)), 'QUIT'],
};
if (!url) { console.error('uso: verify-restart.cjs <url> [porta-cdp] [segundos]'); process.exit(2); }

(async () => {
  const base = `http://127.0.0.1:${port}/json`;
  const created = await fetch(`${base}/new?about:blank`, { method: 'PUT' }).then(r => (r.ok ? r.json() : null)).catch(() => null);
  let target = created;
  for (let i = 0; i < 20 && !target; i++) {
    const list = await fetch(`${base}/list`).then(r => r.json()).catch(() => []);
    target = list.find(t => t.type === 'page' && t.url.startsWith(url));
    if (!target) await new Promise(r => setTimeout(r, 500));
  }
  if (!target) { console.error('FALHA nenhuma pagina no DevTools da porta ' + port); process.exit(1); }
  const ws = new WebSocket(target.webSocketDebuggerUrl);
  await new Promise(r => (ws.onopen = r));
  let id = 0; const pending = new Map(); const log = [];
  ws.onmessage = e => {
    const m = JSON.parse(e.data);
    if (m.id) { pending.get(m.id)?.(m.result); pending.delete(m.id); }
    else if (m.method === 'Runtime.executionContextsCleared') { if (process.env.RESTART_TRACE) log.push('--- pagina recarregada'); else log.length = 0; }
    else if (m.method === 'Runtime.consoleAPICalled') log.push(m.params.args.map(a => a.value ?? a.description ?? '').join(' '));
    else if (m.method === 'Runtime.exceptionThrown') log.push('EXCEPTION ' + (m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text));
  };
  const call = (method, params = {}) => new Promise(r => { pending.set(++id, r); ws.send(JSON.stringify({ id, method, params })); });
  const evalJs = async expr => (await call('Runtime.evaluate', { expression: expr, returnByValue: true, awaitPromise: true, userGesture: true })).result?.value;
  const sleep = ms => new Promise(r => setTimeout(r, ms));

  await call('Runtime.enable'); await call('Page.enable');
  await call('Network.enable'); await call('Network.setCacheDisabled', { cacheDisabled: true });
  await call('Page.navigate', { url });
  let ready = false;
  for (let i = 0; i < seconds * 2 && !ready; i++) {
    await sleep(500);
    ready = await evalJs(`(function(){var b=document.getElementById('play');return !!b&&!b.disabled;})()`);
  }
  if (ready) {
    await evalJs(`(function(){var q=Module.onRangeQuit;Module.onRangeQuit=function(){console.log('[web-restart] QUIT');
        var self=this,a=arguments;if(q)setTimeout(function(){q.apply(self,a);},2000);};
      document.getElementById('play').click();})()`);
    for (let i = 0; i < seconds * 2 && !log.some(l => l.includes('[web-restart] QUIT')); i++) await sleep(500);
  }

  const marks = log.filter(l => l.includes('[web-restart]')).map(l => l.replace(/^.*\[web-restart\] /, ''));
  const expected = EXPECTED[mode];
  const ok = JSON.stringify(marks) === JSON.stringify(expected);
  console.log((ok ? 'OK   ' : 'FALHA') + ' ' + mode + ': ' + (marks.join(' | ') || '(nada)') + ' [pronto=' + ready + ']');
  const bad = log.filter(l => /EXCEPTION|Aborted|RuntimeError|Traceback|Error/.test(l));
  if (bad.length) console.log(bad.slice(0, 20).join('\n'));
  if (process.env.RESTART_TRACE) console.log(log.filter(l => /web-restart|EXCEPTION|recarregada|audio/i.test(l)).join(String.fromCharCode(10)));
  if (!ok) console.log('--- fim do log ---\n' + log.slice(-25).join('\n'));

  if (created) await fetch(`${base}/close/${target.id}`);
  process.exitCode = ok ? 0 : 1;
  await new Promise(r => { ws.onclose = r; ws.close(); });
})();
