// ffp_sm5.hlsl - Native SM 5.0 Fixed-Function Pipeline + Im2D + Im3D + Vertex Blending Shader
// Compiled lazily per FVF signature via D3DCompile with disk .cso cache in VCDX11_cache\.

#ifndef FVF_TEXCOUNT
#define FVF_TEXCOUNT 0
#endif

#ifndef FVF_BLEND_WEIGHTS
#define FVF_BLEND_WEIGHTS 0
#endif

#ifndef FVF_TEX0_TYPE
#define FVF_TEX0_TYPE float2
#endif
#ifndef FVF_TEX1_TYPE
#define FVF_TEX1_TYPE float2
#endif
#ifndef FVF_TEX2_TYPE
#define FVF_TEX2_TYPE float2
#endif
#ifndef FVF_TEX3_TYPE
#define FVF_TEX3_TYPE float2
#endif

#define CMP_NEVER        1u
#define CMP_LESS         2u
#define CMP_EQUAL        3u
#define CMP_LESSEQUAL    4u
#define CMP_GREATER      5u
#define CMP_NOTEQUAL     6u
#define CMP_GREATEREQUAL 7u
#define CMP_ALWAYS       8u

#define CS_MATERIAL      0u
#define CS_COLOR1        1u
#define CS_COLOR2        2u

#define FOGMODE_NONE     0u
#define FOGMODE_EXP      1u
#define FOGMODE_EXP2     2u
#define FOGMODE_LINEAR   3u

#define LIGHT_POINT       1u
#define LIGHT_SPOT        2u
#define LIGHT_DIRECTIONAL 3u

#define TA_SELECTMASK     0x0000000Fu
#define TA_DIFFUSE        0x00000000u
#define TA_CURRENT        0x00000001u
#define TA_TEXTURE        0x00000002u
#define TA_TFACTOR        0x00000003u
#define TA_SPECULAR       0x00000004u
#define TA_TEMP           0x00000005u
#define TA_COMPLEMENT     0x00000010u
#define TA_ALPHAREPLICATE 0x00000020u

#define TOP_DISABLE                    1u
#define TOP_SELECTARG1                 2u
#define TOP_SELECTARG2                 3u
#define TOP_MODULATE                   4u
#define TOP_MODULATE2X                 5u
#define TOP_MODULATE4X                 6u
#define TOP_ADD                        7u
#define TOP_ADDSIGNED                  8u
#define TOP_ADDSIGNED2X                9u
#define TOP_SUBTRACT                  10u
#define TOP_ADDSMOOTH                 11u
#define TOP_BLENDDIFFUSEALPHA         12u
#define TOP_BLENDTEXTUREALPHA         13u
#define TOP_BLENDFACTORALPHA          14u
#define TOP_BLENDTEXTUREALPHAPM       15u
#define TOP_BLENDCURRENTALPHA         16u
#define TOP_PREMODULATE               17u
#define TOP_MODULATEALPHA_ADDCOLOR    18u
#define TOP_MODULATECOLOR_ADDALPHA    19u
#define TOP_MODULATEINVALPHA_ADDCOLOR 20u
#define TOP_MODULATEINVCOLOR_ADDALPHA 21u
#define TOP_DOTPRODUCT3               24u
#define TOP_MULTIPLYADD               25u
#define TOP_LERP                      26u

#define TCI_COORD_MASK                 0x0000FFFFu
#define TCI_SELECT_MASK                0x000F0000u
#define TCI_PASSTHRU                   0x00000000u
#define TCI_CAMERASPACENORMAL          0x00010000u
#define TCI_CAMERASPACEPOSITION        0x00020000u
#define TCI_CAMERASPACEREFLECTIONVEC   0x00030000u

#define TTFF_COUNT_MASK                0x000000FFu
#define TTFF_PROJECTED                 0x00000100u

struct GpuLight {
    float4 diffuse;
    float4 specular;
    float4 ambient;
    float4 posRange;      // xyz = world position, w = range
    float4 dirFalloff;    // xyz = world direction, w = spot falloff
    float4 atten;         // x = att0, y = att1, z = att2, w = 0
    float4 spotAndType;   // x = cos(theta/2), y = cos(phi/2), z = type (1..3), w = enabled (0/1)
};

struct GpuTexStage {
    row_major float4x4 texTransform;
    uint4 ops;       // x = colorOp, y = colorArg1, z = colorArg2, w = colorArg0
    uint4 alphaOps;  // x = alphaOp, y = alphaArg1, z = alphaArg2, w = alphaArg0
    uint4 misc;      // x = resultArg, y = texCoordIndex, z = texTransformFlags, w = flags (bit0=bound, bit1=palettized)
};

cbuffer CbScene : register(b0) {
    row_major float4x4 g_view;
    row_major float4x4 g_proj;
    float4 g_viewport;    // x, y, width, height
    float4 g_camPos;      // xyz, w=0
};

cbuffer CbModel : register(b1) {
    row_major float4x4 g_world;
    row_major float4x4 g_worldInvT;
    float4 g_matDiffuse;
    float4 g_matAmbient;
    float4 g_matSpecular;
    float4 g_matEmissive;
    float4 g_globalAmbient;
    float4 g_lightFlags;  // x = rsLighting, y = rsSpecular, z = rsColorVertex, w = matPower
    uint4  g_matSources;  // x = diffuse, y = ambient, z = specular, w = emissive
    uint4  g_miscVS;      // x = rangeFog, y = vertexBlendCount, z = indexedBlend, w = normalizeNormals
    GpuLight g_lights[8];
};

cbuffer CbPixel : register(b2) {
    float4 g_fogColor;
    float4 g_fogParams;   // x = start, y = end, z = density, w = fogMode
    float4 g_texFactor;
    uint4  g_pixelFlags;  // x = alphaTestEnable, y = alphaFunc, z = alphaRef (0..255), w = rsFogEnable
    uint4  g_pixelFlags2; // x = rsSpecularEnable, y = isRHW, z = activeStageCount, w = currentPalette
};

cbuffer CbStages : register(b3) {
    GpuTexStage g_stages[8];
};

cbuffer CbBones : register(b4) {
    row_major float4x4 g_bones[64];
};

Texture2D g_tex0 : register(t0);
Texture2D g_tex1 : register(t1);
Texture2D g_tex2 : register(t2);
Texture2D g_tex3 : register(t3);
Texture2D g_tex4 : register(t4);
Texture2D g_tex5 : register(t5);
Texture2D g_tex6 : register(t6);
Texture2D g_tex7 : register(t7);
Texture2D g_paletteAtlas : register(t8);

SamplerState g_samp0 : register(s0);
SamplerState g_samp1 : register(s1);
SamplerState g_samp2 : register(s2);
SamplerState g_samp3 : register(s3);
SamplerState g_samp4 : register(s4);
SamplerState g_samp5 : register(s5);
SamplerState g_samp6 : register(s6);
SamplerState g_samp7 : register(s7);

struct VS_IN {
#ifdef FVF_RHW
    float4 pos : POSITION0;
#else
    float3 pos : POSITION0;
#endif

#if FVF_BLEND_WEIGHTS == 1
    float  blendWeights : BLENDWEIGHT0;
#elif FVF_BLEND_WEIGHTS == 2
    float2 blendWeights : BLENDWEIGHT0;
#elif FVF_BLEND_WEIGHTS == 3
    float3 blendWeights : BLENDWEIGHT0;
#elif FVF_BLEND_WEIGHTS == 4
    float4 blendWeights : BLENDWEIGHT0;
#endif

#ifdef FVF_LASTBETA_UBYTE4
    uint4  blendIndices : BLENDINDICES0;
#endif

#ifdef FVF_NORMAL
    float3 normal : NORMAL0;
#endif

#ifdef FVF_PSIZE
    float  psize : PSIZE0;
#endif

#ifdef FVF_DIFFUSE
    float4 diffuse : COLOR0;
#endif

#ifdef FVF_SPECULAR
    float4 specular : COLOR1;
#endif

#if FVF_TEXCOUNT >= 1
    FVF_TEX0_TYPE tex0 : TEXCOORD0;
#endif
#if FVF_TEXCOUNT >= 2
    FVF_TEX1_TYPE tex1 : TEXCOORD1;
#endif
#if FVF_TEXCOUNT >= 3
    FVF_TEX2_TYPE tex2 : TEXCOORD2;
#endif
#if FVF_TEXCOUNT >= 4
    FVF_TEX3_TYPE tex3 : TEXCOORD3;
#endif
};

struct VS_OUT {
    float4 position   : SV_POSITION;
    float4 diffuse    : COLOR0;
    float4 specular   : COLOR1;
    float4 viewPosFog : TEXCOORD0; // xyz = view position, w = fog distance
    float3 viewNormal : TEXCOORD1;
    float4 uv0        : TEXCOORD2;
    float4 uv1        : TEXCOORD3;
    float4 uv2        : TEXCOORD4;
    float4 uv3        : TEXCOORD5;
};

float4 ExpandTexCoord1(float v)  { return float4(v, 0.0, 0.0, 1.0); }
float4 ExpandTexCoord2(float2 v) { return float4(v, 0.0, 1.0); }
float4 ExpandTexCoord3(float3 v) { return float4(v, 1.0); }
float4 ExpandTexCoord4(float4 v) { return v; }

float4 SelectMaterialColor(uint src, float4 matCol, float4 vDiff, float4 vSpec, bool hasDiff, bool hasSpec, bool colorVert) {
    if (!colorVert) return matCol;
    if (src == CS_COLOR1 && hasDiff) return vDiff;
    if (src == CS_COLOR2 && hasSpec) return vSpec;
    return matCol;
}

VS_OUT vs_main(VS_IN input) {
    VS_OUT o = (VS_OUT)0;

    float4 vDiff = float4(1.0, 1.0, 1.0, 1.0);
    float4 vSpec = float4(0.0, 0.0, 0.0, 0.0);
    bool hasDiff = false;
    bool hasSpec = false;

#ifdef FVF_DIFFUSE
    vDiff = input.diffuse;
    hasDiff = true;
#endif
#ifdef FVF_SPECULAR
    vSpec = input.specular;
    hasSpec = true;
#endif

#ifdef FVF_RHW
    // Pre-transformed screen-space 2D coordinates (Im2D, CFont, CSprite2d, HUD, Radar, Fade)
    float vpW = max(g_viewport.z, 1.0);
    float vpH = max(g_viewport.w, 1.0);
    float ndcX = ((input.pos.x - g_viewport.x) / vpW) * 2.0 - 1.0;
    float ndcY = 1.0 - ((input.pos.y - g_viewport.y) / vpH) * 2.0;
    float z = saturate(input.pos.z);
    float rhw = input.pos.w;
    float clipW = (rhw > 1e-5 && rhw < 1e5) ? (1.0 / rhw) : 1.0;

    o.position   = float4(ndcX * clipW, ndcY * clipW, z * clipW, clipW);
    o.diffuse    = vDiff;
    o.specular   = vSpec;
    o.viewPosFog = float4(0.0, 0.0, 0.0, 0.0);
    o.viewNormal = float3(0.0, 0.0, -1.0);
#else
    float4 localPos = float4(input.pos, 1.0);
#ifdef FVF_NORMAL
    float3 localNrm = input.normal;
#else
    float3 localNrm = float3(0.0, 0.0, 1.0);
#endif

    float4 worldPos;
    float3 worldNrm;

    uint blendCnt = g_miscVS.y;
    if (blendCnt > 0u) {
        float w[4] = { 1.0, 0.0, 0.0, 0.0 };
#if FVF_BLEND_WEIGHTS == 1
        w[0] = input.blendWeights;
        w[1] = 1.0 - w[0];
#elif FVF_BLEND_WEIGHTS == 2
        w[0] = input.blendWeights.x;
        w[1] = input.blendWeights.y;
        w[2] = 1.0 - (w[0] + w[1]);
#elif FVF_BLEND_WEIGHTS == 3
        w[0] = input.blendWeights.x;
        w[1] = input.blendWeights.y;
        w[2] = input.blendWeights.z;
        w[3] = 1.0 - (w[0] + w[1] + w[2]);
#elif FVF_BLEND_WEIGHTS == 4
        w[0] = input.blendWeights.x;
        w[1] = input.blendWeights.y;
        w[2] = input.blendWeights.z;
        w[3] = input.blendWeights.w;
#endif
        uint idx[4] = { 0u, 1u, 2u, 3u };
#ifdef FVF_LASTBETA_UBYTE4
        if (g_miscVS.z != 0u) {
            idx[0] = min(input.blendIndices.x, 63u);
            idx[1] = min(input.blendIndices.y, 63u);
            idx[2] = min(input.blendIndices.z, 63u);
            idx[3] = min(input.blendIndices.w, 63u);
        }
#endif
        uint numMats = min(blendCnt + 1u, 4u);
        float4 wp = float4(0.0, 0.0, 0.0, 0.0);
        float3 wn = float3(0.0, 0.0, 0.0);
        [unroll]
        for (uint b = 0u; b < 4u; ++b) {
            if (b < numMats) {
                row_major float4x4 bm = g_bones[idx[b]];
                wp += mul(localPos, bm) * w[b];
                wn += mul(localNrm, (float3x3)bm) * w[b];
            }
        }
        worldPos = float4(wp.xyz, 1.0);
        worldNrm = wn;
    } else {
        worldPos = mul(localPos, g_world);
        worldNrm = mul(localNrm, (float3x3)g_worldInvT);
    }

    float nLen2 = dot(worldNrm, worldNrm);
    if (nLen2 > 1e-12) {
        worldNrm *= rsqrt(nLen2);
    } else {
        worldNrm = float3(0.0, 0.0, 1.0);
    }

    float4 viewPos = mul(worldPos, g_view);
    float3 viewNrm = mul(worldNrm, (float3x3)g_view);
    float vnLen2 = dot(viewNrm, viewNrm);
    if (vnLen2 > 1e-12) viewNrm *= rsqrt(vnLen2);

    float4 clipPos = mul(viewPos, g_proj);
    float fogDist = (g_miscVS.x != 0u) ? length(viewPos.xyz) : abs(viewPos.z);
    o.viewPosFog = float4(viewPos.xyz, fogDist);
    o.viewNormal = viewNrm;

    bool rsLighting = (g_lightFlags.x > 0.5);
    bool rsSpecular = (g_lightFlags.y > 0.5);
    bool colorVert  = (g_lightFlags.z > 0.5);

    if (!rsLighting) {
        o.diffuse  = vDiff;
        o.specular = vSpec;
    } else {
        float4 cDiff = SelectMaterialColor(g_matSources.x, g_matDiffuse,  vDiff, vSpec, hasDiff, hasSpec, colorVert);
        float4 cAmb  = SelectMaterialColor(g_matSources.y, g_matAmbient,  vDiff, vSpec, hasDiff, hasSpec, colorVert);
        float4 cSpec = SelectMaterialColor(g_matSources.z, g_matSpecular, vDiff, vSpec, hasDiff, hasSpec, colorVert);
        float4 cEmis = SelectMaterialColor(g_matSources.w, g_matEmissive, vDiff, vSpec, hasDiff, hasSpec, colorVert);

        float3 accDiff = float3(0.0, 0.0, 0.0);
        float3 accAmb  = float3(0.0, 0.0, 0.0);
        float3 accSpec = float3(0.0, 0.0, 0.0);

        float3 V = float3(0.0, 0.0, 1.0);
        float matPower = max(g_lightFlags.w, 1.0);
        if (rsSpecular) {
            float3 toEye = g_camPos.xyz - worldPos.xyz;
            float eLen2 = dot(toEye, toEye);
            if (eLen2 > 1e-10) V = toEye * rsqrt(eLen2);
        }

        [unroll]
        for (uint i = 0u; i < 8u; ++i) {
            if (g_lights[i].spotAndType.w > 0.5) {
                uint ltype = (uint)(g_lights[i].spotAndType.z + 0.5);
                float3 L = float3(0.0, 0.0, 1.0);
                float atten = 1.0;
                float spot = 1.0;
                bool inRange = true;

                if (ltype == LIGHT_DIRECTIONAL) {
                    float3 d = -g_lights[i].dirFalloff.xyz;
                    float d2 = dot(d, d);
                    L = (d2 > 1e-10) ? (d * rsqrt(d2)) : float3(0.0, 0.0, 1.0);
                } else {
                    float3 toLight = g_lights[i].posRange.xyz - worldPos.xyz;
                    float dist2 = dot(toLight, toLight);
                    float rng = g_lights[i].posRange.w;
                    if (dist2 > rng * rng) {
                        inRange = false;
                    } else {
                        float dist = sqrt(max(dist2, 1e-10));
                        L = toLight / dist;
                        float denom = g_lights[i].atten.x + g_lights[i].atten.y * dist + g_lights[i].atten.z * dist2;
                        atten = (denom > 1e-6) ? (1.0 / denom) : 1.0;

                        if (ltype == LIGHT_SPOT) {
                            float3 sd = g_lights[i].dirFalloff.xyz;
                            float sd2 = dot(sd, sd);
                            sd = (sd2 > 1e-10) ? (sd * rsqrt(sd2)) : float3(0.0, 0.0, -1.0);
                            float rho = dot(-L, sd);
                            float cosTheta2 = g_lights[i].spotAndType.x;
                            float cosPhi2   = g_lights[i].spotAndType.y;
                            if (rho <= cosPhi2) {
                                spot = 0.0;
                            } else if (rho < cosTheta2) {
                                float t = saturate((rho - cosPhi2) / max(cosTheta2 - cosPhi2, 1e-5));
                                spot = pow(t, max(g_lights[i].dirFalloff.w, 0.001));
                            }
                        }
                    }
                }

                if (inRange) {
#ifdef FVF_NORMAL
                    float ndotl = saturate(dot(worldNrm, L));
#else
                    float ndotl = 0.0;
#endif
                    float factor = atten * spot;
                    accAmb  += g_lights[i].ambient.rgb * factor;
                    accDiff += g_lights[i].diffuse.rgb * (ndotl * factor);

                    if (rsSpecular && ndotl > 0.0) {
#ifdef FVF_NORMAL
                        float3 H = normalize(V + L);
                        float ndoth = saturate(dot(worldNrm, H));
                        accSpec += g_lights[i].specular.rgb * (pow(ndoth, matPower) * factor);
#endif
                    }
                }
            }
        }

        float3 litRgb = cEmis.rgb
                      + cAmb.rgb * (g_globalAmbient.rgb + accAmb)
                      + cDiff.rgb * accDiff;
        o.diffuse = float4(saturate(litRgb), saturate(cDiff.a));
        o.specular = rsSpecular ? float4(saturate(cSpec.rgb * accSpec), hasSpec ? vSpec.a : 1.0)
                                : float4(0.0, 0.0, 0.0, hasSpec ? vSpec.a : 1.0);
    }

    o.position = clipPos;
#endif

    o.uv0 = float4(0.0, 0.0, 0.0, 1.0);
    o.uv1 = float4(0.0, 0.0, 0.0, 1.0);
    o.uv2 = float4(0.0, 0.0, 0.0, 1.0);
    o.uv3 = float4(0.0, 0.0, 0.0, 1.0);

#if FVF_TEXCOUNT >= 1
    #if FVF_TEX0_SIZE == 1
        o.uv0 = ExpandTexCoord1(input.tex0);
    #elif FVF_TEX0_SIZE == 3
        o.uv0 = ExpandTexCoord3(input.tex0);
    #elif FVF_TEX0_SIZE == 4
        o.uv0 = ExpandTexCoord4(input.tex0);
    #else
        o.uv0 = ExpandTexCoord2(input.tex0);
    #endif
#endif
#if FVF_TEXCOUNT >= 2
    #if FVF_TEX1_SIZE == 1
        o.uv1 = ExpandTexCoord1(input.tex1);
    #elif FVF_TEX1_SIZE == 3
        o.uv1 = ExpandTexCoord3(input.tex1);
    #elif FVF_TEX1_SIZE == 4
        o.uv1 = ExpandTexCoord4(input.tex1);
    #else
        o.uv1 = ExpandTexCoord2(input.tex1);
    #endif
#endif
#if FVF_TEXCOUNT >= 3
    #if FVF_TEX2_SIZE == 1
        o.uv2 = ExpandTexCoord1(input.tex2);
    #elif FVF_TEX2_SIZE == 3
        o.uv2 = ExpandTexCoord3(input.tex2);
    #elif FVF_TEX2_SIZE == 4
        o.uv2 = ExpandTexCoord4(input.tex2);
    #else
        o.uv2 = ExpandTexCoord2(input.tex2);
    #endif
#endif
#if FVF_TEXCOUNT >= 4
    #if FVF_TEX3_SIZE == 1
        o.uv3 = ExpandTexCoord1(input.tex3);
    #elif FVF_TEX3_SIZE == 3
        o.uv3 = ExpandTexCoord3(input.tex3);
    #elif FVF_TEX3_SIZE == 4
        o.uv3 = ExpandTexCoord4(input.tex3);
    #else
        o.uv3 = ExpandTexCoord2(input.tex3);
    #endif
#endif

    return o;
}

// ============================================================================
// Pixel Shader Helpers
// ============================================================================

float4 SamplePalettized(Texture2D idxTex, float2 uv, uint palRow) {
    uint w = 1u, h = 1u;
    idxTex.GetDimensions(w, h);
    float2 wuv = frac(uv) * float2((float)w, (float)h) - 0.5;
    float2 fl = floor(wuv);
    float2 fr = wuv - fl;

    uint ux0 = (fl.x < 0.0) ? (w - 1u) : min((uint)fl.x, w - 1u);
    uint uy0 = (fl.y < 0.0) ? (h - 1u) : min((uint)fl.y, h - 1u);
    uint ux1 = (ux0 + 1u < w) ? (ux0 + 1u) : 0u;
    uint uy1 = (uy0 + 1u < h) ? (uy0 + 1u) : 0u;

    int ix0 = (int)ux0;
    int iy0 = (int)uy0;
    int ix1 = (int)ux1;
    int iy1 = (int)uy1;

    int p00 = (int)(idxTex.Load(int3(ix0, iy0, 0)).r * 255.0 + 0.5);
    int p10 = (int)(idxTex.Load(int3(ix1, iy0, 0)).r * 255.0 + 0.5);
    int p01 = (int)(idxTex.Load(int3(ix0, iy1, 0)).r * 255.0 + 0.5);
    int p11 = (int)(idxTex.Load(int3(ix1, iy1, 0)).r * 255.0 + 0.5);

    int pr = (int)(palRow & 1023u);
    float4 c00 = g_paletteAtlas.Load(int3(p00, pr, 0));
    float4 c10 = g_paletteAtlas.Load(int3(p10, pr, 0));
    float4 c01 = g_paletteAtlas.Load(int3(p01, pr, 0));
    float4 c11 = g_paletteAtlas.Load(int3(p11, pr, 0));

    return lerp(lerp(c00, c10, fr.x), lerp(c01, c11, fr.x), fr.y);
}

float4 SampleStageTextureGrad(uint s, float2 uv, float2 duvx, float2 duvy, uint isPal) {
    uint palRow = g_pixelFlags2.w;
    if (isPal != 0u) {
        switch (s) {
            case 0u: return SamplePalettized(g_tex0, uv, palRow);
            case 1u: return SamplePalettized(g_tex1, uv, palRow);
            case 2u: return SamplePalettized(g_tex2, uv, palRow);
            case 3u: return SamplePalettized(g_tex3, uv, palRow);
            case 4u: return SamplePalettized(g_tex4, uv, palRow);
            case 5u: return SamplePalettized(g_tex5, uv, palRow);
            case 6u: return SamplePalettized(g_tex6, uv, palRow);
            default: return SamplePalettized(g_tex7, uv, palRow);
        }
    }
    switch (s) {
        case 0u: return g_tex0.SampleGrad(g_samp0, uv, duvx, duvy);
        case 1u: return g_tex1.SampleGrad(g_samp1, uv, duvx, duvy);
        case 2u: return g_tex2.SampleGrad(g_samp2, uv, duvx, duvy);
        case 3u: return g_tex3.SampleGrad(g_samp3, uv, duvx, duvy);
        case 4u: return g_tex4.SampleGrad(g_samp4, uv, duvx, duvy);
        case 5u: return g_tex5.SampleGrad(g_samp5, uv, duvx, duvy);
        case 6u: return g_tex6.SampleGrad(g_samp6, uv, duvx, duvy);
        default: return g_tex7.SampleGrad(g_samp7, uv, duvx, duvy);
    }
    return float4(1.0, 1.0, 1.0, 1.0);
}

float2 ComputeStageUV(VS_OUT input, uint s) {
    uint tci = g_stages[s].misc.y;
    uint tciMode = tci & TCI_SELECT_MASK;
    uint coordIdx = tci & TCI_COORD_MASK;

    float4 tc;
    if (tciMode == TCI_CAMERASPACENORMAL) {
        tc = float4(normalize(input.viewNormal), 1.0);
    } else if (tciMode == TCI_CAMERASPACEPOSITION) {
        tc = float4(input.viewPosFog.xyz, 1.0);
    } else if (tciMode == TCI_CAMERASPACEREFLECTIONVEC) {
        float3 v = normalize(input.viewPosFog.xyz);
        float3 n = normalize(input.viewNormal);
        tc = float4(reflect(v, n), 1.0);
    } else {
        if (coordIdx == 0u)      tc = input.uv0;
        else if (coordIdx == 1u) tc = input.uv1;
        else if (coordIdx == 2u) tc = input.uv2;
        else                     tc = input.uv3;
    }

    uint ttf = g_stages[s].misc.z;
    uint count = ttf & TTFF_COUNT_MASK;
    if (count > 0u) {
        // In D3D8, 2D passthrough coords use (u, v, 1, 0) so row 3 (_31, _32) is 2D UV translation
        if (tciMode == TCI_PASSTHRU && count <= 3u) {
            tc = float4(tc.xy, 1.0, 0.0);
        }
        tc = mul(tc, g_stages[s].texTransform);
        if ((ttf & TTFF_PROJECTED) != 0u) {
            float denom = (count == 3u) ? tc.z : tc.w;
            if (abs(denom) > 1e-6) tc.xy /= denom;
        }
    }
    return tc.xy;
}

bool ArgUsesTexture(uint arg) {
    return (arg & TA_SELECTMASK) == TA_TEXTURE;
}

bool OpUsesTexture(uint op, uint arg1, uint arg2, uint arg0) {
    if (op == TOP_DISABLE) return false;
    if (op == TOP_SELECTARG1) return ArgUsesTexture(arg1);
    if (op == TOP_SELECTARG2) return ArgUsesTexture(arg2);
    if (op == TOP_BLENDTEXTUREALPHA || op == TOP_BLENDTEXTUREALPHAPM) return true;
    if (op == TOP_MULTIPLYADD || op == TOP_LERP) {
        return ArgUsesTexture(arg0) || ArgUsesTexture(arg1) || ArgUsesTexture(arg2);
    }
    return ArgUsesTexture(arg1) || ArgUsesTexture(arg2);
}

float4 FetchArg(uint stageIdx, uint arg, float4 current, float4 texel, float4 tempReg, float4 diffuse, float4 specular) {
    float4 r;
    uint sel = arg & TA_SELECTMASK;
    if (sel == TA_DIFFUSE)       r = diffuse;
    else if (sel == TA_CURRENT)  r = (stageIdx == 0u) ? diffuse : current;
    else if (sel == TA_TEXTURE)  r = texel;
    else if (sel == TA_TFACTOR)  r = g_texFactor;
    else if (sel == TA_SPECULAR) r = specular;
    else if (sel == TA_TEMP)     r = tempReg;
    else                         r = current;

    if ((arg & TA_COMPLEMENT) != 0u)     r = 1.0 - r;
    if ((arg & TA_ALPHAREPLICATE) != 0u) r.rgb = r.aaa;
    return r;
}

float4 EvalTexOp(uint op, float4 a1, float4 a2, float4 a0, float4 texel, float4 current, float4 diffuse) {
    switch (op) {
        case TOP_SELECTARG1:                return a1;
        case TOP_SELECTARG2:                return a2;
        case TOP_MODULATE:                  return a1 * a2;
        case TOP_MODULATE2X:                return 2.0 * (a1 * a2);
        case TOP_MODULATE4X:                return 4.0 * (a1 * a2);
        case TOP_ADD:                       return a1 + a2;
        case TOP_ADDSIGNED:                 return (a1 + a2) - 0.5;
        case TOP_ADDSIGNED2X:               return 2.0 * ((a1 + a2) - 0.5);
        case TOP_SUBTRACT:                  return a1 - a2;
        case TOP_ADDSMOOTH:                 return a1 + a2 - a1 * a2;
        case TOP_BLENDDIFFUSEALPHA:         return lerp(a2, a1, diffuse.a);
        case TOP_BLENDTEXTUREALPHA:         return lerp(a2, a1, texel.a);
        case TOP_BLENDFACTORALPHA:          return lerp(a2, a1, g_texFactor.a);
        case TOP_BLENDTEXTUREALPHAPM:       return a1 + a2 * (1.0 - texel.a);
        case TOP_BLENDCURRENTALPHA:         return lerp(a2, a1, current.a);
        case TOP_MODULATEALPHA_ADDCOLOR:    return float4(a1.rgb + a2.rgb * a1.a, a1.a * a2.a);
        case TOP_MODULATECOLOR_ADDALPHA:    return float4(a1.rgb * a2.rgb, a1.a + a2.a);
        case TOP_MODULATEINVALPHA_ADDCOLOR: return float4(a1.rgb + a2.rgb * (1.0 - a1.a), a1.a * a2.a);
        case TOP_MODULATEINVCOLOR_ADDALPHA: return float4((1.0 - a1.rgb) * a2.rgb, a1.a + a2.a);
        case TOP_DOTPRODUCT3: {
            float d = saturate(dot((a1.rgb - 0.5) * 2.0, (a2.rgb - 0.5) * 2.0));
            return float4(d, d, d, d);
        }
        case TOP_MULTIPLYADD:               return a0 + a1 * a2;
        case TOP_LERP:                      return lerp(a2, a1, a0);
        default:                            return a1;
    }
}

bool AlphaTestPass(uint func, uint aInt, uint refInt) {
    switch (func) {
        case CMP_NEVER:        return false;
        case CMP_LESS:         return aInt < refInt;
        case CMP_EQUAL:        return aInt == refInt;
        case CMP_LESSEQUAL:    return aInt <= refInt;
        case CMP_GREATER:      return aInt > refInt;
        case CMP_NOTEQUAL:     return aInt != refInt;
        case CMP_GREATEREQUAL: return aInt >= refInt;
        case CMP_ALWAYS:       return true;
        default:               return true;
    }
}

float4 ps_main(VS_OUT input) : SV_TARGET {
    float4 current = input.diffuse;
    float4 tempReg = float4(0.0, 0.0, 0.0, 0.0);
    bool colorDone = false;
    bool alphaDone = false;

    uint maxStages = min(g_pixelFlags2.z, 8u);

    // Precompute UV coordinates and derivatives in uniform control flow for SampleGrad
    float2 stageUV[8];
    float2 stageDdx[8];
    float2 stageDdy[8];
    [unroll]
    for (uint u = 0u; u < 8u; ++u) {
        stageUV[u] = ComputeStageUV(input, u);
        stageDdx[u] = ddx(stageUV[u]);
        stageDdy[u] = ddy(stageUV[u]);
    }

    [unroll]
    for (uint s = 0u; s < 8u; ++s) {
        if (s < maxStages) {
            uint cOp = g_stages[s].ops.x;
            uint aOp = g_stages[s].alphaOps.x;
            if (cOp <= TOP_DISABLE) colorDone = true;
            if (aOp <= TOP_DISABLE) alphaDone = true;

            if (!colorDone || !alphaDone) {
                uint flags = g_stages[s].misc.w;
                bool bound = (flags & 1u) != 0u;
                uint isPal = (flags & 2u) != 0u;

                bool cNeedsTex = !colorDone && OpUsesTexture(cOp, g_stages[s].ops.y, g_stages[s].ops.z, g_stages[s].ops.w);
                bool aNeedsTex = !alphaDone && OpUsesTexture(aOp, g_stages[s].alphaOps.y, g_stages[s].alphaOps.z, g_stages[s].alphaOps.w);

                float4 texel = float4(1.0, 1.0, 1.0, 1.0);
                if (bound && (cNeedsTex || aNeedsTex)) {
                    texel = SampleStageTextureGrad(s, stageUV[s], stageDdx[s], stageDdy[s], isPal);
                }

                uint resArg = g_stages[s].misc.x;

                if (!colorDone) {
                    if (!bound && cNeedsTex) {
                        colorDone = true;
                    } else {
                        float4 a1 = FetchArg(s, g_stages[s].ops.y, current, texel, tempReg, input.diffuse, input.specular);
                        float4 a2 = FetchArg(s, g_stages[s].ops.z, current, texel, tempReg, input.diffuse, input.specular);
                        float4 a0 = FetchArg(s, g_stages[s].ops.w, current, texel, tempReg, input.diffuse, input.specular);
                        float3 resRgb = EvalTexOp(cOp, a1, a2, a0, texel, current, input.diffuse).rgb;
                        if (resArg == TA_TEMP) tempReg.rgb = resRgb;
                        else                   current.rgb = resRgb;
                    }
                }

                if (!alphaDone) {
                    if (!bound && aNeedsTex) {
                        alphaDone = true;
                    } else {
                        float4 a1 = FetchArg(s, g_stages[s].alphaOps.y, current, texel, tempReg, input.diffuse, input.specular);
                        float4 a2 = FetchArg(s, g_stages[s].alphaOps.z, current, texel, tempReg, input.diffuse, input.specular);
                        float4 a0 = FetchArg(s, g_stages[s].alphaOps.w, current, texel, tempReg, input.diffuse, input.specular);
                        float resA = EvalTexOp(aOp, a1, a2, a0, texel, current, input.diffuse).a;
                        if (resArg == TA_TEMP) tempReg.a = resA;
                        else                   current.a = resA;
                    }
                }
            }
        }
    }

    float4 color = saturate(current);

    if (g_pixelFlags2.x != 0u) {
        color.rgb = saturate(color.rgb + input.specular.rgb);
    }

    if (g_pixelFlags.x != 0u) {
        uint aInt = (uint)floor(color.a * 255.0 + 0.5);
        if (!AlphaTestPass(g_pixelFlags.y, aInt, g_pixelFlags.z)) {
            discard;
        }
    }

    if (g_pixelFlags.w != 0u && g_pixelFlags2.y == 0u) {
        uint fogMode = (uint)(g_fogParams.w + 0.5);
        float d = input.viewPosFog.w;
        float fogFactor = 1.0;
        if (fogMode == FOGMODE_LINEAR) {
            float span = g_fogParams.y - g_fogParams.x;
            fogFactor = (abs(span) > 1e-5) ? saturate((g_fogParams.y - d) / span) : 1.0;
        } else if (fogMode == FOGMODE_EXP) {
            fogFactor = saturate(exp(-d * g_fogParams.z));
        } else if (fogMode == FOGMODE_EXP2) {
            float f = d * g_fogParams.z;
            fogFactor = saturate(exp(-(f * f)));
        } else {
            fogFactor = saturate(input.specular.a);
        }
        color.rgb = lerp(g_fogColor.rgb, color.rgb, fogFactor);
    }

    return color;
}
