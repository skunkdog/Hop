#version 330 core

layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec4 a_joints;
layout(location = 4) in vec4 a_weights;

uniform mat4 u_model;
uniform mat4 u_view;
uniform mat4 u_proj;
uniform int u_skinned;
uniform mat4 u_joints[64];

out vec3 v_normal;
out vec3 v_world;
out vec2 v_uv;

void main()
{
	vec4 pos = vec4(a_pos, 1.0);
	vec3 nrm = a_normal;
	if (u_skinned == 1) {
		mat4 skin =
			a_weights.x * u_joints[int(a_joints.x)] +
			a_weights.y * u_joints[int(a_joints.y)] +
			a_weights.z * u_joints[int(a_joints.z)] +
			a_weights.w * u_joints[int(a_joints.w)];
		pos = skin * vec4(a_pos, 1.0);
		nrm = mat3(skin) * a_normal;
	}
	vec4 world = u_model * pos;
	v_world = world.xyz;
	v_normal = mat3(u_model) * nrm;
	v_uv = a_uv;
	gl_Position = u_proj * u_view * world;
}
