// @name Interior Mapping
// @category Images
// @description Interiores falsos para fachadas: cada janela mostra um quarto (fundo, paredes, piso e teto) por raio, sem geometria. Ligue no Color do material e use o alpha/mascara das janelas para misturar com a parede.
// @output color
// @surface
// @param atlas: image
// @param room_w: float(0.1, 100) = 3
// @param room_h: float(0.1, 100) = 3
// @param room_depth: float(0.1, 100) = 4
// @param offset_x: float(-100, 100) = 0
// @param offset_y: float(-100, 100) = 0
// @param variation: float(0, 1) = 1
// @param dark_rooms: float(0, 1) = 0.3

// Interior Mapping (ideia de Joost van Dongen, 2008), escrito do zero. A fachada é um plano nos eixos do
// objeto; o eixo da normal dominante é a profundidade, Z (ou Y se a fachada olha para Z) é "para cima".
// O raio do olho entra pela fachada e acha o primeiro plano da grade de quartos (largura room_w, altura
// room_h, fundo room_depth). Atlas 2x2: [0,0] fundo, [1,0] parede lateral, [0,1] piso, [1,1] teto
// (linha 0 embaixo). Cada quarto sorteia, por célula, se espelha o lado e se está apagado (dark_rooms).

float ima_hash(vec2 c)
{
    return fract(sin(dot(c, vec2(127.1, 311.7))) * 43758.5453);
}

vec3 ima_srgb_to_linear(vec3 c)
{
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec4 ima_read(vec2 cell, vec2 uv)
{
    float m = 0.5 / max(res().y * 0.5, 1.0);
    vec2 c = clamp(uv, vec2(m), vec2(1.0 - m));
    return img_atlas_lod((cell + c) * 0.5, 0.0);
}

vec4 node(vec2 uv)
{
    Surface s = surface(uv);
    vec3 an = abs(s.normal);
    vec3 md = (an.x >= an.y && an.x >= an.z) ? vec3(1.0, 0.0, 0.0) : ((an.y >= an.z) ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0));
    vec3 mu = (md.z > 0.5) ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0);
    vec3 ms = vec3(1.0) - md - mu;
    float inward = (dot(s.normal, md) > 0.0) ? -1.0 : 1.0;

    vec3 dir = normalize(s.view);
    float dd = max(dot(dir, md) * inward, 1e-3);

    vec2 size = vec2(params.room_w, params.room_h);
    vec2 p2 = (vec2(dot(s.position, ms), dot(s.position, mu)) + vec2(params.offset_x, params.offset_y)) / size;
    vec2 d2 = vec2(dot(dir, ms), dot(dir, mu)) / size;

    // Cell the ray starts in (nudged along the ray so a point exactly on a plane goes into the room).
    vec2 cell = floor(p2 + d2 * 1e-3);
    vec2 d2s = vec2(abs(d2.x) < 1e-6 ? 1e-6 : d2.x, abs(d2.y) < 1e-6 ? 1e-6 : d2.y);
    vec2 tw = (cell + step(vec2(0.0), d2s) - p2) / d2s;
    float t_back = params.room_depth / dd;
    float t = min(min(tw.x, tw.y), t_back);

    vec2 hp = p2 + d2 * t - cell;
    float z = clamp(dd * t / params.room_depth, 0.0, 1.0);

    float h1 = ima_hash(cell);
    float h2 = ima_hash(cell + vec2(17.0, 5.0));
    bool flip = (params.variation > 0.0) && (h1 < 0.5 * params.variation);

    vec4 c;
    if (t >= t_back - 1e-5) {
        c = ima_read(vec2(0.0, 0.0), vec2(flip ? 1.0 - hp.x : hp.x, hp.y));
    }
    else if (tw.x <= tw.y) {
        // Side wall: depth along U, height along V; the right wall is mirrored.
        c = ima_read(vec2(1.0, 0.0), vec2(d2s.x > 0.0 ? 1.0 - z : z, hp.y));
    }
    else if (d2s.y < 0.0) {
        c = ima_read(vec2(0.0, 1.0), vec2(flip ? 1.0 - hp.x : hp.x, z));
    }
    else {
        c = ima_read(vec2(1.0, 1.0), vec2(flip ? 1.0 - hp.x : hp.x, z));
    }

    float lit = (h2 < params.dark_rooms) ? 0.15 : 1.0;
    return vec4(ima_srgb_to_linear(clamp(c.rgb, 0.0, 1.0)) * lit, 1.0);
}
