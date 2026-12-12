#version 330 core

in vec3 v_normal;
in vec3 v_world;
in vec2 v_uv;

uniform sampler2D u_tex;
uniform vec3 u_tint;
uniform vec3 u_light_dir;
uniform vec3 u_light_color;
uniform float u_ambient;

out vec4 frag_color;

void main()
{
	vec3 n = normalize(v_normal);
	float diffuse = max(dot(n, -u_light_dir), 0.0);
	vec3 albedo = texture(u_tex, v_uv).rgb * u_tint;
	vec3 lit = albedo * (u_ambient + diffuse * u_light_color);
	frag_color = vec4(pow(lit, vec3(1.0 / 2.2)), 1.0);
}
