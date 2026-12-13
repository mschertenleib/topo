#version 460 core

in vec3 v_color;

out vec4 frag_color;

void main()
{
    const vec2 p = gl_PointCoord * 2.0 - 1.0;
    if (dot(p, p) > 1.0) discard;

    frag_color = vec4(v_color, 1.0);
}
