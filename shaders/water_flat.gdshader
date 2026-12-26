shader_type spatial;
render_mode blend_mix, cull_back, diffuse_burley, specular_schlick_ggx;

uniform sampler2D reflection_tex : source_color, filter_linear;
uniform float scroll_dist = 0.0;

float hash21(vec2 p) {
    p = fract(p * vec2(127.1, 311.7));
    p += dot(p, p + 19.19);
    return fract(p.x * p.y);
}

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), u.x),
               mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), u.x), u.y);
}

// 8. Water Caustics: shimmering dual-layer web pattern on submerged sandbed
float caustic_web(vec2 p, float t) {
    vec2 p1 = p * 1.8 + vec2(t * 0.55, -t * 0.42);
    vec2 p2 = p * 2.35 + vec2(-t * 0.48, t * 0.62);
    float c1 = abs(sin(p1.x + sin(p1.y * 1.4)) * cos(p1.y + cos(p1.x * 1.3)));
    float c2 = abs(sin(p2.x - cos(p2.y * 1.2)) * cos(p2.y + sin(p2.x * 1.5)));
    float web = pow(1.0 - min(c1, c2), 4.5);
    return clamp(web, 0.0, 1.0);
}

void fragment() {
    vec3 wp = (INV_VIEW_MATRIX * vec4(VERTEX, 1.0)).xyz;
    vec2 flow_uv = vec2(wp.x, wp.z - scroll_dist);

    // Subtle animated surface wave normal perturbation
    float eps = 0.09;
    float w0 = vnoise(flow_uv * 1.6 + vec2(TIME * 0.8, -TIME * 0.6)) * 0.6
             + vnoise(flow_uv * 3.8 - vec2(TIME * 1.2, TIME * 0.9)) * 0.4;
    float wx = vnoise((flow_uv + vec2(eps, 0.0)) * 1.6 + vec2(TIME * 0.8, -TIME * 0.6)) * 0.6
             + vnoise((flow_uv + vec2(eps, 0.0)) * 3.8 - vec2(TIME * 1.2, TIME * 0.9)) * 0.4;
    float wz = vnoise((flow_uv + vec2(0.0, eps)) * 1.6 + vec2(TIME * 0.8, -TIME * 0.6)) * 0.6
             + vnoise((flow_uv + vec2(0.0, eps)) * 3.8 - vec2(TIME * 1.2, TIME * 0.9)) * 0.4;
    vec2 ripple = vec2(w0 - wx, w0 - wz);

    vec3 bump = normalize(vec3(ripple.x * 1.8, 1.0, ripple.y * 1.8));
    NORMAL_MAP = vec3(bump.x * 0.5 + 0.5, bump.z * 0.5 + 0.5, bump.y * 0.5 + 0.5);
    NORMAL_MAP_DEPTH = 0.65;

    // 7. Planar Reflection: sample mirrored SubViewport (flipped Y) with gentle wave distortion
    vec2 refl_uv = vec2(SCREEN_UV.x, 1.0 - SCREEN_UV.y) + ripple * 0.045;
    refl_uv = clamp(refl_uv, vec2(0.005), vec2(0.995));
    vec3 refl_col = texture(reflection_tex, refl_uv).rgb;

    // Submerged warm sandy riverbed + animated bright water caustics
    float caustics = caustic_web(flow_uv * 0.65, TIME * 1.4);
    float bed_n = vnoise(flow_uv * 2.2);
    vec3 riverbed = mix(vec3(0.32, 0.20, 0.12), vec3(0.46, 0.30, 0.18), bed_n);
    vec3 caustic_glow = vec3(1.0, 0.84, 0.54) * caustics * 0.95;
    vec3 under_water = riverbed + caustic_glow;

    // Physical Fresnel blend: steeper look-down shows caustics, grazing angle mirrors the race twice!
    float ndotv = max(dot(NORMAL, VIEW), 0.0);
    float fresnel = 0.08 + 0.88 * pow(1.0 - ndotv, 3.2);

    // Smooth shoreline fade at front/back and canyon edges
    float edge_z = smoothstep(0.0, 0.14, UV.y) * smoothstep(0.0, 0.14, 1.0 - UV.y);
    float edge_x = smoothstep(0.0, 0.10, UV.x) * smoothstep(0.0, 0.10, 1.0 - UV.x);
    float shore_noise = vnoise(flow_uv * 0.55) * 0.18;
    float edge_fade = clamp((edge_z * edge_x) + shore_noise * edge_z * edge_x, 0.0, 1.0);

    vec3 final_col = mix(under_water, refl_col, clamp(fresnel, 0.18, 0.92));

    ALBEDO = final_col * 0.65;
    EMISSION = final_col * 0.45 + caustic_glow * (1.0 - fresnel) * 0.35;
    METALLIC = 0.15;
    ROUGHNESS = 0.06;
    ALPHA = edge_fade * 0.92;
}
