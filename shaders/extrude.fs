#version 330

in float vSide;
in vec4 fragColor;

uniform float thickness;

out vec4 finalColor;

void main() {
    //finalColor = fragColor;
    float halfWidth = (thickness * 0.5);
    float distFromCenter = abs(vSide) * halfWidth;

    // Smooth 1-pixel anti-aliased edge transition
    float alpha = smoothstep(0.0, halfWidth, distFromCenter);
    float beta = 0.6;

    finalColor = vec4(fragColor.rgb, fragColor.a * (0.8 - pow(alpha, beta)));
}
