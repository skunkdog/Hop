#version 330 core

in vec2 v_uv;
out vec4 frag_color;

uniform sampler2D u_scene;
uniform float u_enabled;
uniform float u_time;
uniform float u_scanline_count;
uniform float u_scanline_strength;
uniform float u_curvature;
uniform float u_vignette;
uniform float u_aberration;
uniform float u_noise;
uniform float u_flicker;
uniform float u_flicker_speed;
uniform vec3 u_tint;

float hash(vec2 p)
{
	return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}

void main()
{
	if (u_enabled < 0.5) {
		frag_color = vec4(texture(u_scene, v_uv).rgb, 1.0);
		return;
	}

	/* Barrel curvature: bend the flat panel into a rounded CRT tube. */
	vec2 uv = v_uv * 2.0 - 1.0;
	float r2 = dot(uv, uv);
	uv *= 1.0 + u_curvature * r2;
	vec2 suv = uv * 0.5 + 0.5;
	if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) {
		frag_color = vec4(0.0, 0.0, 0.0, 1.0);
		return;
	}

	/* Subtle RGB split toward the screen edges. */
	vec2 centered = suv - 0.5;
	float edge = dot(centered, centered);
	vec2 ca = centered * (u_aberration * (0.4 + edge * 2.0));
	vec3 col;
	col.r = texture(u_scene, suv + ca).r;
	col.g = texture(u_scene, suv).g;
	col.b = texture(u_scene, suv - ca).b;

	/* Horizontal scanlines and slow mains-hum flicker. */
	float scan = 0.5 + 0.5 * sin(suv.y * u_scanline_count * 6.28318530718);
	col *= 1.0 - u_scanline_strength * scan;
	col *= 1.0 + u_flicker * sin(u_time * u_flicker_speed);

	/* Darkened rounded tube edges. */
	float vig = 1.0 - u_vignette * smoothstep(0.25, 0.95, edge * 1.8);
	col *= vig;

	/* Fine analog grain. */
	float n = hash(floor(gl_FragCoord.xy) + vec2(fract(u_time * 17.0) * 100.0));
	col += (n - 0.5) * u_noise;

	col *= u_tint;
	col = pow(max(col, vec3(0.0)), vec3(0.96));
	frag_color = vec4(col, 1.0);
}
