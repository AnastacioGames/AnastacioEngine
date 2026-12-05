// @name Box Impostor Interior
// @category Impostor
// @description Box impostor com janelas Interior Mapping. Usado pelo Bake Box Impostor quando o objeto tem material com coordenada Interior.
// @output color
// @surface
// @output_normal
// @param color: image
// @param data: image
// @param imap: image
// @param room: image
// @param layer1: image
// @param layer2: image
// @param extent: float(0.0001, 10000) = 1
// @param box_x: float(0.0001, 10000) = 1
// @param box_y: float(0.0001, 10000) = 1
// @param box_z: float(0.0001, 10000) = 1
// @param center_x: float(-10000, 10000) = 0
// @param center_y: float(-10000, 10000) = 0
// @param center_z: float(-10000, 10000) = 0

// So o modo Box de box_impostor.glsl (mesmo atlas de cor e dados), mais o comodo atras das janelas
// com a mesma matematica de mtex_interior (gpu_shader_material.glsl); manter os dois iguais.
// "imap" (anastacio_impostor_interior.py): 4 faixas empilhadas, cada uma no layout 3x2 do atlas,
// 2 numeros de 12 bits por texel (RGB): 0 centro da janela na face, 1 meio tamanho com sinal
// (0 = nao e janela), 2 celula do comodo (para o sorteio sair igual ao do predio); a faixa 3 tem
// as constantes do comodo nos primeiros texels.
// Alpha da saida: parede (1) ou janela (0), para o material iluminar so a parede. Borda exata (sem
// mistura): um pixel meio parede meio comodo acenderia com a luz da parede.

void imp_axes(int k, out vec3 n, out vec3 u, out vec3 v)
{
    if (k == 0)      { n = vec3( 1.0, 0.0, 0.0); u = vec3( 0.0, 1.0, 0.0); v = vec3(0.0, 0.0, 1.0); }
    else if (k == 1) { n = vec3(-1.0, 0.0, 0.0); u = vec3( 0.0,-1.0, 0.0); v = vec3(0.0, 0.0, 1.0); }
    else if (k == 2) { n = vec3( 0.0, 1.0, 0.0); u = vec3(-1.0, 0.0, 0.0); v = vec3(0.0, 0.0, 1.0); }
    else if (k == 3) { n = vec3( 0.0,-1.0, 0.0); u = vec3( 1.0, 0.0, 0.0); v = vec3(0.0, 0.0, 1.0); }
    else if (k == 4) { n = vec3( 0.0, 0.0, 1.0); u = vec3( 1.0, 0.0, 0.0); v = vec3(0.0, 1.0, 0.0); }
    else             { n = vec3( 0.0, 0.0,-1.0); u = vec3( 1.0, 0.0, 0.0); v = vec3(0.0,-1.0, 0.0); }
}

// Atlas UV of point p (meters, cube center at 0) in view k, clamped half a texel inside the cell so
// linear filtering never reads the neighbour view; depth = how far p is behind the face (0..1).
vec2 imp_uv(int k, vec3 p, float ext, float margin, out float depth)
{
    vec3 n, u, v;
    imp_axes(k, n, u, v);
    vec2 c = clamp(vec2(dot(p, u), dot(p, v)) / ext * 0.5 + 0.5, vec2(margin), vec2(1.0 - margin));
    depth = (ext - dot(p, n)) / (2.0 * ext);
    float col = float(k - (k / 3) * 3);
    float row = float(k / 3);
    return (vec2(col, row) + c) / vec2(3.0, 2.0);
}

vec3 imp_srgb_to_linear(vec3 c)
{
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

// The two 12 bit numbers stored in the texel at st of strip "band".
vec2 imp_pair(vec2 st, float band)
{
    vec2 size = res() * vec2(1.0, 4.0);
    vec2 at = (floor(vec2(st.x, (st.y + band) / 4.0) * size) + 0.5) / size;
    vec3 c = floor(img_imap_lod(at, 0.0).rgb * 255.0 + 0.5);
    float low = floor(c.g / 16.0);
    return vec2(c.r * 16.0 + low, (c.g - low * 16.0) * 256.0 + c.b);
}

// Constant pair k (0..1 each).
vec2 imp_const(int k)
{
    return imp_pair(vec2((float(k) + 0.5) / res().x, 0.5 / res().y), 3.0) / 4095.0;
}

float imp_hash(vec2 cell, float salt)
{
    vec3 p = fract(vec3(cell.xyx) * 0.1031 + salt);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

// d = ray in room units per meter, dz = depth fraction per meter. Same as mtex_interior_project.
vec2 imp_project(vec2 p, vec2 d, float dz, float backwall)
{
    d.x = (abs(d.x) < 1e-6) ? 1e-6 : d.x;
    d.y = (abs(d.y) < 1e-6) ? 1e-6 : d.y;
    vec2 tside = (sign(d) - p) / d;
    float t = min(min(tside.x, tside.y), 1.0 / dz);
    float z = clamp(dz * t, 0.0, 1.0);
    return (p + d * t) / (1.0 + z * (1.0 / backwall - 1.0)) * 0.5 + 0.5;
}

// Tile of the atlas and gradients, as mtex_interior reads the photo (sRGB, like the color atlas).
vec4 imp_room_read(int which, vec2 st, vec2 gx, vec2 gy, vec2 cell, vec2 tiles, float mirror)
{
    if (imp_hash(cell, 0.17) < 0.5 * mirror) {
        st.x = 1.0 - st.x;
        gx.x = -gx.x;
        gy.x = -gy.x;
    }
    float index = floor(imp_hash(cell, 0.53) * tiles.x * tiles.y);
    vec2 tile = vec2(mod(index, tiles.x), floor(index / tiles.x));
    vec2 margin = min(0.5 * max(abs(gx), abs(gy)), vec2(0.25));
    st = clamp(st, margin, vec2(1.0) - margin);
    vec2 at = (tile + st) / tiles;
    if (which == 0) return img_room_grad(at, gx / tiles, gy / tiles);
    if (which == 1) return img_layer1_grad(at, gx / tiles, gy / tiles);
    return img_layer2_grad(at, gx / tiles, gy / tiles);
}

vec4 node(vec2 uv)
{
    Surface s = surface(uv);
    float ext = max(params.extent, 1e-4);
    vec3 center = vec3(params.center_x, params.center_y, params.center_z);
    vec3 p = s.position - center;
    vec3 dir = s.view;
    // Rays of the neighbour pixels, before any branch (derivatives).
    vec3 dpx = dFdx(p), dpy = dFdy(p), ddx = dFdx(dir), ddy = dFdy(dir);
    float margin = 0.5 / max(res().y * 0.5, 1.0);

    vec3 d = vec3(abs(dir.x) < 1e-6 ? 1e-6 : dir.x, abs(dir.y) < 1e-6 ? 1e-6 : dir.y,
                  abs(dir.z) < 1e-6 ? 1e-6 : dir.z);
    vec3 h = min(vec3(params.box_x, params.box_y, params.box_z), vec3(ext));
    vec3 b0 = (-h - p) / d;
    vec3 b1 = (h - p) / d;
    vec3 bn = min(b0, b1);
    vec3 bf = max(b0, b1);
    float b_in = max(max(bn.x, bn.y), bn.z);
    if (b_in >= min(min(bf.x, bf.y), bf.z)) {
        discard;
    }
    ivec3 views = ivec3(dir.x < 0.0 ? 0 : 1, dir.y < 0.0 ? 2 : 3, dir.z < 0.0 ? 4 : 5);
    vec3 q = p + dir * b_in;
    int k = (bn.x >= bn.y && bn.x >= bn.z) ? views.x : (bn.y >= bn.z) ? views.y : views.z;
    float dq;
    vec2 st_box = imp_uv(k, q, ext, margin, dq);
    vec4 c = img_color_lod(st_box, 0.0);
    if (c.a < 0.5) {
        discard;
    }
    vec3 rgb = imp_srgb_to_linear(clamp(c.rgb, 0.0, 1.0));

    vec3 fn, fu, fv;
    imp_axes(k, fn, fu, fv);
    vec2 face = vec2(dot(q, fu), dot(q, fv));
    // The texel's window; at the border between two windows the point may belong to the neighbour's.
    vec2 size = res();
    vec2 half_ = vec2(0.0), room_p = vec2(2.0), at = st_box;
    float wall = 1.0;
    // Face point of the neighbour pixels, relative to this one.
    float plane = dot(q, fn);
    float along = dot(dir, fn);
    along = (abs(along) < 1e-6) ? -1e-6 : along;
    vec3 vx = dir + ddx, vy = dir + ddy;
    vec3 ox = p + dpx, oy = p + dpy;
    vec3 qx = ox + vx * ((plane - dot(ox, fn)) / dot(vx, fn));
    vec3 qy = oy + vy * ((plane - dot(oy, fn)) / dot(vy, fn));
    vec2 face_x = vec2(dot(qx, fu), dot(qx, fv)) - face;
    vec2 face_y = vec2(dot(qy, fu), dot(qy, fv)) - face;
    for (int i = 0; i < 5; i++) {
        vec2 off = (i == 0) ? vec2(0.0) : (i == 1) ? vec2(1.0, 0.0) : (i == 2) ? vec2(-1.0, 0.0) :
                   (i == 3) ? vec2(0.0, 1.0) : vec2(0.0, -1.0);
        at = st_box + off / size;
        vec2 hc = imp_pair(at, 1.0);
        if (hc.x == 2047.0) {
            if (i == 0) {
                break;
            }
            continue;
        }
        half_ = (hc / 2047.0 - 1.0) * ext;
        vec2 cc = (imp_pair(at, 0.0) / 2047.0 - 1.0) * ext;
        room_p = (face - cc) / half_;
        if (all(lessThanEqual(abs(room_p), vec2(1.001)))) {
            break;
        }
    }
    if (all(lessThanEqual(abs(room_p), vec2(1.001)))) {
        wall = 0.0;
        vec2 cell = imp_pair(at, 2.0) - 2048.0;
        vec2 c0 = imp_const(0), c1 = imp_const(1), c2 = imp_const(2) * 4095.0;
        float depth = max(c0.x * 16.0 * 2.0 * abs(half_.y), 1e-6);
        float backwall = clamp(c0.y, 0.05, 1.0);
        vec2 tiles = max(floor(c2 + 0.5), vec2(1.0));

        vec2 step_x = face_x / half_;
        vec2 step_y = face_y / half_;

        vec2 rd = vec2(dot(dir, fu), dot(dir, fv)) / half_;
        float dz = max(abs(along) / depth, 1e-6);
        vec2 st = imp_project(room_p, rd, dz, backwall);
        float sx = any(greaterThan(abs(room_p + step_x), vec2(1.0))) ? -1.0 : 1.0;
        float sy = any(greaterThan(abs(room_p + step_y), vec2(1.0))) ? -1.0 : 1.0;
        vec2 gx = (imp_project(clamp(room_p + sx * step_x, -1.0, 1.0),
                               vec2(dot(dir + sx * ddx, fu), dot(dir + sx * ddx, fv)) / half_,
                               max(abs(dot(dir + sx * ddx, fn)) / depth, 1e-6), backwall) - st) * sx;
        vec2 gy = (imp_project(clamp(room_p + sy * step_y, -1.0, 1.0),
                               vec2(dot(dir + sy * ddy, fu), dot(dir + sy * ddy, fv)) / half_,
                               max(abs(dot(dir + sy * ddy, fn)) / depth, 1e-6), backwall) - st) * sy;
        // Like the material: dark rooms scale the image values, then linear, then the layers mix.
        float light = (imp_hash(cell, 0.89) < c1.x) ? 0.12 : 1.0;
        rgb = imp_srgb_to_linear(imp_room_read(0, st, gx, gy, cell, tiles, c1.y).rgb * light);

        // Furniture and curtain cards, in the material's stack order (mtex_interior_card).
        vec2 ld = imp_const(3);
        for (int i = 0; i < 2; i++) {
            float layer = (i == 0) ? ld.x : ld.y;
            if (layer <= 0.0) {
                continue;
            }
            float reach = layer / dz;
            vec2 lst = (room_p + rd * reach) * 0.5 + 0.5;
            if (any(greaterThan(abs(lst - 0.5), vec2(0.5)))) {
                continue;
            }
            vec2 lx = (room_p + step_x + vec2(dot(dir + ddx, fu), dot(dir + ddx, fv)) / half_ *
                       (layer * depth / max(abs(dot(dir + ddx, fn)), 1e-6))) * 0.5 + 0.5 - lst;
            vec2 ly = (room_p + step_y + vec2(dot(dir + ddy, fu), dot(dir + ddy, fv)) / half_ *
                       (layer * depth / max(abs(dot(dir + ddy, fn)), 1e-6))) * 0.5 + 0.5 - lst;
            vec2 lt = max(floor(imp_const(4 + i) * 4095.0 + 0.5), vec2(1.0));
            vec4 card = imp_room_read(i + 1, lst, lx, ly, cell, lt, c1.y);
            rgb = mix(rgb, imp_srgb_to_linear(card.rgb * light), card.a);
        }
    }

    surface_set_normal(img_data_lod(st_box, 0.0).rgb * 2.0 - 1.0);
    surface_set_position(q + center);
    gl_FragDepth = surface_depth(q + center);
    return vec4(rgb, wall);
}
