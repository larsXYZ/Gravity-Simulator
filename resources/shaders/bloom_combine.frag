uniform sampler2D scene;
uniform sampler2D bloom;
uniform float bloomIntensity;

// Fixed noise of less than one colour step, against visible bands in glows.
float noise()
{
    return fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
}

void main()
{
    vec2 uv = gl_TexCoord[0].xy;
    vec3 light = texture2D(scene, uv).rgb + texture2D(bloom, uv).rgb * bloomIntensity;

    // Brighter than the screen can show: keep the colour, and let only the excess
    // make it paler, instead of cutting every channel off at white.
    float peak = max(max(light.r, light.g), light.b);
    if (peak > 1.0)
        light = mix(light / peak, vec3(1.0), 0.35 * (1.0 - exp(1.0 - peak)));

    gl_FragColor = vec4(light + noise() / 255.0, 1.0);
}
