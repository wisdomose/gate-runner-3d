shader_type spatial;
render_mode blend_mix, cull_disabled, depth_draw_never, unshaded;

uniform vec3 dust_color : source_color = vec3(0.86, 0.64, 0.40);
uniform float opacity = 0.55;
uniform float seed = 0.0;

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

void vertex() {
    // Billboard dust puff toward camera
    MODELVIEW_MATRIX = VIEW_MATRIX * mat4(
        vec4(length(MODEL_MATRIX[0].xyz), 0.0, 0.0, 0.0),
        vec4(0.0, length(MODEL_MATRIX[1].xyz), 0.0, 0.0),
        vec4(0.0, 0.0, length(MODEL_MATRIX[2].xyz), 0.0),
        MODEL_MATRIX[3]
    );
}

void fragment() {
    // 1. Procedural Noise: turns flat dust spheres into soft billowing sand clouds
    vec2 p = UV * 2.0 - 1.0;
    float r = length(p);
    float n = vnoise(UV * 4.2 + vec2(seed, TIME * 0.7)) * 0.65
            + vnoise(UV * 9.0 - vec2(TIME * 1.1, seed)) * 0.35;

    float radial = smoothstep(1.0, 0.15, r + (n - 0.5) * 0.45);
    // Warm sunlit top edge + dusty shadow bottom
    vec3 col = mix(dust_color * 0.72, dust_color * 1.25, clamp(UV.y + n * 0.25, 0.0, 1.0));
    ALBEDO = col;
    ALPHA = radial * opacity;
}
