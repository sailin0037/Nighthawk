Texture2D InputTexture : register(t0);
SamplerState Sampler : register(s0);

cbuffer FilterParams : register(b0) {
    int mode;           // 0=Smart, 1=Full, 2=Sepia, 3=Original
    float brightness;
    float contrast;
    float warmth;       // Sepia amount
};

float3 SRGBToLinear(float3 c) {
    return c < 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

float3 LinearToSRGB(float3 c) {
    return c < 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0/2.4) - 0.055;
}

float Luminance(float3 c) {
    return dot(c, float3(0.2126, 0.7152, 0.0722));
}

float4 main(float4 pos : SV_POSITION, float2 uv : TEXCOORD) : SV_TARGET {
    float4 color = InputTexture.Sample(Sampler, uv);

    if (mode == 3) return color; // Original

    float3 linearCol = SRGBToLinear(color.rgb);
    float lum = Luminance(linearCol);

    if (mode == 0) { // Smart Invert
        if (lum > 0.65) {
            // Background -> dark
            float t = saturate((lum - 0.65) / 0.35);
            linearCol = lerp(float3(0.051, 0.051, 0.059), float3(0.12, 0.12, 0.14), t);
        } else {
            // Text -> warm light
            float t = saturate(lum / 0.65);
            linearCol = lerp(float3(0.45, 0.45, 0.48), float3(0.88, 0.88, 0.90), t);
        }
        // Preserve saturation of non-neutral colors
        float origSat = length(color.rgb - lum);
        linearCol = lerp(float3(lum, lum, lum), linearCol, 0.3 + 0.7 * saturate(origSat * 4.0));
    }
    else if (mode == 1) { // Full Invert
        linearCol = 1.0 - linearCol;
    }
    else if (mode == 2) { // Sepia
        float3 sepia = float3(
            dot(linearCol, float3(0.393, 0.769, 0.189)),
            dot(linearCol, float3(0.349, 0.686, 0.168)),
            dot(linearCol, float3(0.272, 0.534, 0.131))
        );
        linearCol = lerp(linearCol, sepia, warmth);
        linearCol *= brightness;
        linearCol = (linearCol - 0.5) * contrast + 0.5;
    }

    return float4(LinearToSRGB(saturate(linearCol)), color.a);
}
