shader_type spatial;
render_mode blend_add, cull_disabled, depth_draw_never, unshaded;

uniform vec3 core_color : source_color = vec3(1.0, 0.96, 0.78);
uniform vec3 mid_color : source_color = vec3(1.0, 0.46, 0.08);
uniform float intensity = 4.2;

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

void fragment() {
    // 11. Emissive Bloom: incandescent white-hot fire core -> fiery orange flame
    vec2 p = UV * 2.0 - 1.0;
    float n = vnoise(vec2(UV.x * 5.0, UV.y * 7.0 - TIME * 18.0));
    float dist = length(p * vec2(1.15, 0.85)) - n * 0.24;

    float core = smoothstep(0.55, 0.0, dist);
    float outer = smoothstep(0.98, 0.20, dist);
    vec3 fire = mix(mid_color, core_color, core) * intensity;

    ALBEDO = fire;
    ALPHA = outer;
}
