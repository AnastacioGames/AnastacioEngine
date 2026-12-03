// Reinicio e troca de .range no Web, num pacote de tools/create_web_restart_scene.py
// (a.range como jogo, b.range como --extra). So le o console, sem julgamento visual.
//
// Uso: node tools/web/verify-restart.cjs http://127.0.0.1:8791/ [porta-cdp=9333] [segundos=40]
const url = process.argv[2];
const port = process.argv[3] || '9333';
const seconds = Number(process.argv[4] || 40);
if (!url) { console.error('uso: verify-restart.cjs <url> [porta-cdp] [segundos]'); process.exit(2); }

(async () => {
  const target = await (await fetch(`http://127.0.0.1:${port}/json/new?about:blank`, { method: 'PUT' })).json();
  const ws = new WebSocket(target.webSocketDebuggerUrl);
  await new Promise(r => (ws.onopen = r));
  let id = 0; const pending = new Map(); const log = [];
  ws.onmessage = e => {
    const m = JSON.parse(e.data);
    if (m.id) { pending.get(m.id)?.(m.result); pending.delete(m.id); }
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
    await evalJs(`(function(){var q=Module.onRangeQuit;Module.onRangeQuit=function(){console.log('[web-restart] QUIT');if(q)q.apply(this,arguments);};
      document.getElementById('play').click();})()`);
    for (let i = 0; i < seconds * 2 && !log.some(l => l.includes('[web-restart] QUIT')); i++) await sleep(500);
  }

  const marks = log.filter(l => l.includes('[web-restart]')).map(l => l.replace(/^.*\[web-restart\] /, ''));
  const expected = ['BOOT A n=1', 'BOOT A n=2', 'BOOT A n=3', 'BOOT B n=4', 'QUIT'];
  const ok = JSON.stringify(marks) === JSON.stringify(expected);
  console.log((ok ? 'OK   ' : 'FALHA') + ' sequencia: ' + (marks.join(' | ') || '(nada)') + ' [pronto=' + ready + ']');
  const bad = log.filter(l => /EXCEPTION|Aborted|RuntimeError|Traceback|Error/.test(l));
  if (bad.length) console.log(bad.slice(0, 20).join('\n'));
  if (!ok) console.log('--- fim do log ---\n' + log.slice(-25).join('\n'));

  await fetch(`http://127.0.0.1:${port}/json/close/${target.id}`);
  process.exitCode = ok ? 0 : 1;
  await new Promise(r => { ws.onclose = r; ws.close(); });
})();
