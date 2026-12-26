shader_type spatial;
render_mode blend_mix, cull_disabled, depth_draw_never, unshaded;

uniform vec4 gate_color : source_color = vec4(0.10, 0.78, 1.0, 0.42);

void fragment() {
    float scan = 0.78 + 0.22 * sin(UV.y * 58.0 - TIME * 10.0);
    float bx = smoothstep(0.0, 0.065, UV.x) * smoothstep(0.0, 0.065, 1.0 - UV.x);
    float by = smoothstep(0.0, 0.065, UV.y) * smoothstep(0.0, 0.065, 1.0 - UV.y);
    float border = 1.0 - bx * by;

    // 11. Emissive Bloom: HDR glowing border and scanlines
    vec3 col = gate_color.rgb * scan * 1.45 + mix(gate_color.rgb, vec3(1.0), 0.65) * border * 2.8;
    ALBEDO = col;
    ALPHA = clamp(gate_color.a * scan + border * 0.65, 0.0, 0.94);
}
