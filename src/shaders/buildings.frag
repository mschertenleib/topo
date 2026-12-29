#version 460 core

in vec3 v_relative_position;

out vec4 frag_color;

void main()
{
    const vec3 dx = dFdx(v_relative_position);
    const vec3 dy = dFdy(v_relative_position);
    const vec3 normal = normalize(cross(dx, dy));
    const vec3 light_direction = normalize(vec3(1.0, 1.0, 3.0));
    const float diffuse = max(dot(normal, light_direction), 0.0);
    const float lighting = 0.4 + 0.6 * diffuse;
    const vec3 albedo = abs(normal.z) < 0.1 ? vec3(1.0) : vec3(0.5, 0.0, 0.0);
    frag_color = vec4(albedo * lighting, 1.0);
}
