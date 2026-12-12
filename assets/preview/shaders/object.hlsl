// Port of Onyx's object.vert + object.frag (onyx-resources/shaders), line for
// line. Phong point light, no attenuation, no gamma; a material is a flat colour
// or one texture optionally overlaid by a second (ghost/accent). Onyx quirks are
// kept on purpose: output alpha = result.a * alpha (so lit texels exceed 1 and
// the ONE/ONE alpha blend saturates), and colorOverlay premultiplies c1 without
// un-premultiplying. Matrices are row-major (DirectXMath row vectors).
// Hydra's one addition is the Stage Tour flam look (flamLook on a tom,
// cymbalFlamLook on a cymbal), painted only when gFlam names one; every other
// draw runs Onyx's code unchanged.

cbuffer PerFrame : register(b0) {
    row_major float4x4 gView;
    row_major float4x4 gProj;
    float3 gViewPos;
    float _pad0;
};

cbuffer PerObject : register(b1) {
    row_major float4x4 gModel;
    row_major float4x4 gNormalMat;  // transpose(inverse(model)), computed on the CPU
    float3 gLightPos;
    float _pad1;
    float4 gLightAmbient;
    float4 gLightDiffuse;
    float4 gLightSpecular;
    uint gDiffuseType;   // 1 = colour, 2 = texture, 3 = texture + overlay
    float3 _pad2;
    float4 gDiffuseColor;
    float4 gSpecularColor;  // Onyx hard-codes (0.5, 0.5, 0.5, 1) (type 1)
    float gShininess;       // Onyx: 32
    float gAlpha;
    uint gFlam;          // DrawCommand::flam's FlamLook (src/render/highway_draw.h)
    float _pad3;
};

Texture2D gImage : register(t0);
Texture2D gImage2 : register(t1);
SamplerState gSamp : register(s0);

struct VSIn {
    float3 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
};

struct PSIn {
    float4 clip : SV_Position;
    float3 fragPos : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float3 objPos : TEXCOORD3;     // the model's own position, before gModel
    float3 objNormal : TEXCOORD4;  // the model's own normal, before gNormalMat
};

PSIn VSMain(VSIn i) {
    PSIn o;
    float4 wp = mul(float4(i.pos, 1.0), gModel);
    o.clip = mul(mul(wp, gView), gProj);
    o.fragPos = wp.xyz;
    o.normal = mul(float4(i.normal, 0.0), gNormalMat).xyz;
    o.uv = i.uv;
    o.objPos = i.pos;
    o.objNormal = i.normal;
    return o;
}

// The flam look the user chose (design "F", mode 'darkrect' in
// docs/mockups/flam/flam-look.html on the stage-tour-plan branch, whose
// shader block this follows): on the tom's coloured top, the lane colour a
// shade darker, a thin white edge round that top and a white rectangle
// outline in its middle. Every number below is that chosen look's, measured
// in drum-tom.obj's own coordinates.
//
// The top: the coloured band runs to |x| 0.354538 (drum-tom.obj line 50);
// its edge vertices reach 0.355078 (line 65), so the mockup lets the top
// reach 0.001 past the band. Along z it stops at 0.19, just past the vertex
// ring at |z| 0.188176 (line 65) where the hump's gentle part meets its
// steep front and back edges. A normal with y above 0.15 keeps the sides out.
static const float kFlamBandEdgeX = 0.354538;
static const float kFlamBandX = kFlamBandEdgeX + 0.001;
static const float kFlamEdgeZ = 0.19;
static const float kFlamTopNormalY = 0.15;
// Inside the top, the lane colour times 0.45: the mockup's darker shade.
static const float kFlamDarken = 0.45;
// The white of the edge and the outline (0.92 grey in the mockup), and the
// width of each line, 0.035, both the mockup's.
static const float kFlamWhite = 0.92;
static const float kFlamLine = 0.035;
// The rectangle outline's outer half-extents in x and z, the mockup's.
static const float kFlamRectX = 0.20;
static const float kFlamRectZ = 0.105;

float4 flamLook(float4 diffuse, float3 p, float3 n) {
    float ax = abs(p.x), az = abs(p.z);
    bool top = ax < kFlamBandX && az < kFlamEdgeZ && n.y > kFlamTopNormalY;
    if (!top) return diffuse;
    float3 c = diffuse.rgb * kFlamDarken;
    // The mockup measures the white edge from the band's own edge.
    float ex = kFlamBandEdgeX - ax;
    float ez = kFlamEdgeZ - az;
    if (min(ex, ez) < kFlamLine) c = float3(kFlamWhite, kFlamWhite, kFlamWhite);
    bool inOut = ax < kFlamRectX && az < kFlamRectZ;
    bool inIn = ax < kFlamRectX - kFlamLine && az < kFlamRectZ - kFlamLine;
    if (inOut && !inIn) c = float3(kFlamWhite, kFlamWhite, kFlamWhite);
    return float4(c, diffuse.a);
}

// The cymbal flam look the user approved: the 'cflam' shader body in
// docs/mockups/flam/flam-look-cymbal.html on the stage-tour-plan branch,
// drawn on drum-cymbal.obj and cymbal-yellow.png. Every number below is that
// approved look's, in drum-cymbal.obj's own coordinates. The region runs past
// the texture's coloured disc into its white ring; the approved picture shows
// it so.
//
// r is the distance from the cymbal's centre with each axis divided by the
// model's own half-extent, so r = 1 is the model's outer rim: 0.505644 in x
// (drum-cymbal.obj line 16) and 0.308412 in z (line 8). The approved look's.
static const float kCymbalHalfX = 0.505644;
static const float kCymbalHalfZ = 0.308412;
// The top: r below 0.70, with a normal whose y is above 0.15 keeping the
// sides and underside out. The approved look's.
static const float kCymbalFlamR = 0.70;
static const float kCymbalTopNormalY = 0.15;
// Inside the top, the lane colour times 0.45. The approved look's.
static const float kCymbalFlamDarken = 0.45;
// The white of the outer ring and the inner ring, 0.92 grey. The approved
// look's.
static const float kCymbalFlamWhite = 0.92;
// Each ring's width in r, 0.05: the outer ring is r above 0.70 - 0.05, the
// inner ring r between 0.39 - 0.05 and 0.39. The approved look's.
static const float kCymbalFlamLine = 0.05;
static const float kCymbalFlamInnerR = 0.39;

float4 cymbalFlamLook(float4 diffuse, float3 p, float3 n) {
    float r = length(float2(p.x / kCymbalHalfX, p.z / kCymbalHalfZ));
    bool top = n.y > kCymbalTopNormalY && r < kCymbalFlamR;
    if (!top) return diffuse;
    float3 c = diffuse.rgb * kCymbalFlamDarken;
    if (r > kCymbalFlamR - kCymbalFlamLine) c = float3(kCymbalFlamWhite, kCymbalFlamWhite, kCymbalFlamWhite);
    if (r < kCymbalFlamInnerR && r > kCymbalFlamInnerR - kCymbalFlamLine)
        c = float3(kCymbalFlamWhite, kCymbalFlamWhite, kCymbalFlamWhite);
    return float4(c, diffuse.a);
}

float4 colorOverlay(float4 c1, float4 c2) {
    return float4(c1.rgb * c1.a * (1.0 - c2.a) + c2.rgb * c2.a,
                  c1.a * (1.0 - c2.a) + c2.a);
}

float4 getDiffuse(float2 uv) {
    if (gDiffuseType == 1) {
        return gDiffuseColor;
    } else if (gDiffuseType == 2) {
        return gImage.Sample(gSamp, uv);
    } else if (gDiffuseType == 3) {
        float4 color1 = gImage.Sample(gSamp, uv);
        float4 color2 = gImage2.Sample(gSamp, uv);
        return colorOverlay(color1, color2);
    }
    return float4(1.0, 0.0, 1.0, 1.0);  // magenta on invalid input
}

float4 PSMain(PSIn i) : SV_Target {
    float4 diffuseSource = getDiffuse(i.uv);
    // gFlam is a FlamLook (src/render/highway_draw.h): 1 the tom's, 2 the cymbal's.
    if (gFlam == 1) diffuseSource = flamLook(diffuseSource, i.objPos, i.objNormal);
    else if (gFlam == 2) diffuseSource = cymbalFlamLook(diffuseSource, i.objPos, i.objNormal);
    float4 specularSource = gSpecularColor;

    // ambient
    float4 ambient = gLightAmbient * diffuseSource;

    // diffuse
    float3 norm = normalize(i.normal);
    float3 lightDir = normalize(gLightPos - i.fragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    float4 diffuse = gLightDiffuse * diff * diffuseSource;

    // specular
    float3 viewDir = normalize(gViewPos - i.fragPos);
    float3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), gShininess);
    float4 specular = gLightSpecular * (spec * specularSource);

    float4 result = ambient + diffuse + specular;
    return float4(result.rgb, result.a * gAlpha);
}
