#include <SDL2/SDL.h>
#include <glad/glad.h>
#include <cstdio>

// Vertex shader: makes one big triangle that covers the whole screen
static const char* VERT_SRC = R"(#version 330 core
void main() {
    vec2 pos = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(pos * 2.0 - 1.0, 0.0, 1.0);
}
)";

// Fragment shader: synthwave sky + neon road + a retro 80s sports car, all drawn from maths
static const char* FRAG_SRC = R"(#version 330 core
uniform float uTime;
uniform vec2 uRes;
out vec4 fragColor;

const float HORIZON = 0.40;   // height of the horizon line on screen (0..1)

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

// A thin anti-aliased line at every whole number of v
float gridLine(float v) {
    float d = abs(fract(v + 0.5) - 0.5);        // distance to the nearest line
    float aa = fwidth(v);                        // how much v changes per pixel
    float line = 1.0 - smoothstep(0.0, aa * 2.0 + 0.0001, d);
    return line * (1.0 - smoothstep(0.15, 0.5, aa));   // fade lines that get too thin far away
}

// Distance from point p to a box (negative inside the box)
float sdBox(vec2 p, vec2 b) {
    vec2 d = abs(p) - b;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

// Same, with rounded corners
float sdRBox(vec2 p, vec2 b, float r) {
    return sdBox(p, b - vec2(r)) - r;
}

// A trapezoid that is wider at the bottom than at the top (used for the cabin and rear window)
float sdTrap(vec2 p, float yc, float hh, float wBot, float wTop) {
    float t = clamp((p.y - (yc - hh)) / (2.0 * hh), 0.0, 1.0);
    float w = mix(wBot, wTop, t);
    return max((abs(p.x) - w) * 0.97, abs(p.y - yc) - hh);
}

// 1 inside a shape, 0 outside, with a soft edge
float fill(float d) {
    return 1.0 - smoothstep(-0.0025, 0.0025, d);
}

// Distance to an equilateral triangle pointing DOWN (negative inside); r is half the side length.
// The triangle's centre sits at the origin.
float sdTriDown(vec2 p, float r) {
    const float k = 1.7320508;                           // square root of 3
    p.y = -p.y;                                          // flip it so the point faces down
    p.x = abs(p.x) - r;
    p.y = p.y + r / k;
    if (p.x + k * p.y > 0.0) p = vec2(p.x - k * p.y, -k * p.x - p.y) / 2.0;
    p.x -= clamp(p.x, -2.0 * r, 0.0);
    return -length(p) * sign(p.y);
}

vec3 skyColor(vec2 uv, float aspect) {
    float h = (uv.y - HORIZON) / (1.0 - HORIZON);       // 0 at horizon, 1 at top
    vec3 top = vec3(0.02, 0.00, 0.10);
    vec3 mid = vec3(0.45, 0.05, 0.50);
    vec3 low = vec3(1.00, 0.25, 0.45);
    vec3 col = mix(low, mid, smoothstep(0.0, 0.35, h));
    col = mix(col, top, smoothstep(0.25, 1.0, h));

    // stars: lots of tiny twinkling ones, plus a few bigger, brighter ones with a soft glow
    vec2 cell = floor(gl_FragCoord.xy / 3.0);
    float star = step(0.9965, hash(cell));
    float twinkle = 0.5 + 0.5 * sin(uTime * (2.0 + 3.0 * hash(cell + 2.3)) + hash(cell) * 40.0);
    float dim = 0.35 + 0.65 * hash(cell + 5.1);          // every star has its own brightness
    col += star * dim * smoothstep(0.12, 0.6, h) * (0.4 + 0.6 * twinkle);

    vec2 cell2 = floor(gl_FragCoord.xy / 9.0);
    vec2 off = fract(gl_FragCoord.xy / 9.0) - (0.2 + 0.6 * vec2(hash(cell2 + 4.2), hash(cell2 + 9.1)));
    float d2 = length(off) * 9.0;                        // distance in pixels from the big star's centre
    float big = step(0.997, hash(cell2 + 1.7));
    float twinkle2 = 0.6 + 0.4 * sin(uTime * 2.5 + hash(cell2) * 30.0);
    col += big * (exp(-d2 * d2 * 0.4) + 0.35 * exp(-d2 * 0.45)) * twinkle2 * smoothstep(0.25, 0.7, h);

    // retro sun with stripes cut into its lower half
    float sunY = HORIZON + 0.18 + 0.005 * sin(uTime);
    vec2 p = vec2((uv.x - 0.5) * aspect, uv.y - sunY);
    float d = length(p);
    float sunShape = smoothstep(0.17, 0.165, d);
    float k = clamp(-p.y / 0.17, 0.0, 1.0);
    // stripes only start lower down, and always start at a decent thickness (no hairlines)
    float cut = step(0.3, k) * mix(0.25, 0.7, smoothstep(0.3, 1.0, k));
    float bands = step(cut, fract(uv.y * 30.0));
    float mask = (p.y > 0.0) ? 1.0 : bands;
    vec3 sunCol = mix(vec3(1.0, 0.2, 0.5), vec3(1.0, 0.9, 0.3),
                      smoothstep(-0.17, 0.17, p.y));
    col += vec3(1.0, 0.3, 0.5) * 0.30 * exp(-d * 6.0);   // soft glow around the sun
    col = mix(col, sunCol, sunShape * mask);

    // retro ringed planet at the top right
    vec2 pc = vec2((uv.x - 0.5) * aspect, uv.y) - vec2(0.64, 0.80);
    const float PR = 0.062;                              // planet radius
    float ca = cos(-0.38);
    float sa = sin(-0.38);
    vec2 pq = vec2(ca * pc.x - sa * pc.y, sa * pc.x + ca * pc.y);   // tilted frame: the rings lie flat here
    float pdist = length(pc);
    col += vec3(1.0, 0.4, 0.8) * 0.30 * exp(-max(pdist - PR, 0.0) * 50.0);   // soft atmosphere glow

    // ring: a flat ellipse in the tilted frame, split into thin retro bands
    float re = length(vec2(pq.x, pq.y / 0.28)) / PR;     // 1.0 = planet radius, grows outward
    float ringMask = smoothstep(1.45, 1.50, re) * (1.0 - smoothstep(2.15, 2.20, re));
    ringMask *= 1.0 - 0.8 * (1.0 - smoothstep(0.0, 0.05, abs(re - 1.85)));   // dark gap in the ring
    float band = 0.5 + 0.5 * sin(re * 10.0);             // a few broad colour bands
    float rang = atan(pq.y / 0.28, pq.x);                // angle around the ring
    float dash = smoothstep(0.1, 0.9, 0.5 + 0.5 * sin(rang * 8.0 - uTime * 4.0));   // a few soft bright patches orbiting together
    float sweep = 0.5 + 0.5 * sin(rang * 2.0 - uTime * 2.0);                         // slow bright wave sweeping around the ring
    vec3 ringCol = mix(vec3(1.0, 0.45, 0.85), vec3(0.45, 0.95, 1.0), band)
                 * (0.70 + 0.30 * dash) * (0.85 + 0.30 * sweep) * 1.1;
    col = mix(col, ringCol, ringMask * 0.9 * step(0.0, pq.y));      // back half of the ring, behind the planet

    // planet: orange at the top fading to magenta at the bottom, with bands and soft lighting
    float disc = 1.0 - smoothstep(PR - 0.002, PR, pdist);
    vec2 nrm = pc / PR;
    float nz = sqrt(max(1.0 - dot(nrm, nrm), 0.0));
    float lit = 0.45 + 0.55 * clamp(dot(normalize(vec3(-0.5, 0.6, 0.6)), vec3(nrm, nz)), 0.0, 1.0);
    vec3 planetCol = mix(vec3(1.0, 0.75, 0.30), vec3(0.85, 0.10, 0.55), 1.0 - smoothstep(-PR, PR, pq.y));
    planetCol *= (0.85 + 0.15 * sin(pq.y / PR * 10.0 + 1.0)) * lit;
    col = mix(col, planetCol, disc);
    col = mix(col, ringCol, ringMask * 0.9 * step(pq.y, 0.0));      // front half of the ring, in front of the planet

    // downward-pointing triangle portal at the top left, with a spinning black hole inside
    vec2 tpv = vec2((uv.x - 0.5) * aspect, uv.y) - vec2(-0.62, 0.77);
    float tri = sdTriDown(tpv, 0.060);                   // negative inside the triangle
    float tpulse = 0.75 + 0.25 * sin(uTime * 2.0);       // gentle glow pulse
    col += vec3(1.0, 0.30, 0.85) * 0.45 * exp(-max(tri, 0.0) * 45.0) * tpulse;   // magenta halo outside the frame

    // inside: a dark void with spiral arms swirling around the centre
    float trad = length(tpv);
    float tang = atan(tpv.y, tpv.x);
    float tspiral = 0.5 + 0.5 * sin(tang * 3.0 - log(trad + 0.004) * 8.0 + uTime * 3.0);
    float tarms = smoothstep(0.45, 1.0, tspiral);
    vec3 tarmCol = mix(vec3(1.0, 0.25, 0.85), vec3(0.30, 0.90, 1.0), smoothstep(0.0, 0.05, trad));
    vec3 tin = vec3(0.02, 0.0, 0.07) + tarmCol * tarms * 0.75 * smoothstep(0.008, 0.03, trad);
    // bright ring of light around a pitch-black centre
    float tr = (trad - 0.014) * 120.0;
    tin += vec3(1.0, 0.85, 0.60) * exp(-tr * tr) * (0.6 + 0.4 * sin(tang - uTime * 4.0));
    tin *= smoothstep(0.006, 0.010, trad);
    col = mix(col, tin, fill(tri));

    // neon frame: hot pink line with a thin cyan line just outside it
    col += vec3(1.0, 0.55, 0.95) * 1.2 * (1.0 - smoothstep(0.0, 0.004, abs(tri)));
    col += vec3(0.40, 0.95, 1.0) * 0.8 * (1.0 - smoothstep(0.0, 0.003, abs(tri - 0.007)));

    // one big bright star between the moon and the sun, with a long four-point sparkle
    vec2 bsc = vec2((uv.x - 0.5) * aspect, uv.y) - vec2(-0.31, 0.87);
    float btw = 0.75 + 0.25 * sin(uTime * 2.2);          // slow pulse
    float bd = length(bsc);
    float bcore = exp(-bd * 140.0);
    float bhalo = exp(-bd * 28.0) * 0.25;
    float bcross = exp(-abs(bsc.x) * 220.0 - abs(bsc.y) * 14.0 / btw)
                 + exp(-abs(bsc.y) * 220.0 - abs(bsc.x) * 14.0 / btw);
    col += vec3(1.0, 0.97, 0.92) * (bcore * 1.4 + bcross * 0.6) * btw + vec3(0.70, 0.85, 1.0) * bhalo * btw;

    // glowing crescent moon between the sun and the ringed planet, pulsing brighter and softer
    vec2 cmp = vec2((uv.x - 0.5) * aspect, uv.y) - vec2(0.30, 0.86);
    float cmca = cos(0.5);
    float cmsa = sin(0.5);
    vec2 cmq = vec2(cmca * cmp.x - cmsa * cmp.y, cmsa * cmp.x + cmca * cmp.y);   // tilt the crescent
    float crescent = max(length(cmq) - 0.040, -(length(cmq - vec2(0.018, 0.0)) - 0.034));   // big disc minus a shifted disc
    float cmPulse = 0.55 + 0.45 * sin(uTime * 1.8);                                           // slow glow pulse
    col += vec3(1.0, 0.80, 0.45) * 0.25 * exp(-max(crescent, 0.0) * 60.0) * cmPulse;          // tight golden glow hugging the crescent
    col += vec3(1.0, 0.70, 0.55) * 0.20 * exp(-length(cmq - vec2(-0.008, 0.0)) * 12.0) * cmPulse;   // smooth wide haze, no dark hole
    vec3 cmCol = mix(vec3(1.0, 0.82, 0.45), vec3(1.0, 0.98, 0.90), smoothstep(0.0, 0.012, -crescent));
    cmCol *= 0.85 + 0.35 * cmPulse;
    col = mix(col, cmCol, fill(crescent));

    // little red moon high above the sun
    vec2 rmc = vec2((uv.x - 0.5) * aspect, uv.y) - vec2(0.0, 0.92);
    const float RMR = 0.034;                             // moon radius
    float rmdist = length(rmc);
    col += vec3(1.0, 0.20, 0.25) * 0.18 * exp(-max(rmdist - RMR, 0.0) * 45.0);   // faint red halo
    float rmdisc = 1.0 - smoothstep(RMR - 0.0015, RMR, rmdist);
    vec2 rmn = rmc / RMR;                                // position on the moon, -1..1
    float rmz = sqrt(max(1.0 - dot(rmn, rmn), 0.0));
    float rmlit = clamp(dot(normalize(vec3(0.7, -0.3, 0.65)), vec3(rmn, rmz)), 0.0, 1.0);   // lit from the lower right
    vec3 rmCol = mix(vec3(0.12, 0.01, 0.05), vec3(1.0, 0.22, 0.18), smoothstep(0.0, 0.8, rmlit));
    float rmcr = (1.0 - smoothstep(0.24, 0.28, length(rmn - vec2(-0.35, 0.30))))
               + (1.0 - smoothstep(0.17, 0.20, length(rmn - vec2(0.25, -0.20))))
               + (1.0 - smoothstep(0.11, 0.14, length(rmn - vec2(0.35, 0.45))));
    rmCol *= 1.0 - 0.20 * clamp(rmcr, 0.0, 1.0);         // soft craters
    col = mix(col, rmCol, rmdisc);
    return col;
}

vec3 groundColor(vec2 uv, float aspect) {
    // Turn each screen pixel into a point on a flat ground plane
    float g = HORIZON - uv.y;                            // 0 at horizon, bigger toward the bottom
    float depth = 1.3 / max(g, 0.0005);                  // distance ahead of the camera
    float x = (uv.x - 0.5) * aspect * depth;             // sideways position
    float z = depth + uTime * 14.0;                      // forward position, moving with time
    float ax = abs(x);
    float fade = smoothstep(0.01, 0.10, g);              // fade thin details near the horizon

    float roadHalf = 1.5;                                // half the road width
    bool onRoad = ax < roadHalf;

    vec3 col = onRoad ? vec3(0.03, 0.02, 0.08) : vec3(0.05, 0.00, 0.12);

    // neon grid on the ground beside the road
    float grid = max(gridLine(x * 0.5), gridLine(z * 0.5));
    if (!onRoad) col += vec3(0.9, 0.1, 0.8) * grid * 0.9;

    // glowing cyan road edges
    float w = fwidth(x);
    float edge = 1.0 - smoothstep(0.0, 0.02 + w, abs(ax - roadHalf));
    col += vec3(0.1, 0.9, 1.0) * edge * 1.2 * fade;

    // dashed centre line
    float centre = (1.0 - smoothstep(0.0, 0.02 + w, ax)) * step(0.5, fract(z * 0.25));
    col += vec3(1.0, 0.8, 0.9) * centre * 0.9 * fade;

    // pink haze toward the horizon
    col = mix(col, vec3(0.9, 0.15, 0.5), exp(-g * 20.0) * 0.6);
    return col;
}

// A retro 80s sports car seen from behind: sloped cabin, louvered rear window,
// twin tail lights, number plate, bumper and exhaust pipes
vec3 addCar(vec3 col, vec2 uv, float aspect) {
    const float CAR_SCALE = 0.36;                        // smaller number = smaller car
    vec2 p = vec2((uv.x - 0.5) * aspect, uv.y - 0.09);   // car space, 0 = bottom centre of the car
    p.x -= 0.03 * sin(uTime * 0.8);                      // gentle sideways sway
    p.y -= 0.003 * sin(uTime * 13.0);                    // engine vibration
    p /= CAR_SCALE;                                      // shrink everything below to the car's real size
    vec2 q = vec2(abs(p.x), p.y);                        // mirrored copy: draw both sides at once

    // dark shadow and cyan underglow on the road beneath the car
    float sh = length(vec2(p.x / 0.36, (p.y + 0.01) / 0.03));
    col *= 1.0 - 0.7 * (1.0 - smoothstep(0.0, 1.0, sh));
    float under = exp(-length(vec2(p.x * 1.2, (p.y + 0.01) * 7.0)) * 5.0);
    col += vec3(0.2, 1.0, 0.3) * under * 0.8;

    // tyres, sticking out slightly at each side
    float tyres = sdRBox(q - vec2(0.268, 0.040), vec2(0.050, 0.042), 0.014);
    vec3 tyreCol = vec3(0.01, 0.01, 0.02)
                 + vec3(0.1, 0.8, 1.0) * 0.25 * (1.0 - smoothstep(0.0, 0.008, -tyres));
    col = mix(col, tyreCol, fill(tyres));

    // car shape: body, sloped cabin, ducktail lip and two wing mirrors
    float body  = sdRBox(p - vec2(0.0, 0.058), vec2(0.30, 0.052), 0.018);
    float cabin = sdTrap(p, 0.138, 0.032 - 0.008, 0.21 - 0.008, 0.15 - 0.008) - 0.008;
    float duck  = sdRBox(p - vec2(0.0, 0.112), vec2(0.27, 0.008), 0.004);
    float mirr  = sdRBox(q - vec2(0.215, 0.122), vec2(0.030, 0.012), 0.008);
    float car = min(min(body, cabin), min(duck, mirr));
    float m = fill(car);

    // paint: neon green, darker toward the bottom
    vec3 paint = mix(vec3(0.02, 0.22, 0.06), vec3(0.22, 1.00, 0.08), smoothstep(0.02, 0.10, p.y));
    paint *= mix(0.4, 1.0, smoothstep(0.035, 0.06, p.y));
    // light catching the shoulder line
    paint += vec3(0.80, 1.00, 0.70) * 0.35 * (1.0 - smoothstep(0.0, 0.004, abs(p.y - 0.098)))
           * step(abs(p.x), 0.28);
    // dark outline so the shape reads clearly, then a rim light just inside it
    float inner = -car;
    paint *= mix(0.2, 1.0, smoothstep(0.0, 0.006, inner));
    float rim = 1.0 - smoothstep(0.006, 0.014, inner);
    paint += vec3(0.80, 1.00, 0.60) * 0.35 * rim * smoothstep(0.09, 0.17, p.y);
    paint += vec3(0.1, 0.8, 1.0) * 0.40 * rim * (1.0 - smoothstep(0.0, 0.06, p.y));

    // rear window with louver slats and a faint sky reflection
    float win = sdTrap(p, 0.138, 0.024 - 0.006, 0.18 - 0.006, 0.125 - 0.006) - 0.006;
    float slat = step(0.5, fract(p.y * 100.0));
    vec3 winCol = mix(vec3(0.02, 0.0, 0.05), vec3(0.35, 0.10, 0.40), smoothstep(0.115, 0.165, p.y));
    winCol *= mix(1.0, 0.35, slat);
    paint = mix(paint, winCol, fill(win));

    // twin tail lights with slits, in a dark frame
    float lamp = sdRBox(q - vec2(0.185, 0.075), vec2(0.088, 0.024), 0.008);
    float lslat = step(0.55, fract(p.y * 110.0));
    vec3 lampCol = mix(vec3(1.0, 0.12, 0.10), vec3(0.45, 0.0, 0.04), lslat);
    paint = mix(paint, vec3(0.05, 0.0, 0.02), fill(lamp - 0.004));
    paint = mix(paint, lampCol, fill(lamp));

    // thin glowing bar joining the two lights
    float bar = sdRBox(p - vec2(0.0, 0.078), vec2(0.085, 0.004), 0.002);
    paint = mix(paint, vec3(1.0, 0.35, 0.25), fill(bar));

    // number plate
    float plate = sdRBox(p - vec2(0.0, 0.050), vec2(0.050, 0.017), 0.004);
    float ch = step(abs(p.y - 0.050), 0.006) * step(abs(p.x), 0.040) * step(0.4, fract(p.x * 70.0));
    vec3 plateCol = mix(vec3(0.93, 0.90, 0.75), vec3(0.10, 0.10, 0.15), ch);
    paint = mix(paint, plateCol, fill(plate));

    // dark bumper and two exhaust pipes
    float bump = sdRBox(p - vec2(0.0, 0.021), vec2(0.285, 0.015), 0.008);
    paint = mix(paint, vec3(0.03, 0.03, 0.05), fill(bump));
    vec2 e = vec2(q.x - 0.10, p.y - 0.026);
    paint = mix(paint, vec3(0.55, 0.55, 0.65), fill(length(e) - 0.016));
    paint = mix(paint, vec3(0.0, 0.0, 0.02), fill(length(e) - 0.010));

    col = mix(col, paint, m);
    col += vec3(1.0, 0.05, 0.2) * exp(-max(lamp, 0.0) * 40.0) * 0.30;   // red glow around the lights
    return col;
}

// One shooting star: a fading streak with a sparkling head that bursts when it ends
vec3 cometLayer(vec2 p, float start, vec2 from, vec2 to, float dur) {
    float el = (uTime - start) / dur;                    // 0..1 while the comet travels
    if (el < 0.0 || el > 1.4) return vec3(0.0);
    vec2 head = mix(from, to, clamp(el, 0.0, 1.0));
    vec2 tail = mix(from, to, clamp(el - 0.30, 0.0, 1.0));   // the tail trails 30% of the path behind
    vec2 pa = p - tail;
    vec2 ba = head - tail;
    float s = clamp(dot(pa, ba) / max(dot(ba, ba), 0.000001), 0.0, 1.0);   // 0 at tail end, 1 at head
    float d = length(pa - ba * s);
    float w = mix(0.0008, 0.0050, s);                    // thin tail, thicker near the head
    float streak = (1.0 - smoothstep(0.0, w, d)) * s * s;
    float glow = exp(-d * 70.0) * s * s * 0.30;
    vec3 tint = mix(vec3(1.0, 0.45, 0.85), vec3(0.75, 0.95, 1.0), s);   // pink tail, icy white head
    vec3 c = tint * (streak * 1.4 + glow);

    // bright head with a four-point sparkle, flaring up as the comet ends
    vec2 q = p - head;
    float hs = 1.0 - smoothstep(1.0, 1.3, el);
    float burst = 1.0 + 1.5 * smoothstep(0.9, 1.0, el) * hs;
    float sparkle = exp(-length(q) * 90.0) * 1.2
                  + exp(-abs(q.x) * 160.0 - abs(q.y) * 18.0) * 0.6
                  + exp(-abs(q.y) * 160.0 - abs(q.x) * 18.0) * 0.6;
    c += vec3(1.0, 0.97, 0.95) * sparkle * burst * hs;
    return c;
}

// Two comets streak across the upper sky: one at 8 s, one at 17 s
vec3 addComets(vec3 col, vec2 uv, float aspect) {
    vec2 p = vec2((uv.x - 0.5) * aspect, uv.y);
    col += cometLayer(p, 8.0,  vec2( 0.80, 0.96), vec2(-0.25, 0.68), 1.1);
    col += cometLayer(p, 17.0, vec2(-0.80, 0.93), vec2( 0.40, 0.62), 1.2);
    return col;
}

// A small retro 1950s-style rocket far off in the sky, flying across in front of the sun,
// with a flickering flame and a wobbling smoke trail
vec3 addRocket(vec3 col, vec2 uv, float aspect) {
    if (uTime < 4.0) return col;                         // the rocket appears after 4 seconds
    const float PI = 3.14159265;
    const float ROCKET_SCALE = 0.45;                     // smaller number = smaller, more distant rocket
    float tt = mod(uTime - 4.0, 14.0) / 14.0;            // 0..1 progress of one flight (repeats every 14 s)

    // flight path: left to right, low in the sky near the horizon, in a gentle arc
    vec2 pos = vec2(mix(-1.0, 1.7, tt), HORIZON + 0.115 + 0.05 * sin(tt * PI));
    vec2 dir = normalize(vec2(2.7, 0.05 * PI * cos(tt * PI)));

    // this pixel's position relative to the rocket, turned so the rocket points along +x
    vec2 r = vec2((uv.x - 0.5) * aspect, uv.y) - pos;
    vec2 l = vec2(dot(r, dir), dot(r, vec2(-dir.y, dir.x))) / ROCKET_SCALE;

    // smoke trail streaming out behind
    float tx = -l.x - 0.10;
    float trail = step(0.0, tx) * exp(-tx * 2.2);
    float tw = 0.007 + 0.012 * tx;
    float wob = 0.004 * sin(tx * 50.0 - uTime * 9.0) * min(tx * 5.0, 1.0);
    float tmask = trail * (1.0 - smoothstep(0.0, tw, abs(l.y - wob)));
    col = mix(col, vec3(1.0, 0.75, 0.90), tmask * 0.6);

    // flickering flame from the tail
    float flen = 0.12 + 0.03 * sin(uTime * 40.0) + 0.015 * sin(uTime * 71.0);
    float fs = (-0.094 - l.x) / flen;                    // 0 at the nozzle, 1 at the flame tip
    float fw = 0.016 * clamp(1.0 - fs, 0.01, 1.0);       // flame gets thinner toward the tip
    float flame = step(0.0, fs) * step(fs, 1.0) * (1.0 - smoothstep(fw * 0.5, fw, abs(l.y)));
    vec3 flameCol = mix(vec3(1.0, 0.95, 0.70), vec3(1.0, 0.35, 0.10), smoothstep(0.0, 0.8, fs));
    col = mix(col, flameCol, flame);
    col += vec3(1.0, 0.45, 0.20) * 0.30 * exp(-length(vec2(l.x + 0.105, l.y * 2.0)) * 11.0);

    // nozzle
    float noz = sdBox(l - vec2(-0.086, 0.0), vec2(0.008, 0.011));
    col = mix(col, vec3(0.18, 0.14, 0.24), fill(noz));

    // rocket shape: slim body, curved pointed nose, two big swept fins with round tip pods
    float body = sdRBox(l - vec2(-0.005, 0.0), vec2(0.075, 0.016), 0.006);
    float R = 0.208;                                     // nose curve radius (two arcs make the pointed tip)
    float nose = max(length(l - vec2(0.07, -0.192)) - R, length(l - vec2(0.07, 0.192)) - R);
    float ay = abs(l.y);
    float fin = sdBox(vec2(l.x + 0.060 + 1.1 * (ay - 0.040), ay - 0.040), vec2(0.020, 0.024));
    float pod = length(vec2(l.x + 0.092, ay - 0.068)) - 0.007;
    float rocket = min(min(body, nose), min(fin, pod));

    // paint: cream body, red nose, black-and-white checks like an old V2, red tail ring and fins
    vec3 red = vec3(0.95, 0.10, 0.18);
    float shade = smoothstep(-0.016, 0.016, l.y);
    vec3 paint = mix(vec3(0.55, 0.50, 0.72), vec3(1.0, 0.96, 0.98), shade);
    paint = mix(paint, red * mix(0.7, 1.0, shade), step(0.07, l.x));
    float chk = mod(floor(l.x / 0.0125) + floor((l.y + 0.016) / 0.016), 2.0);
    float inBand = step(0.0, l.x) * step(l.x, 0.05) * step(ay, 0.016);
    paint = mix(paint, mix(vec3(0.08, 0.06, 0.14), vec3(0.98, 0.96, 0.98), chk), inBand);
    paint = mix(paint, red, step(-0.075, l.x) * step(l.x, -0.058));
    paint = mix(paint, red * 0.85, step(0.016, ay));
    paint = mix(paint, vec3(1.0, 0.88, 0.45), fill(pod));

    // dark outline, then pink rim light on top and cyan rim light underneath
    float inner = -rocket;
    paint *= mix(0.25, 1.0, smoothstep(0.0, 0.004, inner));
    float rim = 1.0 - smoothstep(0.004, 0.010, inner);
    paint += vec3(1.0, 0.4, 0.7) * 0.30 * rim * step(0.0, l.y);
    paint += vec3(0.1, 0.8, 1.0) * 0.25 * rim * step(l.y, 0.0);

    // porthole window
    float wd = length(l - vec2(-0.028, 0.002)) - 0.008;
    paint = mix(paint, vec3(0.05, 0.05, 0.12), fill(wd - 0.003));
    paint = mix(paint, vec3(0.20, 0.85, 1.00), fill(wd));

    return mix(col, paint, fill(rocket));
}

// A classic 1950s flying saucer: glass dome with a little alien inside, chasing rim lights,
// and a tractor beam. It flies in from the right, hovers and beams, then zips off to the left.
vec3 addUfo(vec3 col, vec2 uv, float aspect) {
    const float START = 24.0;                            // first appearance (seconds)
    const float PERIOD = 20.0;                           // repeats every 20 seconds
    const float UFO_SCALE = 0.65;                        // smaller number = smaller, more distant UFO
    if (uTime < START) return col;
    float tt = mod(uTime - START, PERIOD) / PERIOD;      // 0..1 progress of one visit

    // path: glide in from the right, hover, then dart off to the left
    float x = 1.1 - 0.8 * smoothstep(0.0, 0.30, tt) - 1.4 * smoothstep(0.65, 1.0, tt);
    float y = 0.68 + 0.010 * sin(uTime * 3.0);           // gentle bobbing
    float tilt = 0.08 * sin(uTime * 2.3);                // wobble
    vec2 r = vec2((uv.x - 0.5) * aspect, uv.y) - vec2(x, y);
    if (abs(r.x) > 0.45) return col;                     // far from the UFO: nothing to draw
    float ca = cos(tilt);
    float sa = sin(tilt);
    vec2 l = vec2(ca * r.x + sa * r.y, -sa * r.x + ca * r.y) / UFO_SCALE;

    // tractor beam, only while it hovers
    float beamAmt = smoothstep(0.36, 0.42, tt) * (1.0 - smoothstep(0.55, 0.61, tt));
    float dy = -r.y - 0.02;                              // distance below the saucer
    float bw = 0.012 + 0.20 * max(dy, 0.0);              // the beam widens as it goes down
    float beam = step(0.0, dy) * (1.0 - smoothstep(bw * 0.6, bw, abs(r.x))) * exp(-dy * 2.0);
    beam *= smoothstep(HORIZON, HORIZON + 0.02, uv.y);   // the beam stops at the horizon
    beam *= 0.8 + 0.2 * sin(dy * 120.0 - uTime * 20.0);  // rings of light moving through the beam
    col += vec3(0.45, 1.0, 0.70) * beam * beamAmt * 0.45;

    // shape: disc, belly and glass dome
    float disc = (length(l / vec2(0.085, 0.022)) - 1.0) * 0.022;
    float belly = (length((l - vec2(0.0, -0.016)) / vec2(0.036, 0.014)) - 1.0) * 0.014;
    float dome = max((length((l - vec2(0.0, 0.010)) / vec2(0.040, 0.038)) - 1.0) * 0.038, -(l.y - 0.006));
    float ufo = min(min(disc, belly), dome);

    // soft green glow around and under the saucer
    col += vec3(0.30, 1.0, 0.65) * 0.12 * exp(-max(ufo, 0.0) * 40.0);
    col += vec3(0.40, 1.0, 0.70) * 0.35 * exp(-length(vec2(l.x, (l.y + 0.035) * 3.0)) * 18.0);

    // metal: light on top, dark underneath, with a bright highlight line
    float shade = smoothstep(-0.022, 0.022, l.y);
    vec3 paint = mix(vec3(0.28, 0.22, 0.48), vec3(0.88, 0.90, 0.98), shade);
    paint += vec3(0.25) * (1.0 - smoothstep(0.0, 0.003, abs(l.y - 0.008))) * step(abs(l.x), 0.07);
    paint *= mix(0.55, 1.0, smoothstep(-0.014, -0.004, l.y));

    // glass dome
    vec3 glass = mix(vec3(0.15, 0.55, 0.60), vec3(0.75, 1.0, 0.95), smoothstep(0.0, 0.05, l.y - 0.006));
    paint = mix(paint, glass, fill(dome));

    // dark outline, then a pale rim light on top
    float inner = -ufo;
    paint *= mix(0.3, 1.0, smoothstep(0.0, 0.003, inner));
    paint += vec3(0.40, 1.0, 0.90) * 0.30 * (1.0 - smoothstep(0.003, 0.008, inner)) * step(0.0, l.y);

    // the little alien inside the dome
    float head = (length((l - vec2(0.0, 0.026)) / vec2(0.010, 0.012)) - 1.0) * 0.010;
    paint = mix(paint, vec3(0.25, 0.85, 0.30), fill(head));
    paint = mix(paint, vec3(0.0), fill(length(vec2(abs(l.x) - 0.0045, l.y - 0.028)) - 0.003));

    // rim lights that blink in a chasing pattern
    vec3 lightGlow = vec3(0.0);
    for (int i = 0; i < 7; i++) {
        float fi = float(i) - 3.0;
        float ld = length(l - vec2(fi * 0.022, -0.004)) - 0.0045;
        float on = 0.5 + 0.5 * sin(uTime * 9.0 - float(i) * 1.1);
        vec3 lc = (i % 2 == 0) ? vec3(1.0, 0.35, 0.80) : vec3(1.0, 0.90, 0.30);
        paint = mix(paint, lc * (0.4 + 0.9 * on), fill(ld));
        lightGlow += lc * on * exp(-max(ld, 0.0) * 90.0) * 0.18;
    }

    col = mix(col, paint, fill(ufo));
    col += lightGlow;
    return col;
}

void main() {
    vec2 uv = gl_FragCoord.xy / uRes;
    float aspect = uRes.x / uRes.y;

    vec3 sky = skyColor(uv, aspect);
    vec3 ground = groundColor(uv, aspect);
    vec3 col = (uv.y > HORIZON) ? sky : ground;

    // glowing line along the horizon
    col += vec3(1.0, 0.3, 0.7) * exp(-abs(uv.y - HORIZON) * 60.0) * 0.8;

    col = addComets(col, uv, aspect);
    col = addRocket(col, uv, aspect);
    col = addUfo(col, uv, aspect);
    col = addCar(col, uv, aspect);

    // ---- intro and outro: a glowing line of light stretches out, opens up into the scene,
    //      and closes back into a line at the end (like an old TV switching on and off) ----
    const float INTRO = 5.0;
    const float OUTRO = 5.0;
    const float TOTAL = 70.0;
    float tin  = clamp(uTime / INTRO, 0.0, 1.0);                         // 0..1 during the intro
    float tout = clamp((uTime - (TOTAL - OUTRO)) / OUTRO, 0.0, 1.0);     // 0..1 during the outro
    float prog = min(tin, 1.0 - tout);                   // 0 = black screen, 1 = full scene
    float lineP = smoothstep(0.0, 0.30, prog);           // the line of light stretches out from the centre
    float openP = smoothstep(0.30, 1.0, prog);           // then it opens up above and below
    float halfW = lineP * 0.52;
    float halfH = 0.0025 + 0.75 * openP;
    float dyH = abs(uv.y - HORIZON);
    float dxC = abs(uv.x - 0.5);
    float visX = 1.0 - smoothstep(halfW - 0.01, halfW + 0.01, dxC);
    float visY = 1.0 - smoothstep(halfH - 0.004, halfH + 0.004, dyH);
    float flashT = (prog - 0.30) * 10.0;
    float flash = 1.0 + 2.0 * exp(-flashT * flashT);     // the line flares bright just before it opens
    float edgeGlow = exp(-abs(dyH - halfH) * 80.0)
                   * (1.0 - smoothstep(halfW, halfW + 0.04, dxC))
                   * (1.0 - smoothstep(0.55, 1.0, openP))
                   * smoothstep(0.0, 0.05, prog);
    col = col * visX * visY * (0.35 + 0.65 * openP) + vec3(1.0, 0.55, 0.95) * edgeGlow * flash;

    fragColor = vec4(col, 1.0);
}
)";

static GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, 1024, nullptr, log);
        printf("Shader error:\n%s\n", log);
    }
    return s;
}

int main(int, char**) {
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

    const int W = 1280, H = 720;
    SDL_Window* win = SDL_CreateWindow("Retro Chase",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, SDL_WINDOW_OPENGL);
    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress);
    SDL_GL_SetSwapInterval(1);

    // Build the shader program
    GLuint vs = compile(GL_VERTEX_SHADER, VERT_SRC);
    GLuint fs = compile(GL_FRAGMENT_SHADER, FRAG_SRC);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    GLint linked;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[1024];
        glGetProgramInfoLog(prog, 1024, nullptr, log);
        printf("Link error:\n%s\n", log);
    }

    // Core OpenGL needs a VAO bound, even with no vertex data
    GLuint vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    GLint locTime = glGetUniformLocation(prog, "uTime");
    GLint locRes  = glGetUniformLocation(prog, "uRes");

    const double DURATION = 70.0;   // 5 s intro + 60 s video + 5 s outro
    const double freq = (double)SDL_GetPerformanceFrequency();
    const Uint64 start = SDL_GetPerformanceCounter();

    bool running = true;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT ||
               (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE))
                running = false;

        double t = (SDL_GetPerformanceCounter() - start) / freq;  // master clock
        if (t > DURATION) break;

        glViewport(0, 0, W, H);
        glUseProgram(prog);
        glUniform1f(locTime, (float)t);
        glUniform2f(locRes, (float)W, (float)H);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        SDL_GL_SwapWindow(win);
    }

    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
