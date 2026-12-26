shader_type spatial;
render_mode cull_disabled, diffuse_burley, specular_schlick_ggx;

uniform vec3 flag_color : source_color = vec3(0.86, 0.11, 0.08);
uniform vec3 sss_color : source_color = vec3(1.0, 0.42, 0.08);
uniform float wind_speed = 9.0;

varying float v_flag_x;

float hash21(vec2 p) {
    p = fract(p * vec2(234.34, 435.345));
    p += dot(p, p + 34.23);
    return fract(p.x * p.y);
}

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), u.x),
               mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), u.x), u.y);
}

void vertex() {
    v_flag_x = UV.x;
    // Pin left edge (UV.x == 0) to flagpole; whip trailing cloth in desert wind
    float pin = smoothstep(0.0, 0.25, UV.x);
    float wave1 = sin(UV.x * 8.5 - TIME * wind_speed + UV.y * 1.8) * 0.16;
    float wave2 = cos(UV.x * 16.0 - TIME * wind_speed * 1.45 - UV.y * 3.1) * 0.055;
    VERTEX.z += (wave1 + wave2) * pin;
    VERTEX.y += sin(UV.x * 5.0 - TIME * wind_speed * 0.7) * 0.045 * pin;
}

void fragment() {
    // 1. Procedural Noise: tattered trailing edge & battle-torn holes
    float edge_tear = vnoise(vec2(UV.y * 9.5, 1.7)) * 0.24 + vnoise(vec2(UV.y * 22.0, 4.3)) * 0.08;
    float hole_n = vnoise(UV * vec2(7.0, 5.5) + vec2(2.3, 1.1));
    float in_hole = smoothstep(0.78, 0.84, hole_n) * smoothstep(0.18, 0.45, UV.x);

    float alpha = 1.0;
    if (UV.x > 1.0 - edge_tear || in_hole > 0.5) {
        alpha = 0.0;
    }

    float weave = (sin(UV.x * 95.0) * sin(UV.y * 95.0)) * 0.04;
    float edge_soot = smoothstep(0.62, 0.96, UV.x + edge_tear * 0.5);
    vec3 col = mix(flag_color, flag_color * 0.45, edge_soot * 0.55) + weave;

    ALBEDO = col;
    ROUGHNESS = 0.84;
    METALLIC = 0.0;
    ALPHA = alpha;
    ALPHA_SCISSOR_THRESHOLD = 0.5;
}

void light() {
    // Diffuse + 6. Subsurface Scattering (backlit cloth transmission from the low sun)
    float ndotl = max(dot(NORMAL, LIGHT), 0.0);
    DIFFUSE_LIGHT += ALBEDO * LIGHT_COLOR * ATTENUATION * ndotl;

    float back_dot = pow(clamp(dot(VIEW, -LIGHT), 0.0, 1.0), 2.4);
    float thin_mask = 0.55 + 0.45 * v_flag_x;
    vec3 sss = sss_color * LIGHT_COLOR * (0.35 + 1.65 * back_dot) * thin_mask * ATTENUATION;

    // 9. Fresnel rim glow along fluttering cloth folds
    float rim = pow(1.0 - max(dot(NORMAL, VIEW), 0.0), 3.0) * 0.48;
    DIFFUSE_LIGHT += sss + sss_color * rim * LIGHT_COLOR;
}
