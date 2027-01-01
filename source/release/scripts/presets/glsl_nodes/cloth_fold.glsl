// @name Cloth Fold
// @category Shading
// @description Dobras suaves de tecido justo que aparecem e somem (não correm): mexe no normal onde a máscara é clara, mais forte onde ela é mais clara. Comande Wind pelo jogo: material.setScriptUniform("u_wind", ...).
// @shading
// @input mask: gray = 0
// @param wind: float(0, 2) = 0
// @param amount: float(0, 3) = 1.0
// @param speed: float(0, 12) = 2.2
// @param scale: float(1, 100) = 14

// Vincos horizontais fixos no tecido (o UV não anda); só a força de cada um sobe e desce devagar, cada um no seu
// ritmo, como a camisa dobrando e desdobrando no corpo. A máscara entra elevada a 1,5: a barra pesa muito mais que o
// peito. Com Wind = 0 (ou máscara preta) o normal sai intacto.
void node(inout Shade c)
{
    float m = in_mask(c.uv);
    m = pow(m, 1.5) * clamp(params.wind, 0.0, 2.0);
    if (m <= 0.001)
        return;
    vec3 n = normalize(c.normal);
    vec3 ref = abs(n.z) < 0.9 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 t = normalize(cross(ref, n));
    vec3 b = cross(n, t);
    vec2 q = c.uv * params.scale;
    float ph = TIME * params.speed;
    float a1 = 0.5 + 0.5 * sin(ph + sin(q.x * 0.6 + q.y) * 1.4);
    float a2 = 0.5 + 0.5 * sin(ph * 0.71 + 2.1 + cos(q.y * 0.9 - q.x * 0.5) * 1.4);
    float v1 = sin(q.y + 0.4 * sin(q.x * 0.5)) * a1;
    float v2 = sin(q.y * 1.7 - q.x * 0.3 + 1.3) * a2;
    float h = sin(q.x * 1.2 + q.y * 0.5 + 0.8) * mix(a1, a2, 0.5);
    c.normal = normalize(n + params.amount * m * (b * (v1 + v2) * 0.5 + t * h * 0.3));
}
