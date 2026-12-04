#include "StdAfx.h"
#include "ModelShader.h"
#include <cstring>
#ifdef ENABLE_GPU_SKINNING
#include "../EterLib/StateManager.h"

// Vertex declaration for skinned meshes:
// - Weights: UBYTE4N (normalized 0.0-1.0) so shader math works correctly
// - Indices: UBYTE4 (raw 0-255) which shader casts to int4
const D3DVERTEXELEMENT9 g_SkinnedVertexDecl[] =
{
	{ 0,  0, D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION,     0 },
	{ 0, 12, D3DDECLTYPE_UBYTE4N,  D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT,  0 },  // Normalized 0.0-1.0
	{ 0, 16, D3DDECLTYPE_UBYTE4,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0 },  // Raw 0-255 -> int4
	{ 0, 20, D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL,       0 },
	{ 0, 32, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD,     0 },
	D3DDECL_END()
};

// Vertex declaration for rigid meshes (weapons, etc.):
// Matches TPNTVertex layout: Position (12), Normal (12), TexCoord (8) = 32 bytes
const D3DVERTEXELEMENT9 g_RigidVertexDecl[] =
{
	{ 0,  0, D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION,     0 },
	{ 0, 12, D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL,       0 },
	{ 0, 24, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD,     0 },
	D3DDECL_END()
};

// Vertex declaration for rigid meshes with 2 texture coordinates:
// Matches TPNT2Vertex layout: Position (12), Normal (12), TexCoord0 (8), TexCoord1 (8) = 40 bytes
const D3DVERTEXELEMENT9 g_RigidVertexDeclTex2[] =
{
	{ 0,  0, D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION,     0 },
	{ 0, 12, D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL,       0 },
	{ 0, 24, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD,     0 },
	{ 0, 32, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD,     1 },
	D3DDECL_END()
};

// Static frame ID for per-frame caching
DWORD CGrannyModelShader::ms_dwFrameID = 0;
// Static batch mode flag
bool CGrannyModelShader::ms_bBatchMode = false;
// Batch mode statistics
DWORD CGrannyModelShader::ms_dwTechniqueSwitches = 0;
DWORD CGrannyModelShader::ms_dwBatchSaves = 0;
DWORD CGrannyModelShader::ms_dwForceEnds = 0;

CGrannyModelShader::CGrannyModelShader()
	: m_bInitialized(false)
	, m_eRenderMode(RENDER_NONE)
	, m_pShaderFX(NULL)
	, m_pShaderPool(NULL)
	, m_pVertexDecl(NULL)
	, m_pRigidVertexDecl(NULL)
	, m_pRigidVertexDeclTex2(NULL)
	, m_pSavedStateBlock(NULL)
	, m_nCurrentPassIndex(MODEL_SHADER_PASS_DIFFUSE)
	, m_bSpecularEnabled(false)
{
}

CGrannyModelShader::~CGrannyModelShader()
{
	Destroy();
}

bool CGrannyModelShader::Initialize()
{
	if (m_bInitialized)
		return true;

	TraceError("=== GPU SKINNING INIT ===");

	if (!ms_lpd3dDevice)
	{
		TraceError("  Deferred (no device)");
		return true;
	}

	m_pShaderPool = new GrpShaderFXPool();
	if (!m_pShaderPool)
	{
		TraceError("  FAILED: Shader pool");
		m_bInitialized = true;
		return true;
	}

	if (!LoadShader())
	{
		TraceError("  FAILED: Shader load");
		m_bInitialized = true;
		return true;
	}

	if (!CreateVertexDeclaration())
	{
		TraceError("  FAILED: Vertex decl");
		m_bInitialized = true;
		return true;
	}

	m_bInitialized = true;
	TraceError("  GPU Skinning: ACTIVE (bones=%d)", MAX_GPU_BONES);
	return true;
}

bool CGrannyModelShader::CreateVertexDeclaration()
{
	if (!ms_lpd3dDevice)
		return false;

	// Create skinned vertex declaration
	HRESULT hr = ms_lpd3dDevice->CreateVertexDeclaration(g_SkinnedVertexDecl, &m_pVertexDecl);
	if (FAILED(hr))
	{
		TraceError("CGrannyModelShader::CreateVertexDeclaration skinned failed (hr=0x%08X)", hr);
		return false;
	}

	// Create rigid vertex declaration for weapons/items (32 bytes, 1 tex coord)
	hr = ms_lpd3dDevice->CreateVertexDeclaration(g_RigidVertexDecl, &m_pRigidVertexDecl);
	if (FAILED(hr))
	{
		TraceError("CGrannyModelShader::CreateVertexDeclaration rigid failed (hr=0x%08X)", hr);
		m_pVertexDecl->Release();
		m_pVertexDecl = NULL;
		return false;
	}

	// Create rigid vertex declaration for buildings/objects with 2 tex coords (40 bytes)
	hr = ms_lpd3dDevice->CreateVertexDeclaration(g_RigidVertexDeclTex2, &m_pRigidVertexDeclTex2);
	if (FAILED(hr))
	{
		TraceError("CGrannyModelShader::CreateVertexDeclaration rigidTex2 failed (hr=0x%08X)", hr);
		m_pRigidVertexDecl->Release();
		m_pRigidVertexDecl = NULL;
		m_pVertexDecl->Release();
		m_pVertexDecl = NULL;
		return false;
	}

	return true;
}

bool CGrannyModelShader::LoadShader()
{
	// GPU Skinning Shader - Matching reference implementation EXACTLY
	// Uses float4x3 BoneMatrices[64] = 192 constant registers (within 256 limit)
	// Uses int4 for bone indices (direct integer access)
	// Fog uses clip-space Z exactly like reference
	static const char* s_szShaderSource =
		"//=============================================================================\n"
		"// GPU Skinning Shader - Exact copy of Reference SimpleModelShader.hlsl\n"
		"//=============================================================================\n"
		"\n"
		"float4x4 ObjToWorld;  // World matrix for rigid meshes\n"
		"float4x4 g_viewProj;  // View-projection matrix\n"
		"float3 g_vCameraPos;  // Camera position for specular reflection\n"
		"float3 DirFromLight = {0.5f, 1.0f, 0.5f};\n"
		"float4 LightColour = {1.0f, 0.8f, 0.8f, 1.0f};\n"
		"float4 g_vDiffuseColor = {1.0f, 1.0f, 1.0f, 1.0f};\n"
		"float4 g_vMaterialDiffuse = {1.0f, 1.0f, 1.0f, 1.0f};\n"
		"float4 g_vMaterialAmbient = {0.3f, 0.3f, 0.3f, 1.0f};\n"
		"float4x3 BoneMatrices[64];  // 64 bones * 3 registers = 192 registers\n"
		"float g_fAlphaValue = 1.0f;\n"
		"float g_fDebugMode = 0.0f;  // Set to 1.0 to show bright red (debug visibility)\n"
		"\n"
		"// Specular parameters (spheremap-based, matching reference)\n"
		"float3x3 g_specularMat;       // Matrix to transform reflection vector to UV\n"
		"float g_specularEnable = 0.0f; // 1.0 = enabled, 0.0 = disabled\n"
		"float g_specularPower = 1.0f;  // Specular intensity multiplier\n"
		"\n"
		"texture diffuse_texture;\n"
		"sampler2D diffuse_sampler : register(s0) = sampler_state {\n"
		"    Texture = <diffuse_texture>;\n"
		"    MipFilter = LINEAR;\n"
		"    MinFilter = LINEAR;\n"
		"    MagFilter = LINEAR;\n"
		"    AddressU = WRAP;\n"
		"    AddressV = WRAP;\n"
		"};\n"
		"\n"
		"// Specular spheremap texture\n"
		"texture g_specularTex;\n"
		"sampler2D specular_sampler : register(s1) = sampler_state {\n"
		"    Texture = <g_specularTex>;\n"
		"    MipFilter = LINEAR;\n"
		"    MinFilter = LINEAR;\n"
		"    MagFilter = LINEAR;\n"
		"    AddressU = WRAP;\n"
		"    AddressV = WRAP;\n"
		"};\n"
		"\n"
		"struct VS_IN {\n"
		"    float3 Position : POSITION0;\n"
		"    float4 BoneWeights : BLENDWEIGHT;\n"
		"    int4 BoneIndices : BLENDINDICES;\n"
		"    float3 Normal : NORMAL;\n"
		"    float2 Tex0 : TEXCOORD0;\n"
		"};\n"
		"\n"
		"struct VS_IN_RIGID {\n"
		"    float3 Position : POSITION0;\n"
		"    float3 Normal : NORMAL;\n"
		"    float2 Tex0 : TEXCOORD0;\n"
		"};\n"
		"\n"
		"struct VS_OUT {\n"
		"    float4 Position : POSITION;\n"
		"    float4 Diffuse : COLOR0;\n"
		"    float2 Tex0 : TEXCOORD0;\n"
		"    float2 TexSpec : TEXCOORD1;  // Specular UV from reflection\n"
		"};\n"
		"\n"
		"void CalcDiffuseLight(float3 lightDir, float3 normal, float4 ambient, float4 diffuse, out float4 oDiffuse) {\n"
		"    float ndotl = saturate(dot(normal, lightDir));\n"
		"    oDiffuse = ndotl * diffuse + ambient;\n"
		"}\n"
		"\n"
		"// Two-sided lighting for rigid meshes (weapons, objects may have flipped normals)\n"
		"void CalcDiffuseLightTwoSided(float3 lightDir, float3 normal, float4 ambient, float4 diffuse, out float4 oDiffuse) {\n"
		"    float ndotl = abs(dot(normal, lightDir));  // abs() for two-sided lighting\n"
		"    oDiffuse = ndotl * diffuse + ambient;\n"
		"}\n"
		"\n"
		"//=============================================================================\n"
		"// Skinned Vertex Shader - Full bone blending (matching Reference)\n"
		"//=============================================================================\n"
		"// DEBUG: Set to 1 to bypass ViewProj and render at fixed screen position\n"
		"#define DEBUG_FIXED_POSITION 0\n"
		"\n"
		"VS_OUT SkinnedVS(VS_IN In) {\n"
		"    VS_OUT Out;\n"
		"\n"
		"    // Blend position and normal across up to 4 bones\n"
		"    float3 WorldPos = float3(0, 0, 0);\n"
		"    float3 WorldNormal = float3(0, 0, 0);\n"
		"\n"
		"    // Bone 0\n"
		"    float4x3 BoneMatrix0 = BoneMatrices[In.BoneIndices.x];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix0) * In.BoneWeights.x;\n"
		"    WorldNormal += mul(float4(In.Normal, 0), BoneMatrix0) * In.BoneWeights.x;\n"
		"\n"
		"    // Bone 1\n"
		"    float4x3 BoneMatrix1 = BoneMatrices[In.BoneIndices.y];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix1) * In.BoneWeights.y;\n"
		"    WorldNormal += mul(float4(In.Normal, 0), BoneMatrix1) * In.BoneWeights.y;\n"
		"\n"
		"    // Bone 2\n"
		"    float4x3 BoneMatrix2 = BoneMatrices[In.BoneIndices.z];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix2) * In.BoneWeights.z;\n"
		"    WorldNormal += mul(float4(In.Normal, 0), BoneMatrix2) * In.BoneWeights.z;\n"
		"\n"
		"    // Bone 3\n"
		"    float4x3 BoneMatrix3 = BoneMatrices[In.BoneIndices.w];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix3) * In.BoneWeights.w;\n"
		"    WorldNormal += mul(float4(In.Normal, 0), BoneMatrix3) * In.BoneWeights.w;\n"
		"\n"
		"#if DEBUG_FIXED_POSITION\n"
		"    // Bypass ViewProj - render small triangle at screen center\n"
		"    float4 ClipPos = float4(In.Position.x * 0.01, In.Position.y * 0.01, 0.5, 1.0);\n"
		"#else\n"
		"    float4 ClipPos = mul(float4(WorldPos, 1), g_viewProj);\n"
		"#endif\n"
		"\n"
		"    float3 l = -DirFromLight;  // Pre-normalized on CPU\n"
		"    float3 n = normalize(WorldNormal);\n"
		"    CalcDiffuseLight(l, n, g_vMaterialAmbient, LightColour * g_vMaterialDiffuse, Out.Diffuse);\n"
		"\n"
		"    Out.Position = ClipPos;\n"
		"    Out.Tex0 = In.Tex0;\n"
		"\n"
		"    // Calculate specular UV using reflection vector (matching reference)\n"
		"    float3 EyeVec = g_vCameraPos.xyz - WorldPos.xyz;\n"
		"    Out.TexSpec = mul(reflect(normalize(EyeVec), n), g_specularMat).xy;\n"
		"\n"
		"    return Out;\n"
		"}\n"
		"\n"
		"//=============================================================================\n"
		"// Rigid Vertex Shader - For non-skinned meshes with specular\n"
		"// Uses two-sided lighting to handle models with inconsistent normal directions\n"
		"//=============================================================================\n"
		"VS_OUT RigidVS(VS_IN_RIGID In) {\n"
		"    VS_OUT Out;\n"
		"    // Transform position (vector * matrix for D3D row-major convention)\n"
		"    float3 WorldPos = mul(float4(In.Position, 1), ObjToWorld).xyz;\n"
		"    float4 ClipPos = mul(float4(WorldPos, 1), g_viewProj);\n"
		"    // Transform normal\n"
		"    float3 WorldNormal = mul(float4(In.Normal, 0), ObjToWorld).xyz;\n"
		"    float3 l = normalize(-DirFromLight);\n"
		"    float3 n = normalize(WorldNormal);\n"
		"\n"
		"    // Use two-sided lighting for rigid meshes (abs() handles inconsistent normals)\n"
		"    CalcDiffuseLightTwoSided(l, n, g_vMaterialAmbient, LightColour * g_vMaterialDiffuse, Out.Diffuse);\n"
		"\n"
		"    Out.Position = ClipPos;\n"
		"    Out.Tex0 = In.Tex0;\n"
		"\n"
		"    float3 EyeVec = g_vCameraPos.xyz - WorldPos.xyz;\n"
		"    Out.TexSpec = mul(reflect(normalize(EyeVec), n), g_specularMat).xy;\n"
		"\n"
		"    return Out;\n"
		"}\n"
		"\n"
		"//=============================================================================\n"
		"// Pixel Shaders with Specular support\n"
		"//=============================================================================\n"
		"// DEBUG: Set to 1 to output solid red (test if geometry renders)\n"
		"#define DEBUG_SOLID_RED 0\n"
		"\n"
		"float4 GrannyPS(VS_OUT In) : COLOR {\n"
		"    // Debug mode 1: show bright red to verify geometry is rendering\n"
		"    if (g_fDebugMode > 0.5f && g_fDebugMode < 1.5f)\n"
		"        return float4(1, 0, 0, 1);\n"
		"    // Debug mode 2: show UV coordinates as colors (R=U, G=V)\n"
		"    if (g_fDebugMode > 1.5f)\n"
		"        return float4(frac(In.Tex0.x), frac(In.Tex0.y), 0, 1);\n"
		"\n"
		"    float4 baseColor = tex2D(diffuse_sampler, In.Tex0);\n"
		"    float3 color = baseColor.rgb * In.Diffuse.rgb;\n"
		"    float4 outColor = float4(color, In.Diffuse.a);\n"
		"\n"
		"    // Add specular from spheremap only when enabled per-material\n"
		"    if (g_specularEnable > 0.5f) {\n"
		"        float4 specularColor = tex2D(specular_sampler, In.TexSpec);\n"
		"        outColor.rgb = outColor.rgb + (baseColor.a * specularColor.rgb * g_specularPower);\n"
		"    }\n"
		"\n"
		"    outColor.rgb = outColor.rgb * g_vDiffuseColor.rgb;\n"
		"    return outColor;\n"
		"}\n"
		"\n"
		"float4 GrannyPSBlend(VS_OUT In) : COLOR {\n"
		"    // Debug mode 1: show bright green to verify blend geometry is rendering\n"
		"    if (g_fDebugMode > 0.5f && g_fDebugMode < 1.5f)\n"
		"        return float4(0, 1, 0, 1);\n"
		"    // Debug mode 2: show UV coordinates as colors (R=U, G=V)\n"
		"    if (g_fDebugMode > 1.5f)\n"
		"        return float4(frac(In.Tex0.x), frac(In.Tex0.y), 0, 1);\n"
		"    if (g_fAlphaValue < 0.1f)\n"
		"        discard;\n"
		"\n"
		"    float4 baseColor = tex2D(diffuse_sampler, In.Tex0);\n"
		"    float3 color = baseColor.rgb * In.Diffuse.rgb;\n"
		"    float4 outColor = float4(color, baseColor.a * In.Diffuse.a);\n"
		"    outColor.rgb = outColor.rgb * g_vDiffuseColor.rgb;\n"
		"    return float4(outColor.xyz, g_fAlphaValue);\n"
		"}\n"
		"\n"
		"//=============================================================================\n"
		"// Shadow Map Shaders - Output solid gray for shadow map generation\n"
		"//=============================================================================\n"
		"struct VS_OUT_SHADOW {\n"
		"    float4 Position : POSITION;\n"
		"};\n"
		"\n"
		"VS_OUT_SHADOW SkinnedShadowVS(VS_IN In) {\n"
		"    VS_OUT_SHADOW Out;\n"
		"    float3 WorldPos = float3(0, 0, 0);\n"
		"    float4x3 BoneMatrix0 = BoneMatrices[In.BoneIndices.x];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix0) * In.BoneWeights.x;\n"
		"    float4x3 BoneMatrix1 = BoneMatrices[In.BoneIndices.y];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix1) * In.BoneWeights.y;\n"
		"    float4x3 BoneMatrix2 = BoneMatrices[In.BoneIndices.z];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix2) * In.BoneWeights.z;\n"
		"    float4x3 BoneMatrix3 = BoneMatrices[In.BoneIndices.w];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix3) * In.BoneWeights.w;\n"
		"    Out.Position = mul(float4(WorldPos, 1), g_viewProj);\n"
		"    return Out;\n"
		"}\n"
		"\n"
		"VS_OUT_SHADOW RigidShadowVS(VS_IN_RIGID In) {\n"
		"    VS_OUT_SHADOW Out;\n"
		"    float3 WorldPos = mul(float4(In.Position, 1), ObjToWorld).xyz;\n"
		"    Out.Position = mul(float4(WorldPos, 1), g_viewProj);\n"
		"    return Out;\n"
		"}\n"
		"\n"
		"float4 ShadowPS() : COLOR {\n"
		"    return float4(0.5f, 0.5f, 0.5f, 1.0f);  // Gray for shadow map\n"
		"}\n"
		"\n"
		"//=============================================================================\n"
		"// No-Specular Fast Path - Simplified shaders without specular calculations\n"
		"// Use these when specular is disabled for faster rendering\n"
		"//=============================================================================\n"
		"struct VS_OUT_NOSPEC {\n"
		"    float4 Position : POSITION;\n"
		"    float4 Diffuse : COLOR0;\n"
		"    float2 Tex0 : TEXCOORD0;\n"
		"};\n"
		"\n"
		"VS_OUT_NOSPEC SkinnedVS_NoSpec(VS_IN In) {\n"
		"    VS_OUT_NOSPEC Out;\n"
		"    float3 WorldPos = float3(0, 0, 0);\n"
		"    float3 WorldNormal = float3(0, 0, 0);\n"
		"    float4x3 BoneMatrix0 = BoneMatrices[In.BoneIndices.x];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix0) * In.BoneWeights.x;\n"
		"    WorldNormal += mul(float4(In.Normal, 0), BoneMatrix0) * In.BoneWeights.x;\n"
		"    float4x3 BoneMatrix1 = BoneMatrices[In.BoneIndices.y];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix1) * In.BoneWeights.y;\n"
		"    WorldNormal += mul(float4(In.Normal, 0), BoneMatrix1) * In.BoneWeights.y;\n"
		"    float4x3 BoneMatrix2 = BoneMatrices[In.BoneIndices.z];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix2) * In.BoneWeights.z;\n"
		"    WorldNormal += mul(float4(In.Normal, 0), BoneMatrix2) * In.BoneWeights.z;\n"
		"    float4x3 BoneMatrix3 = BoneMatrices[In.BoneIndices.w];\n"
		"    WorldPos += mul(float4(In.Position, 1), BoneMatrix3) * In.BoneWeights.w;\n"
		"    WorldNormal += mul(float4(In.Normal, 0), BoneMatrix3) * In.BoneWeights.w;\n"
		"    float4 ClipPos = mul(float4(WorldPos, 1), g_viewProj);\n"
		"    float3 l = -DirFromLight;\n"
		"    float3 n = normalize(WorldNormal);\n"
		"    CalcDiffuseLight(l, n, g_vMaterialAmbient, LightColour * g_vMaterialDiffuse, Out.Diffuse);\n"
		"    Out.Position = ClipPos;\n"
		"    Out.Tex0 = In.Tex0;\n"
		"    return Out;\n"
		"}\n"
		"\n"
		"VS_OUT_NOSPEC RigidVS_NoSpec(VS_IN_RIGID In) {\n"
		"    VS_OUT_NOSPEC Out;\n"
		"    float3 WorldPos = mul(float4(In.Position, 1), ObjToWorld).xyz;\n"
		"    float4 ClipPos = mul(float4(WorldPos, 1), g_viewProj);\n"
		"    float3 WorldNormal = mul(float4(In.Normal, 0), ObjToWorld).xyz;\n"
		"    float3 l = normalize(-DirFromLight);\n"
		"    float3 n = normalize(WorldNormal);\n"
		"    // Use two-sided lighting for rigid meshes (abs() handles inconsistent normals)\n"
		"    CalcDiffuseLightTwoSided(l, n, g_vMaterialAmbient, LightColour * g_vMaterialDiffuse, Out.Diffuse);\n"
		"    Out.Position = ClipPos;\n"
		"    Out.Tex0 = In.Tex0;\n"
		"    return Out;\n"
		"}\n"
		"\n"
		"float4 GrannyPS_NoSpec(VS_OUT_NOSPEC In) : COLOR {\n"
		"    // Debug mode 1: show bright red to verify geometry is rendering\n"
		"    if (g_fDebugMode > 0.5f && g_fDebugMode < 1.5f)\n"
		"        return float4(1, 0, 0, 1);\n"
		"    // Debug mode 2: show UV coordinates as colors (R=U, G=V)\n"
		"    if (g_fDebugMode > 1.5f)\n"
		"        return float4(frac(In.Tex0.x), frac(In.Tex0.y), 0, 1);\n"
		"    float4 baseColor = tex2D(diffuse_sampler, In.Tex0);\n"
		"    float3 color = baseColor.rgb * In.Diffuse.rgb * g_vDiffuseColor.rgb;\n"
		"    return float4(color, In.Diffuse.a);\n"
		"}\n"
		"\n"
		"float4 GrannyPSBlend_NoSpec(VS_OUT_NOSPEC In) : COLOR {\n"
		"    if (g_fDebugMode > 0.5f)\n"
		"        return float4(0, 1, 0, 1);\n"
		"    if (g_fAlphaValue < 0.1f)\n"
		"        discard;\n"
		"    float4 baseColor = tex2D(diffuse_sampler, In.Tex0);\n"
		"    float3 color = baseColor.rgb * In.Diffuse.rgb * g_vDiffuseColor.rgb;\n"
		"    return float4(color, g_fAlphaValue);\n"
		"}\n"
		"\n"
		"//=============================================================================\n"
		"// Techniques - With backface culling enabled for opaque passes\n"
		"// CCW culling = skip triangles with counter-clockwise winding (backfaces)\n"
		"//=============================================================================\n"
		"technique Rigid {\n"
		"    pass P0 {\n"
		"        CullMode = None;\n"  // Match N2: None for base pass (weapons may have inverted normals)
		"        AlphaBlendEnable = false;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 RigidVS();\n"
		"        PixelShader = compile ps_3_0 GrannyPS();\n"
		"    }\n"
		"    pass P1 {\n"
		"        CullMode = CW;\n"
		"        AlphaBlendEnable = false;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 RigidShadowVS();\n"
		"        PixelShader = compile ps_3_0 ShadowPS();\n"
		"    }\n"
		"    pass P2 {\n"
		"        CullMode = None;\n"
		"        AlphaBlendEnable = true;\n"
		"        SrcBlend = SrcAlpha;\n"
		"        DestBlend = InvSrcAlpha;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 RigidVS();\n"
		"        PixelShader = compile ps_3_0 GrannyPSBlend();\n"
		"    }\n"
		"}\n"
		"\n"
		"technique Skinned {\n"
		"    pass P0 {\n"
		"        CullMode = CW;\n"
		"        AlphaBlendEnable = false;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 SkinnedVS();\n"
		"        PixelShader = compile ps_3_0 GrannyPS();\n"
		"    }\n"
		"    pass P1 {\n"
		"        CullMode = CW;\n"
		"        AlphaBlendEnable = false;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 SkinnedShadowVS();\n"
		"        PixelShader = compile ps_3_0 ShadowPS();\n"
		"    }\n"
		"    pass P2 {\n"
		"        CullMode = None;\n"
		"        AlphaBlendEnable = true;\n"
		"        SrcBlend = SrcAlpha;\n"
		"        DestBlend = InvSrcAlpha;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 SkinnedVS();\n"
		"        PixelShader = compile ps_3_0 GrannyPSBlend();\n"
		"    }\n"
		"}\n"
		"\n"
		"technique Blend {\n"
		"    pass P0 {\n"
		"        CullMode = None;\n"
		"        AlphaBlendEnable = true;\n"
		"        SrcBlend = SrcAlpha;\n"
		"        DestBlend = InvSrcAlpha;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 SkinnedVS();\n"
		"        PixelShader = compile ps_3_0 GrannyPSBlend();\n"
		"    }\n"
		"}\n"
		"\n"
		"technique RigidBlend {\n"
		"    pass P0 {\n"
		"        CullMode = None;\n"
		"        AlphaBlendEnable = true;\n"
		"        SrcBlend = SrcAlpha;\n"
		"        DestBlend = InvSrcAlpha;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 RigidVS();\n"
		"        PixelShader = compile ps_3_0 GrannyPSBlend();\n"
		"    }\n"
		"}\n"
		"\n"
		"//=============================================================================\n"
		"// No-Specular Fast Path Techniques\n"
		"// Use these when specular is disabled for better performance\n"
		"//=============================================================================\n"
		"technique RigidNoSpec {\n"
		"    pass P0 {\n"
		"        CullMode = CW;\n"
		"        AlphaBlendEnable = false;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 RigidVS_NoSpec();\n"
		"        PixelShader = compile ps_3_0 GrannyPS_NoSpec();\n"
		"    }\n"
		"    pass P1 {\n"
		"        CullMode = CW;\n"
		"        AlphaBlendEnable = false;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 RigidShadowVS();\n"
		"        PixelShader = compile ps_3_0 ShadowPS();\n"
		"    }\n"
		"    pass P2 {\n"
		"        CullMode = None;\n"
		"        AlphaBlendEnable = true;\n"
		"        SrcBlend = SrcAlpha;\n"
		"        DestBlend = InvSrcAlpha;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 RigidVS_NoSpec();\n"
		"        PixelShader = compile ps_3_0 GrannyPSBlend_NoSpec();\n"
		"    }\n"
		"}\n"
		"\n"
		"technique SkinnedNoSpec {\n"
		"    pass P0 {\n"
		"        CullMode = CW;\n"
		"        AlphaBlendEnable = false;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 SkinnedVS_NoSpec();\n"
		"        PixelShader = compile ps_3_0 GrannyPS_NoSpec();\n"
		"    }\n"
		"    pass P1 {\n"
		"        CullMode = CW;\n"
		"        AlphaBlendEnable = false;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 SkinnedShadowVS();\n"
		"        PixelShader = compile ps_3_0 ShadowPS();\n"
		"    }\n"
		"    pass P2 {\n"
		"        CullMode = None;\n"
		"        AlphaBlendEnable = true;\n"
		"        SrcBlend = SrcAlpha;\n"
		"        DestBlend = InvSrcAlpha;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 SkinnedVS_NoSpec();\n"
		"        PixelShader = compile ps_3_0 GrannyPSBlend_NoSpec();\n"
		"    }\n"
		"}\n"
		"\n"
		"technique BlendNoSpec {\n"
		"    pass P0 {\n"
		"        CullMode = None;\n"
		"        AlphaBlendEnable = true;\n"
		"        SrcBlend = SrcAlpha;\n"
		"        DestBlend = InvSrcAlpha;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 SkinnedVS_NoSpec();\n"
		"        PixelShader = compile ps_3_0 GrannyPSBlend_NoSpec();\n"
		"    }\n"
		"}\n"
		"\n"
		"technique RigidBlendNoSpec {\n"
		"    pass P0 {\n"
		"        CullMode = None;\n"
		"        AlphaBlendEnable = true;\n"
		"        SrcBlend = SrcAlpha;\n"
		"        DestBlend = InvSrcAlpha;\n"
		"        ZEnable = true;\n"
		"        ZWriteEnable = true;\n"
		"        VertexShader = compile vs_3_0 RigidVS_NoSpec();\n"
		"        PixelShader = compile ps_3_0 GrannyPSBlend_NoSpec();\n"
		"    }\n"
		"}\n";

	m_pShaderFX = new GrpShaderFX();

	if (!m_pShaderFX->CreateFromMemoryWithCache(ms_lpd3dDevice, s_szShaderSource,
		(UINT)strlen(s_szShaderSource), "cache/gpuskinning.fxo", m_pShaderPool))
	{
		TraceError("  Shader compilation FAILED");
		delete m_pShaderFX;
		m_pShaderFX = NULL;
		return false;
	}

	// Get handles matching reference names
	m_cViewProjMatrix = m_pShaderFX->GetConstant("g_viewProj");
	m_cWorldMatrix = m_pShaderFX->GetConstant("ObjToWorld");
	m_cBoneMatrices = m_pShaderFX->GetConstant("BoneMatrices");
	m_cLightDirection = m_pShaderFX->GetConstant("DirFromLight");
	m_cLightColor = m_pShaderFX->GetConstant("LightColour");
	m_cMaterialAmbient = m_pShaderFX->GetConstant("g_vMaterialAmbient");
	m_cMaterialDiffuse = m_pShaderFX->GetConstant("g_vMaterialDiffuse");
	m_cDiffuseTexture = m_pShaderFX->GetConstant("diffuse_texture");
	m_cFogParams = m_pShaderFX->GetConstant("g_vFogParams");
	m_cFogColor = m_pShaderFX->GetConstant("g_vFogColor");
	m_cAlphaValue = m_pShaderFX->GetConstant("g_fAlphaValue");
	m_cDiffuseColor = m_pShaderFX->GetConstant("g_vDiffuseColor");
	m_cCameraPos = m_pShaderFX->GetConstant("g_vCameraPos");
	m_cDebugMode = m_pShaderFX->GetConstant("g_fDebugMode");

	// Specular constants
	m_cSpecularTexture = m_pShaderFX->GetConstant("g_specularTex");
	m_cSpecularMatrix = m_pShaderFX->GetConstant("g_specularMat");
	m_cSpecularPower = m_pShaderFX->GetConstant("g_specularPower");
	m_cSpecularEnable = m_pShaderFX->GetConstant("g_specularEnable");

	SetAlpha(1.0f);
	SetDiffuseColor(D3DXVECTOR4(1,1,1,1));
	SetDebugMode(false);
	SetSpecularEnable(false);
	SetSpecularPower(0.0f);

	// Initialize lighting defaults to prevent dark objects on first render
	SetLightDirection(D3DXVECTOR3(0.5f, 1.0f, 0.5f));
	SetLightColor(D3DXVECTOR4(1.0f, 0.8f, 0.8f, 1.0f));
	SetMaterialAmbient(D3DXVECTOR4(0.3f, 0.3f, 0.3f, 1.0f));
	SetMaterialDiffuse(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));

	// Initialize world matrix to identity
	D3DXMATRIX matIdentity;
	D3DXMatrixIdentity(&matIdentity);
	SetWorldMatrix(matIdentity);

	return true;
}

void CGrannyModelShader::Destroy()
{
	if (m_pSavedStateBlock)
	{
		m_pSavedStateBlock->Release();
		m_pSavedStateBlock = NULL;
	}
	if (m_pVertexDecl)
	{
		m_pVertexDecl->Release();
		m_pVertexDecl = NULL;
	}
	if (m_pRigidVertexDecl)
	{
		m_pRigidVertexDecl->Release();
		m_pRigidVertexDecl = NULL;
	}
	if (m_pRigidVertexDeclTex2)
	{
		m_pRigidVertexDeclTex2->Release();
		m_pRigidVertexDeclTex2 = NULL;
	}
	if (m_pShaderFX)
	{
		delete m_pShaderFX;
		m_pShaderFX = NULL;
	}
	if (m_pShaderPool)
	{
		delete m_pShaderPool;
		m_pShaderPool = NULL;
	}
	m_bInitialized = false;
}

void CGrannyModelShader::SetViewProjectionMatrix(const D3DXMATRIX& mat)
{
	m_cViewProjMatrix.SetMatrixTranspose(mat);
}

void CGrannyModelShader::SetWorldMatrix(const D3DXMATRIX& mat)
{
	m_cWorldMatrix.SetMatrix(mat);
}

void CGrannyModelShader::SetBoneMatrices(const D3DXMATRIX* p, UINT c)
{
	static D3DXMATRIX s_paddedMatrices[MAX_GPU_BONES];
	static UINT s_uLastBoneCount = 0;
	static bool s_bInitialized = false;

	// One-time initialization of identity matrices
	if (!s_bInitialized)
	{
		for (int i = 0; i < MAX_GPU_BONES; ++i)
			D3DXMatrixIdentity(&s_paddedMatrices[i]);
		s_bInitialized = true;
	}

	if (c > MAX_GPU_BONES)
		c = MAX_GPU_BONES;

	// Use memcpy for faster bulk copy
	if (c > 0)
		memcpy(s_paddedMatrices, p, c * sizeof(D3DXMATRIX));

	// Only re-initialize identity matrices in unused slots when bone count decreases
	if (c < s_uLastBoneCount)
	{
		for (UINT i = c; i < s_uLastBoneCount; ++i)
			D3DXMatrixIdentity(&s_paddedMatrices[i]);
	}
	s_uLastBoneCount = c;

	// Only upload the actual bone count needed (plus a small buffer for safety)
	UINT uploadCount = min(c + 4, (UINT)MAX_GPU_BONES);
	m_cBoneMatrices.SetMatrixArray(s_paddedMatrices, uploadCount);
}

void CGrannyModelShader::SetLightDirection(const D3DXVECTOR3& v)
{
	// Pre-normalize on CPU to avoid normalizing in shader for every vertex
	D3DXVECTOR3 vNormalized;
	D3DXVec3Normalize(&vNormalized, &v);
	m_cLightDirection.SetVector3(vNormalized);
}

void CGrannyModelShader::SetLightColor(const D3DXVECTOR4& v)
{
	m_cLightColor.SetVector4(v);
}

void CGrannyModelShader::SetMaterialAmbient(const D3DXVECTOR4& v)
{
	m_cMaterialAmbient.SetVector4(v);
}

void CGrannyModelShader::SetMaterialDiffuse(const D3DXVECTOR4& v)
{
	m_cMaterialDiffuse.SetVector4(v);
}

void CGrannyModelShader::SetDiffuseTexture(LPDIRECT3DTEXTURE9 p)
{
	m_cDiffuseTexture.SetTexture(p);
}

void CGrannyModelShader::SetFogParams(float fStart, float fEnd, const D3DXVECTOR3& vColor)
{
	// Reference format: g_vFogParams = {start, end, distance}
	// FogValue = saturate((fFogEnd - clipZ) / fFogDist)
	float fDist = fEnd - fStart;
	if (fDist <= 0.0f)
		fDist = 1.0f;
	m_cFogParams.SetVector3(fStart, fEnd, fDist);
	m_cFogColor.SetVector3(vColor.x, vColor.y, vColor.z);
}

void CGrannyModelShader::SetCameraPosition(const D3DXVECTOR3& v)
{
	m_cCameraPos.SetVector3(v.x, v.y, v.z);
}

void CGrannyModelShader::UpdatePerFrameConstants(const D3DXMATRIX& matView)
{
	// Cache to avoid redundant calculations - only update once per frame
	static DWORD s_dwLastFrameID = 0xFFFFFFFF;

	if (s_dwLastFrameID == ms_dwFrameID)
		return;  // Already updated this frame

	s_dwLastFrameID = ms_dwFrameID;

	// Calculate camera position from inverse view matrix (once per frame)
	D3DXMATRIX matViewInv;
	D3DXMatrixInverse(&matViewInv, NULL, &matView);
	m_cCameraPos.SetVector3(matViewInv._41, matViewInv._42, matViewInv._43);
}

void CGrannyModelShader::SetAlpha(float f)
{
	m_cAlphaValue.SetFloat(f);
}

void CGrannyModelShader::SetDiffuseColor(const D3DXVECTOR4& v)
{
	m_cDiffuseColor.SetVector4(v);
}

void CGrannyModelShader::SetDebugMode(bool bEnable)
{
	m_cDebugMode.SetFloat(bEnable ? 1.0f : 0.0f);
}

void CGrannyModelShader::SetDebugModeValue(float fValue)
{
	m_cDebugMode.SetFloat(fValue);
}

void CGrannyModelShader::SetSpecularTexture(LPDIRECT3DTEXTURE9 pTexture)
{
	m_cSpecularTexture.SetTexture(pTexture);
}

void CGrannyModelShader::SetSpecularMatrix(const D3DXMATRIX& mat)
{
	// Reference uses float3x3 for specular matrix - extract upper-left 3x3
	// The matrix transforms reflection vector to UV coordinates
	m_cSpecularMatrix.SetMatrix(mat);
}

void CGrannyModelShader::SetSpecularPower(float fPower)
{
	m_cSpecularPower.SetFloat(fPower);
}

void CGrannyModelShader::SetSpecularEnable(bool bEnable)
{
	m_bSpecularEnabled = bEnable;
	m_cSpecularEnable.SetFloat(bEnable ? 1.0f : 0.0f);
}

void CGrannyModelShader::SetShadowTexture(LPDIRECT3DTEXTURE9 pTexture)
{
	m_cShadowTexture.SetTexture(pTexture);
}

void CGrannyModelShader::SetShadowTexMatrix(const D3DXMATRIX& mat)
{
	m_cShadowTexMatrix.SetMatrix(mat);
}

void CGrannyModelShader::SetViewToLightProjection(const D3DXMATRIX& mat)
{
	m_cViewToLightProj.SetMatrix(mat);
}

void CGrannyModelShader::SetTransformConstant(const D3DXMATRIX& mat)
{
	// SetTransformConstant sets the view-projection matrix (used for shadow rendering)
	// The matrix should already be transposed by the caller
	m_cViewProjMatrix.SetMatrixTranspose(mat);
}

void CGrannyModelShader::SetPassIndex(int nPassIndex)
{
	m_nCurrentPassIndex = nPassIndex;
}

bool CGrannyModelShader::BeginSkinnedRendering()
{
	if (!IsGPUSkinningAvailable() || !m_pShaderFX || !m_pShaderFX->GetEffect())
		return false;

	// CRITICAL: Always set vertex declaration - even in batch mode!
	// This ensures correct vertex layout when switching between skinned/rigid rendering
	if (ms_lpd3dDevice && m_pVertexDecl)
		STATEMANAGER.SetVertexDeclarationForce(m_pVertexDecl);

	// In batch mode, if already in SKINNED mode with same pass, just continue
	if (ms_bBatchMode && m_eRenderMode == RENDER_SKINNED)
	{
		++ms_dwBatchSaves;  // Avoided a technique switch
		return true;
	}

	// If in a different mode, end it first
	if (m_eRenderMode != RENDER_NONE)
	{
		m_pShaderFX->EndPass();
		m_pShaderFX->EndTechnique();
		m_eRenderMode = RENDER_NONE;
	}

	UINT n = 0;
	if (!m_pShaderFX->BeginTechnique("Skinned", &n) || n == 0)
		return false;

	// Use pass index: 0=diffuse, 1=shadow, 2=blend
	int passToUse = (m_nCurrentPassIndex == MODEL_SHADER_PASS_SHADOW) ? 1 : 0;
	if (!m_pShaderFX->BeginPass(passToUse))
	{
		m_pShaderFX->EndTechnique();
		return false;
	}

	++ms_dwTechniqueSwitches;  // Actual technique switch
	m_eRenderMode = RENDER_SKINNED;
	return true;
}

bool CGrannyModelShader::BeginRigidRendering()
{
	if (!IsGPUSkinningAvailable() || !m_pShaderFX || !m_pShaderFX->GetEffect())
		return false;

	// CRITICAL: Always set vertex declaration - even in batch mode!
	// This fixes the bug where skinned vertex declaration (40 bytes) stays active
	// for rigid meshes (32 bytes), causing UV reads at offset 32 to fail
	if (ms_lpd3dDevice && m_pRigidVertexDecl)
		STATEMANAGER.SetVertexDeclarationForce(m_pRigidVertexDecl);

	// In batch mode, if already in RIGID mode, just continue (technique already active)
	if (ms_bBatchMode && m_eRenderMode == RENDER_RIGID)
	{
		++ms_dwBatchSaves;  // Avoided a technique switch
		return true;
	}

	// If in a different mode, end it first
	if (m_eRenderMode != RENDER_NONE)
	{
		m_pShaderFX->EndPass();
		m_pShaderFX->EndTechnique();
		m_eRenderMode = RENDER_NONE;
	}

	UINT n = 0;
	if (!m_pShaderFX->BeginTechnique("Rigid", &n) || n == 0)
		return false;

	// Use pass index: 0=diffuse, 1=shadow, 2=blend
	int passToUse = (m_nCurrentPassIndex == MODEL_SHADER_PASS_SHADOW) ? 1 : 0;
	if (!m_pShaderFX->BeginPass(passToUse))
	{
		m_pShaderFX->EndTechnique();
		return false;
	}

	++ms_dwTechniqueSwitches;  // Actual technique switch
	m_eRenderMode = RENDER_RIGID;
	return true;
}

bool CGrannyModelShader::BeginRigidRenderingTex2()
{
	if (!IsGPUSkinningAvailable() || !m_pShaderFX || !m_pShaderFX->GetEffect())
		return false;

	// CRITICAL: Always set vertex declaration - even in batch mode!
	// This fixes the bug where skinned vertex declaration stays active for rigid meshes
	if (ms_lpd3dDevice && m_pRigidVertexDeclTex2)
		STATEMANAGER.SetVertexDeclarationForce(m_pRigidVertexDeclTex2);

	// In batch mode, if already in RIGID mode, just continue (technique already active)
	if (ms_bBatchMode && m_eRenderMode == RENDER_RIGID)
	{
		++ms_dwBatchSaves;  // Avoided a technique switch
		return true;
	}

	// If in a different mode, end it first
	if (m_eRenderMode != RENDER_NONE)
	{
		m_pShaderFX->EndPass();
		m_pShaderFX->EndTechnique();
		m_eRenderMode = RENDER_NONE;
	}

	UINT n = 0;
	if (!m_pShaderFX->BeginTechnique("Rigid", &n) || n == 0)
		return false;

	// Use pass index: 0=diffuse, 1=shadow, 2=blend
	int passToUse = (m_nCurrentPassIndex == MODEL_SHADER_PASS_SHADOW) ? 1 : 0;
	if (!m_pShaderFX->BeginPass(passToUse))
	{
		m_pShaderFX->EndTechnique();
		return false;
	}

	++ms_dwTechniqueSwitches;  // Actual technique switch
	m_eRenderMode = RENDER_RIGID;
	return true;
}

bool CGrannyModelShader::BeginBlendRendering()
{
	if (!IsGPUSkinningAvailable() || !m_pShaderFX || !m_pShaderFX->GetEffect())
		return false;

	// CRITICAL: Always set vertex declaration - even in batch mode!
	// Blend rendering uses skinned vertices (40 bytes)
	if (ms_lpd3dDevice && m_pVertexDecl)
		STATEMANAGER.SetVertexDeclarationForce(m_pVertexDecl);

	// In batch mode, if already in BLEND mode, just continue
	if (ms_bBatchMode && m_eRenderMode == RENDER_BLEND)
	{
		++ms_dwBatchSaves;  // Avoided a technique switch
		return true;
	}

	// If in a different mode, end it first
	if (m_eRenderMode != RENDER_NONE)
	{
		m_pShaderFX->EndPass();
		m_pShaderFX->EndTechnique();
		m_eRenderMode = RENDER_NONE;
	}

	UINT n = 0;
	if (!m_pShaderFX->BeginTechnique("Blend", &n) || n == 0)
		return false;
	if (!m_pShaderFX->BeginPass(0))
	{
		m_pShaderFX->EndTechnique();
		return false;
	}

	++ms_dwTechniqueSwitches;  // Actual technique switch
	m_eRenderMode = RENDER_BLEND;
	return true;
}

bool CGrannyModelShader::BeginRigidBlendRendering()
{
	if (!IsGPUSkinningAvailable() || !m_pShaderFX || !m_pShaderFX->GetEffect())
		return false;

	// CRITICAL: Always set vertex declaration FIRST - before any mode checks!
	// This ensures correct 32-byte rigid vertex layout
	if (ms_lpd3dDevice && m_pRigidVertexDecl)
		STATEMANAGER.SetVertexDeclarationForce(m_pRigidVertexDecl);

	// If in a different mode, end it first
	if (m_eRenderMode != RENDER_NONE)
	{
		m_pShaderFX->EndPass();
		m_pShaderFX->EndTechnique();
		m_eRenderMode = RENDER_NONE;
	}

	UINT n = 0;
	if (!m_pShaderFX->BeginTechnique("RigidBlend", &n) || n == 0)
		return false;
	if (!m_pShaderFX->BeginPass(0))
	{
		m_pShaderFX->EndTechnique();
		return false;
	}

	++ms_dwTechniqueSwitches;  // Actual technique switch
	m_eRenderMode = RENDER_BLEND;  // Use same enum value as blend for compatibility
	return true;
}

void CGrannyModelShader::EndRendering()
{
	// In batch mode, don't actually end the technique - keep it open for next character
	// This saves massive overhead from technique switching per character
	if (ms_bBatchMode)
		return;

	// End the current technique but skip heavy state reset (that's in FlushRendering)
	if (m_eRenderMode == RENDER_NONE)
		return;

	if (m_pShaderFX && m_pShaderFX->GetEffect())
	{
		m_pShaderFX->EndPass();
		m_pShaderFX->EndTechnique();
	}

	// ID3DXEffect changes device state directly. Its cache is now stale.
	STATEMANAGER.InvalidateCachedDeviceState();

	// Clear shaders so CPU rendering works correctly
	if (ms_lpd3dDevice)
	{
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
	}

	m_eRenderMode = RENDER_NONE;
}

void CGrannyModelShader::FlushRendering()
{
	// Increment frame ID for next frame's per-frame caching
	++ms_dwFrameID;

	// Called at end of frame to do final cleanup
	if (m_eRenderMode == RENDER_NONE)
		return;

	// End current technique
	if (m_pShaderFX && m_pShaderFX->GetEffect())
	{
		m_pShaderFX->EndPass();
		m_pShaderFX->EndTechnique();
	}

	// ID3DXEffect restores the device state, but not CStateManager's cache.
	STATEMANAGER.InvalidateCachedDeviceState();

	m_eRenderMode = RENDER_NONE;

	// Full state restore only once at end of frame
	if (ms_lpd3dDevice)
	{
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
		STATEMANAGER.SetVertexDeclaration(NULL);
		STATEMANAGER.SetFVF(D3DFVF_XYZ);
		STATEMANAGER.SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
		STATEMANAGER.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		STATEMANAGER.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		STATEMANAGER.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	}

	if (m_pSavedStateBlock)
	{
		m_pSavedStateBlock->Release();
		m_pSavedStateBlock = NULL;
	}
}

void CGrannyModelShader::CommitChanges()
{
	if (m_pShaderFX)
		m_pShaderFX->CommitChanges();
}

void CGrannyModelShader::OnLostDevice()
{
	// Release state block before device is lost
	if (m_pSavedStateBlock)
	{
		m_pSavedStateBlock->Release();
		m_pSavedStateBlock = NULL;
	}

	if (m_pShaderFX)
		m_pShaderFX->OnLostDevice();
}

void CGrannyModelShader::OnResetDevice()
{
	if (m_pShaderFX)
		m_pShaderFX->OnResetDevice();
}

void CGrannyModelShader::ForceEndTechnique()
{
	// End current technique even in batch mode (for CPU fallback)
	// Keeps batch mode active so next GPU render can restart technique
	if (m_eRenderMode == RENDER_NONE)
		return;

	++ms_dwForceEnds;  // Track CPU fallback interruptions

	if (m_pShaderFX && m_pShaderFX->GetEffect())
	{
		m_pShaderFX->EndPass();
		m_pShaderFX->EndTechnique();
	}

	// The next CPU render must submit its state instead of using stale cache data.
	STATEMANAGER.InvalidateCachedDeviceState();

	m_eRenderMode = RENDER_NONE;

	// Reset D3D state for fixed-function pipeline
	// Use STATEMANAGER to keep cache consistent with device state
	if (ms_lpd3dDevice)
	{
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
		STATEMANAGER.SetVertexDeclaration(NULL);
	}
}

void CGrannyModelShader::BeginBatch()
{
	ms_bBatchMode = true;
}

void CGrannyModelShader::EndBatch()
{
	ms_bBatchMode = false;

	// Now actually end the current technique that was kept open
	CGrannyModelShader& inst = Instance();
	if (inst.m_eRenderMode != RENDER_NONE)
	{
		if (inst.m_pShaderFX && inst.m_pShaderFX->GetEffect())
		{
			inst.m_pShaderFX->EndPass();
			inst.m_pShaderFX->EndTechnique();
		}
		inst.m_eRenderMode = RENDER_NONE;
	}

	if (inst.ms_lpd3dDevice)
	{
		// End() restores the D3D device state, but CStateManager still caches
		// the shader/declaration used by ID3DXEffect.
		STATEMANAGER.InvalidateCachedDeviceState();
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
		STATEMANAGER.SetVertexDeclaration(NULL);
		STATEMANAGER.SetFVF(D3DFVF_XYZ);
		STATEMANAGER.SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
		STATEMANAGER.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		STATEMANAGER.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		STATEMANAGER.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	}
}

void CGrannyModelShader::ResetBatchStats()
{
	ms_dwTechniqueSwitches = 0;
	ms_dwBatchSaves = 0;
	ms_dwForceEnds = 0;
}

void CGrannyModelShader::GetBatchStats(DWORD* pTechniqueSwitches, DWORD* pBatchSaves, DWORD* pForceEnds)
{
	if (pTechniqueSwitches) *pTechniqueSwitches = ms_dwTechniqueSwitches;
	if (pBatchSaves) *pBatchSaves = ms_dwBatchSaves;
	if (pForceEnds) *pForceEnds = ms_dwForceEnds;
}

#endif
