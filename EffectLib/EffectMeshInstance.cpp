#include "StdAfx.h"
#ifdef ENABLE_STEPTIMER_FPS
#include "../EterBase/StepTimer.h"
#endif
#include "../eterLib/StateManager.h"
#include "../eterLib/ResourceManager.h"
#include "EffectMeshInstance.h"
#include "EffectManager.h"
#include "../eterlib/GrpMath.h"
#include <float.h>
#include <math.h>

CDynamicPool<CEffectMeshInstance>		CEffectMeshInstance::ms_kPool;

#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
namespace
{
	const DWORD TERRAIN_DEFORMATION_MAX_VERTEX_COUNT = 8192;
	const float TERRAIN_DEFORMATION_REBUILD_DISTANCE = 25.0f;
	const float TERRAIN_DEFORMATION_MATRIX_EPSILON = 0.001f;
	const float TERRAIN_DEFORMATION_POINT_EPSILON = 0.01f;

	int __RoundToInt(float fValue)
	{
		return (int)(fValue >= 0.0f ? fValue + 0.5f : fValue - 0.5f);
	}

	long __GetTerrainCell(float fValue, float fCellScale)
	{
		return (long)floor(fValue / fCellScale);
	}

	bool __IsMatrixBasisChanged(const D3DXMATRIX & c_rLeft, const D3DXMATRIX & c_rRight)
	{
		return fabs(c_rLeft._11 - c_rRight._11) > TERRAIN_DEFORMATION_MATRIX_EPSILON ||
			fabs(c_rLeft._12 - c_rRight._12) > TERRAIN_DEFORMATION_MATRIX_EPSILON ||
			fabs(c_rLeft._13 - c_rRight._13) > TERRAIN_DEFORMATION_MATRIX_EPSILON ||
			fabs(c_rLeft._21 - c_rRight._21) > TERRAIN_DEFORMATION_MATRIX_EPSILON ||
			fabs(c_rLeft._22 - c_rRight._22) > TERRAIN_DEFORMATION_MATRIX_EPSILON ||
			fabs(c_rLeft._23 - c_rRight._23) > TERRAIN_DEFORMATION_MATRIX_EPSILON ||
			fabs(c_rLeft._31 - c_rRight._31) > TERRAIN_DEFORMATION_MATRIX_EPSILON ||
			fabs(c_rLeft._32 - c_rRight._32) > TERRAIN_DEFORMATION_MATRIX_EPSILON ||
			fabs(c_rLeft._33 - c_rRight._33) > TERRAIN_DEFORMATION_MATRIX_EPSILON;
	}

	void __GetLocalBounds(const std::vector<TPTVertex> & c_rVertexVector, float * pfMinX, float * pfMaxX, float * pfMinY, float * pfMaxY, float * pfAverageZ)
	{
		*pfMinX = FLT_MAX;
		*pfMaxX = -FLT_MAX;
		*pfMinY = FLT_MAX;
		*pfMaxY = -FLT_MAX;
		*pfAverageZ = 0.0f;

		for (DWORD i = 0; i < c_rVertexVector.size(); ++i)
		{
			const D3DXVECTOR3 & c_rPosition = c_rVertexVector[i].position;
			if (c_rPosition.x < *pfMinX)
				*pfMinX = c_rPosition.x;
			if (c_rPosition.x > *pfMaxX)
				*pfMaxX = c_rPosition.x;
			if (c_rPosition.y < *pfMinY)
				*pfMinY = c_rPosition.y;
			if (c_rPosition.y > *pfMaxY)
				*pfMaxY = c_rPosition.y;

			*pfAverageZ += c_rPosition.z;
		}

		if (!c_rVertexVector.empty())
			*pfAverageZ /= (float)c_rVertexVector.size();
	}

	D3DXVECTOR2 __GetNearestTexCoord(const std::vector<TPTVertex> & c_rVertexVector, float fX, float fY)
	{
		D3DXVECTOR2 texCoord(0.0f, 0.0f);
		float fBestDistance = FLT_MAX;

		for (DWORD i = 0; i < c_rVertexVector.size(); ++i)
		{
			const D3DXVECTOR3 & c_rPosition = c_rVertexVector[i].position;
			const float fDX = c_rPosition.x - fX;
			const float fDY = c_rPosition.y - fY;
			const float fDistance = fDX * fDX + fDY * fDY;
			if (fDistance < fBestDistance)
			{
				fBestDistance = fDistance;
				texCoord = c_rVertexVector[i].texCoord;
			}
		}

		return texCoord;
	}

	D3DXVECTOR2 __InterpolateTexCoord(const D3DXVECTOR2 & c_r00, const D3DXVECTOR2 & c_r10, const D3DXVECTOR2 & c_r01, const D3DXVECTOR2 & c_r11, float fU, float fV)
	{
		D3DXVECTOR2 texCoord;
		const float fInvU = 1.0f - fU;
		const float fInvV = 1.0f - fV;

		texCoord.x =
			c_r00.x * fInvU * fInvV +
			c_r10.x * fU * fInvV +
			c_r01.x * fInvU * fV +
			c_r11.x * fU * fV;
		texCoord.y =
			c_r00.y * fInvU * fInvV +
			c_r10.y * fU * fInvV +
			c_r01.y * fInvU * fV +
			c_r11.y * fU * fV;

		return texCoord;
	}
}

CEffectMeshInstance::STerrainDeformCache::STerrainDeformCache()
{
	ResetState();
	D3DXMatrixIdentity(&matWorld);
}

void CEffectMeshInstance::STerrainDeformCache::ResetState()
{
	bValid = FALSE;
	iFrameIndex = -1;
	dwTerrainRevision = 0;
	lCellX = 0;
	lCellY = 0;
}

void CEffectMeshInstance::STerrainDeformCache::Clear()
{
	ResetState();
	VertexVector.clear();
	GridVertexVector.clear();
	HeightSampleVector.clear();
	D3DXMatrixIdentity(&matWorld);
}
#endif

void CEffectMeshInstance::DestroySystem()
{
	ms_kPool.Destroy();
}

CEffectMeshInstance* CEffectMeshInstance::New()
{
	return ms_kPool.Alloc();
}

void CEffectMeshInstance::Delete(CEffectMeshInstance* pkMeshInstance)
{
	pkMeshInstance->Destroy();
	ms_kPool.Free(pkMeshInstance);
}

BOOL CEffectMeshInstance::isActive()
{
	if (!CEffectElementBaseInstance::isActive())
		return FALSE;

	if (!m_MeshFrameController.isActive())
		return FALSE;

	for (DWORD j = 0; j < m_TextureInstanceVector.size(); ++j)
	{
		int iCurrentFrame = m_MeshFrameController.GetCurrentFrame();
		if (m_TextureInstanceVector[j].TextureFrameController.isActive(iCurrentFrame))
			return TRUE;
	}

	return FALSE;
}

bool CEffectMeshInstance::OnUpdate(float fElapsedTime)
{
	if (!isActive())
		return false;

	if (m_MeshFrameController.isActive())
		m_MeshFrameController.Update(fElapsedTime);

	for (DWORD j = 0; j < m_TextureInstanceVector.size(); ++j)
	{
		int iCurrentFrame = m_MeshFrameController.GetCurrentFrame();
		if (m_TextureInstanceVector[j].TextureFrameController.isActive(iCurrentFrame))
			m_TextureInstanceVector[j].TextureFrameController.Update(fElapsedTime);
	}

	return true;
}

void CEffectMeshInstance::OnRender()
{
	if (!isActive())
		return;

	CEffectMesh * pEffectMesh = m_roMesh.GetPointer();

	for (DWORD i = 0; i < pEffectMesh->GetMeshCount(); ++i)
	{
		assert(i < m_TextureInstanceVector.size());

		CFrameController & rTextureFrameController = m_TextureInstanceVector[i].TextureFrameController;
		if (!rTextureFrameController.isActive(m_MeshFrameController.GetCurrentFrame()))
			continue;

		int iBillboardType = m_pMeshScript->GetBillboardType(i);

		D3DXMATRIX m_matWorld;
		D3DXMatrixIdentity(&m_matWorld);

		switch(iBillboardType)
		{
			case MESH_BILLBOARD_TYPE_ALL:
				{
					D3DXMATRIX matTemp;
					D3DXMatrixRotationX(&matTemp, 90.0f);
					D3DXMatrixInverse(&m_matWorld, NULL, &CScreen::GetViewMatrix());

					m_matWorld = matTemp * m_matWorld;
				}
				break;

			case MESH_BILLBOARD_TYPE_Y:
				{
					D3DXMATRIX matTemp;
					D3DXMatrixIdentity(&matTemp);

					D3DXMatrixInverse(&matTemp, NULL, &CScreen::GetViewMatrix());
					m_matWorld._11 = matTemp._11;
					m_matWorld._12 = matTemp._12;
					m_matWorld._21 = matTemp._21;
					m_matWorld._22 = matTemp._22;
				}
				break;

			case MESH_BILLBOARD_TYPE_MOVE:
				{
					D3DXVECTOR3 Position;
					m_pMeshScript->GetPosition(m_fLocalTime, Position);
					D3DXVECTOR3 LastPosition;
#ifdef ENABLE_STEPTIMER_FPS
					m_pMeshScript->GetPosition(m_fLocalTime - static_cast<float>(DX::StepTimer::Instance().GetElapsedSeconds()), LastPosition);
#else
					m_pMeshScript->GetPosition(m_fLocalTime-CTimer::Instance().GetElapsedSecond(), LastPosition);
#endif
					Position -= LastPosition;
					if (D3DXVec3LengthSq(&Position)>0.001f)
					{
						D3DXVec3Normalize(&Position,&Position);
						D3DXQUATERNION q = SafeRotationNormalizedArc(D3DXVECTOR3(0.0f,-1.0f,0.0f),Position);
						D3DXMatrixRotationQuaternion(&m_matWorld,&q);
					}
				}
				break;
		}

		if (!m_pMeshScript->isBlendingEnable(i))
		{
			STATEMANAGER.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		}
		else
		{
			int iBlendingSrcType = m_pMeshScript->GetBlendingSrcType(i);
			int iBlendingDestType = m_pMeshScript->GetBlendingDestType(i);
			STATEMANAGER.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
			STATEMANAGER.SetRenderState(D3DRS_SRCBLEND, iBlendingSrcType);
			STATEMANAGER.SetRenderState(D3DRS_DESTBLEND, iBlendingDestType);
		}

		D3DXVECTOR3 Position;
		m_pMeshScript->GetPosition(m_fLocalTime, Position);
		m_matWorld._41 = Position.x;
		m_matWorld._42 = Position.y;
		m_matWorld._43 = Position.z;
		m_matWorld = m_matWorld * *mc_pmatLocal;
		STATEMANAGER.SetTransform(D3DTS_WORLD, &m_matWorld);

		BYTE byType;
		D3DXCOLOR Color(1.0f, 1.0f, 1.0f, 1.0f);
		if (m_pMeshScript->GetColorOperationType(i, &byType))
			STATEMANAGER.SetTextureStageState(0, D3DTSS_COLOROP, byType);
		m_pMeshScript->GetColorFactor(i, &Color);

		TTimeEventTableFloat * TableAlpha;

		float fAlpha = 1.0f;
		if (m_pMeshScript->GetTimeTableAlphaPointer(i, &TableAlpha) && !TableAlpha->empty())
			GetTimeEventBlendValue(m_fLocalTime,*TableAlpha, &fAlpha);

		// Render
		CEffectMesh::TEffectMeshData * pMeshData = pEffectMesh->GetMeshDataPointer(i);

		assert(m_MeshFrameController.GetCurrentFrame() < pMeshData->EffectFrameDataVector.size());
		CEffectMesh::TEffectFrameData & rFrameData = pMeshData->EffectFrameDataVector[m_MeshFrameController.GetCurrentFrame()];

		DWORD dwcurTextureFrame = rTextureFrameController.GetCurrentFrame();
		if (dwcurTextureFrame < m_TextureInstanceVector[i].TextureInstanceVector.size())
		{
			CGraphicImageInstance * pImageInstance = m_TextureInstanceVector[i].TextureInstanceVector[dwcurTextureFrame];
			STATEMANAGER.SetTexture(0, pImageInstance->GetTexturePointer()->GetD3DTexture());
		}

		Color.a = fAlpha * rFrameData.fVisibility;
		STATEMANAGER.SetRenderState(D3DRS_TEXTUREFACTOR, DWORD(Color));
#ifdef DIRECTX9
		STATEMANAGER.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
#else
		STATEMANAGER.SetVertexShader(D3DFVF_XYZ | D3DFVF_TEX1);
#endif
		const TPTVertex * pRenderVertex = NULL;
		DWORD dwRenderVertexCount = 0;

		if (rFrameData.dwIndexCount) // @fixme027
		{
			pRenderVertex = &rFrameData.PDTVertexVector[0];
			dwRenderVertexCount = rFrameData.dwIndexCount;
#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
			const TPTVertex * pTerrainDeformedVertex = NULL;
			DWORD dwTerrainDeformedVertexCount = 0;
			if (__GetTerrainDeformedVertices(i, rFrameData, m_matWorld, &pTerrainDeformedVertex, &dwTerrainDeformedVertexCount))
			{
				pRenderVertex = pTerrainDeformedVertex;
				dwRenderVertexCount = dwTerrainDeformedVertexCount;
			}
#endif
		}

		if (dwRenderVertexCount)
			STATEMANAGER.DrawPrimitiveUP(D3DPT_TRIANGLELIST,
									 dwRenderVertexCount/3,
									 pRenderVertex,
									 sizeof(TPTVertex));
		// Render
	}
}

#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
bool __QueryTerrainHeightCached(std::vector<CEffectMeshInstance::TTerrainDeformHeightSample> & rHeightSampleVector, float fx, float fy, float * pfHeight)
{
	const int iX = __RoundToInt(fx);
	const int iY = __RoundToInt(fy);

	for (DWORD i = 0; i < rHeightSampleVector.size(); ++i)
	{
		const CEffectMeshInstance::TTerrainDeformHeightSample & c_rSample = rHeightSampleVector[i];
		if (c_rSample.iX == iX && c_rSample.iY == iY)
		{
			if (c_rSample.bSuccess)
				*pfHeight = c_rSample.fHeight;
			return TRUE == c_rSample.bSuccess;
		}
	}

	CEffectMeshInstance::TTerrainDeformHeightSample sample;
	sample.iX = iX;
	sample.iY = iY;
	sample.fHeight = 0.0f;
	sample.bSuccess = CEffectManager::QueryTerrainHeight(fx, fy, &sample.fHeight) ? TRUE : FALSE;

	if (rHeightSampleVector.size() < rHeightSampleVector.capacity())
		rHeightSampleVector.push_back(sample);

	if (sample.bSuccess)
		*pfHeight = sample.fHeight;

	return TRUE == sample.bSuccess;
}

bool __MakeTerrainDeformedVertex(const TPTVertex & c_rSourceVertex, const D3DXMATRIX & c_rmatWorld, const D3DXMATRIX & c_rmatWorldInverse, float fEpsilon, BOOL bKeepLocalZOffset, std::vector<CEffectMeshInstance::TTerrainDeformHeightSample> & rHeightSampleVector, TPTVertex * pOutputVertex)
{
	pOutputVertex->position = c_rSourceVertex.position;
	pOutputVertex->texCoord = c_rSourceVertex.texCoord;

	D3DXVECTOR3 v3WorldPosition;
	D3DXVec3TransformCoord(&v3WorldPosition, &c_rSourceVertex.position, &c_rmatWorld);

	float fTerrainHeight;
	if (!__QueryTerrainHeightCached(rHeightSampleVector, v3WorldPosition.x, v3WorldPosition.y, &fTerrainHeight))
		return false;

	const float fLocalOffset = bKeepLocalZOffset ? c_rSourceVertex.position.z : 0.0f;
	v3WorldPosition.z = fTerrainHeight + fLocalOffset + fEpsilon;
	D3DXVec3TransformCoord(&pOutputVertex->position, &v3WorldPosition, &c_rmatWorldInverse);
	return true;
}

void CEffectMeshInstance::__ClearTerrainDeformationCache()
{
	for (DWORD i = 0; i < m_TerrainDeformCacheVector.size(); ++i)
		m_TerrainDeformCacheVector[i].Clear();

	m_TerrainDeformCacheVector.clear();
}

void CEffectMeshInstance::__ReserveTerrainDeformationCache()
{
	__ClearTerrainDeformationCache();

	if (!m_pEffectMesh || !m_pMeshScript)
		return;

	const DWORD dwMeshCount = m_pEffectMesh->GetMeshCount();
	m_TerrainDeformCacheVector.resize(dwMeshCount);

	for (DWORD i = 0; i < dwMeshCount; ++i)
	{
		if (!m_pMeshScript->isTerrainDeformationEnable(i))
			continue;

		if (MESH_BILLBOARD_TYPE_NONE != m_pMeshScript->GetBillboardType(i))
			continue;

		CEffectMesh::TEffectMeshData * pMeshData = m_pEffectMesh->GetMeshDataPointer(i);
		if (!pMeshData)
			continue;

		TTerrainDeformCache & rCache = m_TerrainDeformCacheVector[i];
		const int iSegmentCount = m_pMeshScript->GetTerrainDeformationSegmentCount(i);

		DWORD dwReserveVertexCount = 0;
		DWORD dwReserveGridVertexCount = 0;

		if (m_pMeshScript->isTerrainDeformationSubdivide(i))
		{
			dwReserveVertexCount = (DWORD)(iSegmentCount * iSegmentCount * 6);
			dwReserveGridVertexCount = (DWORD)((iSegmentCount + 1) * (iSegmentCount + 1));
		}
		else
		{
			for (DWORD j = 0; j < pMeshData->EffectFrameDataVector.size(); ++j)
			{
				const DWORD dwIndexCount = pMeshData->EffectFrameDataVector[j].dwIndexCount;
				if (dwIndexCount > dwReserveVertexCount)
					dwReserveVertexCount = dwIndexCount;
			}
		}

		if (dwReserveVertexCount > TERRAIN_DEFORMATION_MAX_VERTEX_COUNT)
			continue;

		rCache.VertexVector.reserve(dwReserveVertexCount);
		rCache.GridVertexVector.reserve(dwReserveGridVertexCount);
		rCache.HeightSampleVector.reserve(dwReserveGridVertexCount ? dwReserveGridVertexCount : dwReserveVertexCount);
	}
}

bool CEffectMeshInstance::__GetTerrainDeformedVertices(DWORD dwMeshIndex, const CEffectMesh::TEffectFrameData & c_rFrameData, const D3DXMATRIX & c_rmatWorld, const TPTVertex ** ppVertices, DWORD * pdwVertexCount)
{
	if (!CEffectManager::HasTerrainHeightProvider())
		return false;

	if (!m_pMeshScript || !m_pMeshScript->isTerrainDeformationEnable(dwMeshIndex))
		return false;

	if (MESH_BILLBOARD_TYPE_NONE != m_pMeshScript->GetBillboardType(dwMeshIndex))
		return false;

	if (dwMeshIndex >= m_TerrainDeformCacheVector.size())
		return false;

	TTerrainDeformCache & rCache = m_TerrainDeformCacheVector[dwMeshIndex];
	const int iFrameIndex = m_MeshFrameController.GetCurrentFrame();
	const DWORD dwTerrainRevision = CEffectManager::GetTerrainHeightProviderRevision();

	if (__ShouldRebuildTerrainDeformation(rCache, c_rmatWorld, iFrameIndex, dwTerrainRevision))
	{
		if (!__BuildTerrainDeformation(dwMeshIndex, c_rFrameData, c_rmatWorld, iFrameIndex, dwTerrainRevision))
			return false;
	}

	if (!rCache.bValid || rCache.VertexVector.empty())
		return false;

	*ppVertices = &rCache.VertexVector[0];
	*pdwVertexCount = (DWORD)rCache.VertexVector.size();
	return true;
}

bool CEffectMeshInstance::__ShouldRebuildTerrainDeformation(TTerrainDeformCache & rCache, const D3DXMATRIX & c_rmatWorld, int iFrameIndex, DWORD dwTerrainRevision)
{
	if (!rCache.bValid)
		return true;

	if (rCache.iFrameIndex != iFrameIndex)
		return true;

	if (rCache.dwTerrainRevision != dwTerrainRevision)
		return true;

	if (__IsMatrixBasisChanged(rCache.matWorld, c_rmatWorld))
		return true;

	const float fCellScale = CEffectManager::GetTerrainHeightProviderCellScale();
	const long lCellX = __GetTerrainCell(c_rmatWorld._41, fCellScale);
	const long lCellY = __GetTerrainCell(c_rmatWorld._42 < 0.0f ? -c_rmatWorld._42 : c_rmatWorld._42, fCellScale);
	if (rCache.lCellX != lCellX || rCache.lCellY != lCellY)
		return true;

	const float fDX = c_rmatWorld._41 - rCache.matWorld._41;
	const float fDY = c_rmatWorld._42 - rCache.matWorld._42;
	const float fDZ = c_rmatWorld._43 - rCache.matWorld._43;
	return (fDX * fDX + fDY * fDY + fDZ * fDZ) > (TERRAIN_DEFORMATION_REBUILD_DISTANCE * TERRAIN_DEFORMATION_REBUILD_DISTANCE);
}

bool CEffectMeshInstance::__BuildTerrainDeformation(DWORD dwMeshIndex, const CEffectMesh::TEffectFrameData & c_rFrameData, const D3DXMATRIX & c_rmatWorld, int iFrameIndex, DWORD dwTerrainRevision)
{
	if (dwMeshIndex >= m_TerrainDeformCacheVector.size())
		return false;

	TTerrainDeformCache & rCache = m_TerrainDeformCacheVector[dwMeshIndex];
	rCache.ResetState();
	rCache.HeightSampleVector.clear();

	D3DXMATRIX matWorldInverse;
	if (!D3DXMatrixInverse(&matWorldInverse, NULL, &c_rmatWorld))
		return false;

	bool bResult;
	if (m_pMeshScript->isTerrainDeformationSubdivide(dwMeshIndex))
		bResult = __BuildTerrainDeformationSubdivided(dwMeshIndex, c_rFrameData, c_rmatWorld, matWorldInverse, rCache);
	else
		bResult = __BuildTerrainDeformationExisting(dwMeshIndex, c_rFrameData, c_rmatWorld, matWorldInverse, rCache);

	if (!bResult || rCache.VertexVector.empty())
		return false;

	const float fCellScale = CEffectManager::GetTerrainHeightProviderCellScale();
	rCache.iFrameIndex = iFrameIndex;
	rCache.dwTerrainRevision = dwTerrainRevision;
	rCache.lCellX = __GetTerrainCell(c_rmatWorld._41, fCellScale);
	rCache.lCellY = __GetTerrainCell(c_rmatWorld._42 < 0.0f ? -c_rmatWorld._42 : c_rmatWorld._42, fCellScale);
	rCache.matWorld = c_rmatWorld;
	rCache.bValid = TRUE;
	return true;
}

bool CEffectMeshInstance::__BuildTerrainDeformationExisting(DWORD dwMeshIndex, const CEffectMesh::TEffectFrameData & c_rFrameData, const D3DXMATRIX & c_rmatWorld, const D3DXMATRIX & c_rmatWorldInverse, TTerrainDeformCache & rCache)
{
	if (c_rFrameData.dwIndexCount == 0 || c_rFrameData.dwIndexCount > TERRAIN_DEFORMATION_MAX_VERTEX_COUNT)
		return false;

	if (rCache.VertexVector.capacity() < c_rFrameData.dwIndexCount)
		return false;

	rCache.VertexVector.resize(c_rFrameData.dwIndexCount);

	const float fEpsilon = m_pMeshScript->GetTerrainDeformationEpsilon(dwMeshIndex);
	const BOOL bKeepLocalZOffset = m_pMeshScript->isTerrainDeformationKeepLocalZOffset(dwMeshIndex);

	for (DWORD i = 0; i < c_rFrameData.dwIndexCount; ++i)
		__MakeTerrainDeformedVertex(c_rFrameData.PDTVertexVector[i], c_rmatWorld, c_rmatWorldInverse, fEpsilon, bKeepLocalZOffset, rCache.HeightSampleVector, &rCache.VertexVector[i]);

	return true;
}

bool CEffectMeshInstance::__BuildTerrainDeformationSubdivided(DWORD dwMeshIndex, const CEffectMesh::TEffectFrameData & c_rFrameData, const D3DXMATRIX & c_rmatWorld, const D3DXMATRIX & c_rmatWorldInverse, TTerrainDeformCache & rCache)
{
	if (c_rFrameData.PDTVertexVector.empty())
		return false;

	const int iSegmentCount = m_pMeshScript->GetTerrainDeformationSegmentCount(dwMeshIndex);
	const DWORD dwGridVertexCount = (DWORD)((iSegmentCount + 1) * (iSegmentCount + 1));
	const DWORD dwRenderVertexCount = (DWORD)(iSegmentCount * iSegmentCount * 6);

	if (dwRenderVertexCount == 0 || dwRenderVertexCount > TERRAIN_DEFORMATION_MAX_VERTEX_COUNT)
		return false;

	if (rCache.GridVertexVector.capacity() < dwGridVertexCount || rCache.VertexVector.capacity() < dwRenderVertexCount)
		return false;

	float fMinX, fMaxX, fMinY, fMaxY, fAverageZ;
	__GetLocalBounds(c_rFrameData.PDTVertexVector, &fMinX, &fMaxX, &fMinY, &fMaxY, &fAverageZ);

	const float fWidth = fMaxX - fMinX;
	const float fHeight = fMaxY - fMinY;
	if (fabs(fWidth) <= TERRAIN_DEFORMATION_POINT_EPSILON || fabs(fHeight) <= TERRAIN_DEFORMATION_POINT_EPSILON)
		return false;

	const D3DXVECTOR2 texCoord00 = __GetNearestTexCoord(c_rFrameData.PDTVertexVector, fMinX, fMinY);
	const D3DXVECTOR2 texCoord10 = __GetNearestTexCoord(c_rFrameData.PDTVertexVector, fMaxX, fMinY);
	const D3DXVECTOR2 texCoord01 = __GetNearestTexCoord(c_rFrameData.PDTVertexVector, fMinX, fMaxY);
	const D3DXVECTOR2 texCoord11 = __GetNearestTexCoord(c_rFrameData.PDTVertexVector, fMaxX, fMaxY);

	rCache.GridVertexVector.resize(dwGridVertexCount);
	rCache.VertexVector.resize(dwRenderVertexCount);

	const float fEpsilon = m_pMeshScript->GetTerrainDeformationEpsilon(dwMeshIndex);
	const BOOL bKeepLocalZOffset = m_pMeshScript->isTerrainDeformationKeepLocalZOffset(dwMeshIndex);

	for (int iy = 0; iy <= iSegmentCount; ++iy)
	{
		const float fV = (float)iy / (float)iSegmentCount;
		for (int ix = 0; ix <= iSegmentCount; ++ix)
		{
			const float fU = (float)ix / (float)iSegmentCount;
			const DWORD dwGridIndex = (DWORD)(iy * (iSegmentCount + 1) + ix);

			TPTVertex sourceVertex;
			sourceVertex.position.x = fMinX + fWidth * fU;
			sourceVertex.position.y = fMinY + fHeight * fV;
			sourceVertex.position.z = fAverageZ;
			sourceVertex.texCoord = __InterpolateTexCoord(texCoord00, texCoord10, texCoord01, texCoord11, fU, fV);

			__MakeTerrainDeformedVertex(sourceVertex, c_rmatWorld, c_rmatWorldInverse, fEpsilon, bKeepLocalZOffset, rCache.HeightSampleVector, &rCache.GridVertexVector[dwGridIndex]);
		}
	}

	DWORD dwOutIndex = 0;
	for (int iy = 0; iy < iSegmentCount; ++iy)
	{
		for (int ix = 0; ix < iSegmentCount; ++ix)
		{
			const DWORD dw00 = (DWORD)(iy * (iSegmentCount + 1) + ix);
			const DWORD dw10 = dw00 + 1;
			const DWORD dw01 = dw00 + (DWORD)(iSegmentCount + 1);
			const DWORD dw11 = dw01 + 1;

			rCache.VertexVector[dwOutIndex++] = rCache.GridVertexVector[dw00];
			rCache.VertexVector[dwOutIndex++] = rCache.GridVertexVector[dw10];
			rCache.VertexVector[dwOutIndex++] = rCache.GridVertexVector[dw01];

			rCache.VertexVector[dwOutIndex++] = rCache.GridVertexVector[dw10];
			rCache.VertexVector[dwOutIndex++] = rCache.GridVertexVector[dw11];
			rCache.VertexVector[dwOutIndex++] = rCache.GridVertexVector[dw01];
		}
	}

	return true;
}
#endif

void CEffectMeshInstance::OnSetDataPointer(CEffectElementBase * pElement)
{
	CEffectMeshScript * pMesh = (CEffectMeshScript *)pElement;
	m_pMeshScript = pMesh;
#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
	__ClearTerrainDeformationCache();
#endif

	const char * c_szMeshFileName = pMesh->GetMeshFileName();

	m_pEffectMesh = (CEffectMesh *) CResourceManager::Instance().GetResourcePointer(c_szMeshFileName);

	if (!m_pEffectMesh)
		return;

	m_roMesh.SetPointer(m_pEffectMesh);

	m_MeshFrameController.Clear();
	m_MeshFrameController.SetMaxFrame(m_roMesh.GetPointer()->GetFrameCount());
	m_MeshFrameController.SetFrameTime(pMesh->GetMeshAnimationFrameDelay());
	m_MeshFrameController.SetLoopFlag(pMesh->isMeshAnimationLoop());
	m_MeshFrameController.SetLoopCount(pMesh->GetMeshAnimationLoopCount());
	m_MeshFrameController.SetStartFrame(0);

	m_TextureInstanceVector.clear();
	m_TextureInstanceVector.resize(m_pEffectMesh->GetMeshCount());
	for (DWORD j = 0; j < m_TextureInstanceVector.size(); ++j)
	{
		CEffectMeshScript::TMeshData * pMeshData;
		if (!m_pMeshScript->GetMeshDataPointer(j, &pMeshData))
			continue;

		CEffectMesh* pkEftMesh=m_roMesh.GetPointer();

		if (!pkEftMesh)
			continue;

		std::vector<CGraphicImage*>* pTextureVector = pkEftMesh->GetTextureVectorPointer(j);
		if (!pTextureVector)
			continue;

		std::vector<CGraphicImage*>& rTextureVector = *pTextureVector;

		CFrameController & rFrameController = m_TextureInstanceVector[j].TextureFrameController;
		rFrameController.Clear();
		rFrameController.SetMaxFrame(rTextureVector.size());
		rFrameController.SetFrameTime(pMeshData->fTextureAnimationFrameDelay);
		rFrameController.SetLoopFlag(pMeshData->bTextureAnimationLoopEnable);
		rFrameController.SetStartFrame(pMeshData->dwTextureAnimationStartFrame);

		std::vector<CGraphicImageInstance*> & rImageInstanceVector = m_TextureInstanceVector[j].TextureInstanceVector;
		rImageInstanceVector.clear();
		rImageInstanceVector.reserve(rTextureVector.size());
		for (std::vector<CGraphicImage*>::iterator itor = rTextureVector.begin(); itor != rTextureVector.end(); ++itor)
		{
			CGraphicImage * pImage = *itor;
			CGraphicImageInstance * pImageInstance = CGraphicImageInstance::ms_kPool.Alloc();
			pImageInstance->SetImagePointer(pImage);
			rImageInstanceVector.push_back(pImageInstance);
		}
	}

#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
	__ReserveTerrainDeformationCache();
#endif
}

void CEffectMeshInstance_DeleteImageInstance(CGraphicImageInstance * pkInstance)
{
	CGraphicImageInstance::ms_kPool.Free(pkInstance);
}

void CEffectMeshInstance_DeleteTextureInstance(CEffectMeshInstance::TTextureInstance & rkInstance)
{
	std::vector<CGraphicImageInstance*> & rVector = rkInstance.TextureInstanceVector;
	for_each(rVector.begin(), rVector.end(), CEffectMeshInstance_DeleteImageInstance);
	rVector.clear();
}

void CEffectMeshInstance::OnInitialize()
{
#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
	__ClearTerrainDeformationCache();
#endif
}

void CEffectMeshInstance::OnDestroy()
{
#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
	__ClearTerrainDeformationCache();
#endif
	for_each(m_TextureInstanceVector.begin(), m_TextureInstanceVector.end(), CEffectMeshInstance_DeleteTextureInstance);
	m_TextureInstanceVector.clear();
	m_roMesh.SetPointer(NULL);
}

CEffectMeshInstance::CEffectMeshInstance()
{
	Initialize();
}

CEffectMeshInstance::~CEffectMeshInstance()
{
	Destroy();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
