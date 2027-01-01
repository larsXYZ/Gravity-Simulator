// Everything in a ShapeBatch. gl_TexCoord is the place on the shape (radius 1,
// the light comes from +x), with 16 * kind added to x. Kinds: ShapeBatch::Kind.

// See ShapeBatch::addWorld.
uniform sampler2D worlds;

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

vec4 texel(float index)
{
    return texture2D(worlds, (vec2(mod(index, 512.0), floor(index / 512.0)) + 0.5) / 512.0);
}

// Two bytes, from -4 to 4.
float word(vec2 bytes)
{
    return dot(bytes, vec2(65280.0, 255.0)) / 65535.0 * 8.0 - 4.0;
}

float wave(float index, vec3 place)
{
    vec4 numbers = texel(index);
    return sin(dot((numbers.xyz * 2.0 - 1.0) * 3.2, place) + numbers.w * 6.2831853);
}

// The height of a pattern, of its first four waves
float roughHeight(float index, vec3 place)
{
    return wave(index, place) + 0.6156 * wave(index + 1.0, place) + 0.4635 * wave(index + 2.0, place) + 0.3789 * wave(index + 3.0, place);
}

// Patches with a pattern of their own, longer along the wind than wide, that drift around the pole
vec3 withClouds(vec3 color, vec3 place, float first, float pattern)
{
    vec4 cloud = texel(first + 29.0), shape = texel(first + 30.0);
    float turn = word(shape.zw), c = cos(turn), s = sin(turn);
    place = vec3(c * place.x + s * place.z, 3.4 * place.y, c * place.z - s * place.x) * 2.6; // CLOUD_STRETCH, CLOUD_FINE
    float height = roughHeight(6.0 * mod(pattern + 64.0, 128.0), place);
    return mix(color, cloud.rgb, cloud.a * clamp(0.5 + (word(shape.xy) - height) / max(fwidth(height) * 1.4, 0.05), 0.0, 1.0)); // 0.05: patches appear softly, not as thin lines
}

// The bands of a giant along its lines of latitude, with slightly wavy edges that drift around the pole
vec3 bandColor(vec3 color, vec3 place, float first, vec4 head)
{
    float turn = word(texel(first + 30.0).zw), c = cos(turn), s = sin(turn);
    vec3 turned = vec3(c * place.x + s * place.z, 2.0 * place.y, c * place.z - s * place.x) * 2.2;
    float north = place.y + 0.011 * roughHeight(6.0 * head.x, turned);
    float northStep = max(fwidth(north) * 1.4, 0.00001);
    float bright = texel(first + 2.0).r;
    for (int i = 1; i < 14; i++)
    {
        if (float(i) >= head.y)
            break;
        vec4 band = texel(first + 2.0 + float(i));
        bright = mix(bright, band.r, clamp(0.5 + (north - word(band.zw)) / northStep, 0.0, 1.0));
    }
    return color + bright - 128.0 / 255.0;
}

// Flat shapes for seas and ice on a ball. It does not turn; its north pole leans towards us.
vec3 worldColor(vec2 p, float world)
{
    float first = 1024.0 + 32.0 * world;
    vec4 average = texel(first);
    vec4 head = floor(texel(first + 1.0) * 255.0 + 0.5); // pattern, number of layers or bands, 1 if it has clouds, 2 bands, 255 an outline, number of specks
    float pixel = max(0.7 * length(fwidth(p)), 0.00001);
    if (average.a == 0.0) // one colour, and the specks of life on an asteroid in place of layers
    {
        vec4 speckColor = texel(first + 2.0);
        for (int i = 0; i < 6; i++)
        {
            if (float(i) >= head.a)
                break;
            vec4 speck = texel(first + 3.0 + float(i));
            float inside = clamp(0.5 + (speck.z - length(p - (speck.xy * 2.0 - 1.0))) / pixel, 0.0, 1.0);
            average.rgb = mix(average.rgb, speckColor.rgb, speckColor.a * inside);
        }
        return average.rgb;
    }

    p *= vec2(1.0, -1.0) * min(1.0, 0.999 / max(length(p), 0.001));
    float z = sqrt(1.0 - dot(p, p));
    vec3 place = vec3(p.x, p.y * 0.91309 + z * 0.40776, z * 0.91309 - p.y * 0.40776); // WorldPatterns TILT
    if (head.b == 2.0)
        return mix(average.rgb, bandColor(average.rgb, place, first, head), average.a);
    float waves = 6.0 * head.x;
    float height = roughHeight(waves, place) + 0.3241 * wave(waves + 4.0, place) + 0.2853 * wave(waves + 5.0, place);
    float pole = abs(place.y);
    float heightStep = max(fwidth(height) * 1.4, 0.00001), poleStep = max(fwidth(pole) * 1.4, 0.00001);

    vec3 color = vec3(0.0);
    for (int i = 0; i < 9; i++)
    {
        if (float(i) >= head.y)
            break;
        float layer = first + 2.0 + 3.0 * float(i);
        vec4 limits = texel(layer + 2.0);
        float ice = clamp(0.5 + (pole - word(limits.zw)) / poleStep, 0.0, 1.0);
        float inside = i == 0 ? 1.0 : clamp(0.5 + (word(limits.xy) - height) / heightStep, 0.0, 1.0);
        color = mix(color, mix(texel(layer).rgb, texel(layer + 1.0).rgb, ice), inside);
    }
    if (head.b == 1.0)
        color = withClouds(color, place, first, head.x);
    return mix(average.rgb, color, average.a);
}

// From a lumpy body to the disc: x and y, and in z how far out it is, 1 at the edge. As Outline::radiusTo and placeOn.
vec3 fromOutline(vec2 p, float world, bool byLight)
{
    float first = 1024.0 + 32.0 * world;
    if (texel(first + 1.0).b < 0.5)
        return vec3(p, length(p));
    vec4 angles = texel(first + 31.0);
    float angle = word(byLight ? angles.zw : angles.xy);
    vec2 turned = vec2(cos(angle) * p.x + sin(angle) * p.y, cos(angle) * p.y - sin(angle) * p.x);
    vec4 low = (texel(first + 29.0) * 255.0 - 128.0) / 508.0, high = (texel(first + 30.0) * 255.0 - 128.0) / 508.0;
    vec2 one = turned / max(length(p), 0.00001);
    vec2 two = vec2(one.x * one.x - one.y * one.y, 2.0 * one.x * one.y);
    vec2 three = vec2(two.x * one.x - two.y * one.y, two.x * one.y + two.y * one.x);
    vec2 four = vec2(two.x * two.x - two.y * two.y, 2.0 * two.x * two.y);
    vec2 five = vec2(three.x * two.x - three.y * two.y, three.x * two.y + three.y * two.x);
    float radius = (1.0 + dot(low.xy, two) + dot(low.zw, three) + dot(high.xy, four) + dot(high.zw, five))
        / sqrt(1.0 + 0.5 * (dot(low, low) + dot(high, high))); // the area of the circle
    float dist = length(p) / radius;
    return vec3((byLight ? p : turned) / mix(1.0, radius, min(1.0, dist * dist)), dist); // no crease in the middle
}

void main()
{
    vec4 color = gl_Color;
    float kind = floor((gl_TexCoord[0].x + 8.0) / 16.0);
    vec2 p = vec2(gl_TexCoord[0].x - 16.0 * kind, gl_TexCoord[0].y);
    float world = 0.0, dist = length(p);
    if (kind >= 8.0) // the colour is the number of a world
    {
        vec2 bytes = floor(gl_Color.rg * 255.0 + 0.5);
        world = bytes.x + 256.0 * bytes.y;
        vec3 place = fromOutline(p, world, kind >= 9.0);
        p = place.xy;
        dist = place.z;
    }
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
    else if (kind == 4.0) // light in the middle of a disc
        color.a *= max(0.0, 1.0 - dist * dist);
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
    else if (kind == 8.0) // world
        color = vec4(worldColor(p, world), color.a * edge);
    else if (kind == 9.0) // night side of a world
        color = vec4(0.0, 0.0, 0.0, color.a * edge * (1.0 - daylight(p)));
    else if (kind == 10.0) // its colour on the day side only
        color = vec4(texel(1024.0 + 32.0 * world).rgb, color.a * edge * daylight(p));
    // else a plain shape

    gl_FragColor = color;
}
