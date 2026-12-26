shader_type spatial;
render_mode cull_back, diffuse_burley, specular_schlick_ggx;

uniform vec3 paint_color : source_color = vec3(0.75, 0.34, 0.10);
uniform vec3 rust_color : source_color = vec3(0.34, 0.14, 0.06);
uniform float chrome_amount = 0.45;
uniform float hit_flash = 0.0;

float hash21(vec2 p) {
    p = fract(p * vec2(127.1, 311.7));
    p += dot(p, p + 34.5);
    return fract(p.x * p.y);
}

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), u.x),
               mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), u.x), u.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; i++) {
        v += a * vnoise(p);
        p *= 2.15;
        a *= 0.5;
    }
    return v;
}

void fragment() {
    vec2 uv = UV * 4.5;
    float rust_n = fbm(uv);
    float scratch_n = vnoise(vec2(UV.x * 24.0, UV.y * 5.0));

    // 2. Normal Mapping: dents, panel ribs, and rough rust pitting
    float eps = 0.03;
    float h = rust_n * 0.7 + scratch_n * 0.3;
    float hx = fbm(uv + vec2(eps, 0.0)) * 0.7 + vnoise(vec2((UV.x + eps) * 24.0, UV.y * 5.0)) * 0.3;
    float hy = fbm(uv + vec2(0.0, eps)) * 0.7 + vnoise(vec2(UV.x * 24.0, (UV.y + eps) * 5.0)) * 0.3;
    vec3 bump = normalize(vec3((h - hx) * 2.2, (h - hy) * 2.2, 1.0));
    NORMAL_MAP = bump * 0.5 + 0.5;
    NORMAL_MAP_DEPTH = 0.9;

    // 3. Roughness Map: split gleaming chrome steel from rough corroded rust
    float rust_mask = smoothstep(0.46, 0.68, rust_n);
    float chrome_mask = smoothstep(0.55 - chrome_amount * 0.4, 0.78 - chrome_amount * 0.3, scratch_n) * (1.0 - rust_mask);

    vec3 chrome_col = vec3(0.76, 0.79, 0.84);
    vec3 col = mix(paint_color, rust_color, rust_mask);
    col = mix(col, chrome_col, chrome_mask);

    // 4. Ambient Occlusion: darken panel seams & crevices
    float seam = abs(fract(UV.y * 3.0) - 0.5);
    float seam_ao = smoothstep(0.0, 0.08, seam);
    float ao = clamp(mix(0.42, 1.0, seam_ao) * mix(0.72, 1.0, 1.0 - rust_mask), 0.35, 1.0);

    // 9. Fresnel Rim Light: golden grazing gleam on metal edges
    float fresnel = pow(1.0 - max(dot(NORMAL, VIEW), 0.0), 3.0);
    vec3 rim = vec3(1.0, 0.82, 0.52) * fresnel * mix(0.28, 0.85, chrome_mask);

    ALBEDO = mix(col, vec3(1.0), hit_flash);
    METALLIC = mix(mix(0.55, 0.06, rust_mask), 0.95, chrome_mask);
    ROUGHNESS = mix(mix(0.42, 0.92, rust_mask), 0.15, chrome_mask);
    AO = ao;
    AO_LIGHT_AFFECT = 0.75;
    EMISSION = rim + vec3(1.0, 0.85, 0.6) * hit_flash * 1.4;
}
