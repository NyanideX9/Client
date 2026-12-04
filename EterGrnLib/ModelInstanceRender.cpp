#include "StdAfx.h"
#include "../eterlib/StateManager.h"
#include "ModelInstance.h"
#include "Model.h"


#ifdef ENABLE_GPU_SKINNING
#include "ModelShader.h"
bool CGrannyModelInstance::ms_bUseGPUSkinning = true;

// Stats counters - Detailed breakdown
static DWORD s_dwGPURenderCount = 0;      // Skinned models rendered with GPU
static DWORD s_dwCPURenderCount = 0;      // Skinned models falling back to CPU
static DWORD s_dwGPUBlendCount = 0;       // Skinned blend models using GPU
static DWORD s_dwCPUBlendCount = 0;       // Skinned blend models falling back to CPU
static DWORD s_dwSkinnedMeshCount = 0;    // Skinned mesh draw calls
static DWORD s_dwRigidMeshCount = 0;      // Rigid mesh draw calls
static DWORD s_dwBonesProcessed = 0;      // Total bones uploaded to shader
static DWORD s_dwNonSkinnedCount = 0;     // Non-skinned models (expected CPU, don't count as fallback)
static DWORD s_dwNoMatricesCount = 0;     // Skinned models missing bone matrices (fallback reason)

// Per-frame cached data (shared between render functions)
static DWORD s_dwLastSetupFrameID = 0xFFFFFFFF;
static D3DXMATRIX s_matViewProjTransposed;

static D3DXVECTOR4 GetModelShaderAmbient(const D3DLIGHT9& c_rLight, bool bLightValid, const D3DMATERIAL9& c_rMaterial)
{
	const float fAmbientR = bLightValid ? c_rLight.Ambient.r : 0.5f;
	const float fAmbientG = bLightValid ? c_rLight.Ambient.g : 0.5f;
	const float fAmbientB = bLightValid ? c_rLight.Ambient.b : 0.5f;

	return D3DXVECTOR4(
		c_rMaterial.Emissive.r + c_rMaterial.Ambient.r * fAmbientR,
		c_rMaterial.Emissive.g + c_rMaterial.Ambient.g * fAmbientG,
		c_rMaterial.Emissive.b + c_rMaterial.Ambient.b * fAmbientB,
		c_rMaterial.Ambient.a);
}
#endif

#if defined(DIRECTX9) && defined(ENABLE_GPU_SKINNING_DX9)
namespace
{
	const DWORD GPU_SKINNING_WVP_REGISTER = 0;
	const DWORD GPU_SKINNING_BONE_REGISTER = 4;
	const DWORD GPU_SKINNING_MAX_BONES_DX9 = 50;

	D3DXVECTOR4 MakeMatrixColumn(const D3DXMATRIX& c_rMatrix, int iColumn)
	{
		switch (iColumn)
		{
			case 0:
				return D3DXVECTOR4(c_rMatrix._11, c_rMatrix._21, c_rMatrix._31, c_rMatrix._41);
			case 1:
				return D3DXVECTOR4(c_rMatrix._12, c_rMatrix._22, c_rMatrix._32, c_rMatrix._42);
			case 2:
				return D3DXVECTOR4(c_rMatrix._13, c_rMatrix._23, c_rMatrix._33, c_rMatrix._43);
			default:
				return D3DXVECTOR4(c_rMatrix._14, c_rMatrix._24, c_rMatrix._34, c_rMatrix._44);
		}
	}

	class CGPUSkinningDX9Runtime : public CGraphicBase
	{
		public:
			CGPUSkinningDX9Runtime() : m_lpVertexShader(NULL), m_lpVertexDeclaration(NULL), m_isFailed(false) {}
			~CGPUSkinningDX9Runtime()
			{
				Destroy();
			}

			bool Apply()
			{
				if (m_isFailed)
					return false;

				if (!m_lpVertexShader || !m_lpVertexDeclaration)
				{
					if (!Create())
						return false;
				}

				STATEMANAGER.SetVertexShader(m_lpVertexShader);
				STATEMANAGER.SetVertexDeclaration(m_lpVertexDeclaration);
				return true;
			}

			void Destroy()
			{
				safe_release(m_lpVertexShader);
				safe_release(m_lpVertexDeclaration);
				m_isFailed = false;
			}

		private:
			bool Create()
			{
				if (!ms_lpd3dDevice)
					return false;

				if (ms_d3dCaps.VertexShaderVersion < D3DVS_VERSION(3, 0))
				{
					TraceError("GPU Skinning DX9 disabled - vertex shader 3.0 is not supported");
					m_isFailed = true;
					return false;
				}

				const DWORD requiredConstants = GPU_SKINNING_BONE_REGISTER + GPU_SKINNING_MAX_BONES_DX9 * 3;
				if (ms_d3dCaps.MaxVertexShaderConst < requiredConstants)
				{
					TraceError("GPU Skinning DX9 disabled - MaxVertexShaderConst=%u, required=%u", ms_d3dCaps.MaxVertexShaderConst, requiredConstants);
					m_isFailed = true;
					return false;
				}

				const D3DVERTEXELEMENT9 c_aVertexElements[] =
				{
					{ 0,  0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION,     0 },
					{ 0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL,       0 },
					{ 0, 24, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD,     0 },
					{ 0, 32, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT,  0 },
					{ 0, 48, D3DDECLTYPE_UBYTE4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0 },
					D3DDECL_END()
				};

				if (FAILED(ms_lpd3dDevice->CreateVertexDeclaration(c_aVertexElements, &m_lpVertexDeclaration)))
				{
					TraceError("GPU Skinning DX9 disabled - CreateVertexDeclaration failed");
					m_isFailed = true;
					return false;
				}

				static const char* c_szShaderSource =
					"#define MAX_BONES 50\n"
					"float4 g_vWorldViewProj[4] : register(c0);\n"
					"float4 g_vBonePalette[MAX_BONES * 3] : register(c4);\n"
					"struct VS_INPUT\n"
					"{\n"
					"    float3 Position : POSITION0;\n"
					"    float3 Normal : NORMAL0;\n"
					"    float2 TexCoord : TEXCOORD0;\n"
					"    float4 BlendWeights : BLENDWEIGHT0;\n"
					"    float4 BlendIndices : BLENDINDICES0;\n"
					"};\n"
					"struct VS_OUTPUT\n"
					"{\n"
					"    float4 Position : POSITION0;\n"
					"    float4 Diffuse : COLOR0;\n"
					"    float2 TexCoord0 : TEXCOORD0;\n"
					"    float2 TexCoord1 : TEXCOORD1;\n"
					"};\n"
					"float3 TransformPosition(float3 position, int boneIndex)\n"
					"{\n"
					"    int baseIndex = boneIndex * 3;\n"
					"    float4 p = float4(position, 1.0f);\n"
					"    return float3(dot(p, g_vBonePalette[baseIndex + 0]), dot(p, g_vBonePalette[baseIndex + 1]), dot(p, g_vBonePalette[baseIndex + 2]));\n"
					"}\n"
					"float3 TransformNormal(float3 normal, int boneIndex)\n"
					"{\n"
					"    int baseIndex = boneIndex * 3;\n"
					"    return float3(dot(normal, g_vBonePalette[baseIndex + 0].xyz), dot(normal, g_vBonePalette[baseIndex + 1].xyz), dot(normal, g_vBonePalette[baseIndex + 2].xyz));\n"
					"}\n"
					"VS_OUTPUT main(VS_INPUT input)\n"
					"{\n"
					"    VS_OUTPUT output;\n"
					"    int bone0 = (int)(input.BlendIndices.x + 0.5f);\n"
					"    int bone1 = (int)(input.BlendIndices.y + 0.5f);\n"
					"    int bone2 = (int)(input.BlendIndices.z + 0.5f);\n"
					"    int bone3 = (int)(input.BlendIndices.w + 0.5f);\n"
					"    float3 skinnedPosition = TransformPosition(input.Position, bone0) * input.BlendWeights.x;\n"
					"    skinnedPosition += TransformPosition(input.Position, bone1) * input.BlendWeights.y;\n"
					"    skinnedPosition += TransformPosition(input.Position, bone2) * input.BlendWeights.z;\n"
					"    skinnedPosition += TransformPosition(input.Position, bone3) * input.BlendWeights.w;\n"
					"    float3 skinnedNormal = TransformNormal(input.Normal, bone0) * input.BlendWeights.x;\n"
					"    skinnedNormal += TransformNormal(input.Normal, bone1) * input.BlendWeights.y;\n"
					"    skinnedNormal += TransformNormal(input.Normal, bone2) * input.BlendWeights.z;\n"
					"    skinnedNormal += TransformNormal(input.Normal, bone3) * input.BlendWeights.w;\n"
					"    float4 p = float4(skinnedPosition, 1.0f);\n"
					"    output.Position = float4(dot(p, g_vWorldViewProj[0]), dot(p, g_vWorldViewProj[1]), dot(p, g_vWorldViewProj[2]), dot(p, g_vWorldViewProj[3]));\n"
					"    output.Diffuse = float4(1.0f, 1.0f, 1.0f, 1.0f);\n"
					"    output.TexCoord0 = input.TexCoord;\n"
					"    output.TexCoord1 = input.TexCoord;\n"
					"    return output;\n"
					"}\n";

				LPD3DXBUFFER lpShaderBuffer = NULL;
				LPD3DXBUFFER lpErrorBuffer = NULL;
				HRESULT hr = D3DXCompileShader(c_szShaderSource, (UINT)strlen(c_szShaderSource), NULL, NULL, "main", "vs_3_0", 0, &lpShaderBuffer, &lpErrorBuffer, NULL);
				if (FAILED(hr))
				{
					if (lpErrorBuffer)
						TraceError("GPU Skinning DX9 disabled - shader compile failed: %s", (const char*)lpErrorBuffer->GetBufferPointer());
					else
						TraceError("GPU Skinning DX9 disabled - shader compile failed: 0x%08X", hr);

					safe_release(lpShaderBuffer);
					safe_release(lpErrorBuffer);
					Destroy();
					m_isFailed = true;
					return false;
				}

				hr = ms_lpd3dDevice->CreateVertexShader((const DWORD*)lpShaderBuffer->GetBufferPointer(), &m_lpVertexShader);
				safe_release(lpShaderBuffer);
				safe_release(lpErrorBuffer);

				if (FAILED(hr))
				{
					TraceError("GPU Skinning DX9 disabled - CreateVertexShader failed: 0x%08X", hr);
					Destroy();
					m_isFailed = true;
					return false;
				}

				return true;
			}

		private:
			LPDIRECT3DVERTEXSHADER9		m_lpVertexShader;
			LPDIRECT3DVERTEXDECLARATION9 m_lpVertexDeclaration;
			bool						m_isFailed;
	};

	CGPUSkinningDX9Runtime& GetGPUSkinningDX9Runtime()
	{
		static CGPUSkinningDX9Runtime s_runtime;
		return s_runtime;
	}
}

void CGrannyModelInstance::__DestroyGPUSkinningSystem()
{
	GetGPUSkinningDX9Runtime().Destroy();
}

bool CGrannyModelInstance::__BeginGPUSkinningRender()
{
	if (!__IsGPUSkinningVertexBuffer())
		return false;

	if (!GetGPUSkinningDX9Runtime().Apply())
	{
		__DestroyGPUSkinningVertexBuffer();
		return false;
	}

	return true;
}

void CGrannyModelInstance::__EndGPUSkinningRender()
{
	STATEMANAGER.SetVertexShader(NULL);
	STATEMANAGER.SetVertexDeclaration(NULL);
	STATEMANAGER.SetFVF(D3DFVF_XYZ);
	STATEMANAGER.SetFVF(ms_pntVS);
}

bool CGrannyModelInstance::__SetGPUSkinningVertexShaderConstants(int iMesh)
{
	if (!__IsGPUSkinningVertexBuffer())
		return false;

	if (iMesh < 0 || iMesh >= (int)m_gpuSkinningMeshPalettes.size())
		return false;

	const SGPUSkinningMeshPalette& rPalette = m_gpuSkinningMeshPalettes[iMesh];
	if (!rPalette.isValid || rPalette.boneIndices.empty() || rPalette.boneIndices.size() > GPU_SKINNING_MAX_BONES)
		return false;

	D3DXMATRIX matView;
	D3DXMATRIX matProj;
	D3DXMATRIX matWorldView;
	D3DXMATRIX matWorldViewProj;

	STATEMANAGER.GetTransform(D3DTS_VIEW, &matView);
	STATEMANAGER.GetTransform(D3DTS_PROJECTION, &matProj);
	D3DXMatrixMultiply(&matWorldView, &m_meshMatrices[iMesh], &matView);
	D3DXMatrixMultiply(&matWorldViewProj, &matWorldView, &matProj);

	D3DXVECTOR4 aWVP[4];
	aWVP[0] = MakeMatrixColumn(matWorldViewProj, 0);
	aWVP[1] = MakeMatrixColumn(matWorldViewProj, 1);
	aWVP[2] = MakeMatrixColumn(matWorldViewProj, 2);
	aWVP[3] = MakeMatrixColumn(matWorldViewProj, 3);
	STATEMANAGER.SetVertexShaderConstant(GPU_SKINNING_WVP_REGISTER, aWVP, 4);

	D3DXMATRIX* pBoneMatrices = (D3DXMATRIX*)GrannyGetWorldPoseComposite4x4Array(__GetWorldPosePtr());
	if (!pBoneMatrices)
		return false;

	D3DXVECTOR4 aBoneConstants[GPU_SKINNING_MAX_BONES * 3];
	for (size_t i = 0; i < rPalette.boneIndices.size(); ++i)
	{
		const D3DXMATRIX& rBoneMatrix = pBoneMatrices[rPalette.boneIndices[i]];
		aBoneConstants[i * 3 + 0] = MakeMatrixColumn(rBoneMatrix, 0);
		aBoneConstants[i * 3 + 1] = MakeMatrixColumn(rBoneMatrix, 1);
		aBoneConstants[i * 3 + 2] = MakeMatrixColumn(rBoneMatrix, 2);
	}

	const DWORD boneConstantCount = DWORD(rPalette.boneIndices.size() * 3);
	const DWORD cachedCapacity = STATEMANAGER_MAX_VCONSTANTS - GPU_SKINNING_BONE_REGISTER;
	const DWORD cachedConstantCount = (boneConstantCount < cachedCapacity) ? boneConstantCount : cachedCapacity;

	if (cachedConstantCount > 0)
		STATEMANAGER.SetVertexShaderConstant(GPU_SKINNING_BONE_REGISTER, aBoneConstants, cachedConstantCount);

	if (boneConstantCount > cachedConstantCount)
	{
		const DWORD directRegister = GPU_SKINNING_BONE_REGISTER + cachedConstantCount;
		const DWORD directCount = boneConstantCount - cachedConstantCount;
		if (FAILED(ms_lpd3dDevice->SetVertexShaderConstantF(directRegister, (const float*)(aBoneConstants + cachedConstantCount), directCount)))
			return false;
	}

	return true;
}
#endif

#ifdef _TEST

#include "../eterlib/GrpScreen.h"

void Granny_RenderBoxBones(const granny_skeleton* pkGrnSkeleton, const granny_world_pose* pkGrnWorldPose, const D3DXMATRIX& matBase)
{
	D3DXMATRIX matWorld;
	CScreen screen;
	for (int iBone = 0; iBone != pkGrnSkeleton->BoneCount; ++iBone)
	{
		const granny_bone& rkGrnBone = pkGrnSkeleton->Bones[iBone];
		const D3DXMATRIX* c_matBone=(const D3DXMATRIX*)GrannyGetWorldPose4x4(pkGrnWorldPose, iBone);

		D3DXMatrixMultiply(&matWorld, c_matBone, &matBase);

		STATEMANAGER.SetTransform(D3DTS_WORLD, &matWorld);
		screen.RenderBox3d(-5.0f, -5.0f, -5.0f, 5.0f, 5.0f, 5.0f);
	}
}

#endif

void CGrannyModelInstance::DeformNoSkin(const D3DXMATRIX * c_pWorldMatrix)
{
	if (IsEmpty())
		return;

	// DELETED
	//m_pgrnWorldPose = m_pgrnWorldPoseReal;
	///////////////////////////////

	UpdateWorldPose();
	UpdateWorldMatrices(c_pWorldMatrix);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////
//// Render
///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////


#ifdef ENABLE_GPU_SKINNING
void CGrannyModelInstance::SetUseGPUSkinning(bool bUse)
{
	ms_bUseGPUSkinning = bUse;
}

bool CGrannyModelInstance::IsUsingGPUSkinning()
{
	return ms_bUseGPUSkinning && MODELSHADER.IsGPUSkinningAvailable();
}

bool CGrannyModelInstance::CanUseGPUSkinning()
{
	if (!ms_bUseGPUSkinning || !MODELSHADER.IsGPUSkinningAvailable())
		return false;

	if (!m_pModel || !m_pModel->HasSkinnedVertexBuffer())
		return false;

	const int iMeshCount = m_pModel->GetMeshCount();
	for (int iMesh = 0; iMesh < iMeshCount; ++iMesh)
	{
		const CGrannyMesh* pMesh = m_pModel->GetMeshPointer(iMesh);
		if (!pMesh || !pMesh->CanDeformPNTVertices())
			continue;

		if (iMesh >= (int)m_vct_pgrnMeshBinding.size() || !m_vct_pgrnMeshBinding[iMesh])
			return false;

		const int iBoneCount = GrannyGetMeshBindingBoneCount(m_vct_pgrnMeshBinding[iMesh]);
		if (iBoneCount <= 0 || iBoneCount > MAX_GPU_BONES)
			return false;
	}

	return true;
}

void CGrannyModelInstance::ResetGPUSkinningStats()
{
	s_dwGPURenderCount = 0;
	s_dwCPURenderCount = 0;
	s_dwGPUBlendCount = 0;
	s_dwCPUBlendCount = 0;
	s_dwSkinnedMeshCount = 0;
	s_dwRigidMeshCount = 0;
	s_dwBonesProcessed = 0;
	s_dwNonSkinnedCount = 0;
	s_dwNoMatricesCount = 0;
	MODELSHADER.ResetBatchStats();
}

void CGrannyModelInstance::GetGPUSkinningStats(DWORD* pGPURender, DWORD* pCPURender, DWORD* pGPUBlend, DWORD* pCPUBlend, DWORD* pSkinned, DWORD* pRigid, DWORD* pBones, DWORD* pNonSkinned, DWORD* pNoMatrices)
{
	if (pGPURender) *pGPURender = s_dwGPURenderCount;
	if (pCPURender) *pCPURender = s_dwCPURenderCount;
	if (pGPUBlend) *pGPUBlend = s_dwGPUBlendCount;
	if (pCPUBlend) *pCPUBlend = s_dwCPUBlendCount;
	if (pSkinned) *pSkinned = s_dwSkinnedMeshCount;
	if (pRigid) *pRigid = s_dwRigidMeshCount;
	if (pBones) *pBones = s_dwBonesProcessed;
	if (pNonSkinned) *pNonSkinned = s_dwNonSkinnedCount;
	if (pNoMatrices) *pNoMatrices = s_dwNoMatricesCount;
}

void CGrannyModelInstance::PrintGPUSkinningStats()
{
	DWORD dwTechniqueSwitches = 0, dwBatchSaves = 0, dwForceEnds = 0;
	MODELSHADER.GetBatchStats(&dwTechniqueSwitches, &dwBatchSaves, &dwForceEnds);

	TraceError("=== GPU Skinning Stats ===");
	TraceError("  GPU Renders: %d, CPU Fallback: %d", s_dwGPURenderCount, s_dwCPURenderCount);
	TraceError("  GPU Blends: %d, CPU Blend Fallback: %d", s_dwGPUBlendCount, s_dwCPUBlendCount);
	TraceError("  Non-Skinned (expected CPU): %d", s_dwNonSkinnedCount);
	TraceError("  Missing Matrices (fallback reason): %d", s_dwNoMatricesCount);
	TraceError("  Skinned Meshes: %d, Rigid Meshes: %d", s_dwSkinnedMeshCount, s_dwRigidMeshCount);
	TraceError("  Bones Processed: %d", s_dwBonesProcessed);
	TraceError("--- Batch Mode Stats ---");
	TraceError("  Technique Switches: %d", dwTechniqueSwitches);
	TraceError("  Batch Saves (avoided switches): %d", dwBatchSaves);
	TraceError("  Force Ends (CPU interruptions): %d", dwForceEnds);
	if (dwTechniqueSwitches + dwBatchSaves > 0)
	{
		float fEfficiency = 100.0f * dwBatchSaves / (dwTechniqueSwitches + dwBatchSaves);
		TraceError("  Batch Efficiency: %.1f%%", fEfficiency);
	}
	TraceError("==========================");
}

void CGrannyModelInstance::RenderWithOneTexture_GPU()
{
	if (IsEmpty())
		return;

	// Handle rigid-only models (weapons, objects)
	if (!m_pModel->HasSkinnedVertexBuffer())
	{
		LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();

		// GPU rigid rendering for rigid-only models
		if (MODELSHADER.IsGPUSkinningAvailable() && lpd3dRigidPNTVtxBuf)
		{

			// ViewProj matrix setup (cached per frame)
			if (s_dwLastSetupFrameID != MODELSHADER.GetFrameID())
			{
				s_dwLastSetupFrameID = MODELSHADER.GetFrameID();
				D3DXMATRIX matViewProj;
				D3DXMatrixMultiply(&matViewProj, &ms_matView, &ms_matProj);
				D3DXMatrixTranspose(&s_matViewProjTransposed, &matViewProj);

				STATEMANAGER.SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
				STATEMANAGER.SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
				STATEMANAGER.SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
				STATEMANAGER.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
				STATEMANAGER.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
			}

			// IMPORTANT: Read lighting/material state for EACH rigid-only model
			// This prevents using cached state from skinned models which may be different
			LPDIRECT3DDEVICE9 pDevice = STATEMANAGER.GetDevice();
			D3DLIGHT9 light;
			D3DMATERIAL9 material;

			bool bLightValid = (pDevice && SUCCEEDED(pDevice->GetLight(0, &light)));
			// Additional validation: ensure light data is not uninitialized zeros
			if (bLightValid)
			{
				float fDirLenSq = light.Direction.x * light.Direction.x +
				                  light.Direction.y * light.Direction.y +
				                  light.Direction.z * light.Direction.z;
				float fColorSum = light.Diffuse.r + light.Diffuse.g + light.Diffuse.b;
				if (fDirLenSq < 0.001f || fColorSum < 0.001f)
					bLightValid = false;
			}
			if (bLightValid)
			{
				MODELSHADER.SetLightDirection(D3DXVECTOR3(light.Direction.x, light.Direction.y, light.Direction.z));
				MODELSHADER.SetLightColor(D3DXVECTOR4(light.Diffuse.r, light.Diffuse.g, light.Diffuse.b, light.Diffuse.a));
			}
			else
			{
				MODELSHADER.SetLightDirection(D3DXVECTOR3(0.5f, 1.0f, 0.5f));
				MODELSHADER.SetLightColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
			}

			// Read current D3D material for this model
			bool bMaterialValid = (pDevice && SUCCEEDED(pDevice->GetMaterial(&material)));
			// Validate material data is not all zeros
			if (bMaterialValid)
			{
				float fDiffuseSum = material.Diffuse.r + material.Diffuse.g + material.Diffuse.b;
				float fAmbientSum = material.Ambient.r + material.Ambient.g + material.Ambient.b;
				if (fDiffuseSum < 0.001f && fAmbientSum < 0.001f)
					bMaterialValid = false;
			}
			if (bMaterialValid)
			{
				MODELSHADER.SetMaterialAmbient(GetModelShaderAmbient(light, bLightValid, material));
				MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(material.Diffuse.r, material.Diffuse.g, material.Diffuse.b, material.Diffuse.a));
			}
			else
			{
				MODELSHADER.SetMaterialAmbient(D3DXVECTOR4(0.3f, 0.3f, 0.3f, 1.0f));
				MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
			}

			MODELSHADER.SetAlpha(1.0f);
			MODELSHADER.SetDiffuseColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
			MODELSHADER.UpdatePerFrameConstants(ms_matView);
			MODELSHADER.SetDebugMode(false);

			// GPU render rigid-only model - use appropriate vertex declaration (N2 approach)
			bool bIsMultiTex = m_pModel->IsMultiTexCoord();

			bool bBeginOK = bIsMultiTex ?
				MODELSHADER.BeginRigidRenderingTex2() : MODELSHADER.BeginRigidRendering();

			if (bBeginOK)
			{
				MODELSHADER.SetViewProjectionMatrix(s_matViewProjTransposed);

				// For rigid-only models (weapons, objects), read the current D3DTS_WORLD transform
				// The attachment system sets this before calling render
				D3DXMATRIX matWorld;
				if (pDevice)
					pDevice->GetTransform(D3DTS_WORLD, &matWorld);
				else
					D3DXMatrixIdentity(&matWorld);

				STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
				// CRITICAL: Force set rigid vertex declaration (D3DX Effect may have changed state)
				STATEMANAGER.SetVertexDeclarationForce(bIsMultiTex ?
					MODELSHADER.GetRigidVertexDeclTex2() : MODELSHADER.GetRigidVertexDecl());
				STATEMANAGER.SetFVF(0);  // Invalidate FVF cache

				// Render each rigid mesh with its proper world transform
				const CGrannyModel::TMeshNode* pMeshNode = m_pModel->GetMeshNodeList(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
				LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();

				while (pMeshNode)
				{
					const CGrannyMesh* pMesh = pMeshNode->pMesh;
					int vtxMeshBasePos = pMesh->GetVertexBasePosition();

					STATEMANAGER.SetIndices(lpd3dIdxBuf, vtxMeshBasePos);

					// Use m_meshMatrices if available, otherwise use D3DTS_WORLD
					if (m_meshMatrices)
						MODELSHADER.SetWorldMatrix(m_meshMatrices[pMeshNode->iMesh]);
					else
						MODELSHADER.SetWorldMatrix(matWorld);

					const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(CGrannyMaterial::TYPE_DIFFUSE_PNT);

					while (pTriGroupNode)
					{
						CGrannyMaterial& rkMtrl = m_kMtrlPal.GetMaterialRef(pTriGroupNode->mtrlIndex);
						LPDIRECT3DTEXTURE9 pTex = (LPDIRECT3DTEXTURE9)rkMtrl.GetD3DTexture(0);

						MODELSHADER.SetDiffuseTexture(pTex);
						MODELSHADER.CommitChanges();
						STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, m_pModel->GetVertexCount(), pTriGroupNode->idxPos, pTriGroupNode->triCount);
						pTriGroupNode = pTriGroupNode->pNextTriGroupNode;
					}
					pMeshNode = pMeshNode->pNextMeshNode;
				}

				s_dwGPURenderCount++;
				MODELSHADER.EndRendering();
				return;
			}
		}

		// CPU fallback for rigid-only models (when GPU not available)
		s_dwCPURenderCount++;
		STATEMANAGER.SetVertexDeclaration(NULL);
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
		STATEMANAGER.SetFVF(ms_pntVS);
		LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
		if (lpd3dDeformPNTVtxBuf)
		{
			STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		}
		if (lpd3dRigidPNTVtxBuf)
		{
			STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		}
		return;
	}

	// GPU skinning not available - fallback to CPU
	if (!MODELSHADER.IsGPUSkinningAvailable())
	{
		s_dwCPURenderCount++;
		STATEMANAGER.SetVertexDeclaration(NULL);
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
		STATEMANAGER.SetFVF(ms_pntVS);
		LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
		LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();
		if (lpd3dDeformPNTVtxBuf)
		{
			STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		}
		if (lpd3dRigidPNTVtxBuf)
		{
			STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		}
		return;
	}

	// Increment GPU render counter
	s_dwGPURenderCount++;

	// Per-frame setup - only done once per frame using frame ID caching
	if (s_dwLastSetupFrameID != MODELSHADER.GetFrameID())
	{
		s_dwLastSetupFrameID = MODELSHADER.GetFrameID();

		// Calculate ViewProj matrix once per frame
		D3DXMATRIX matViewProj;
		D3DXMatrixMultiply(&matViewProj, &ms_matView, &ms_matProj);
		D3DXMatrixTranspose(&s_matViewProjTransposed, &matViewProj);

		// Get lighting from D3D state (once per frame)
		LPDIRECT3DDEVICE9 pDevice = STATEMANAGER.GetDevice();
		D3DLIGHT9 light;
		D3DMATERIAL9 material;

		bool bLightValid = (pDevice && SUCCEEDED(pDevice->GetLight(0, &light)));
		// Additional validation: ensure light data is not uninitialized zeros
		if (bLightValid)
		{
			float fDirLenSq = light.Direction.x * light.Direction.x +
			                  light.Direction.y * light.Direction.y +
			                  light.Direction.z * light.Direction.z;
			float fColorSum = light.Diffuse.r + light.Diffuse.g + light.Diffuse.b;
			if (fDirLenSq < 0.001f || fColorSum < 0.001f)
				bLightValid = false;
		}
		if (bLightValid)
		{
			MODELSHADER.SetLightDirection(D3DXVECTOR3(light.Direction.x, light.Direction.y, light.Direction.z));
			MODELSHADER.SetLightColor(D3DXVECTOR4(light.Diffuse.r, light.Diffuse.g, light.Diffuse.b, light.Diffuse.a));
		}
		else
		{
			MODELSHADER.SetLightDirection(D3DXVECTOR3(0.5f, 1.0f, 0.5f));
			MODELSHADER.SetLightColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		}

		// Get material from D3D state
		bool bMaterialValid = (pDevice && SUCCEEDED(pDevice->GetMaterial(&material)));
		// Validate material data is not all zeros
		if (bMaterialValid)
		{
			float fDiffuseSum = material.Diffuse.r + material.Diffuse.g + material.Diffuse.b;
			float fAmbientSum = material.Ambient.r + material.Ambient.g + material.Ambient.b;
			if (fDiffuseSum < 0.001f && fAmbientSum < 0.001f)
				bMaterialValid = false;
		}
		if (bMaterialValid)
		{
			MODELSHADER.SetMaterialAmbient(GetModelShaderAmbient(light, bLightValid, material));
			MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(material.Diffuse.r, material.Diffuse.g, material.Diffuse.b, material.Diffuse.a));
		}
		else
		{
			MODELSHADER.SetMaterialAmbient(D3DXVECTOR4(0.3f, 0.3f, 0.3f, 1.0f));
			MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		}

		MODELSHADER.SetAlpha(1.0f);
		MODELSHADER.SetDiffuseColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		MODELSHADER.UpdatePerFrameConstants(ms_matView);
		MODELSHADER.SetDebugMode(false);

		// Set sampler states once per frame
		STATEMANAGER.SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
	}

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	if (!lpd3dIdxBuf)
		return;

	// Render DEFORM meshes with GPU skinning
	LPDIRECT3DVERTEXBUFFER8 lpd3dSkinnedVtxBuf = m_pModel->GetSkinnedD3DVertexBuffer();
	bool bDeformRendered = false;

	if (lpd3dSkinnedVtxBuf && MODELSHADER.BeginSkinnedRendering())
	{
		MODELSHADER.SetViewProjectionMatrix(s_matViewProjTransposed);
		// Sampler states are now set once per frame in the per-frame setup block above

		STATEMANAGER.SetStreamSource(0, lpd3dSkinnedVtxBuf, MODELSHADER.GetSkinnedVertexSize());
		// Set vertex declaration directly, then invalidate StateManager's FVF cache
		// by setting FVF to 0. This ensures StateManager knows FVF state is invalid.
		STATEMANAGER.SetVertexDeclarationForce(MODELSHADER.GetSkinnedVertexDecl());
		STATEMANAGER.SetFVF(0);  // Invalidate FVF cache (0 = no valid FVF, declaration is active)

		RenderMeshNodeListWithShader(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		bDeformRendered = true;

		MODELSHADER.EndRendering();
	}

	// Fallback to CPU for DEFORM if shader failed
	if (!bDeformRendered)
	{
		LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
		if (lpd3dDeformPNTVtxBuf)
		{
			// Clear vertex declaration for CPU fallback
			STATEMANAGER.SetVertexDeclaration(NULL);
			STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
			STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
			STATEMANAGER.SetFVF(ms_pntVS);
			STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		}
	}

	// Render RIGID meshes with GPU
	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();
	bool bRigidRendered = false;

	// Use appropriate vertex declaration based on model format (N2 approach)
	bool bBeginRigidOK = lpd3dRigidPNTVtxBuf && (m_pModel->IsMultiTexCoord() ?
		MODELSHADER.BeginRigidRenderingTex2() : MODELSHADER.BeginRigidRendering());

	if (bBeginRigidOK)
	{
		MODELSHADER.SetViewProjectionMatrix(s_matViewProjTransposed);

		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
		// CRITICAL: Force set rigid vertex declaration (D3DX Effect may have changed state)
		STATEMANAGER.SetVertexDeclarationForce(m_pModel->IsMultiTexCoord() ?
			MODELSHADER.GetRigidVertexDeclTex2() : MODELSHADER.GetRigidVertexDecl());
		STATEMANAGER.SetFVF(0);  // Invalidate FVF cache

		RenderMeshNodeListWithShader(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		bRigidRendered = true;

		MODELSHADER.EndRendering();
	}

	// CPU fallback for RIGID if shader failed
	if (!bRigidRendered && lpd3dRigidPNTVtxBuf)
	{
		// Clear vertex declaration for CPU fallback
		STATEMANAGER.SetVertexDeclaration(NULL);
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
		STATEMANAGER.SetFVF(ms_pntVS);
		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
		RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
	}
}

// Split rendering for batch optimization - render only skinned (DEFORM) meshes
void CGrannyModelInstance::RenderSkinnedMeshesOnly()
{
	if (IsEmpty())
		return;

	// Skip rigid-only models (they have no skinned meshes)
	if (!m_pModel->HasSkinnedVertexBuffer())
		return;

	// GPU skinning not available - skip (will be handled by RenderRigidMeshesOnly fallback)
	if (!MODELSHADER.IsGPUSkinningAvailable())
		return;

	// Per-frame setup - only done once per frame using frame ID caching
	if (s_dwLastSetupFrameID != MODELSHADER.GetFrameID())
	{
		s_dwLastSetupFrameID = MODELSHADER.GetFrameID();

		D3DXMATRIX matViewProj;
		D3DXMatrixMultiply(&matViewProj, &ms_matView, &ms_matProj);
		D3DXMatrixTranspose(&s_matViewProjTransposed, &matViewProj);

		LPDIRECT3DDEVICE9 pDevice = STATEMANAGER.GetDevice();
		D3DLIGHT9 light;
		D3DMATERIAL9 material;

		bool bLightValid = (pDevice && SUCCEEDED(pDevice->GetLight(0, &light)));
		if (bLightValid)
		{
			float fDirLenSq = light.Direction.x * light.Direction.x +
			                  light.Direction.y * light.Direction.y +
			                  light.Direction.z * light.Direction.z;
			float fColorSum = light.Diffuse.r + light.Diffuse.g + light.Diffuse.b;
			if (fDirLenSq < 0.001f || fColorSum < 0.001f)
				bLightValid = false;
		}
		if (bLightValid)
		{
			MODELSHADER.SetLightDirection(D3DXVECTOR3(light.Direction.x, light.Direction.y, light.Direction.z));
			MODELSHADER.SetLightColor(D3DXVECTOR4(light.Diffuse.r, light.Diffuse.g, light.Diffuse.b, light.Diffuse.a));
		}
		else
		{
			MODELSHADER.SetLightDirection(D3DXVECTOR3(0.5f, 1.0f, 0.5f));
			MODELSHADER.SetLightColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		}

		bool bMaterialValid = (pDevice && SUCCEEDED(pDevice->GetMaterial(&material)));
		if (bMaterialValid)
		{
			float fDiffuseSum = material.Diffuse.r + material.Diffuse.g + material.Diffuse.b;
			float fAmbientSum = material.Ambient.r + material.Ambient.g + material.Ambient.b;
			if (fDiffuseSum < 0.001f && fAmbientSum < 0.001f)
				bMaterialValid = false;
		}
		if (bMaterialValid)
		{
			MODELSHADER.SetMaterialAmbient(GetModelShaderAmbient(light, bLightValid, material));
			MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(material.Diffuse.r, material.Diffuse.g, material.Diffuse.b, material.Diffuse.a));
		}
		else
		{
			MODELSHADER.SetMaterialAmbient(D3DXVECTOR4(0.3f, 0.3f, 0.3f, 1.0f));
			MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		}

		MODELSHADER.SetAlpha(1.0f);
		MODELSHADER.SetDiffuseColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		MODELSHADER.UpdatePerFrameConstants(ms_matView);
		MODELSHADER.SetDebugMode(false);

		STATEMANAGER.SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
	}

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	if (!lpd3dIdxBuf)
		return;

	// Render only DEFORM (skinned) meshes
	LPDIRECT3DVERTEXBUFFER8 lpd3dSkinnedVtxBuf = m_pModel->GetSkinnedD3DVertexBuffer();

	if (lpd3dSkinnedVtxBuf && MODELSHADER.BeginSkinnedRendering())
	{
		MODELSHADER.SetViewProjectionMatrix(s_matViewProjTransposed);
		STATEMANAGER.SetStreamSource(0, lpd3dSkinnedVtxBuf, MODELSHADER.GetSkinnedVertexSize());
		STATEMANAGER.SetVertexDeclarationForce(MODELSHADER.GetSkinnedVertexDecl());
		STATEMANAGER.SetFVF(0);

		RenderMeshNodeListWithShader(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		s_dwGPURenderCount++;

		// NOTE: Don't call EndRendering here - let batch mode keep technique open
		MODELSHADER.EndRendering();
	}
}

// Split rendering for batch optimization - render only rigid meshes
void CGrannyModelInstance::RenderRigidMeshesOnly()
{
	if (IsEmpty())
		return;

	// Per-frame setup (same as RenderSkinnedMeshesOnly, cached)
	if (s_dwLastSetupFrameID != MODELSHADER.GetFrameID())
	{
		s_dwLastSetupFrameID = MODELSHADER.GetFrameID();

		D3DXMATRIX matViewProj;
		D3DXMatrixMultiply(&matViewProj, &ms_matView, &ms_matProj);
		D3DXMatrixTranspose(&s_matViewProjTransposed, &matViewProj);

		LPDIRECT3DDEVICE9 pDevice = STATEMANAGER.GetDevice();
		D3DLIGHT9 light;
		D3DMATERIAL9 material;

		bool bLightValid = (pDevice && SUCCEEDED(pDevice->GetLight(0, &light)));
		if (bLightValid)
		{
			float fDirLenSq = light.Direction.x * light.Direction.x +
			                  light.Direction.y * light.Direction.y +
			                  light.Direction.z * light.Direction.z;
			float fColorSum = light.Diffuse.r + light.Diffuse.g + light.Diffuse.b;
			if (fDirLenSq < 0.001f || fColorSum < 0.001f)
				bLightValid = false;
		}
		if (bLightValid)
		{
			MODELSHADER.SetLightDirection(D3DXVECTOR3(light.Direction.x, light.Direction.y, light.Direction.z));
			MODELSHADER.SetLightColor(D3DXVECTOR4(light.Diffuse.r, light.Diffuse.g, light.Diffuse.b, light.Diffuse.a));
		}
		else
		{
			MODELSHADER.SetLightDirection(D3DXVECTOR3(0.5f, 1.0f, 0.5f));
			MODELSHADER.SetLightColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		}

		bool bMaterialValid = (pDevice && SUCCEEDED(pDevice->GetMaterial(&material)));
		if (bMaterialValid)
		{
			float fDiffuseSum = material.Diffuse.r + material.Diffuse.g + material.Diffuse.b;
			float fAmbientSum = material.Ambient.r + material.Ambient.g + material.Ambient.b;
			if (fDiffuseSum < 0.001f && fAmbientSum < 0.001f)
				bMaterialValid = false;
		}
		if (bMaterialValid)
		{
			MODELSHADER.SetMaterialAmbient(GetModelShaderAmbient(light, bLightValid, material));
			MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(material.Diffuse.r, material.Diffuse.g, material.Diffuse.b, material.Diffuse.a));
		}
		else
		{
			MODELSHADER.SetMaterialAmbient(D3DXVECTOR4(0.3f, 0.3f, 0.3f, 1.0f));
			MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		}

		MODELSHADER.SetAlpha(1.0f);
		MODELSHADER.SetDiffuseColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		MODELSHADER.UpdatePerFrameConstants(ms_matView);
		MODELSHADER.SetDebugMode(false);

		STATEMANAGER.SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
	}

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();

	if (!lpd3dIdxBuf || !lpd3dRigidPNTVtxBuf)
		return;

	// GPU rigid rendering
	if (MODELSHADER.IsGPUSkinningAvailable())
	{
		bool bIsMultiTex = m_pModel->IsMultiTexCoord();
		bool bBeginRigidOK = bIsMultiTex ?
			MODELSHADER.BeginRigidRenderingTex2() : MODELSHADER.BeginRigidRendering();

		if (bBeginRigidOK)
		{
			MODELSHADER.SetViewProjectionMatrix(s_matViewProjTransposed);
			STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
			// CRITICAL: Force set rigid vertex declaration (D3DX Effect may have changed state)
			STATEMANAGER.SetVertexDeclarationForce(bIsMultiTex ?
				MODELSHADER.GetRigidVertexDeclTex2() : MODELSHADER.GetRigidVertexDecl());
			STATEMANAGER.SetFVF(0);  // Invalidate FVF cache

			RenderMeshNodeListWithShader(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			s_dwGPURenderCount++;

			MODELSHADER.EndRendering();
			return;
		}
	}

	// CPU fallback for rigid meshes
	STATEMANAGER.SetVertexDeclaration(NULL);
	STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
	STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
	STATEMANAGER.SetFVF(ms_pntVS);
	STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
	RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
}

// Blend split rendering - skinned only
void CGrannyModelInstance::BlendRenderSkinnedMeshesOnly()
{
	if (IsEmpty())
		return;

	if (!m_pModel->HasSkinnedVertexBuffer())
		return;

	if (!MODELSHADER.IsGPUSkinningAvailable())
		return;

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	if (!lpd3dIdxBuf)
		return;

	LPDIRECT3DVERTEXBUFFER8 lpd3dSkinnedVtxBuf = m_pModel->GetSkinnedD3DVertexBuffer();

	if (lpd3dSkinnedVtxBuf && MODELSHADER.BeginBlendRendering())
	{
		MODELSHADER.SetViewProjectionMatrix(s_matViewProjTransposed);
		STATEMANAGER.SetStreamSource(0, lpd3dSkinnedVtxBuf, MODELSHADER.GetSkinnedVertexSize());
		STATEMANAGER.SetVertexDeclarationForce(MODELSHADER.GetSkinnedVertexDecl());
		STATEMANAGER.SetFVF(0);

		RenderMeshNodeListWithShader(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
		s_dwGPUBlendCount++;

		MODELSHADER.EndRendering();
	}
}

// Blend split rendering - rigid only
void CGrannyModelInstance::BlendRenderRigidMeshesOnly()
{
	if (IsEmpty())
		return;

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();

	if (!lpd3dIdxBuf || !lpd3dRigidPNTVtxBuf)
		return;

	if (MODELSHADER.IsGPUSkinningAvailable())
	{
		bool bIsMultiTex = m_pModel->IsMultiTexCoord();
		bool bBeginOK = bIsMultiTex ?
			MODELSHADER.BeginRigidRenderingTex2() : MODELSHADER.BeginRigidRendering();

		if (bBeginOK)
		{
			MODELSHADER.SetViewProjectionMatrix(s_matViewProjTransposed);
			STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
			// CRITICAL: Force set rigid vertex declaration (D3DX Effect may have changed state)
			STATEMANAGER.SetVertexDeclarationForce(bIsMultiTex ?
				MODELSHADER.GetRigidVertexDeclTex2() : MODELSHADER.GetRigidVertexDecl());
			STATEMANAGER.SetFVF(0);  // Invalidate FVF cache

			RenderMeshNodeListWithShader(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
			s_dwGPUBlendCount++;

			MODELSHADER.EndRendering();
			return;
		}
	}

	// CPU fallback
	STATEMANAGER.SetVertexDeclaration(NULL);
	STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
	STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
	STATEMANAGER.SetFVF(ms_pntVS);
	STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
	RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
}

void CGrannyModelInstance::BlendRenderWithOneTexture_GPU()
{
	if (IsEmpty())
		return;

	// Handle rigid-only models (weapons, objects)
	if (!m_pModel->HasSkinnedVertexBuffer())
	{
		LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();

		// GPU rigid blend rendering
		if (MODELSHADER.IsGPUSkinningAvailable() && lpd3dRigidPNTVtxBuf)
		{
			// ViewProj matrix setup (cached per frame)
			if (s_dwLastSetupFrameID != MODELSHADER.GetFrameID())
			{
				s_dwLastSetupFrameID = MODELSHADER.GetFrameID();
				D3DXMATRIX matViewProj;
				D3DXMatrixMultiply(&matViewProj, &ms_matView, &ms_matProj);
				D3DXMatrixTranspose(&s_matViewProjTransposed, &matViewProj);
			}

			// IMPORTANT: Read lighting/material state for EACH rigid-only model
			LPDIRECT3DDEVICE9 pDevice = STATEMANAGER.GetDevice();
			D3DLIGHT9 light;
			D3DMATERIAL9 material;

			bool bLightValid = (pDevice && SUCCEEDED(pDevice->GetLight(0, &light)));
			// Additional validation: ensure light data is not uninitialized zeros
			if (bLightValid)
			{
				float fDirLenSq = light.Direction.x * light.Direction.x +
				                  light.Direction.y * light.Direction.y +
				                  light.Direction.z * light.Direction.z;
				float fColorSum = light.Diffuse.r + light.Diffuse.g + light.Diffuse.b;
				if (fDirLenSq < 0.001f || fColorSum < 0.001f)
					bLightValid = false;
			}
			if (bLightValid)
			{
				MODELSHADER.SetLightDirection(D3DXVECTOR3(light.Direction.x, light.Direction.y, light.Direction.z));
				MODELSHADER.SetLightColor(D3DXVECTOR4(light.Diffuse.r, light.Diffuse.g, light.Diffuse.b, light.Diffuse.a));
			}
			else
			{
				MODELSHADER.SetLightDirection(D3DXVECTOR3(0.5f, 1.0f, 0.5f));
				MODELSHADER.SetLightColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
			}

			// Read current D3D material for this model
			bool bMaterialValid = (pDevice && SUCCEEDED(pDevice->GetMaterial(&material)));
			// Validate material data is not all zeros
			if (bMaterialValid)
			{
				float fDiffuseSum = material.Diffuse.r + material.Diffuse.g + material.Diffuse.b;
				float fAmbientSum = material.Ambient.r + material.Ambient.g + material.Ambient.b;
				if (fDiffuseSum < 0.001f && fAmbientSum < 0.001f)
					bMaterialValid = false;
			}
			if (bMaterialValid)
			{
				MODELSHADER.SetMaterialAmbient(GetModelShaderAmbient(light, bLightValid, material));
				MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(material.Diffuse.r, material.Diffuse.g, material.Diffuse.b, material.Diffuse.a));
			}
			else
			{
				MODELSHADER.SetMaterialAmbient(D3DXVECTOR4(0.3f, 0.3f, 0.3f, 1.0f));
				MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
			}

			MODELSHADER.SetAlpha(1.0f);
			MODELSHADER.SetDiffuseColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
			MODELSHADER.UpdatePerFrameConstants(ms_matView);
			MODELSHADER.SetDebugMode(false);

			// GPU render rigid-only blend model
			bool bIsMultiTex = m_pModel->IsMultiTexCoord();
			if (MODELSHADER.BeginRigidBlendRendering())
			{
				MODELSHADER.SetViewProjectionMatrix(s_matViewProjTransposed);

				// For rigid-only models (weapons, objects), read the current D3DTS_WORLD transform
				// The attachment system sets this before calling render
				D3DXMATRIX matWorld;
				if (pDevice)
					pDevice->GetTransform(D3DTS_WORLD, &matWorld);
				else
					D3DXMatrixIdentity(&matWorld);

				STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
				// CRITICAL: Force set rigid vertex declaration (D3DX Effect may have changed state)
				STATEMANAGER.SetVertexDeclarationForce(bIsMultiTex ?
					MODELSHADER.GetRigidVertexDeclTex2() : MODELSHADER.GetRigidVertexDecl());
				STATEMANAGER.SetFVF(0);  // Invalidate FVF cache

				// Render each rigid mesh with its proper world transform
				const CGrannyModel::TMeshNode* pMeshNode = m_pModel->GetMeshNodeList(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
				LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();

				while (pMeshNode)
				{
					const CGrannyMesh* pMesh = pMeshNode->pMesh;
					int vtxMeshBasePos = pMesh->GetVertexBasePosition();

					STATEMANAGER.SetIndices(lpd3dIdxBuf, vtxMeshBasePos);

					// Use m_meshMatrices if available, otherwise use D3DTS_WORLD
					if (m_meshMatrices)
						MODELSHADER.SetWorldMatrix(m_meshMatrices[pMeshNode->iMesh]);
					else
						MODELSHADER.SetWorldMatrix(matWorld);

					const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(CGrannyMaterial::TYPE_BLEND_PNT);
					while (pTriGroupNode)
					{
						CGrannyMaterial& rkMtrl = m_kMtrlPal.GetMaterialRef(pTriGroupNode->mtrlIndex);
						MODELSHADER.SetDiffuseTexture((LPDIRECT3DTEXTURE9)rkMtrl.GetD3DTexture(0));
						MODELSHADER.CommitChanges();
						STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, m_pModel->GetVertexCount(), pTriGroupNode->idxPos, pTriGroupNode->triCount);
						pTriGroupNode = pTriGroupNode->pNextTriGroupNode;
					}
					pMeshNode = pMeshNode->pNextMeshNode;
				}
				s_dwGPUBlendCount++;
				MODELSHADER.EndRendering();
				return;
			}
		}

		// CPU fallback for rigid-only blend models
		s_dwCPUBlendCount++;
		STATEMANAGER.SetVertexDeclaration(NULL);
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
		LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
		STATEMANAGER.SetFVF(ms_pntVS);

		if (lpd3dDeformPNTVtxBuf)
		{
			STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
		}
		if (lpd3dRigidPNTVtxBuf)
		{
			STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
		}
		return;
	}

	// GPU skinning not available - fallback to CPU
	if (!MODELSHADER.IsGPUSkinningAvailable())
	{
		s_dwCPUBlendCount++;
		STATEMANAGER.SetVertexDeclaration(NULL);
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
		LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
		LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();
		STATEMANAGER.SetFVF(ms_pntVS);

		if (lpd3dDeformPNTVtxBuf)
		{
			STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
		}
		if (lpd3dRigidPNTVtxBuf)
		{
			STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
		}
		return;
	}

	// Increment GPU blend counter
	s_dwGPUBlendCount++;

	// Per-frame setup - reuses the same cached data as RenderWithOneTexture_GPU
	if (s_dwLastSetupFrameID != MODELSHADER.GetFrameID())
	{
		s_dwLastSetupFrameID = MODELSHADER.GetFrameID();

		// Calculate ViewProj matrix once per frame
		D3DXMATRIX matViewProj;
		D3DXMatrixMultiply(&matViewProj, &ms_matView, &ms_matProj);
		D3DXMatrixTranspose(&s_matViewProjTransposed, &matViewProj);

		// Get lighting from D3D state (once per frame)
		LPDIRECT3DDEVICE9 pDevice = STATEMANAGER.GetDevice();
		D3DLIGHT9 light;
		D3DMATERIAL9 material;

		bool bLightValid = (pDevice && SUCCEEDED(pDevice->GetLight(0, &light)));
		// Additional validation: ensure light data is not uninitialized zeros
		if (bLightValid)
		{
			float fDirLenSq = light.Direction.x * light.Direction.x +
			                  light.Direction.y * light.Direction.y +
			                  light.Direction.z * light.Direction.z;
			float fColorSum = light.Diffuse.r + light.Diffuse.g + light.Diffuse.b;
			if (fDirLenSq < 0.001f || fColorSum < 0.001f)
				bLightValid = false;
		}
		if (bLightValid)
		{
			MODELSHADER.SetLightDirection(D3DXVECTOR3(light.Direction.x, light.Direction.y, light.Direction.z));
			MODELSHADER.SetLightColor(D3DXVECTOR4(light.Diffuse.r, light.Diffuse.g, light.Diffuse.b, light.Diffuse.a));
		}
		else
		{
			MODELSHADER.SetLightDirection(D3DXVECTOR3(0.5f, 1.0f, 0.5f));
			MODELSHADER.SetLightColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		}

		// Get material from D3D state
		bool bMaterialValid = (pDevice && SUCCEEDED(pDevice->GetMaterial(&material)));
		// Validate material data is not all zeros
		if (bMaterialValid)
		{
			float fDiffuseSum = material.Diffuse.r + material.Diffuse.g + material.Diffuse.b;
			float fAmbientSum = material.Ambient.r + material.Ambient.g + material.Ambient.b;
			if (fDiffuseSum < 0.001f && fAmbientSum < 0.001f)
				bMaterialValid = false;
		}
		if (bMaterialValid)
		{
			MODELSHADER.SetMaterialAmbient(GetModelShaderAmbient(light, bLightValid, material));
			MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(material.Diffuse.r, material.Diffuse.g, material.Diffuse.b, material.Diffuse.a));
		}
		else
		{
			MODELSHADER.SetMaterialAmbient(D3DXVECTOR4(0.3f, 0.3f, 0.3f, 1.0f));
			MODELSHADER.SetMaterialDiffuse(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		}

		MODELSHADER.SetAlpha(1.0f);
		MODELSHADER.SetDiffuseColor(D3DXVECTOR4(1.0f, 1.0f, 1.0f, 1.0f));
		MODELSHADER.UpdatePerFrameConstants(ms_matView);
		MODELSHADER.SetDebugMode(false);
	}

	LPDIRECT3DVERTEXBUFFER8 lpd3dSkinnedVtxBuf = m_pModel->GetSkinnedD3DVertexBuffer();
	LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();

	bool bSkinnedBlendRendered = false;
	bool bRigidBlendRendered = false;

	// Render skinned blend meshes
	if (lpd3dSkinnedVtxBuf && MODELSHADER.BeginBlendRendering())
	{
		MODELSHADER.SetViewProjectionMatrix(s_matViewProjTransposed);
		STATEMANAGER.SetStreamSource(0, lpd3dSkinnedVtxBuf, MODELSHADER.GetSkinnedVertexSize());
		STATEMANAGER.SetVertexDeclarationForce(MODELSHADER.GetSkinnedVertexDecl());
		STATEMANAGER.SetFVF(0);  // Invalidate FVF cache
		RenderMeshNodeListWithShader(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
		bSkinnedBlendRendered = true;
		MODELSHADER.EndRendering();
	}

	// Render rigid blend meshes with separate technique (uses RigidVS instead of SkinnedVS)
	if (lpd3dRigidPNTVtxBuf && MODELSHADER.BeginRigidBlendRendering())
	{
		MODELSHADER.SetViewProjectionMatrix(s_matViewProjTransposed);
		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
		// CRITICAL: Force set rigid vertex declaration (D3DX Effect may have changed state)
		STATEMANAGER.SetVertexDeclarationForce(m_pModel->IsMultiTexCoord() ?
			MODELSHADER.GetRigidVertexDeclTex2() : MODELSHADER.GetRigidVertexDecl());
		STATEMANAGER.SetFVF(0);  // Invalidate FVF cache
		RenderMeshNodeListWithShader(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
		bRigidBlendRendered = true;
		MODELSHADER.EndRendering();
	}

	// Fallback to CPU rendering for any failed GPU paths
	if (!bSkinnedBlendRendered && lpd3dDeformPNTVtxBuf)
	{
		STATEMANAGER.SetVertexDeclaration(NULL);
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
		STATEMANAGER.SetFVF(ms_pntVS);
		STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
		RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
	}
	if (!bRigidBlendRendered && lpd3dRigidPNTVtxBuf)
	{
		STATEMANAGER.SetVertexDeclaration(NULL);
		STATEMANAGER.SetVertexShader((LPDIRECT3DVERTEXSHADER9)NULL);
		STATEMANAGER.SetPixelShader((LPDIRECT3DPIXELSHADER9)NULL);
		STATEMANAGER.SetFVF(ms_pntVS);
		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
		RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
	}
}

void CGrannyModelInstance::RenderMeshNodeListWithShader(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType)
{
	assert(m_pModel != NULL);

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	assert(lpd3dIdxBuf != NULL);

	const CGrannyModel::TMeshNode* pMeshNode = m_pModel->GetMeshNodeList(eMeshType, eMtrlType);

	while (pMeshNode)
	{
		const CGrannyMesh* pMesh = pMeshNode->pMesh;
		int iMesh = pMeshNode->iMesh;
		int vtxMeshBasePos = pMesh->GetVertexBasePosition();

		STATEMANAGER.SetIndices(lpd3dIdxBuf, vtxMeshBasePos);

		// Increment mesh type counters
		if (eMeshType == CGrannyMesh::TYPE_RIGID)
			s_dwRigidMeshCount++;
		else
			s_dwSkinnedMeshCount++;

		if (eMeshType == CGrannyMesh::TYPE_RIGID)
		{
			// For RIGID meshes, set the world matrix (ObjToWorld)
			if (m_meshMatrices)
			{
				MODELSHADER.SetWorldMatrix(m_meshMatrices[iMesh]);
			}
			else
			{
				D3DXMATRIX matIdentity;
				D3DXMatrixIdentity(&matIdentity);
				MODELSHADER.SetWorldMatrix(matIdentity);
			}
		}
		else if (eMeshType == CGrannyMesh::TYPE_DEFORM)
		{
			// For DEFORM meshes, use PRE-COMPUTED bone matrices from UpdateWorldMatrices
			auto it = m_meshToMatrices.find(iMesh);

			if (it != m_meshToMatrices.end() && !it->second.empty() &&
				iMesh < (int)m_vct_pgrnMeshBinding.size() && m_vct_pgrnMeshBinding[iMesh])
			{
				granny_mesh_binding* pMeshBinding = m_vct_pgrnMeshBinding[iMesh];
				int numMeshBones = GrannyGetMeshBindingBoneCount(pMeshBinding);

				MODELSHADER.SetBoneMatrices(it->second.data(), numMeshBones);
				s_dwBonesProcessed += numMeshBones;
			}
			else
			{
				// Skip this mesh - will fall back to CPU
				pMeshNode = pMeshNode->pNextMeshNode;
				continue;
			}
		}

		const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(eMtrlType);
		int vtxCount = pMesh->GetVertexCount();

		while (pTriGroupNode)
		{
			ms_faceCount += pTriGroupNode->triCount;

			CGrannyMaterial& rkMtrl = m_kMtrlPal.GetMaterialRef(pTriGroupNode->mtrlIndex);

			// Handle two-sided materials (face/head meshes)
			DWORD dwPrevCullMode = 0;
			bool bTwoSided = rkMtrl.IsTwoSided();
			if (bTwoSided)
			{
				dwPrevCullMode = STATEMANAGER.GetRenderState(D3DRS_CULLMODE);
				STATEMANAGER.SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
			}

			// Set texture through shader effect
			LPDIRECT3DTEXTURE8 pTexture = rkMtrl.GetD3DTexture(0);
			MODELSHADER.SetDiffuseTexture((LPDIRECT3DTEXTURE9)pTexture);

			// Set specular parameters if material has specular enabled
			if (rkMtrl.IsSpecularEnable())
			{
				CGraphicImageInstance* pSphereMap = CGrannyMaterial::GetSphereMapInstance(rkMtrl.GetSphereMapIndex());
				if (pSphereMap && pSphereMap->GetTexturePointer())
				{
					MODELSHADER.SetSpecularTexture((LPDIRECT3DTEXTURE9)pSphereMap->GetTexturePointer()->GetD3DTexture());
					MODELSHADER.SetSpecularMatrix(CGrannyMaterial::GetSpecularMatrix());
					MODELSHADER.SetSpecularPower(rkMtrl.GetSpecularPower());
					MODELSHADER.SetSpecularEnable(true);
				}
				else
				{
					MODELSHADER.SetSpecularEnable(false);
				}
			}
			else
			{
				MODELSHADER.SetSpecularEnable(false);
			}

			MODELSHADER.CommitChanges();
			STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, vtxCount, pTriGroupNode->idxPos, pTriGroupNode->triCount, vtxMeshBasePos);

			// Restore cull mode if it was changed
			if (bTwoSided)
			{
				STATEMANAGER.SetRenderState(D3DRS_CULLMODE, dwPrevCullMode);
			}

			// Note: Specular state is handled by dirty flag caching in GrpShaderConstant
			// No need to reset - next material will set appropriate state

			pTriGroupNode = pTriGroupNode->pNextTriGroupNode;
		}

		pMeshNode = pMeshNode->pNextMeshNode;
	}
}

void CGrannyModelInstance::RenderWithoutTexture_GPU()
{
	if (IsEmpty())
		return;

	if (!MODELSHADER.IsGPUSkinningAvailable())
		return;

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	if (!lpd3dIdxBuf)
		return;

	// The fixed-function shadow renderer updates D3DTS_VIEW/D3DTS_PROJECTION,
	// but D3DX effects do not inherit those transforms.  Upload the current
	// light view-projection matrix before starting the shadow technique.
	D3DXMATRIX matLightView;
	D3DXMATRIX matLightProj;
	D3DXMATRIX matLightViewProj;
	D3DXMATRIX matLightViewProjTransposed;
	STATEMANAGER.GetTransform(D3DTS_VIEW, &matLightView);
	STATEMANAGER.GetTransform(D3DTS_PROJECTION, &matLightProj);
	D3DXMatrixMultiply(&matLightViewProj, &matLightView, &matLightProj);
	D3DXMatrixTranspose(&matLightViewProjTransposed, &matLightViewProj);
	MODELSHADER.SetViewProjectionMatrix(matLightViewProjTransposed);

	// Setting the pass index tells the shader to use the shadow pass (P1).
	MODELSHADER.SetPassIndex(MODEL_SHADER_PASS_SHADOW);

	// Check if this is a skinned model
	bool bHasSkinned = m_pModel->HasSkinnedVertexBuffer();

	// Render DEFORM (skinned) meshes with GPU
	if (bHasSkinned)
	{
		LPDIRECT3DVERTEXBUFFER8 lpd3dSkinnedVtxBuf = m_pModel->GetSkinnedD3DVertexBuffer();
		if (lpd3dSkinnedVtxBuf && MODELSHADER.BeginSkinnedRendering())
		{
			STATEMANAGER.SetStreamSource(0, lpd3dSkinnedVtxBuf, MODELSHADER.GetSkinnedVertexSize());
			STATEMANAGER.SetVertexDeclarationForce(MODELSHADER.GetSkinnedVertexDecl());
			STATEMANAGER.SetFVF(0);

			// Render skinned meshes for shadow (no texture needed)
			RenderMeshNodeListWithShaderNoTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			RenderMeshNodeListWithShaderNoTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);

			MODELSHADER.EndRendering();
		}
	}

	// Render RIGID meshes - use appropriate vertex declaration based on model format (N2 approach)
	// This handles both rigid parts of skinned models AND rigid-only models (weapons)
	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();
	bool bIsMultiTex = m_pModel->IsMultiTexCoord();
	bool bBeginRigidOK = lpd3dRigidPNTVtxBuf && (bIsMultiTex ?
		MODELSHADER.BeginRigidRenderingTex2() : MODELSHADER.BeginRigidRendering());

	if (bBeginRigidOK)
	{
		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, m_pModel->GetRigidVertexStride());
		// CRITICAL: Force set rigid vertex declaration (D3DX Effect may have changed state)
		STATEMANAGER.SetVertexDeclarationForce(bIsMultiTex ?
			MODELSHADER.GetRigidVertexDeclTex2() : MODELSHADER.GetRigidVertexDecl());
		STATEMANAGER.SetFVF(0);  // Invalidate FVF cache

		// For rigid-only models, set identity world matrix
		if (!bHasSkinned)
		{
			D3DXMATRIX matWorld;
			D3DXMatrixIdentity(&matWorld);
			MODELSHADER.SetWorldMatrix(matWorld);
		}

		RenderMeshNodeListWithShaderNoTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		RenderMeshNodeListWithShaderNoTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);

		MODELSHADER.EndRendering();
	}

	// Reset pass index back to diffuse for subsequent renders
	MODELSHADER.SetPassIndex(MODEL_SHADER_PASS_DIFFUSE);
}

void CGrannyModelInstance::RenderMeshNodeListWithShaderNoTexture(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType)
{
	assert(m_pModel != NULL);

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	assert(lpd3dIdxBuf != NULL);

	const CGrannyModel::TMeshNode* pMeshNode = m_pModel->GetMeshNodeList(eMeshType, eMtrlType);

	while (pMeshNode)
	{
		const CGrannyMesh* pMesh = pMeshNode->pMesh;
		int iMesh = pMeshNode->iMesh;
		int vtxMeshBasePos = pMesh->GetVertexBasePosition();

		STATEMANAGER.SetIndices(lpd3dIdxBuf, vtxMeshBasePos);

		if (eMeshType == CGrannyMesh::TYPE_RIGID)
		{
			if (m_meshMatrices)
				MODELSHADER.SetWorldMatrix(m_meshMatrices[iMesh]);
		}
		else if (eMeshType == CGrannyMesh::TYPE_DEFORM)
		{
			auto it = m_meshToMatrices.find(iMesh);
			if (it != m_meshToMatrices.end() && !it->second.empty() &&
				iMesh < (int)m_vct_pgrnMeshBinding.size() && m_vct_pgrnMeshBinding[iMesh])
			{
				granny_mesh_binding* pMeshBinding = m_vct_pgrnMeshBinding[iMesh];
				int numMeshBones = GrannyGetMeshBindingBoneCount(pMeshBinding);
				MODELSHADER.SetBoneMatrices(it->second.data(), numMeshBones);
			}
			else
			{
				pMeshNode = pMeshNode->pNextMeshNode;
				continue;
			}
		}

		const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(eMtrlType);
		int vtxCount = pMesh->GetVertexCount();

		while (pTriGroupNode)
		{
			ms_faceCount += pTriGroupNode->triCount;
			MODELSHADER.CommitChanges();
			STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, vtxCount, pTriGroupNode->idxPos, pTriGroupNode->triCount, vtxMeshBasePos);
			pTriGroupNode = pTriGroupNode->pNextTriGroupNode;
		}

		pMeshNode = pMeshNode->pNextMeshNode;
	}
}
#endif // ENABLE_GPU_SKINNING

// With One Texture
void CGrannyModelInstance::RenderWithOneTexture()
{
	if (IsEmpty())
		return;

#ifdef ENABLE_GPU_SKINNING
	if (MODELSHADER.IsGPUSkinningAvailable())
	{
		// Use full GPU path for skinned models (has all the lighting/material setup)
		bool bHasSkinnedVB = m_pModel && m_pModel->HasSkinnedVertexBuffer();
		if (bHasSkinnedVB && CanUseGPUSkinning())
		{
			RenderWithOneTexture_GPU();
			return;
		}

	}
#endif

#ifdef ENABLE_GPU_SKINNING
	if (MODELSHADER.IsGPUSkinningAvailable() && MODELSHADER.IsInBatchMode() && MODELSHADER.GetRenderMode() != CGrannyModelShader::RENDER_NONE)
		MODELSHADER.ForceEndTechnique();
#endif


#ifdef _TEST
	Granny_RenderBoxBones(GrannyGetSourceSkeleton(m_pgrnModelInstance), m_pgrnWorldPose, TEST_matWorld);
	if (GetAsyncKeyState('P'))
		Tracef("render %x", m_pgrnModelInstance);
	return;
#endif

#ifdef DIRECTX9
	STATEMANAGER.SetFVF(ms_pntVS);
#else
	STATEMANAGER.SetVertexShader(ms_pntVS);
#endif

	// WORK
	LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
	// END_OF_WORK

	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();


	if (lpd3dDeformPNTVtxBuf)

	{

		{
			STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		}
	}
	if (lpd3dRigidPNTVtxBuf)
	{
		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, sizeof(TPNTVertex));
		RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
	}
}

void CGrannyModelInstance::BlendRenderWithOneTexture()
{
	if (IsEmpty())
		return;

#ifdef ENABLE_GPU_SKINNING
	if (MODELSHADER.IsGPUSkinningAvailable())
	{
		// Use full GPU path for skinned models
		bool bHasSkinnedVB = m_pModel && m_pModel->HasSkinnedVertexBuffer();
		if (bHasSkinnedVB && CanUseGPUSkinning())
		{
			BlendRenderWithOneTexture_GPU();
			return;
		}

	}
#endif

#ifdef ENABLE_GPU_SKINNING
	if (MODELSHADER.IsGPUSkinningAvailable() && MODELSHADER.IsInBatchMode() && MODELSHADER.GetRenderMode() != CGrannyModelShader::RENDER_NONE)
		MODELSHADER.ForceEndTechnique();
#endif

	// WORK
	LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
	// END_OF_WORK
	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();

#ifdef DIRECTX9
	STATEMANAGER.SetFVF(ms_pntVS);
#else
	STATEMANAGER.SetVertexShader(ms_pntVS);
#endif


	if (lpd3dDeformPNTVtxBuf)

	{

		{
			STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
		}
	}

	if (lpd3dRigidPNTVtxBuf)
	{
		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, sizeof(TPNTVertex));
		RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
	}
}

// With Two Texture
void CGrannyModelInstance::RenderWithTwoTexture()
{
	if (IsEmpty())
		return;


#ifdef ENABLE_GPU_SKINNING
	// CRITICAL: If in batch mode, we must end the shader technique before CPU rendering
	if (MODELSHADER.IsGPUSkinningAvailable() && MODELSHADER.IsInBatchMode() && MODELSHADER.GetRenderMode() != CGrannyModelShader::RENDER_NONE)
	{
		MODELSHADER.ForceEndTechnique();
	}
#endif

#ifdef DIRECTX9
	STATEMANAGER.SetFVF(ms_pntVS);
#else
	STATEMANAGER.SetVertexShader(ms_pntVS);
#endif

	// WORK
	LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
	// END_OF_WORK
	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();


	if (lpd3dDeformPNTVtxBuf)

	{

		{
			STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
			RenderMeshNodeListWithTwoTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		}
	}
	if (lpd3dRigidPNTVtxBuf)
	{
		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, sizeof(TPNTVertex));
		RenderMeshNodeListWithTwoTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
	}
}

void CGrannyModelInstance::BlendRenderWithTwoTexture()
{
	if (IsEmpty())
		return;

#ifdef ENABLE_GPU_SKINNING
	// CRITICAL: If in batch mode, we must end the shader technique before CPU rendering
	if (MODELSHADER.IsGPUSkinningAvailable() && MODELSHADER.IsInBatchMode() && MODELSHADER.GetRenderMode() != CGrannyModelShader::RENDER_NONE)
	{
		MODELSHADER.ForceEndTechnique();
	}
#endif

	// WORK
	LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
	// END_OF_WORK
	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();

#ifdef DIRECTX9
	STATEMANAGER.SetFVF(ms_pntVS);
#else
	STATEMANAGER.SetVertexShader(ms_pntVS);
#endif


	if (lpd3dDeformPNTVtxBuf)

	{

		{
			STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
			RenderMeshNodeListWithTwoTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
		}
	}

	if (lpd3dRigidPNTVtxBuf)
	{
		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, sizeof(TPNTVertex));
		RenderMeshNodeListWithTwoTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
	}
}

void CGrannyModelInstance::RenderWithoutTexture()
{
	if (IsEmpty())
		return;

#ifdef ENABLE_GPU_SKINNING
	if (MODELSHADER.IsGPUSkinningAvailable())
	{
		// Use full GPU path for skinned models
		bool bHasSkinnedVB = m_pModel && m_pModel->HasSkinnedVertexBuffer();
		if (bHasSkinnedVB && CanUseGPUSkinning())
		{
			RenderWithoutTexture_GPU();
			return;
		}

	}
#endif

#ifdef ENABLE_GPU_SKINNING
	if (MODELSHADER.IsGPUSkinningAvailable() && MODELSHADER.IsInBatchMode() && MODELSHADER.GetRenderMode() != CGrannyModelShader::RENDER_NONE)
		MODELSHADER.ForceEndTechnique();
#endif

#ifdef DIRECTX9
	STATEMANAGER.SetFVF(ms_pntVS);
#else
	STATEMANAGER.SetVertexShader(ms_pntVS);
#endif
	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);

	// WORK
	LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = __GetDeformableD3DVertexBufferPtr();
	// END_OF_WORK
	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();

#ifdef ENABLE_GPU_SKINNING_DX9
	if (lpd3dDeformPNTVtxBuf || __IsGPUSkinningVertexBuffer())
#else
	if (lpd3dDeformPNTVtxBuf)
#endif
	{
#ifdef ENABLE_GPU_SKINNING_DX9
		bool isGPUSkinningRendered = false;
		if (__IsGPUSkinningVertexBuffer() && __BeginGPUSkinningRender())
		{
			STATEMANAGER.SetStreamSource(0, __GetGPUSkinningD3DVertexBufferPtr(), sizeof(TSkinnedVertex));
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
			__EndGPUSkinningRender();
			isGPUSkinningRendered = true;
		}

		if (!isGPUSkinningRendered && lpd3dDeformPNTVtxBuf && __UpdateGPUSkinningCPUFallbackVertices())
#endif
		{
			STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
		}
	}

	if (lpd3dRigidPNTVtxBuf)
	{
		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, sizeof(TPNTVertex));
		RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////
//// Render Mesh List
///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

// With One Texture
void CGrannyModelInstance::RenderMeshNodeListWithOneTexture(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType)
{
	assert(m_pModel != NULL);

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	assert(lpd3dIdxBuf != NULL);

	const CGrannyModel::TMeshNode * pMeshNode = m_pModel->GetMeshNodeList(eMeshType, eMtrlType);

#ifdef ENABLE_GR2_STATE_CACHE
	CGrannyMaterial* pAppliedMaterial = NULL;
#endif

	while (pMeshNode)
	{
		const CGrannyMesh * pMesh = pMeshNode->pMesh;
		int vtxMeshBasePos = pMesh->GetVertexBasePosition();

		STATEMANAGER.SetIndices(lpd3dIdxBuf, vtxMeshBasePos);
		STATEMANAGER.SetTransform(D3DTS_WORLD, &m_meshMatrices[pMeshNode->iMesh]);
#ifdef ENABLE_GPU_SKINNING_DX9
		if (eMeshType == CGrannyMesh::TYPE_DEFORM && __IsGPUSkinningVertexBuffer())
		{
			if (!__SetGPUSkinningVertexShaderConstants(pMeshNode->iMesh))
			{
				pMeshNode = pMeshNode->pNextMeshNode;
				continue;
			}
		}
#endif

		/////
		const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(eMtrlType);
		int vtxCount = pMesh->GetVertexCount();
		while (pTriGroupNode)
		{
			ms_faceCount += pTriGroupNode->triCount;

			CGrannyMaterial& rkMtrl=m_kMtrlPal.GetMaterialRef(pTriGroupNode->mtrlIndex);
#ifdef ENABLE_GR2_STATE_CACHE
			if (pAppliedMaterial != &rkMtrl)
			{
				if (pAppliedMaterial)
					pAppliedMaterial->RestoreRenderState();

				rkMtrl.ApplyRenderState();
				pAppliedMaterial = &rkMtrl;
			}
#else
			rkMtrl.ApplyRenderState();
#endif
#ifdef DIRECTX9
			STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, vtxCount, pTriGroupNode->idxPos, pTriGroupNode->triCount, vtxMeshBasePos);
#else
			STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, vtxCount, pTriGroupNode->idxPos, pTriGroupNode->triCount);
#endif
#ifndef ENABLE_GR2_STATE_CACHE
			rkMtrl.RestoreRenderState();
#endif

			pTriGroupNode = pTriGroupNode->pNextTriGroupNode;
		}
		/////

		pMeshNode = pMeshNode->pNextMeshNode;
	}

#ifdef ENABLE_GR2_STATE_CACHE
	if (pAppliedMaterial)
		pAppliedMaterial->RestoreRenderState();
#endif
}

// With Two Texture
void CGrannyModelInstance::RenderMeshNodeListWithTwoTexture(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType)
{
	assert(m_pModel != NULL);

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	assert(lpd3dIdxBuf != NULL);

	const CGrannyModel::TMeshNode * pMeshNode = m_pModel->GetMeshNodeList(eMeshType, eMtrlType);

#ifdef ENABLE_GR2_STATE_CACHE
	LPDIRECT3DTEXTURE8 lpd3dAppliedTexture0 = (LPDIRECT3DTEXTURE8) 0xFFFFFFFF;
	LPDIRECT3DTEXTURE8 lpd3dAppliedTexture1 = (LPDIRECT3DTEXTURE8) 0xFFFFFFFF;
#endif

	while (pMeshNode)
	{
		const CGrannyMesh * pMesh = pMeshNode->pMesh;
		int vtxMeshBasePos = pMesh->GetVertexBasePosition();

		STATEMANAGER.SetIndices(lpd3dIdxBuf, vtxMeshBasePos);
		STATEMANAGER.SetTransform(D3DTS_WORLD, &m_meshMatrices[pMeshNode->iMesh]);
#ifdef ENABLE_GPU_SKINNING_DX9
		if (eMeshType == CGrannyMesh::TYPE_DEFORM && __IsGPUSkinningVertexBuffer())
		{
			if (!__SetGPUSkinningVertexShaderConstants(pMeshNode->iMesh))
			{
				pMeshNode = pMeshNode->pNextMeshNode;
				continue;
			}
		}
#endif

		/////
		const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(eMtrlType);
		int vtxCount = pMesh->GetVertexCount();
		while (pTriGroupNode)
		{
			ms_faceCount += pTriGroupNode->triCount;

			const CGrannyMaterial& rkMtrl=m_kMtrlPal.GetMaterialRef(pTriGroupNode->mtrlIndex);
			LPDIRECT3DTEXTURE8 lpd3dTexture0 = rkMtrl.GetD3DTexture(0);
			LPDIRECT3DTEXTURE8 lpd3dTexture1 = rkMtrl.GetD3DTexture(1);
#ifdef ENABLE_GR2_STATE_CACHE
			if (lpd3dAppliedTexture0 != lpd3dTexture0)
			{
				STATEMANAGER.SetTexture(0, lpd3dTexture0);
				lpd3dAppliedTexture0 = lpd3dTexture0;
			}
			if (lpd3dAppliedTexture1 != lpd3dTexture1)
			{
				STATEMANAGER.SetTexture(1, lpd3dTexture1);
				lpd3dAppliedTexture1 = lpd3dTexture1;
			}
#else
			STATEMANAGER.SetTexture(0, lpd3dTexture0);
			STATEMANAGER.SetTexture(1, lpd3dTexture1);
#endif
#ifdef DIRECTX9
			STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, vtxCount, pTriGroupNode->idxPos, pTriGroupNode->triCount, vtxMeshBasePos);
#else
			STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, vtxCount, pTriGroupNode->idxPos, pTriGroupNode->triCount);
#endif
			pTriGroupNode = pTriGroupNode->pNextTriGroupNode;
		}
		/////

		pMeshNode = pMeshNode->pNextMeshNode;
	}
}

// Without Texture
void CGrannyModelInstance::RenderMeshNodeListWithoutTexture(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType)
{
	assert(m_pModel != NULL);

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	assert(lpd3dIdxBuf != NULL);

	const CGrannyModel::TMeshNode * pMeshNode = m_pModel->GetMeshNodeList(eMeshType, eMtrlType);

	while (pMeshNode)
	{
		const CGrannyMesh * pMesh = pMeshNode->pMesh;
		int vtxMeshBasePos = pMesh->GetVertexBasePosition();

		STATEMANAGER.SetIndices(lpd3dIdxBuf, vtxMeshBasePos);
		STATEMANAGER.SetTransform(D3DTS_WORLD, &m_meshMatrices[pMeshNode->iMesh]);
#ifdef ENABLE_GPU_SKINNING_DX9
		if (eMeshType == CGrannyMesh::TYPE_DEFORM && __IsGPUSkinningVertexBuffer())
		{
			if (!__SetGPUSkinningVertexShaderConstants(pMeshNode->iMesh))
			{
				pMeshNode = pMeshNode->pNextMeshNode;
				continue;
			}
		}
#endif

		/////
		const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(eMtrlType);
		int vtxCount = pMesh->GetVertexCount();

		while (pTriGroupNode)
		{
			ms_faceCount += pTriGroupNode->triCount;
#ifdef DIRECTX9
			STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, vtxCount, pTriGroupNode->idxPos, pTriGroupNode->triCount, vtxMeshBasePos);
#else
			STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, vtxCount, pTriGroupNode->idxPos, pTriGroupNode->triCount);
#endif
			pTriGroupNode = pTriGroupNode->pNextTriGroupNode;
		}
		/////

		pMeshNode = pMeshNode->pNextMeshNode;
	}
}

/*
void CGrannyModelInstance::RenderMeshNodeList(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType)
{
	assert(m_pModel != NULL);

	LPDIRECT3DINDEXBUFFER8 lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	assert(lpd3dIdxBuf != NULL);

	const CGrannyModel::TMeshNode * pMeshNode = m_pModel->GetMeshNodeList(eMeshType, eMtrlType);

	while (pMeshNode)
	{
		const CGrannyMesh * pMesh = pMeshNode->pMesh;
		int vtxMeshBasePos = pMesh->GetVertexBasePosition();

		STATEMANAGER.SetIndices(lpd3dIdxBuf, vtxMeshBasePos);
		STATEMANAGER.SetTransform(D3DTS_WORLD, &m_meshMatrices[pMeshNode->iMesh]);

		/////
		const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(eMtrlType);
		int vtxCount = pMesh->GetVertexCount();
		while (pTriGroupNode)
		{
			ms_faceCount += pTriGroupNode->triCount;
			STATEMANAGER.SetTexture(0, pTriGroupNode->lpd3dTextures[0]);

			if (pTriGroupNode->lpd3dTextures[1])
				STATEMANAGER.SetTexture(1, pTriGroupNode->lpd3dTextures[1]);
			else
			{
				STATEMANAGER.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);

				STATEMANAGER.SetTextureStageState(1, D3DTSS_COLORARG1,	D3DTA_CURRENT);
				STATEMANAGER.SetTextureStageState(1, D3DTSS_COLOROP,	D3DTOP_SELECTARG1);
				STATEMANAGER.SetTextureStageState(1, D3DTSS_ALPHAARG1,	D3DTA_CURRENT);
				STATEMANAGER.SetTextureStageState(1, D3DTSS_ALPHAARG2,	D3DTA_TEXTURE);
				STATEMANAGER.SetTextureStageState(1, D3DTSS_ALPHAOP,	D3DTOP_MODULATE);
				STATEMANAGER.SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
				STATEMANAGER.SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
				STATEMANAGER.SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
				STATEMANAGER.SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);

				STATEMANAGER.SetTexture(1, m_FogInstance.GetTexturePointer()->GetD3DTexture());

				D3DXMATRIX mat;
				memset(&mat, 0, sizeof(D3DXMATRIX));
				mat._31 = -0.001f;
				mat._41 = -7.0f;
				mat._42 = 0.5f;
				STATEMANAGER.SetTransform(D3DTS_TEXTURE1, &mat);
			}

			STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, vtxCount, pTriGroupNode->idxPos, pTriGroupNode->triCount);

			if (!pTriGroupNode->lpd3dTextures[1])
			{
				STATEMANAGER.SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
				STATEMANAGER.SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
				STATEMANAGER.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
			}

			pTriGroupNode = pTriGroupNode->pNextTriGroupNode;
		}
		/////

		pMeshNode = pMeshNode->pNextMeshNode;
	}
}
void CGrannyModelInstance::RenderToShadowMap()
{
	if (IsEmpty())
		return;

	STATEMANAGER.SetVertexShader(ms_pntVS);

// 	LPDIRECT3DVERTEXBUFFER8 lpd3dDynamicPNTVtxBuf = m_dynamicPNTVtxBuf.GetD3DVertexBuffer();
	LPDIRECT3DVERTEXBUFFER8 lpd3dDeformPNTVtxBuf = m_dynamicPNTVtxBuf.GetD3DVertexBuffer();
	LPDIRECT3DVERTEXBUFFER8 lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();

//	STATEMANAGER.SaveRenderState(D3DRS_ALPHATESTENABLE, TRUE);
//	STATEMANAGER.SaveRenderState(D3DRS_ALPHAREF, 0);
//	STATEMANAGER.SaveRenderState(D3DRS_ALPHAFUNC, D3DCMP_NOTEQUAL);
//
//	if (lpd3dDynamicPNTVtxBuf)
//	{
//		STATEMANAGER.SetStreamSource(0, lpd3dDynamicPNTVtxBuf, sizeof(TPNTVertex));
//		RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
//	}
//
//	STATEMANAGER.RestoreRenderState(D3DRS_ALPHATESTENABLE);
//	STATEMANAGER.RestoreRenderState(D3DRS_ALPHAREF);
//	STATEMANAGER.RestoreRenderState(D3DRS_ALPHAFUNC);

	if (lpd3dDeformPNTVtxBuf)
	{
		STATEMANAGER.SetStreamSource(0, lpd3dDeformPNTVtxBuf, sizeof(TPNTVertex));
		RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
	}

	if (lpd3dRigidPNTVtxBuf)
	{
		STATEMANAGER.SetStreamSource(0, lpd3dRigidPNTVtxBuf, sizeof(TPNTVertex));
		RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
	}
}
*/
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
