// @name Interior Room
// @category Images
// @description Interior Mapping por foto (a mesma conta da coordenada de textura Interior): cada UV 0..1 e a abertura de um comodo. Usado pelo Bake Room no modo PBR. Ligue as UVs em UV.
// @output color
// @surface
// @param room: image
// @param layer1: image
// @param layer2: image
// @param depth: float(0.01, 20) = 1
// @param back_wall: float(0.05, 1) = 0.5
// @param dark_rooms: float(0, 1) = 0
// @param random_mirror: float(0, 1) = 0
// @param layer1_depth: float(0, 1) = 0
// @param layer2_depth: float(0, 1) = 0

// Manter igual a mtex_interior (gpu_shader_material.glsl). layer_depth 0 = sem cartao.

float room_hash(vec2 cell, float salt)
{
    vec3 p = fract(vec3(cell.xyx) * 0.1031 + salt);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

vec3 room_linear(vec3 c)
{
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec2 room_project(vec2 p, vec3 view, vec3 du, vec3 dv, vec3 nor, float depth, float backwall)
{
    vec2 d = 2.0 * vec2(dot(view, du), dot(view, dv));
    d.x = (abs(d.x) < 1e-6) ? 1e-6 : d.x;
    d.y = (abs(d.y) < 1e-6) ? 1e-6 : d.y;
    float dz = max(abs(dot(view, nor)) / depth, 1e-6);
    vec2 tside = (sign(d) - p) / d;
    float t = min(min(tside.x, tside.y), 1.0 / dz);
    float z = clamp(dz * t, 0.0, 1.0);
    return (p + d * t) / (1.0 + z * (1.0 / backwall - 1.0)) * 0.5 + 0.5;
}

vec2 room_card(vec2 p, vec3 view, vec3 du, vec3 dv, vec3 nor, float depth, float layer)
{
    vec2 d = 2.0 * vec2(dot(view, du), dot(view, dv));
    float dz = max(abs(dot(view, nor)) / depth, 1e-6);
    return (p + d * (layer / dz)) * 0.5 + 0.5;
}

// Mirrors st like the room does and keeps the base level filter inside the photo.
vec2 room_fit(inout vec2 gx, inout vec2 gy, vec2 st, float mirrored)
{
    if (mirrored > 0.5) {
        st.x = 1.0 - st.x;
        gx.x = -gx.x;
        gy.x = -gy.x;
    }
    vec2 margin = min(0.5 * max(abs(gx), abs(gy)), vec2(0.25));
    return clamp(st, margin, vec2(1.0) - margin);
}

vec4 node(vec2 uv)
{
    Surface s = surface(uv);
    vec3 view = s.view;
    vec3 dp1 = dFdx(s.position), dp2 = dFdy(s.position);
    vec2 du1 = dFdx(uv), du2 = dFdy(uv);
    vec3 dv1 = dFdx(view), dv2 = dFdy(view);
    vec2 cell = floor(uv);
    vec2 p = fract(uv) * 2.0 - 1.0;

    float det = du1.x * du2.y - du2.x * du1.y;
    vec3 dpdu = dp1 * du2.y - dp2 * du1.y;
    vec3 dpdv = dp2 * du1.x - dp1 * du2.x;
    vec3 nor = cross(dpdu, dpdv);
    float nlen = length(nor);
    bool valid = det != 0.0 && nlen > 0.0;

    vec3 du = vec3(0.0), dv = vec3(0.0);
    float depth = 1e-6;
    float backwall = clamp(params.back_wall, 0.05, 1.0);
    vec2 st = fract(uv), gx = du1, gy = du2;
    if (valid) {
        dpdu /= det;
        dpdv /= det;
        nor /= nlen;
        float denom = dot(dpdu, cross(dpdv, nor));
        du = cross(dpdv, nor) / denom;
        dv = cross(nor, dpdu) / denom;
        depth = max(params.depth * length(dpdv), 1e-6);
        st = room_project(p, view, du, dv, nor, depth, backwall);
        float sx = any(greaterThan(abs(p + 2.0 * du1), vec2(1.0))) ? -1.0 : 1.0;
        float sy = any(greaterThan(abs(p + 2.0 * du2), vec2(1.0))) ? -1.0 : 1.0;
        vec2 px = clamp(p + sx * 2.0 * du1, -1.0, 1.0);
        vec2 py = clamp(p + sy * 2.0 * du2, -1.0, 1.0);
        gx = (room_project(px, view + sx * dv1, du, dv, nor, depth, backwall) - st) * sx;
        gy = (room_project(py, view + sy * dv2, du, dv, nor, depth, backwall) - st) * sy;
    }

    float mirrored = (room_hash(cell, 0.17) < 0.5 * params.random_mirror) ? 1.0 : 0.0;
    float light = (room_hash(cell, 0.89) < params.dark_rooms) ? 0.12 : 1.0;
    st = room_fit(gx, gy, st, mirrored);
    vec3 rgb = room_linear(clamp(img_room_grad(st, gx, gy).rgb * light, 0.0, 1.0));

    for (int i = 0; i < 2; i++) {
        float layer = (i == 0) ? params.layer1_depth : params.layer2_depth;
        if (!valid || layer <= 0.0) {
            continue;
        }
        vec2 at = room_card(p, view, du, dv, nor, depth, layer);
        if (any(greaterThan(abs(at - 0.5), vec2(0.5)))) {
            continue;
        }
        vec2 lx = room_card(p + 2.0 * du1, view + dv1, du, dv, nor, depth, layer) - at;
        vec2 ly = room_card(p + 2.0 * du2, view + dv2, du, dv, nor, depth, layer) - at;
        at = room_fit(lx, ly, at, mirrored);
        vec4 card = (i == 0) ? img_layer1_grad(at, lx, ly) : img_layer2_grad(at, lx, ly);
        rgb = mix(rgb, room_linear(clamp(card.rgb * light, 0.0, 1.0)), card.a);
    }
    return vec4(rgb, 1.0);
}
