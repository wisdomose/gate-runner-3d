shader_type spatial;
render_mode blend_add, cull_disabled, depth_draw_never, unshaded;

uniform vec3 sun_color : source_color = vec3(1.0, 0.78, 0.42);
uniform float ray_intensity = 0.52;

void fragment() {
    // 10. Volumetric Fog Sunbeams / God Rays radiating from the horizon sun
    vec2 p = UV - vec2(0.5, 0.32);
    float dist = length(p);
    float angle = atan(p.y, p.x);

    // Soft rotating volumetric light shafts
    float rays1 = sin(angle * 11.0 + TIME * 0.18) * 0.5 + 0.5;
    float rays2 = sin(angle * 19.0 - TIME * 0.12 + 1.4) * 0.5 + 0.5;
    float shafts = pow(rays1 * 0.65 + rays2 * 0.35, 1.8);

    // Bright incandescent solar disc core + wide golden atmospheric haze halo
    float core = exp(-dist * 15.0) * 2.8;
    float halo = exp(-dist * 3.2) * (0.55 + 0.65 * shafts);
    float edge_fade = smoothstep(0.5, 0.18, dist);

    vec3 col = sun_color * (core + halo * ray_intensity) * edge_fade;
    ALBEDO = col;
    ALPHA = clamp((core + halo) * edge_fade, 0.0, 1.0);
}
