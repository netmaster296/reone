#include "u_globals.glsl"
#include "u_locals.glsl"
#include "u_particles.glsl"

#include "i_forcesight.glsl"
#include "i_luma.glsl"
#include "i_oit.glsl"

uniform sampler2D sMainTex;

in vec2 fragUV1;
flat in int fragInstanceID;

layout(location = 0) out vec4 fragColor1;
layout(location = 1) out vec4 fragColor2;

void main() {
    float oneOverGridX = 1.0 / uGridSize.x;
    float oneOverGridY = 1.0 / uGridSize.y;

    vec2 uv = fragUV1;
    uv.x *= oneOverGridX;
    uv.y *= oneOverGridY;

    int frame = int(uParticles[fragInstanceID].positionFrame.w);
    if (frame > 0) {
        uv.y += oneOverGridY * (frame / uGridSize.x);
        uv.x += oneOverGridX * (frame % uGridSize.x);
    }

    vec4 mainTexSample = texture(sMainTex, uv);
    vec3 mainTexColor = mainTexSample.rgb;
    float mainTexAlpha = mainTexSample.a;
    if (isFeatureEnabled(FEATURE_PREMULALPHA)) {
        // Lighten particles add light: texture colour x particle colour x texture alpha x particle alpha.
        // The blend resolves coverage x colour, so coverage is brightness x texture alpha and the
        // colour is divided by brightness. Texture alpha therefore shapes the glow and no longer
        // fills the whole quad.
        float brightness = rgbToLuma(mainTexSample.rgb);
        mainTexAlpha = brightness * mainTexSample.a;
        mainTexColor *= 1.0 / max(0.0001, brightness);
    }
    vec3 objectColor = uParticles[fragInstanceID].color.rgb * mainTexColor;
    if (uForceSight != 0) {
        objectColor = forceSightGrey(objectColor);
    }
    float objectAlpha = uParticles[fragInstanceID].color.a * mainTexAlpha;
    if (objectAlpha == 0.0) {
        discard;
    }

    float w = OIT_weight(gl_FragCoord.z, objectAlpha);
    fragColor1 = vec4(objectColor * w, objectAlpha);
    fragColor2 = vec4(w);
}
