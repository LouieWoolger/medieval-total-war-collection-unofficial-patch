// INTZ is a depth texture. Only the GPU knows its physical layout.
sampler2D depthMap : register(s0);
float4 main(float2 uv : TEXCOORD0) : COLOR0 {
    return tex2D(depthMap, uv).rrrr;
}
