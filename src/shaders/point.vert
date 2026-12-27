#version 460 core

layout(location = 0) in vec3 a_position;
layout(location = 1) in uint a_intensity;
layout(location = 2) in uint a_classification;

layout(binding = 0) uniform sampler2D u_orthophoto;

uniform mat4 u_view;
uniform mat4 u_projection;
uniform vec3 u_uv_row0;
uniform vec3 u_uv_row1;

out vec3 v_color;

vec3 class_color(uint classification)
{
    switch (classification)
    {
        case 1u:
        return vec3(0.50, 0.52, 0.54); // Unclassified / temporary
        case 2u:
        return vec3(0.68, 0.53, 0.35); // Ground
        case 3u:
        return vec3(0.24, 0.55, 0.25); // Vegetation
        case 6u:
        return vec3(0.80, 0.34, 0.25); // Building roofs
        case 9u:
        return vec3(0.18, 0.43, 0.85); // Water
        case 14u:
        return vec3(0.95, 0.84, 0.25); // Power / transport lines
        case 15u:
        return vec3(0.95, 0.52, 0.18); // Supporting masts
        case 17u:
        return vec3(0.65, 0.35, 0.82); // Bridge decks
        case 26u:
        return vec3(0.90, 0.57, 0.54); // Building facades
        case 27u:
        return vec3(0.48, 0.34, 0.22); // Bridge piers / cables
        default:
        return vec3(1.0, 0.0, 1.0); // Unexpected class
    }
}

void main()
{
    gl_Position = u_projection * u_view * vec4(a_position, 1.0);
    const float world_size = 0.25;
    const float view_height = 720;
    gl_PointSize = clamp(world_size * u_projection[1][1] * view_height / (2.0 * gl_Position.w), 1.0, 100.0);

    #if 0
    const vec3 base_color = class_color(a_classification);
    const float intensity = float(a_intensity) / 65536.0;
    v_color = base_color * intensity;
    #else
    const vec3 p = vec3(a_position.xy, 1.0);
    const vec2 uv = vec2(
            dot(u_uv_row0, p),
            dot(u_uv_row1, p)
        );
    v_color = textureLod(u_orthophoto, uv, 0.0).rgb;
    #endif
}
