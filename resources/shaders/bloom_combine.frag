uniform sampler2D scene;
uniform sampler2D bloom;
uniform float bloomIntensity;

// Black holes in pixels from the bottom left: x, y, radius.
uniform vec3 lenses[16];
uniform int lensCount;
uniform vec2 size;

// What must not be bent because it shows values: the heatmaps, orbit and Roche limit.
// They are in the scene too, whose alpha then says how much of them is covered.
uniform bool hasExact;
uniform sampler2D exact;
uniform sampler2D exactGlow;

// Fixed noise of less than one colour step, against visible bands in glows.
float noise()
{
    return fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
}

// Light passing a black hole is bent, so what is behind it appears further out.
// Close to the hole the far side of the picture shows up, turned around.
vec2 bend(vec2 pixel)
{
    vec2 source = pixel;
    for (int i = 0; i < 16; i++)
    {
        if (i >= lensCount)
            break;
        vec2 away = pixel - lenses[i].xy;
        float radius = lenses[i].z;
        float dist = max(length(away), 0.5 * radius);
        float strength = 1.4 * radius * radius * (1.0 - smoothstep(2.0, 6.0, dist / radius)); // LENS_REACH
        source -= away * (strength / (dist * dist));
    }
    return source;
}

void main()
{
    vec2 uv = lensCount > 0 ? bend(gl_TexCoord[0].xy * size) / size : gl_TexCoord[0].xy;
    vec3 light = texture2D(scene, uv).rgb + texture2D(bloom, uv).rgb * bloomIntensity;
    if (hasExact)
    {
        // Take the bent values out and put the right ones in.
        vec2 straight = gl_TexCoord[0].xy;
        light += (texture2D(exact, straight).rgb - texture2D(exact, uv).rgb) * (1.0 - texture2D(scene, uv).a);
        light += (texture2D(exactGlow, straight).rgb - texture2D(exactGlow, uv).rgb) * bloomIntensity;
        light = max(light, 0.0);
    }

    // Brighter than the screen can show: keep the colour, and let only the excess
    // make it paler, instead of cutting every channel off at white.
    float peak = max(max(light.r, light.g), light.b);
    if (peak > 1.0)
        light = mix(light / peak, vec3(1.0), 0.35 * (1.0 - exp(1.0 - peak)));

    gl_FragColor = vec4(light + noise() / 255.0, 1.0);
}
