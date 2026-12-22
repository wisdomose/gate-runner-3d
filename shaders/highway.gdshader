shader_type spatial;
render_mode cull_back, diffuse_burley, specular_schlick_ggx;

uniform float scroll_dist = 0.0;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

void fragment() {
    vec2 wp = (INV_VIEW_MATRIX * vec4(VERTEX, 1.0)).xz;
    float x = wp.x;
    float z = wp.y - scroll_dist;

    // Dark carbon-asphalt deck with micro-grain
    float grain = hash(floor(vec2(x * 14.0, z * 14.0))) * 0.04;
    vec3 base = vec3(0.06, 0.075, 0.11) + grain;

    // Panel grid seams
    float gx = abs(fract(x * 0.5) - 0.5);
    float gz = abs(fract(z * 0.25) - 0.5);
    float seam = smoothstep(0.475, 0.5, max(gx, gz));
    base = mix(base, vec3(0.14, 0.17, 0.24), seam * 0.7);

    // Center glowing speed dashes
    float dash = smoothstep(0.08, 0.025, abs(x)) * step(0.42, fract(z * 0.25));
    // Glowing cyan edge strips
    float edge = smoothstep(3.92, 4.18, abs(x));

    vec3 glow = vec3(0.12, 0.78, 1.0) * (dash * 1.4 + edge * 2.2);

    ALBEDO = base;
    METALLIC = 0.55;
    ROUGHNESS = mix(0.32, 0.18, seam);
    EMISSION = glow;
}
