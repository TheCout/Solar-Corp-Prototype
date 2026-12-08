#version 330

//  standard rlgl attributes:
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;

uniform mat4 mvp;
uniform vec2 resolution;
uniform float thickness;

void main() {
    gl_Position = vec4(vertexPosition.xy, 0.0, 1.0);
}
