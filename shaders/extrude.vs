#version 330

in vec3 vertexPosition;   // xy = curr in NDC [-1, 1]
in vec2 vertexTexCoord;   // xy = next in NDC [-1, 1]
in vec4 vertexColor;      // from rlColor4ub

uniform vec2 resolution;  // screen width & height in pixels
uniform float thickness;  // thickness in pixels (e.g., 6.0)

//const vec2 resolution = vec2(1200, 800);
//const float thickness = 2.0f;

out float vSide;
out vec4 fragColor;

void main() {
    // Can't pass negative numbers through rlColor4f, so gotta remap [0.0, 1.0] to [-1.0, 1.0] through this line
    vSide = vertexColor.z * 2.0 - 1.0;
    fragColor = vec4(1.0, 0.0, 1.0, 1.0);

    // Fallback to 16:9 and 6px if uniforms aren't set yet
    vec2 res = (resolution.x > 0.0 && resolution.y > 0.0) ? resolution : vec2(1280.0, 720.0);
    float thickPx = (thickness > 0.0) ? thickness : 6.0;

    // Convert NDC [-1, 1] -> Screen Pixels so angles & thickness aren't squished by aspect ratio
    vec2 sPrev = (vertexColor.xy * 0.5 + 0.5) * res;
    vec2 sCurr = (vertexPosition.xy * 0.5 + 0.5) * res;
    vec2 sNext = (vertexTexCoord.xy * 0.5 + 0.5) * res;

    // Segment directions in pixel space
    vec2 dA = sCurr - sPrev;
    vec2 dB = sNext - sCurr;

    float lenA = length(dA);
    float lenB = length(dB);

    vec2 normalized_db = normalize(dB);
    vec2 tangent = vec2(-normalized_db.y, normalized_db.x);

    // Safe unit tangents (avoids NaN if endpoints have prev == curr or next == curr)
    /*vec2 tanB = (lenB > 1e-4) ? (dB / lenB) : vec2(0.0, 1.0);
    vec2 tanA = (lenA > 1e-4) ? (dA / lenA) : tanB;
    if (lenB <= 1e-4) tanB = tanA;

    // Miter normal in pixel space
    vec2 tangent = tanA + tanB;
    tangent = (length(tangent) > 1e-4) ? normalize(tangent) : tanB;

    vec2 miter = vec2(-tangent.y, tangent.x);
    vec2 normB = vec2(-tanB.y, tanB.x);*/

    // Offset in pixels, then convert pixel delta back to NDC delta
    vec2 pixelOffset = /*miter*/tangent * (thickPx * vSide);
    vec2 ndcOffset = 2.0 * pixelOffset / res;

    gl_Position = vec4(vertexPosition.xy + ndcOffset, 0.0, 1.0);
}
