#pragma once
#include "../UserInterface/Locale_inc.h"
#ifdef ENABLE_GPU_SKINNING
#include "../EterLib/GrpShaderFX.h"
#include "../EterLib/GrpBase.h"
#include <cstdio>
#include <cstdarg>

// Match reference: 64 bones max, using float4x3 = 192 constant registers (within 256 limit)
#define MAX_GPU_BONES 64

// Shader pass indices
#define MODEL_SHADER_PASS_DIFFUSE 0
#define MODEL_SHADER_PASS_SHADOW 1

// GPU Skinning Debug Logging - writes to mesherror.txt
// Set to 1 to enable detailed debug logging, 0 to disable
#define GPU_SKINNING_DEBUG 0

#if GPU_SKINNING_DEBUG
inline void GPUDebugLog(const char* fmt, ...)
{
	static FILE* s_fp = nullptr;
	static bool s_bFirstCall = true;

	if (s_bFirstCall)
	{
		s_fp = fopen("mesherror.txt", "w");  // Clear file on first call
		s_bFirstCall = false;
		if (s_fp)
		{
			fprintf(s_fp, "=== GPU SKINNING DEBUG LOG ===\n\n");
			fclose(s_fp);
		}
	}

	s_fp = fopen("mesherror.txt", "a");
	if (s_fp)
	{
		va_list args;
		va_start(args, fmt);
		vfprintf(s_fp, fmt, args);
		va_end(args);
		fprintf(s_fp, "\n");
		fclose(s_fp);
	}
}

inline void GPUDebugMatrix(const char* name, const D3DXMATRIX& mat)
{
	GPUDebugLog("  %s:", name);
	GPUDebugLog("    [%8.3f %8.3f %8.3f %8.3f]", mat._11, mat._12, mat._13, mat._14);
	GPUDebugLog("    [%8.3f %8.3f %8.3f %8.3f]", mat._21, mat._22, mat._23, mat._24);
	GPUDebugLog("    [%8.3f %8.3f %8.3f %8.3f]", mat._31, mat._32, mat._33, mat._34);
	GPUDebugLog("    [%8.3f %8.3f %8.3f %8.3f] (Translation row)", mat._41, mat._42, mat._43, mat._44);
}
#else
#define GPUDebugLog(...) ((void)0)
#define GPUDebugMatrix(name, mat) ((void)0)
#endif

#pragma pack(push, 1)
struct TGPUSkinnedVertex {
	float Position[3];      // 12 bytes - offset 0
	BYTE BoneWeights[4];    // 4 bytes  - offset 12 (raw 0-255, NOT normalized)
	BYTE BoneIndices[4];    // 4 bytes  - offset 16 (raw 0-255 as int)
	float Normal[3];        // 12 bytes - offset 20
	float TexCoord[2];      // 8 bytes  - offset 32
};                          // Total: 40 bytes
#pragma pack(pop)

#define D3DFVF_GPUSKINNEDVERTEX (D3DFVF_XYZB4 | D3DFVF_LASTBETA_UBYTE4 | D3DFVF_NORMAL | D3DFVF_TEX1)

class CGrannyModelShader : public CGraphicBase {
public:
	static CGrannyModelShader& Instance() {
		static CGrannyModelShader s_instance;
		return s_instance;
	}

	CGrannyModelShader();
	~CGrannyModelShader();

	// BUG #10 FIX: State block for complete D3D state save/restore
	// This ensures GPU skinning doesn't pollute state for CPU rendering
	LPDIRECT3DSTATEBLOCK9 m_pSavedStateBlock;
	bool Initialize();
	void Destroy();
	bool IsGPUSkinningAvailable() const {
		// Also check ms_lpd3dDevice to avoid crashes during device lost/reset
		return ms_lpd3dDevice != NULL && m_bInitialized && m_pShaderFX != NULL &&
		       m_pVertexDecl != NULL && m_cViewProjMatrix.IsValid() && m_cBoneMatrices.IsValid();
	}
	void SetViewProjectionMatrix(const D3DXMATRIX& matViewProj);
	void SetWorldMatrix(const D3DXMATRIX& matWorld);
	void SetBoneMatrices(const D3DXMATRIX* pMatrices, UINT count);
	void SetLightDirection(const D3DXVECTOR3& vDir);
	void SetLightColor(const D3DXVECTOR4& vColor);
	void SetMaterialAmbient(const D3DXVECTOR4& vAmbient);
	void SetMaterialDiffuse(const D3DXVECTOR4& vDiffuse);
	void SetDiffuseTexture(LPDIRECT3DTEXTURE9 pTexture);
	void SetFogParams(float fStart, float fEnd, const D3DXVECTOR3& vColor);
	void SetCameraPosition(const D3DXVECTOR3& vPos);
	void UpdatePerFrameConstants(const D3DXMATRIX& matView);  // Call once per frame
	void SetAlpha(float fAlpha);
	void SetDiffuseColor(const D3DXVECTOR4& vColor);
	void SetDebugMode(bool bEnable);  // Enable to show red/green debug colors
	void SetDebugModeValue(float fValue);  // 0=normal, 1=red, 2=UV colors

	// Specular support (spheremap-based, matching reference)
	void SetSpecularTexture(LPDIRECT3DTEXTURE9 pTexture);
	void SetSpecularMatrix(const D3DXMATRIX& matSpecular);
	void SetSpecularPower(float fPower);
	void SetSpecularEnable(bool bEnable);
	bool IsSpecularEnabled() const { return m_bSpecularEnabled; }

	// Shadow mapping support
	void SetShadowTexture(LPDIRECT3DTEXTURE9 pTexture);
	void SetShadowTexMatrix(const D3DXMATRIX& matShadow);
	void SetViewToLightProjection(const D3DXMATRIX& matViewToLight);
	void SetTransformConstant(const D3DXMATRIX& matTransform);
	void SetPassIndex(int nPassIndex);

	bool BeginSkinnedRendering();
	bool BeginRigidRendering();
	bool BeginBlendRendering();
	bool BeginRigidBlendRendering();
	void EndRendering();
	void FlushRendering();  // Call at end of frame to do final state cleanup
	void CommitChanges();
	void OnLostDevice();
	void OnResetDevice();
	LPDIRECT3DVERTEXDECLARATION9 GetSkinnedVertexDecl() const { return m_pVertexDecl; }
	LPDIRECT3DVERTEXDECLARATION9 GetRigidVertexDecl() const { return m_pRigidVertexDecl; }
	LPDIRECT3DVERTEXDECLARATION9 GetRigidVertexDeclTex2() const { return m_pRigidVertexDeclTex2; }

	// Set appropriate rigid vertex declaration based on model format
	bool BeginRigidRenderingTex2();  // For models with 2 texture coordinates
	DWORD GetSkinnedFVF() const { return D3DFVF_GPUSKINNEDVERTEX; }
	UINT GetSkinnedVertexSize() const { return sizeof(TGPUSkinnedVertex); }

	// Rendering mode for batching
	enum ERenderMode { RENDER_NONE = 0, RENDER_SKINNED, RENDER_RIGID, RENDER_BLEND };
	ERenderMode GetRenderMode() const { return m_eRenderMode; }

	// Frame ID for per-frame caching
	static DWORD GetFrameID() { return ms_dwFrameID; }
	static void IncrementFrameID() { ++ms_dwFrameID; }

	// Batch rendering mode - keeps techniques open between characters
	// Call BeginBatch before rendering multiple characters, EndBatch after all done
	static void BeginBatch();
	static void EndBatch();
	static bool IsInBatchMode() { return ms_bBatchMode; }

	// Force end current technique (for CPU fallback during batch mode)
	// This ends the technique but keeps batch mode active
	void ForceEndTechnique();

	// Batch mode statistics - call ResetBatchStats at frame start, GetBatchStats at frame end
	static void ResetBatchStats();
	static void GetBatchStats(DWORD* pTechniqueSwitches, DWORD* pBatchSaves, DWORD* pForceEnds);

private:
	static DWORD ms_dwFrameID;
	static bool ms_bBatchMode;
	static DWORD ms_dwTechniqueSwitches;  // Actual technique switches
	static DWORD ms_dwBatchSaves;         // Technique switches avoided by batch mode
	static DWORD ms_dwForceEnds;          // ForceEndTechnique calls (CPU fallback interruptions)
	bool LoadShader();
	bool CreateVertexDeclaration();
	bool m_bInitialized;
	ERenderMode m_eRenderMode;
	GrpShaderFX* m_pShaderFX;
	GrpShaderFXPool* m_pShaderPool;
	LPDIRECT3DVERTEXDECLARATION9 m_pVertexDecl;
	LPDIRECT3DVERTEXDECLARATION9 m_pRigidVertexDecl;
	LPDIRECT3DVERTEXDECLARATION9 m_pRigidVertexDeclTex2;  // For models with 2 texture coordinates (40 bytes)
	GrpShaderConstant m_cViewProjMatrix, m_cWorldMatrix, m_cBoneMatrices;
	GrpShaderConstant m_cLightDirection, m_cLightColor, m_cMaterialAmbient, m_cMaterialDiffuse;
	GrpShaderConstant m_cDiffuseTexture, m_cFogParams, m_cFogColor, m_cAlphaValue, m_cDiffuseColor, m_cCameraPos;
	GrpShaderConstant m_cDebugMode;
	// Specular constants
	GrpShaderConstant m_cSpecularTexture, m_cSpecularMatrix, m_cSpecularPower, m_cSpecularEnable;
	// Shadow mapping constants
	GrpShaderConstant m_cShadowTexture, m_cShadowTexMatrix, m_cViewToLightProj, m_cTransformConstant;
	int m_nCurrentPassIndex;
	bool m_bSpecularEnabled;  // Track specular state for technique selection
};

#define MODELSHADER CGrannyModelShader::Instance()
#endif
