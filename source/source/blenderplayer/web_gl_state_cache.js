/* Web: getParameter() is a synchronous round trip to the GPU process in Firefox (about 0.1 ms each).
 * The engine and Emscripten's GL emulation ask for these bindings dozens of times per frame, so
 * they are tracked here and answered without asking the browser. */
(function () {
  if (typeof WebGL2RenderingContext === 'undefined') return;
  var P = WebGL2RenderingContext.prototype;
  var ELEMENT = 0x8893, ELEMENT_BINDING = 0x8895, FRAMEBUFFER = 0x8D40, DRAW_FRAMEBUFFER = 0x8CA9,
      DRAW_BINDING = 0x8CA6, MAX_DRAW = 0x8824, DRAW0 = 0x8825;
  function state(gl) {
    return gl.rangeState || (gl.rangeState = {vao: null, ibo: new Map(), draw: null, bufs: new Map(), max: 0});
  }
  function wrap(name, after) {
    var real = P[name];
    P[name] = function (a, b) {
      var result = real.apply(this, arguments);
      after(state(this), a, b);
      return result;
    };
  }
  wrap('bindVertexArray', function (s, vao) { s.vao = vao || null; });
  wrap('bindBuffer', function (s, target, buffer) { if (target === ELEMENT) s.ibo.set(s.vao, buffer || null); });
  wrap('deleteBuffer', function (s, buffer) { if (buffer && s.ibo.get(s.vao) === buffer) s.ibo.set(s.vao, null); });
  wrap('deleteVertexArray', function (s, vao) { if (vao) { s.ibo.delete(vao); if (s.vao === vao) s.vao = null; } });
  wrap('bindFramebuffer', function (s, target, fb) {
    if (target === FRAMEBUFFER || target === DRAW_FRAMEBUFFER) s.draw = fb || null;
  });
  wrap('deleteFramebuffer', function (s, fb) { if (fb) { s.bufs.delete(fb); if (s.draw === fb) s.draw = null; } });
  wrap('drawBuffers', function (s, list) { s.bufs.set(s.draw, Array.prototype.slice.call(list)); });
  var get = P.getParameter;
  P.getParameter = function (name) {
    var s = state(this);
    if (name === ELEMENT_BINDING) return s.ibo.get(s.vao) || null;
    if (name === DRAW_BINDING) return s.draw;
    if (name === MAX_DRAW) return s.max || (s.max = get.call(this, name));
    if (name >= DRAW0 && name < DRAW0 + 16) {
      var list = s.bufs.get(s.draw), i = name - DRAW0;
      if (list) return i < list.length ? list[i] : 0;
      /* Never set: BACK on the canvas, COLOR_ATTACHMENT0 on a framebuffer, NONE for the rest. */
      return i ? 0 : (s.draw ? 0x8CE0 : 0x0405);
    }
    return get.call(this, name);
  };
})();
