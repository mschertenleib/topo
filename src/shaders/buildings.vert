#version 460 core

layout (location = 0) in vec3 a_position;

layout (location = 0) uniform ivec3 camera_origin;
layout (location = 1) uniform vec3 camera_offset;
layout (location = 2) uniform mat3 view_rotation;
layout (location = 3) uniform mat4 projection;
layout (location = 4) uniform ivec2 tile_origin;

out vec3 v_relative_position;

void main()
{
    const ivec3 delta = ivec3(tile_origin, 0) - camera_origin;
    v_relative_position = (vec3(delta) + a_position) - camera_offset;
    const vec3 view_position = view_rotation * v_relative_position;
    gl_Position = projection * vec4(view_position, 1.0);
}
