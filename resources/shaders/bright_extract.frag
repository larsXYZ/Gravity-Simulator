uniform sampler2D texture;
uniform float threshold;

void main()
{
    vec4 color = texture2D(texture, gl_TexCoord[0].xy);
    float luminance = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
    float peak = max(max(color.r, color.g), color.b); // so that red and blue light glow too
    float contribution = smoothstep(threshold, threshold + 0.3, mix(luminance, peak, 0.5));
    gl_FragColor = color * contribution;
}
