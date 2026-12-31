#version 300 es
// Ara Fell, sprite colour shader (port): same picture, without the RGB->HSV->RGB round trip when the hue
// adjustment is 0 and without any work on texels whose alpha is 0 (blend: src alpha, 1 - src alpha).
precision highp float;
precision highp int;
precision highp sampler2D;
#define HLSLCC_ENABLE_UNIFORM_BUFFERS 1
#if HLSLCC_ENABLE_UNIFORM_BUFFERS
#define UNITY_UNIFORM
#else
#define UNITY_UNIFORM uniform
#endif
#define UNITY_SUPPORTS_UNIFORM_LOCATION 0
#if UNITY_SUPPORTS_UNIFORM_LOCATION
#define UNITY_LOCATION(x) layout(location = x)
#define UNITY_BINDING(x) layout(binding = x, std140)
#else
#define UNITY_LOCATION(x)
#define UNITY_BINDING(x) layout(std140)
#endif
uniform 	int _UseClipRect;
uniform 	vec4 _ClipRect;
uniform 	vec4 _Color;
uniform 	vec4 _HSVAAdjust;
uniform 	float _HSVRangeMin;
uniform 	float _HSVRangeMax;
uniform 	float _Saturation;
UNITY_LOCATION(0) uniform  sampler2D _MainTex;
in  vec2 vs_TEXCOORD0;
in  vec4 vs_TEXCOORD1;
layout(location = 0) out vec4 SV_Target0;
vec3 hsvAdjusted(vec3 c)
{
    vec4 p = c.g >= c.b ? vec4(c.g, c.b, 0.0, -0.333333343) : vec4(c.b, c.g, -1.0, 0.666666687);
    vec4 q = c.r >= p.x ? vec4(c.r, p.y, p.z, p.x) : vec4(p.x, p.y, p.w, c.r);
    float d = q.x - min(q.w, q.y);
    float h = abs(q.z + (q.w - q.y) / (6.0 * d + 1.00000001e-10));
    vec3 hsv = vec3(h, d / (q.x + 1.00000001e-10), q.x);
    if (h >= _HSVRangeMin && _HSVRangeMax >= h) hsv += _HSVAAdjust.xyz;
    hsv.yz = clamp(hsv.yz, 0.0, 1.0);
    vec3 k = clamp(abs(fract(hsv.xxx + vec3(1.0, 0.666666687, 0.333333343)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
    return hsv.z * (hsv.y * (k - 1.0) + 1.0);
}
void main()
{
    vec4 t = texture(_MainTex, vs_TEXCOORD0.xy);
    if (t.w == 0.0) { SV_Target0 = vec4(0.0); return; }
    vec3 c = t.xyz;
    if (_HSVAAdjust.xyz != vec3(0.0)) c = hsvAdjusted(c);
    c = mix(2.0 * _Color.xyz * c, 1.0 - 2.0 * (1.0 - _Color.xyz) * (1.0 - c), vec3(greaterThan(_Color.xyz, vec3(0.5))));
    if (_Saturation < 1.0) c = mix(vec3(dot(c, vec3(0.300000012, 0.589999974, 0.109999999))), c, _Saturation);
    vec4 o = vec4(c, t.w * _Color.w);
    if (_UseClipRect != 0 && (any(lessThan(vs_TEXCOORD1.xy, _ClipRect.xy)) || any(lessThan(_ClipRect.zw, vs_TEXCOORD1.xy)))) o = vec4(0.0);
    SV_Target0 = o;
}
