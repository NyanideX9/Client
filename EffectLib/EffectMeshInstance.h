#pragma once

#include "../eterlib/GrpScreen.h"
#include "../eterlib/GrpImageInstance.h"
#include "EffectElementBaseInstance.h"
#include "FrameController.h"
#include "EffectMesh.h"

class CEffectMeshInstance : public CEffectElementBaseInstance
{
	public:
		typedef struct STextureInstance
		{
			CFrameController							TextureFrameController;
			std::vector<CGraphicImageInstance*>			TextureInstanceVector;
		} TTextureInstance;

#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
		typedef struct STerrainDeformHeightSample
		{
			int iX;
			int iY;
			BOOL bSuccess;
			float fHeight;
		} TTerrainDeformHeightSample;

		typedef struct STerrainDeformCache
		{
			BOOL bValid;
			int iFrameIndex;
			DWORD dwTerrainRevision;
			long lCellX;
			long lCellY;
			D3DXMATRIX matWorld;
			std::vector<TPTVertex> VertexVector;
			std::vector<TPTVertex> GridVertexVector;
			std::vector<TTerrainDeformHeightSample> HeightSampleVector;

			STerrainDeformCache();
			void Clear();
			void ResetState();
		} TTerrainDeformCache;
#endif

	public:
		CEffectMeshInstance();
		virtual ~CEffectMeshInstance();

	public:
		static void DestroySystem();

		static CEffectMeshInstance* New();
		static void Delete(CEffectMeshInstance* pkMeshInstance);

		static CDynamicPool<CEffectMeshInstance>		ms_kPool;

	protected:
		void OnSetDataPointer(CEffectElementBase * pElement);

		void OnInitialize();
		void OnDestroy();

		bool OnUpdate(float fElapsedTime);
		void OnRender();

		BOOL isActive();

#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
		void __ClearTerrainDeformationCache();
		void __ReserveTerrainDeformationCache();
		bool __GetTerrainDeformedVertices(DWORD dwMeshIndex, const CEffectMesh::TEffectFrameData & c_rFrameData, const D3DXMATRIX & c_rmatWorld, const TPTVertex ** ppVertices, DWORD * pdwVertexCount);
		bool __ShouldRebuildTerrainDeformation(TTerrainDeformCache & rCache, const D3DXMATRIX & c_rmatWorld, int iFrameIndex, DWORD dwTerrainRevision);
		bool __BuildTerrainDeformation(DWORD dwMeshIndex, const CEffectMesh::TEffectFrameData & c_rFrameData, const D3DXMATRIX & c_rmatWorld, int iFrameIndex, DWORD dwTerrainRevision);
		bool __BuildTerrainDeformationExisting(DWORD dwMeshIndex, const CEffectMesh::TEffectFrameData & c_rFrameData, const D3DXMATRIX & c_rmatWorld, const D3DXMATRIX & c_rmatWorldInverse, TTerrainDeformCache & rCache);
		bool __BuildTerrainDeformationSubdivided(DWORD dwMeshIndex, const CEffectMesh::TEffectFrameData & c_rFrameData, const D3DXMATRIX & c_rmatWorld, const D3DXMATRIX & c_rmatWorldInverse, TTerrainDeformCache & rCache);
#endif

	protected:
		CEffectMeshScript *						m_pMeshScript;
		CEffectMesh *							m_pEffectMesh;

		CFrameController						m_MeshFrameController;
		std::vector<TTextureInstance>			m_TextureInstanceVector;

		CEffectMesh::TRef						m_roMesh;

#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
		std::vector<TTerrainDeformCache>		m_TerrainDeformCacheVector;
#endif
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
