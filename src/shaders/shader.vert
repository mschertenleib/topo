#version 460 core

layout (location = 0) in vec3 a_position;

uniform mat4 u_view;
uniform mat4 u_projection;
uniform vec3 u_uv_row0;
uniform vec3 u_uv_row1;

out vec3 v_world_position;
out vec2 v_uv;

void main()
{
    gl_Position = u_projection * u_view * vec4(a_position, 1.0);
    v_world_position = a_position;
    
    const vec3 p = vec3(a_position.xy, 1.0);
    v_uv = vec2(
        dot(u_uv_row0, p),
        dot(u_uv_row1, p)
    );
}