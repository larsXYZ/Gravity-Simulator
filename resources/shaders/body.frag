// Everything in a ShapeBatch. gl_TexCoord is the place on the shape (radius 1,
// the light comes from +x), with 16 * kind added to x. Kinds: ShapeBatch::Kind.

float noise()
{
    return fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
}

// 0 on the night side, 1 on the day side, as on a ball seen from above.
float daylight(vec2 p)
{
    vec3 normal = vec3(p, sqrt(max(0.0, 1.0 - dot(p, p))));
    return smoothstep(-0.35, 0.65, dot(normal, vec3(0.93, 0.0, 0.37)));
}

void main()
{
    vec4 color = gl_Color;
    float kind = floor((gl_TexCoord[0].x + 8.0) / 16.0);
    vec2 p = vec2(gl_TexCoord[0].x - 16.0 * kind, gl_TexCoord[0].y);
    float dist = length(p);
    float edge = clamp(0.5 + (1.0 - dist) / max(fwidth(dist), 0.00001), 0.0, 1.0);

    if (kind == 0.0) // disc
        color.a *= edge;
    else if (kind == 1.0) // glow
    {
        float fade = max(0.0, 1.0 - dist * dist);
        color.a *= fade * fade;
        color.a += noise() / 255.0 * step(0.002, color.a);
    }
    else if (kind == 2.0) // night side
        color.a *= edge * (1.0 - daylight(p));
    else if (kind == 3.0) // disc seen on the day side only
        color.a *= edge * daylight(p);
    else if (kind == 4.0) // opaque disc with a bright core, as bright as alpha says
    {
        float inside = max(0.0, 1.0 - dist * dist);
        color = vec4(mix(color.rgb, vec3(1.0), color.a * inside), edge);
    }
    else if (kind == 5.0) // ring: sharp outside, soft inside
    {
        float inside = smoothstep(0.86, 1.0, dist);
        color.a *= edge * inside * inside;
    }
    else if (kind == 6.0) // matter falling into a black hole: hot at the inner edge
    {
        float out_ = clamp((dist - 0.25) / 0.75, 0.0, 1.0);
        float fade = 1.0 - out_;
        color.rgb = mix(vec3(1.0, 0.93, 0.82), color.rgb, smoothstep(0.0, 0.5, out_));
        color.a *= smoothstep(0.0, 0.08, out_) * fade * fade;
        color.a += noise() / 255.0 * step(0.002, color.a);
    }
    // else a plain shape

    gl_FragColor = color;
}
