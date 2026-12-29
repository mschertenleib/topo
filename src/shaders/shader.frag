#version 460 core

layout(binding = 0) uniform sampler2D u_orthophoto;

in vec3 v_relative_position;
in vec2 v_uv;

out vec4 frag_color;

void main()
{
    #if 1
    frag_color = texture(u_orthophoto, v_uv);
    #else
    const vec3 dx = dFdx(v_relative_position);
    const vec3 dy = dFdy(v_relative_position);
    const vec3 normal = normalize(cross(dx, dy));
    const vec3 light_direction = normalize(vec3(1.0, 1.0, 3.0));
    const float diffuse = max(dot(normal, light_direction), 0.0);
    const float lighting = 0.2 + 0.8 * diffuse;
    const vec3 albedo = vec3(0.75, 0.75, 0.75);
    frag_color = vec4(albedo * lighting, 1.0);
    #endif
}
