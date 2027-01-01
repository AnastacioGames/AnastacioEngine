// @name Cloth Flipbook
// @category Shading
// @description Dobras de tecido assadas de uma simulacao (cloth + vento) num flipbook em loop perfeito: soma o delta do quadro atual ao normal map ligado em base (espaco tangente) e devolve o novo normal map; ligue a saida num Normal Map. A mascara (mais clara = mais mexe) e o Wind (0 = parado) mandam. Comande o Wind pelo jogo: material.setScriptUniform("u_wind", ...).
// @output color
// @input base: color = 0.5, 0.5, 1
// @input flip: color = 0.5, 0.5, 0.5
// @input mask: gray = 0
// @param wind: float(0, 2) = 0
// @param amount: float(0, 3) = 1.0
// @param speed: float(0, 4) = 0.6

// Valores da grade do flipbook (tools/camisa_flipbook_v2.py grava o .json; tools/camisa_material_v2.py troca estas linhas):
const vec4 FLIP_BOX = vec4(0.0, 0.0, 1.0, 1.0);      // caixa dos UVs (u0, v0, u1, v1) que cada quadro cobre
const vec2 FLIP_GRID = vec2(8.0, 4.0);               // colunas, linhas
const float FLIP_FRAMES = 32.0;                      // quadros do ciclo
const float FLIP_ESC = 2.0;                          // delta = (valor - 0.5) / FLIP_ESC
const vec2 FLIP_CELL = vec2(256.0, 256.0);           // pixels de um quadro (para nao sangrar para o vizinho)

vec2 flip_delta(float frame, vec2 f)
{
    float col = mod(frame, FLIP_GRID.x);
    float row = floor(frame / FLIP_GRID.x);
    vec2 uvc = (vec2(col, row) + f) / FLIP_GRID;
    return (in_flip(uvc).rg - 0.5) / FLIP_ESC;
}

// Com Wind = 0 (ou mascara preta) o normal map de base sai intacto.
vec4 node(vec2 uv)
{
    vec4 b = in_base(uv);
    float m = pow(clamp(in_mask(uv), 0.0, 1.0), 1.5) * clamp(params.wind, 0.0, 2.0);
    if (m <= 0.001)
        return b;
    vec2 f = (uv - FLIP_BOX.xy) / (FLIP_BOX.zw - FLIP_BOX.xy);
    vec2 pad = 0.75 / FLIP_CELL;
    f = clamp(f, pad, 1.0 - pad);
    float t = fract(TIME * params.speed) * FLIP_FRAMES;   // quadro fracionario: mistura o atual com o proximo
    float f0 = floor(t);
    float f1 = mod(f0 + 1.0, FLIP_FRAMES);
    vec2 d = mix(flip_delta(f0, f), flip_delta(f1, f), t - f0);
    vec3 n = b.rgb * 2.0 - 1.0;
    n.xy += params.amount * m * d;
    return vec4(normalize(n) * 0.5 + 0.5, b.a);
}
