/******************************************************************************

  Copyright (C) 1999, 2000 NVIDIA Corporation

  This file is provided without support, instruction, or implied warranty of any
  kind.  NVIDIA makes no guarantee of its fitness for a particular purpose and is
  not liable under any circumstances for any damages or loss whatsoever arising
  from the use or inability to use this file or items derived from it.

    Comments:

      A simple class to manage rendering state.  Created as a singleton.
	  Create it as a static global, or with new.  It doesn't matter as long as it is created
	  before you use the CStateManager::GetSingleton() API to get a reference to it.

	  Call it with STATEMANAGER.SetRenderState(...)
	  Call it with STATEMANAGER.SetTextureStageState(...), etc.

	  Call the 'Save' versions of the function if you want to deviate from the current state.
	  Call the 'Restore' version to retrieve the last Save.

	  There are two levels of caching:
	  - All Sets/Saves/Restores are tracked for redundancy.  This reduces the size of the batch to
	  be flushed
	  - The flush function is called before rendering, and only copies state that is
	  different from the current chip state.

  If you get an assert it is probably because an API call failed.

  See NVLink for a good example of how this class is used.

  Don't be afraid of the vector being used to track the flush batch.  It will grow as big as
  it needs to be and then stop, so it shouldn't be reallocated.

  The state manager holds a reference to the d3d device.

  - cmaughan@nvidia.com

******************************************************************************/

#ifndef __CSTATEMANAGER_H
#define __CSTATEMANAGER_H

#ifdef DIRECTX9
#include <DirectX9/d3d9.h>
#include <DirectX9/d3dx9.h>
#else
#include <DirectX8/d3d8.h>
#include <DirectX8/d3dx8.h>
#endif

#include "../UserInterface/Locale_inc.h"
#include <cstring>
#include <vector>

#include "../eterBase/Singleton.h"

#define CHECK_D3DAPI(a)		\
{							\
	HRESULT hr = (a);		\
							\
	if (hr != S_OK)			\
		assert(!#a);		\
}

static const DWORD STATEMANAGER_MAX_RENDERSTATES = 256;
static const DWORD STATEMANAGER_MAX_TEXTURESTATES = 128;
#ifdef DIRECTX9
static const DWORD STATEMANAGER_MAX_SAMPLERSTATES = 128;
#endif
static const DWORD STATEMANAGER_MAX_STAGES = 8;
static const DWORD STATEMANAGER_MAX_VCONSTANTS = 96;
static const DWORD STATEMANAGER_MAX_PCONSTANTS = 8;
static const DWORD STATEMANAGER_MAX_TRANSFORMSTATES = 300;	// World1 lives way up there...
static const DWORD STATEMANAGER_MAX_STREAMS = 16;

class CStreamData
{
	public:
	#ifdef DIRECTX9
		CStreamData(LPDIRECT3DVERTEXBUFFER9 pStreamData = NULL, UINT Stride = 0) : m_lpStreamData(pStreamData), m_Stride(Stride) {}
	#else
		CStreamData(LPDIRECT3DVERTEXBUFFER8 pStreamData = NULL, UINT Stride = 0) : m_lpStreamData(pStreamData), m_Stride(Stride) {}
	#endif

		bool operator == (const CStreamData& rhs) const
		{
			return ((m_lpStreamData == rhs.m_lpStreamData) && (m_Stride == rhs.m_Stride));
		}
	#ifdef DIRECTX9
		LPDIRECT3DVERTEXBUFFER9	m_lpStreamData;
	#else
		LPDIRECT3DVERTEXBUFFER8	m_lpStreamData;
	#endif
		UINT					m_Stride;
};

class CIndexData
{
	public:
	#ifdef DIRECTX9
		CIndexData(LPDIRECT3DINDEXBUFFER9 pIndexData = NULL, UINT BaseVertexIndex = 0)
	#else
		CIndexData(LPDIRECT3DINDEXBUFFER8 pIndexData = NULL, UINT BaseVertexIndex = 0)
	#endif
			: m_lpIndexData(pIndexData),
		m_BaseVertexIndex(BaseVertexIndex)
		{
		}

		bool operator == (const CIndexData& rhs) const
		{
			return ((m_lpIndexData == rhs.m_lpIndexData) && (m_BaseVertexIndex == rhs.m_BaseVertexIndex));
		}
	#ifdef DIRECTX9
		LPDIRECT3DINDEXBUFFER9	m_lpIndexData;
	#else
		LPDIRECT3DINDEXBUFFER8	m_lpIndexData;
	#endif
		UINT					m_BaseVertexIndex;
};

// State types managed by the class
typedef enum eStateType
{
	STATE_MATERIAL = 0,
	STATE_RENDER,
	STATE_TEXTURE,
	STATE_TEXTURESTAGE,
	STATE_VSHADER,
	STATE_PSHADER,
	STATE_TRANSFORM,
	STATE_VCONSTANT,
	STATE_PCONSTANT,
	STATE_STREAM,
	STATE_INDEX
} eStateType;

class CStateID
{
	public:
		CStateID(eStateType Type, DWORD dwValue0 = 0, DWORD dwValue1 = 0)
			: m_Type(Type),
		m_dwValue0(dwValue0),
		m_dwValue1(dwValue1)
		{
		}

		CStateID(eStateType Type, DWORD dwStage, D3DTEXTURESTAGESTATETYPE StageType)
			: m_Type(Type),
		m_dwStage(dwStage),
		m_TextureStageStateType(StageType)
		{
		}

		CStateID(eStateType Type, D3DRENDERSTATETYPE RenderType)
			: m_Type(Type),
		m_RenderStateType(RenderType)
		{
		}

		eStateType m_Type;

		union
		{
			DWORD					m_dwValue0;
			DWORD					m_dwStage;
			D3DRENDERSTATETYPE		m_RenderStateType;
			D3DTRANSFORMSTATETYPE	m_TransformStateType;
		};

		union
		{
			DWORD						m_dwValue1;
			D3DTEXTURESTAGESTATETYPE	m_TextureStageStateType;
		};
};

typedef std::vector<CStateID> TStateID;

class CStateManagerState
{
	public:
		CStateManagerState()
		{
		}

		void ResetState()
		{
			DWORD i, y;

			for (i = 0; i < STATEMANAGER_MAX_RENDERSTATES; i++)
				m_RenderStates[i] = 0x7FFFFFFF;

			for (i = 0; i < STATEMANAGER_MAX_STAGES; i++)
				for (y = 0; y < STATEMANAGER_MAX_TEXTURESTATES; y++)
					m_TextureStates[i][y] = 0x7FFFFFFF;
		#ifdef DIRECTX9
			for (i = 0; i < STATEMANAGER_MAX_STAGES; ++i)
				for (y = 0; y < STATEMANAGER_MAX_SAMPLERSTATES; y++)
					m_SamplerStates[i][y] = 0x7FFFFFFF;
		#endif
			for (i = 0; i < STATEMANAGER_MAX_STREAMS; i++)
				m_StreamData[i] = CStreamData();

			m_IndexData = CIndexData();

			for (i = 0; i < STATEMANAGER_MAX_STAGES; i++)
				m_Textures[i] = nullptr;

	        for (i = 0; i < STATEMANAGER_MAX_TRANSFORMSTATES; i++)
	            D3DXMatrixIdentity(&m_Matrices[i]);

			for (i = 0; i < STATEMANAGER_MAX_VCONSTANTS; i++)
				m_VertexShaderConstants[i] = D3DXVECTOR4(0.0f, 0.0f, 0.0f, 0.0f);

			for (i = 0; i < STATEMANAGER_MAX_PCONSTANTS; i++)
				m_PixelShaderConstants[i] = D3DXVECTOR4(0.0f, 0.0f, 0.0f, 0.0f);

			m_dwPixelShader = 0;
		#ifdef DIRECTX9
			m_dwVertexShader = 0;
			m_dwVertexDeclaration = 0;
			m_dwFVF = D3DFVF_XYZ;
			m_bVertexProcessing = FALSE;
		#else
			m_dwVertexShader = D3DFVF_XYZ;
		#endif
			ZeroMemory(&m_Matrices, sizeof(D3DXMATRIX) * STATEMANAGER_MAX_TRANSFORMSTATES);
			ZeroMemory(&m_D3DMaterial, sizeof(m_D3DMaterial));

		}

		void InvalidateState()
		{
			ResetState();

			DWORD i;
			for (i = 0; i < STATEMANAGER_MAX_STAGES; i++)
				m_Textures[i] = (LPDIRECT3DBASETEXTURE8) 0xFFFFFFFF;

			for (i = 0; i < STATEMANAGER_MAX_TRANSFORMSTATES; i++)
				memset(&m_Matrices[i], 0xFF, sizeof(D3DXMATRIX));

			memset(m_VertexShaderConstants, 0xFF, sizeof(m_VertexShaderConstants));
			memset(m_PixelShaderConstants, 0xFF, sizeof(m_PixelShaderConstants));
			memset(&m_D3DMaterial, 0xFF, sizeof(m_D3DMaterial));

			for (i = 0; i < STATEMANAGER_MAX_STREAMS; i++)
				m_StreamData[i] = CStreamData((LPDIRECT3DVERTEXBUFFER8) 0xFFFFFFFF, UINT(-1));

			m_IndexData = CIndexData((LPDIRECT3DINDEXBUFFER8) 0xFFFFFFFF, UINT(-1));

		#ifdef DIRECTX9
			m_dwPixelShader = (LPDIRECT3DPIXELSHADER9) 0xFFFFFFFF;
			m_dwVertexShader = (LPDIRECT3DVERTEXSHADER9) 0xFFFFFFFF;
			m_dwVertexDeclaration = (LPDIRECT3DVERTEXDECLARATION9) 0xFFFFFFFF;
			m_dwFVF = 0xFFFFFFFF;
			m_bVertexProcessing = TRUE;
		#else
			m_dwPixelShader = 0xFFFFFFFF;
			m_dwVertexShader = 0xFFFFFFFF;
		#endif
		}

		// Renderstates
		DWORD					m_RenderStates[STATEMANAGER_MAX_RENDERSTATES];

		// Texture stage states
		DWORD					m_TextureStates[STATEMANAGER_MAX_STAGES][STATEMANAGER_MAX_TEXTURESTATES];
	#ifdef DIRECTX9
		DWORD					m_SamplerStates[STATEMANAGER_MAX_STAGES][STATEMANAGER_MAX_SAMPLERSTATES];
	#endif

		// Vertex shader constants
		D3DXVECTOR4				m_VertexShaderConstants[STATEMANAGER_MAX_VCONSTANTS];

		// Pixel shader constants
		D3DXVECTOR4				m_PixelShaderConstants[STATEMANAGER_MAX_PCONSTANTS];

		// Textures
	#ifdef DIRECTX9
	    LPDIRECT3DBASETEXTURE9	m_Textures[STATEMANAGER_MAX_STAGES];
	#else
		LPDIRECT3DBASETEXTURE8	m_Textures[STATEMANAGER_MAX_STAGES];
	#endif

	#ifdef DIRECTX9
		// Shaders
		LPDIRECT3DPIXELSHADER9					m_dwPixelShader;
		LPDIRECT3DVERTEXSHADER9					m_dwVertexShader;
		// Vertex Declaration
		LPDIRECT3DVERTEXDECLARATION9			m_dwVertexDeclaration;
		// FVF
		DWORD									m_dwFVF;
	#else
		// Shaders
		DWORD					m_dwPixelShader;
		DWORD					m_dwVertexShader;
	#endif

	    // Matrices
	    D3DXMATRIX				m_Matrices[STATEMANAGER_MAX_TRANSFORMSTATES];
	#ifdef DIRECTX9
	    D3DMATERIAL9 m_D3DMaterial;
	#else
	    D3DMATERIAL8 m_D3DMaterial;
	#endif

		CStreamData				m_StreamData[STATEMANAGER_MAX_STREAMS];
		CIndexData				m_IndexData;
	#ifdef DIRECTX9
		// Vertex Processing
		BOOL					m_bVertexProcessing;
	#endif
};

class CStateManager : public CSingleton<CStateManager>
{
	public:
	#ifdef DIRECTX9
	#ifdef DIRECTX9EX
		CStateManager(LPDIRECT3DDEVICE9EX lpDevice);
	#else
		CStateManager(LPDIRECT3DDEVICE9 lpDevice);
	#endif
	#else
		CStateManager(LPDIRECT3DDEVICE8 lpDevice);
	#endif
		virtual ~CStateManager();

	#ifdef DIRECTX9
	#ifdef DIRECTX9EX
		LPDIRECT3DDEVICE9EX GetDevice() const { return m_lpD3DDev; }
	#else
		LPDIRECT3DDEVICE9 GetDevice() const { return m_lpD3DDev; }
	#endif
	#else
		LPDIRECT3DDEVICE8 GetDevice() const { return m_lpD3DDev; }
	#endif

		void	SetDefaultState();
		void	Restore();

		bool	BeginScene();
		void	EndScene();
		void	InvalidateCachedDeviceState();

		// Material
		void	SaveMaterial();
	#ifdef DIRECTX9
	    void SaveMaterial(const D3DMATERIAL9* pMaterial);
	#else
	    void SaveMaterial(const D3DMATERIAL8* pMaterial);
	#endif
	    void RestoreMaterial();
	#ifdef DIRECTX9
	    void SetMaterial(const D3DMATERIAL9* pMaterial);
	    void GetMaterial(D3DMATERIAL9* pMaterial);
	    void SetLight(DWORD index, CONST D3DLIGHT9* pLight);
	    void GetLight(DWORD index, D3DLIGHT9* pLight);
	#else
	    void SetMaterial(const D3DMATERIAL8* pMaterial);
	    void GetMaterial(D3DMATERIAL8* pMaterial);
	    void SetLight(DWORD index, CONST D3DLIGHT8* pLight);
	    void GetLight(DWORD index, D3DLIGHT8* pLight);
	#endif

		// Renderstates
		void	SaveRenderState(D3DRENDERSTATETYPE Type, DWORD dwValue);
		void	RestoreRenderState(D3DRENDERSTATETYPE Type);
		void	SetRenderState(D3DRENDERSTATETYPE Type, DWORD Value);
		void	GetRenderState(D3DRENDERSTATETYPE Type, DWORD * pdwValue);

		// Textures
	#ifdef DIRECTX9
	    void SaveTexture(DWORD dwStage, LPDIRECT3DBASETEXTURE9 pTexture);
	#else
	    void SaveTexture(DWORD dwStage, LPDIRECT3DBASETEXTURE8 pTexture);
	#endif
	    void RestoreTexture(DWORD dwStage);
	#ifdef DIRECTX9
	    void SetTexture(DWORD dwStage, LPDIRECT3DBASETEXTURE9 pTexture);
	    void GetTexture(DWORD dwStage, LPDIRECT3DBASETEXTURE9* ppTexture);
	#else
	    void SetTexture(DWORD dwStage, LPDIRECT3DBASETEXTURE8 pTexture);
	    void GetTexture(DWORD dwStage, LPDIRECT3DBASETEXTURE8* ppTexture);
	#endif

		// Texture stage states
		void	SaveTextureStageState(DWORD dwStage, D3DTEXTURESTAGESTATETYPE Type, DWORD dwValue);
		void	RestoreTextureStageState(DWORD dwStage, D3DTEXTURESTAGESTATETYPE Type);
		void	SetTextureStageState(DWORD dwStage, D3DTEXTURESTAGESTATETYPE Type, DWORD dwValue);
		void	GetTextureStageState(DWORD dwStage, D3DTEXTURESTAGESTATETYPE Type, DWORD * pdwValue);
		void	SetBestFiltering(DWORD dwStage); // if possible set anisotropy filtering, or use trilinear

		// Sampler states
	#ifdef DIRECTX9
	    void SaveSamplerState(DWORD dwStage, D3DSAMPLERSTATETYPE Type, DWORD dwValue);
	    void RestoreSamplerState(DWORD dwStage, D3DSAMPLERSTATETYPE Type);
	    void SetSamplerState(DWORD dwStage, D3DSAMPLERSTATETYPE Type, DWORD dwValue);
	    void GetSamplerState(DWORD dwStage, D3DSAMPLERSTATETYPE Type, DWORD* pdwValue);
	#endif

	    // Vertex Shader
	#ifdef DIRECTX9
	    void SaveVertexShader(LPDIRECT3DVERTEXSHADER9 dwShader);
	#else
	    void SaveVertexShader(DWORD dwShader);
	#endif
	    void RestoreVertexShader();
	#ifdef DIRECTX9
	    void SetVertexShader(LPDIRECT3DVERTEXSHADER9 dwShader);
	    void GetVertexShader(LPDIRECT3DVERTEXSHADER9* pdwShader);
	#else
	    void SetVertexShader(DWORD dwShader);
	    void GetVertexShader(DWORD* pdwShader);
	#endif

	#ifdef DIRECTX9
	    // Vertex Declaration
	    void SaveVertexDeclaration(LPDIRECT3DVERTEXDECLARATION9 dwShader);
	    void RestoreVertexDeclaration();
	    void SetVertexDeclaration(LPDIRECT3DVERTEXDECLARATION9 dwShader);
	    void SetVertexDeclarationForce(LPDIRECT3DVERTEXDECLARATION9 dwShader);
	    void GetVertexDeclaration(LPDIRECT3DVERTEXDECLARATION9* pdwShader);
	    // FVF
		void	SaveFVF(DWORD dwFVF);
		void	RestoreFVF();
		void	SetFVF(DWORD dwFVF);
		void	GetFVF(DWORD *pdwFVF);
	#endif

	    // Pixel Shader
	#ifdef DIRECTX9
	    void SavePixelShader(LPDIRECT3DPIXELSHADER9 dwShader);
	#else
	    void SavePixelShader(DWORD dwShader);
	#endif
	    void RestorePixelShader();
	#ifdef DIRECTX9
	    void SetPixelShader(LPDIRECT3DPIXELSHADER9 dwShader);
	    void GetPixelShader(LPDIRECT3DPIXELSHADER9 * pdwShader);
	#else
	    void SetPixelShader(DWORD dwShader);
	    void GetPixelShader(DWORD* pdwShader);
	#endif

		// Transform
		void SaveTransform(D3DTRANSFORMSTATETYPE Transform, const D3DMATRIX* pMatrix);
		void RestoreTransform(D3DTRANSFORMSTATETYPE Transform);
	#ifdef DIRECTX9
		// VertexProcessing
		void SaveVertexProcessing(BOOL IsON);
		void RestoreVertexProcessing();
	#endif

		// Transform and shader constants are cache-checked against chip state.
		void SetTransform(D3DTRANSFORMSTATETYPE Type, const D3DMATRIX* pMatrix);
		void GetTransform(D3DTRANSFORMSTATETYPE Type, D3DMATRIX * pMatrix);

		// SetVertexShaderConstant
		void SaveVertexShaderConstant(DWORD dwRegister, CONST void* pConstantData, DWORD dwConstantCount);
		void RestoreVertexShaderConstant(DWORD dwRegister, DWORD dwConstantCount);
		void SetVertexShaderConstant(DWORD dwRegister, CONST void* pConstantData, DWORD dwConstantCount);

		// SetPixelShaderConstant
		void SavePixelShaderConstant(DWORD dwRegister, CONST void* pConstantData, DWORD dwConstantCount);
		void RestorePixelShaderConstant(DWORD dwRegister, DWORD dwConstantCount);
		void SetPixelShaderConstant(DWORD dwRegister, CONST void* pConstantData, DWORD dwConstantCount);

	#ifdef DIRECTX9
	    void SaveStreamSource(UINT StreamNumber, LPDIRECT3DVERTEXBUFFER9 pStreamData, UINT Stride);
	#else
	    void SaveStreamSource(UINT StreamNumber, LPDIRECT3DVERTEXBUFFER8 pStreamData, UINT Stride);
	#endif
	    void RestoreStreamSource(UINT StreamNumber);
	#ifdef DIRECTX9
	    void SetStreamSource(UINT StreamNumber, LPDIRECT3DVERTEXBUFFER9 pStreamData, UINT Stride);
	#else
	    void SetStreamSource(UINT StreamNumber, LPDIRECT3DVERTEXBUFFER8 pStreamData, UINT Stride);
	#endif

	#ifdef DIRECTX9
	    void SaveIndices(LPDIRECT3DINDEXBUFFER9 pIndexData, UINT BaseVertexIndex);
	#else
	    void SaveIndices(LPDIRECT3DINDEXBUFFER8 pIndexData, UINT BaseVertexIndex);
	#endif
	    void RestoreIndices();
	#ifdef DIRECTX9
	    void SetIndices(LPDIRECT3DINDEXBUFFER9 pIndexData, UINT BaseVertexIndex);
	#else
	    void SetIndices(LPDIRECT3DINDEXBUFFER8 pIndexData, UINT BaseVertexIndex);
	#endif

		HRESULT DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount);
		HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount, const void* pVertexStreamZeroData, UINT VertexStreamZeroStride);
#ifdef DIRECTX9
		HRESULT DrawIndexedPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT minIndex, UINT NumVertices, UINT startIndex, UINT primCount, INT baseVertexIndex = 0);
#else
		HRESULT DrawIndexedPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT minIndex, UINT NumVertices, UINT startIndex, UINT primCount);
#endif
		HRESULT DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertexIndices, UINT PrimitiveCount, CONST void * pIndexData, D3DFORMAT IndexDataFormat, CONST void * pVertexStreamZeroData, UINT VertexStreamZeroStride);

#ifdef ENABLE_TEST_BENCHMARK
		void SetTestBenchmarkEnabled(bool bEnabled);
		void ResetTestBenchmarkStats();
		void ResetTestBenchmarkTotalStats();
		DWORD GetTestBenchmarkDrawCalls() const		{ return m_dwTestBenchmarkDrawCalls; }
		DWORD GetTestBenchmarkTriangles() const		{ return m_dwTestBenchmarkTriangles; }
		DWORD GetTestBenchmarkTextureBinds() const	{ return m_dwTestBenchmarkTextureBinds; }
		DWORD GetTestBenchmarkVertexBuffers() const	{ return m_dwTestBenchmarkVertexBuffers; }
		DWORD GetTestBenchmarkIndexBuffers() const	{ return m_dwTestBenchmarkIndexBuffers; }
		unsigned __int64 GetTestBenchmarkDrawCallsTotal() const		{ return m_ullTestBenchmarkDrawCalls; }
		unsigned __int64 GetTestBenchmarkTextureBindsTotal() const	{ return m_ullTestBenchmarkTextureBinds; }
		unsigned __int64 GetTestBenchmarkVertexBuffersTotal() const	{ return m_ullTestBenchmarkVertexBuffers; }
		unsigned __int64 GetTestBenchmarkIndexBuffersTotal() const	{ return m_ullTestBenchmarkIndexBuffers; }
#endif

		// Codes For Debug
		DWORD GetRenderState(D3DRENDERSTATETYPE Type);

	private:
	#ifdef DIRECTX9
	#ifdef DIRECTX9EX
		void SetDevice(LPDIRECT3DDEVICE9EX lpDevice);
	#else
	    void SetDevice(LPDIRECT3DDEVICE9 lpDevice);
	#endif
	#else
	    void SetDevice(LPDIRECT3DDEVICE8 lpDevice);
	#endif

#ifdef ENABLE_GR2_STATE_CACHE_STATS
		enum EStateCacheStat
		{
			STATE_CACHE_STAT_MATERIAL,
			STATE_CACHE_STAT_RENDERSTATE,
			STATE_CACHE_STAT_TEXTURE,
			STATE_CACHE_STAT_TEXTURESTAGE,
			STATE_CACHE_STAT_SAMPLER,
			STATE_CACHE_STAT_SHADER,
			STATE_CACHE_STAT_SHADERCONSTANT,
			STATE_CACHE_STAT_TRANSFORM,
			STATE_CACHE_STAT_STREAM,
			STATE_CACHE_STAT_INDEX,
			STATE_CACHE_STAT_COUNT
		};

		void ResetStateCacheStats();
		void TraceStateCacheStats();
#endif

#ifdef ENABLE_TEST_BENCHMARK
		void __AddTestBenchmarkPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount);
#endif

	private:
		CStateManagerState	m_ChipState;
		CStateManagerState	m_CurrentState;
		CStateManagerState	m_CopyState;
		TStateID			m_DirtyStates;
		bool				m_bForce;
		bool				m_bScene;
		DWORD				m_dwBestMinFilter;
		DWORD				m_dwBestMagFilter;
	#ifdef DIRECTX9
	#ifdef DIRECTX9EX
		LPDIRECT3DDEVICE9EX	m_lpD3DDev;
	#else
	    LPDIRECT3DDEVICE9	m_lpD3DDev;
	#endif
	#else
	    LPDIRECT3DDEVICE8	m_lpD3DDev;
	#endif

#ifdef ENABLE_GR2_STATE_CACHE_STATS
		unsigned __int64	m_aullStateCacheRequests[STATE_CACHE_STAT_COUNT];
		unsigned __int64	m_aullStateCacheSubmits[STATE_CACHE_STAT_COUNT];
		unsigned __int64	m_ullStateCacheDrawCalls;
		DWORD				m_dwStateCacheStatsFrame;
#endif

#ifdef ENABLE_TEST_BENCHMARK
		bool				m_bTestBenchmarkEnabled;
		DWORD				m_dwTestBenchmarkDrawCalls;
		DWORD				m_dwTestBenchmarkTriangles;
		DWORD				m_dwTestBenchmarkTextureBinds;
		DWORD				m_dwTestBenchmarkVertexBuffers;
		DWORD				m_dwTestBenchmarkIndexBuffers;
		unsigned __int64	m_ullTestBenchmarkDrawCalls;
		unsigned __int64	m_ullTestBenchmarkTextureBinds;
		unsigned __int64	m_ullTestBenchmarkVertexBuffers;
		unsigned __int64	m_ullTestBenchmarkIndexBuffers;
#endif

	#ifdef _DEBUG
	    // Saving Flag
	    bool				m_bRenderStateSavingFlag[STATEMANAGER_MAX_RENDERSTATES];
	    bool				m_bTextureStageStateSavingFlag[STATEMANAGER_MAX_STAGES][STATEMANAGER_MAX_TEXTURESTATES];
	#ifdef DIRECTX9
	    bool				m_bSamplerStateSavingFlag[STATEMANAGER_MAX_STAGES][STATEMANAGER_MAX_SAMPLERSTATES];
	#endif
		bool				m_bTransformSavingFlag[STATEMANAGER_MAX_TRANSFORMSTATES];
	#endif
};

#define STATEMANAGER (CStateManager::Instance())

#endif __CSTATEMANAGER_H
//martysama0134's 2e58d0b8baeb072acdf3afc4a5d1999f
