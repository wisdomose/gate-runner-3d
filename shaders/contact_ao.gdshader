shader_type spatial;
render_mode blend_mix, cull_disabled, depth_draw_never, unshaded;

uniform float strength = 0.58;

void fragment() {
    // 4. Ambient Occlusion: soft ground contact shadow disc right under units & props
    vec2 p = UV * 2.0 - 1.0;
    float d = length(p);
    float a = (1.0 - smoothstep(0.18, 1.0, d)) * strength;
    ALBEDO = vec3(0.08, 0.04, 0.02);
    ALPHA = a;
}
