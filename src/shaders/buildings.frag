#version 460 core

in vec3 v_world_position;

out vec4 frag_color;

void main()
{
    const vec3 dx = dFdx(v_world_position);
    const vec3 dy = dFdy(v_world_position);
    const vec3 normal = normalize(cross(dx, dy));
    if (abs(normal.z) < 0.1)
    {
        frag_color = vec4(0.75, 0.75, 0.75, 1.0);
    }
    else
    {
        frag_color = vec4(0.5, 0.0, 0.0, 1.0);
    }
}
