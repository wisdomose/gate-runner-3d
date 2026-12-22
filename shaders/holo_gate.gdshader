shader_type spatial;
render_mode blend_mix, cull_disabled, depth_draw_never, unshaded;

uniform vec4 gate_color : source_color = vec4(0.1, 0.75, 1.0, 0.42);

void fragment() {
    float scan = 0.80 + 0.20 * sin(UV.y * 64.0 - TIME * 9.0);
    float bx = smoothstep(0.0, 0.07, UV.x) * smoothstep(0.0, 0.07, 1.0 - UV.x);
    float by = smoothstep(0.0, 0.07, UV.y) * smoothstep(0.0, 0.07, 1.0 - UV.y);
    float border = 1.0 - bx * by;

    ALBEDO = gate_color.rgb * scan * 1.35 + vec3(0.85) * border * 1.6;
    ALPHA = clamp(gate_color.a * scan + border * 0.55, 0.0, 0.92);
}
