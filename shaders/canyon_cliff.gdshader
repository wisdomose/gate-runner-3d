shader_type spatial;
render_mode cull_back, diffuse_burley, specular_schlick_ggx;

uniform vec3 rock_tint : source_color = vec3(0.60, 0.27, 0.13);

varying vec3 v_local_pos;
varying float v_world_y;

float hash31(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float vnoise3(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    vec3 u = f * f * (3.0 - 2.0 * f);
    float n000 = hash31(i + vec3(0,0,0));
    float n100 = hash31(i + vec3(1,0,0));
    float n010 = hash31(i + vec3(0,1,0));
    float n110 = hash31(i + vec3(1,1,0));
    float n001 = hash31(i + vec3(0,0,1));
    float n101 = hash31(i + vec3(1,0,1));
    float n011 = hash31(i + vec3(0,1,1));
    float n111 = hash31(i + vec3(1,1,1));
    float nx00 = mix(n000, n100, u.x);
    float nx10 = mix(n010, n110, u.x);
    float nx01 = mix(n001, n101, u.x);
    float nx11 = mix(n011, n111, u.x);
    return mix(mix(nx00, nx10, u.y), mix(nx01, nx11, u.y), u.z);
}

float rock_height(vec3 p) {
    // Fast sedimentary sandstone horizontal strata + sharp vertical fracture cracks
    float n_warp = vnoise3(p * 0.55);
    float strata = sin(p.y * 3.4 + n_warp * 3.2) * 0.5 + 0.5;
    float crack_field = abs(vnoise3(vec3(p.x * 1.1, p.y * 0.34, p.z * 1.1)) - 0.5);
    float cracks = smoothstep(0.0, 0.09, crack_field);
    return strata * 0.48 + cracks * 0.42 + n_warp * 0.20;
}

void vertex() {
    // Displace rock vertices slightly with organic crags & lock noise in scaled local space
    vec3 scale_vec = vec3(
        length(MODEL_MATRIX[0].xyz),
        length(MODEL_MATRIX[1].xyz),
        length(MODEL_MATRIX[2].xyz)
    );
    v_local_pos = VERTEX * scale_vec;
    float crag = (vnoise3(v_local_pos * 0.42) - 0.5) * 0.55;
    VERTEX += NORMAL * (crag / max(scale_vec, vec3(0.1)));
    v_world_y = (MODEL_MATRIX * vec4(VERTEX, 1.0)).y;
}

void fragment() {
    vec3 lp = v_local_pos;
    float eps = 0.09;
    float h = rock_height(lp);
    float hx = rock_height(lp + vec3(eps, 0.0, 0.0));
    float hy = rock_height(lp + vec3(0.0, eps, 0.0));
    float hz = rock_height(lp + vec3(0.0, 0.0, eps));

    // 2. Normal Mapping: cut crisp cracks & ledges into cliffs and boulders
    vec3 grad = vec3(h - hx, h - hy, h - hz) * 3.4;
    vec3 n_world = normalize((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz + grad);
    NORMAL = normalize((VIEW_MATRIX * vec4(n_world, 0.0)).xyz);

    // 1. Procedural Noise: layered sandstone strata + sunlit dust caps
    float strata_band = sin(lp.y * 2.5 + vnoise3(lp * 0.3) * 2.4) * 0.5 + 0.5;
    vec3 dark_ochre = rock_tint * 0.52;
    vec3 warm_sandstone = rock_tint * vec3(1.18, 1.04, 0.90);
    vec3 dust_cap = vec3(0.78, 0.56, 0.33);

    vec3 col = mix(dark_ochre, warm_sandstone, strata_band);
    float top_dust = smoothstep(0.52, 0.90, n_world.y);
    col = mix(col, dust_cap, top_dust * 0.55);

    // 4. Ambient Occlusion: darken crevices, cracks, and ground contact base
    float crack_ao = smoothstep(0.16, 0.72, h);
    float base_ao = smoothstep(-0.2, 1.6, v_world_y);
    float ao = clamp(mix(0.30, 1.0, crack_ao) * mix(0.45, 1.0, base_ao), 0.25, 1.0);
    col *= mix(0.55, 1.0, crack_ao);

    // 9. Fresnel Rim Light: grazing warm sunlight along cliff crests & boulder edges
    float fresnel = pow(1.0 - max(dot(NORMAL, VIEW), 0.0), 3.4);
    vec3 rim = vec3(1.0, 0.76, 0.44) * fresnel * 0.46;

    ALBEDO = col;
    METALLIC = 0.04;
    // 3. Roughness Map: matte dust vs subtle mineral ridge sheen
    ROUGHNESS = mix(0.95, 0.68, strata_band * (1.0 - top_dust));
    AO = ao;
    AO_LIGHT_AFFECT = 0.75;
    EMISSION = rim;
}
