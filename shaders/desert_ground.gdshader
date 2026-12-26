shader_type spatial;
render_mode cull_back, diffuse_burley, specular_schlick_ggx;

uniform float scroll_dist = 0.0;
uniform float wetness = 0.0;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float fbm3(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    mat2 rot = mat2(vec2(0.8, 0.6), vec2(-0.6, 0.8));
    for (int i = 0; i < 3; i++) {
        v += a * vnoise(p);
        p = rot * p * 2.05 + vec2(13.7, 7.1);
        a *= 0.5;
    }
    return v;
}

float sand_height(vec2 xz) {
    // Fast wind-blown sand ripples + fine grit + compacted lane ruts + canyon shoulders
    float n1 = vnoise(xz * 0.45);
    float grit = vnoise(xz * 2.1) * 0.55 + n1 * 0.45;
    float ripples = sin(xz.y * 3.4 + n1 * 4.5) * 0.16;

    float rut1 = exp(-pow((abs(xz.x) - 1.35) * 2.4, 2.0));
    float rut2 = exp(-pow((abs(xz.x) - 2.75) * 2.2, 2.0));
    float ruts = (rut1 + rut2 * 0.75) * smoothstep(5.0, 3.2, abs(xz.x));

    float shoulder = smoothstep(4.0, 9.5, abs(xz.x)) * (0.65 + n1 * 0.9);
    return grit * 0.45 + ripples * (1.0 - ruts * 0.8) - ruts * 0.32 + shoulder;
}

void fragment() {
    vec3 world_pos = (INV_VIEW_MATRIX * vec4(VERTEX, 1.0)).xyz;
    vec2 xz = vec2(world_pos.x, world_pos.z - scroll_dist);

    // 1. Procedural Noise + 2. Normal Mapping via finite differences
    float eps = 0.08;
    float h = sand_height(xz);
    float hx = sand_height(xz + vec2(eps, 0.0));
    float hz = sand_height(xz + vec2(0.0, eps));
    vec3 bump = normalize(vec3((h - hx) * 2.8, 1.0, (h - hz) * 2.8));
    NORMAL_MAP = vec3(bump.x * 0.5 + 0.5, bump.z * 0.5 + 0.5, bump.y * 0.5 + 0.5);
    NORMAL_MAP_DEPTH = 1.35;

    float n_macro = fbm3(xz * 0.18);
    float n_fine = vnoise(xz * 7.5);

    // Track lane ruts & darkened packed earth vs warm sunlit sand
    float in_track = smoothstep(4.8, 3.4, abs(world_pos.x));
    float rut_mask = (exp(-pow((abs(world_pos.x) - 1.35) * 2.3, 2.0))
                    + exp(-pow((abs(world_pos.x) - 2.75) * 2.1, 2.0)) * 0.8) * in_track;
    float edge_band = smoothstep(3.8, 4.35, abs(world_pos.x)) * smoothstep(5.2, 4.35, abs(world_pos.x));

    vec3 dry_sand = mix(vec3(0.68, 0.44, 0.24), vec3(0.52, 0.31, 0.17), n_macro);
    vec3 packed_track = mix(vec3(0.46, 0.28, 0.15), vec3(0.35, 0.21, 0.12), n_fine);
    vec3 red_rock = vec3(0.44, 0.20, 0.11);

    vec3 col = mix(dry_sand, packed_track, rut_mask * 0.72 + in_track * 0.18);
    col = mix(col, red_rock, smoothstep(4.4, 8.5, abs(world_pos.x)) * (0.45 + 0.55 * n_macro));
    col += vec3(0.06, 0.04, 0.02) * (n_fine - 0.5);
    // Subtle weathered tactical lane marker dust along track edges
    col = mix(col, vec3(0.76, 0.56, 0.34), edge_band * 0.35);

    // 3. Roughness Map: dry sand matte, compacted ruts & wet spots sleeker
    float damp = clamp(wetness * 0.7 + rut_mask * 0.18, 0.0, 0.85);
    col *= mix(1.0, 0.62, wetness * 0.65);

    // 4. Ambient Occlusion: darken rut trenches & grit pockets
    float ao = clamp(0.62 + h * 0.55 - rut_mask * 0.22, 0.38, 1.0);

    ALBEDO = col;
    METALLIC = damp * 0.12;
    ROUGHNESS = mix(0.92 - n_fine * 0.10, 0.24, damp);
    AO = ao;
    AO_LIGHT_AFFECT = 0.65;
}
