#include "StdAfx.h"
#include "Model.h"
#include "Mesh.h"
#ifdef ENABLE_GPU_SKINNING
#include "ModelShader.h"
#include "../EterLib/GrpBase.h"
#endif
const CGrannyMaterialPalette& CGrannyModel::GetMaterialPalette() const
{
	return m_kMtrlPal;
}

const CGrannyModel::TMeshNode* CGrannyModel::GetMeshNodeList(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType) const
{
	return m_meshNodeLists[eMeshType][eMtrlType];
}

UINT CGrannyModel::GetRigidVertexStride() const
{
	UINT uStride = 0;

	if (m_dwFvF & D3DFVF_XYZ)
		uStride += 12;
	if (m_dwFvF & D3DFVF_NORMAL)
		uStride += 12;
	if (m_dwFvF & D3DFVF_TEX2)
		uStride += 16;
	else if (m_dwFvF & D3DFVF_TEX1)
		uStride += 8;

	if (uStride == 0)
		uStride = sizeof(TPNTVertex);

	return uStride;
}

CGrannyMesh * CGrannyModel::GetMeshPointer(int iMesh)
{
	assert(CheckMeshIndex(iMesh));
	assert(m_meshs != NULL);

	return m_meshs + iMesh;
}

const CGrannyMesh* CGrannyModel::GetMeshPointer(int iMesh) const
{
	assert(CheckMeshIndex(iMesh));
	assert(m_meshs != NULL);

	return m_meshs + iMesh;
}

bool CGrannyModel::CanDeformPNTVertices() const
{
	return m_canDeformPNVertices;
}

void CGrannyModel::DeformPNTVertices(void * dstBaseVertices, D3DXMATRIX * boneMatrices, int iBoneMatrixCount, const std::vector<granny_mesh_binding*>& c_rvct_pgrnMeshBinding) const
{
	// DEV: nie deformujemy przy niepelnej pozie, aby nie przekazac SIMD nieprawidlowej tablicy kosci.
	if (!dstBaseVertices || !boneMatrices || iBoneMatrixCount <= 0 || !m_meshs)
		return;

	int meshCount = GetMeshCount();
	if (meshCount <= 0 || c_rvct_pgrnMeshBinding.size() < (size_t)meshCount)
		return;

	for (int iMesh = 0; iMesh < meshCount; ++iMesh)
	{
		assert(iMesh < c_rvct_pgrnMeshBinding.size());
		if (!c_rvct_pgrnMeshBinding[iMesh])
			return;

		CGrannyMesh & rMesh = m_meshs[iMesh];
		if (rMesh.CanDeformPNTVertices())
			rMesh.DeformPNTVertices(dstBaseVertices, boneMatrices, iBoneMatrixCount, c_rvct_pgrnMeshBinding[iMesh]);
	}
}

int CGrannyModel::GetRigidVertexCount() const
{
	return m_rigidVtxCount;
}

int CGrannyModel::GetDeformVertexCount() const
{
	return m_deformVtxCount;
}

int CGrannyModel::GetVertexCount() const
{
	return m_vtxCount;
}

int CGrannyModel::GetMeshCount() const
{
	return m_pgrnModel ? m_pgrnModel->MeshBindingCount : 0;
}

granny_model* CGrannyModel::GetGrannyModelPointer()
{
	return m_pgrnModel;
}

LPDIRECT3DINDEXBUFFER8 CGrannyModel::GetD3DIndexBuffer() const
{
	return m_idxBuf.GetD3DIndexBuffer();
}

LPDIRECT3DVERTEXBUFFER8 CGrannyModel::GetPNTD3DVertexBuffer() const
{
	return m_pntVtxBuf.GetD3DVertexBuffer();
}

bool CGrannyModel::LockVertices(void** indicies, void** vertices) const
{
	if (!m_idxBuf.Lock(indicies))
		return false;

	if (!m_pntVtxBuf.Lock(vertices))
	{
		m_idxBuf.Unlock();
		return false;
	}

	return true;
}

void CGrannyModel::UnlockVertices() const
{
	m_idxBuf.Unlock();
	m_pntVtxBuf.Unlock();
}

bool CGrannyModel::LoadPNTVertices()
{
	if (m_rigidVtxCount <= 0)
		return true;

	assert(m_meshs != NULL);
#ifdef DIRECTX9EX
	if (!m_pntVtxBuf.Create(m_rigidVtxCount, m_dwFvF, D3DUSAGE_WRITEONLY, D3DPOOL_DEFAULT))
#else
	if (!m_pntVtxBuf.Create(m_rigidVtxCount, m_dwFvF, D3DUSAGE_WRITEONLY, D3DPOOL_MANAGED))
#endif
		return false;

	void* vertices;
	if (!m_pntVtxBuf.Lock(&vertices))
		return false;

	for (int m = 0; m < m_pgrnModel->MeshBindingCount; ++m)
	{
		CGrannyMesh& rMesh = m_meshs[m];
		rMesh.LoadPNTVertices(vertices);
	}

	m_pntVtxBuf.Unlock();
	return true;
}

bool CGrannyModel::LoadIndices()
{
	//assert(m_idxCount > 0);
	if (m_idxCount <= 0)
		return true;

	if (!m_idxBuf.Create(m_idxCount, D3DFMT_INDEX16))
		return false;

	void * indices;

	if (!m_idxBuf.Lock((void**)&indices))
		return false;

	for (int m = 0; m < m_pgrnModel->MeshBindingCount; ++m)
	{
		CGrannyMesh& rMesh = m_meshs[m];
		rMesh.LoadIndices(indices);
	}

	m_idxBuf.Unlock();
	return true;
}

bool CGrannyModel::LoadMeshs()
{
	assert(m_meshs == NULL);
	assert(m_pgrnModel != NULL);

	if (m_pgrnModel->MeshBindingCount <= 0)
		return true;

	granny_skeleton * pgrnSkeleton = m_pgrnModel->Skeleton;

	int vtxRigidPos = 0;
	int vtxDeformPos = 0;
	int vtxPos = 0;
	int idxPos = 0;

	int diffusePNTMeshNodeCount = 0;
	int blendPNTMeshNodeCount = 0;
	int blendPNT2MeshNodeCount = 0;

	int meshCount = GetMeshCount();
	m_meshs = new CGrannyMesh[meshCount];

	m_dwFvF = 0;
	m_bIsMultiTexCoord = false;

	for (int m = 0; m < meshCount; ++m)
	{
		CGrannyMesh& rMesh = m_meshs[m];
		granny_mesh* pgrnMesh = m_pgrnModel->MeshBindings[m].Mesh;

		if (GrannyMeshIsRigid(pgrnMesh))
		{
			if (!rMesh.CreateFromGrannyMeshPointer(pgrnSkeleton, pgrnMesh, vtxRigidPos, idxPos, m_kMtrlPal))
				return false;

			vtxRigidPos += GrannyGetMeshVertexCount(pgrnMesh);
		}
		else
		{
			if (!rMesh.CreateFromGrannyMeshPointer(pgrnSkeleton, pgrnMesh, vtxDeformPos, idxPos, m_kMtrlPal))
				return false;

			vtxDeformPos += GrannyGetMeshVertexCount(pgrnMesh);
			m_canDeformPNVertices |= rMesh.CanDeformPNTVertices();
		}
		m_bHaveBlendThing |= rMesh.HaveBlendThing();

		granny_int32x grni32xTypeCount = GrannyGetTotalTypeSize(pgrnMesh->PrimaryVertexData->VertexType) / 32;
		int i = 0;
		while (i < grni32xTypeCount)
		{
			if (NULL == pgrnMesh->PrimaryVertexData->VertexType[i].Name || 0 == strlen(pgrnMesh->PrimaryVertexData->VertexType[i].Name))
			{
				++i;
				continue;
			}
			if ( 0 == strcmp(pgrnMesh->PrimaryVertexData->VertexType[i].Name, GrannyVertexPositionName) )
				m_dwFvF |= D3DFVF_XYZ;
			else if ( 0 == strcmp(pgrnMesh->PrimaryVertexData->VertexType[i].Name, GrannyVertexNormalName) )
				m_dwFvF |= D3DFVF_NORMAL;
			else if ( 0 == strcmp(pgrnMesh->PrimaryVertexData->VertexType[i].Name, GrannyVertexTextureCoordinatesName"0") )
				m_dwFvF |= D3DFVF_TEX1;
			else if ( 0 == strcmp(pgrnMesh->PrimaryVertexData->VertexType[i].Name, GrannyVertexTextureCoordinatesName"1") )
			{
				m_dwFvF |= D3DFVF_TEX2;
				m_bIsMultiTexCoord = true;
			}
			++i;
		}

		vtxPos += GrannyGetMeshVertexCount(pgrnMesh);
		idxPos += GrannyGetMeshIndexCount(pgrnMesh);

		if (rMesh.GetTriGroupNodeList(CGrannyMaterial::TYPE_DIFFUSE_PNT))
			++diffusePNTMeshNodeCount;

		if (rMesh.GetTriGroupNodeList(CGrannyMaterial::TYPE_BLEND_PNT))
			++blendPNTMeshNodeCount;
	}

	m_meshNodeCapacity = diffusePNTMeshNodeCount + blendPNTMeshNodeCount + blendPNT2MeshNodeCount;
	m_meshNodes = new TMeshNode[m_meshNodeCapacity];

	for (int n = 0; n < meshCount; ++n)
	{
		CGrannyMesh& rMesh = m_meshs[n];
		granny_mesh* pgrnMesh = m_pgrnModel->MeshBindings[n].Mesh;

		CGrannyMesh::EType eMeshType = GrannyMeshIsRigid(pgrnMesh) ? CGrannyMesh::TYPE_RIGID : CGrannyMesh::TYPE_DEFORM;

		if (rMesh.GetTriGroupNodeList(CGrannyMaterial::TYPE_DIFFUSE_PNT))
			AppendMeshNode(eMeshType, CGrannyMaterial::TYPE_DIFFUSE_PNT, n);

		if (rMesh.GetTriGroupNodeList(CGrannyMaterial::TYPE_BLEND_PNT))
			AppendMeshNode(eMeshType, CGrannyMaterial::TYPE_BLEND_PNT, n);
	}

	// For Dungeon Block
	if ((D3DFVF_XYZ|D3DFVF_NORMAL|D3DFVF_TEX1|D3DFVF_TEX2) == m_dwFvF)
	{
		for (int n = 0; n < meshCount; ++n)
		{
			CGrannyMesh& rMesh = m_meshs[n];
			rMesh.SetPNT2Mesh();
		}
	}

	m_rigidVtxCount = vtxRigidPos;
	m_deformVtxCount = vtxDeformPos;

	m_vtxCount = vtxPos;
	m_idxCount = idxPos;
	return true;
}

BOOL CGrannyModel::CheckMeshIndex(int iIndex) const
{
	if (iIndex < 0)
		return FALSE;
	if (iIndex >= m_meshNodeSize)
		return FALSE;

	return TRUE;
}

void CGrannyModel::AppendMeshNode(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType, int iMesh)
{
	assert(m_meshNodeSize < m_meshNodeCapacity);

	TMeshNode& rMeshNode = m_meshNodes[m_meshNodeSize++];

	rMeshNode.iMesh = iMesh;
	rMeshNode.pMesh = m_meshs + iMesh;
	rMeshNode.pNextMeshNode = m_meshNodeLists[eMeshType][eMtrlType];
	m_meshNodeLists[eMeshType][eMtrlType] = &rMeshNode;
}

bool CGrannyModel::CreateFromGrannyModelPointer(granny_model* pgrnModel)
{
	assert(IsEmpty());

	m_pgrnModel = pgrnModel;

	if (!LoadMeshs())
		return false;

	if (!__LoadVertices())
		return false;

	if (!LoadIndices())
		return false;

#ifdef ENABLE_GPU_SKINNING
	// Create GPU skinning vertex buffer
	if (m_deformVtxCount > 0)
		CreateSkinnedVertexBuffer();
#endif

	AddReference();

	return true;
}

int CGrannyModel::GetIdxCount()
{
	return m_idxCount;
}

bool CGrannyModel::CreateDeviceObjects()
{
	if (m_rigidVtxCount > 0)
		if (!m_pntVtxBuf.CreateDeviceObjects())
			return false;

#ifdef ENABLE_GPU_SKINNING
	// D3DPOOL_DEFAULT buffers need to be recreated after device reset
	if (m_deformVtxCount > 0)
		CreateSkinnedVertexBuffer();
#endif

	if (m_idxCount > 0)
		if (!m_idxBuf.CreateDeviceObjects())
			return false;

	int meshCount = GetMeshCount();

	for (int i = 0; i < meshCount; ++i)
	{
		CGrannyMesh& rMesh = m_meshs[i];
		rMesh.RebuildTriGroupNodeList();
	}

	return true;
}

void CGrannyModel::DestroyDeviceObjects()
{
	m_pntVtxBuf.DestroyDeviceObjects();
#ifdef ENABLE_GPU_SKINNING
	// D3DPOOL_DEFAULT buffers must be destroyed on device reset
	DestroySkinnedVertexBuffer();
#endif
	m_idxBuf.DestroyDeviceObjects();
}

bool CGrannyModel::IsEmpty() const
{
	if (m_pgrnModel)
		return false;

	return true;
}

void CGrannyModel::Destroy()
{
	m_kMtrlPal.Clear();

	if (m_meshNodes)
		delete [] m_meshNodes;

	if (m_meshs)
		delete [] m_meshs;

	m_pntVtxBuf.Destroy();
#ifdef ENABLE_GPU_SKINNING
	if (m_lpd3dSkinnedVB)
	{
		m_lpd3dSkinnedVB->Release();
		m_lpd3dSkinnedVB = NULL;
	}
#endif
	m_idxBuf.Destroy();

	Initialize();
}

bool CGrannyModel::__LoadVertices()
{
	if (m_rigidVtxCount <= 0)
		return true;

	assert(m_meshs != NULL);

//	assert((m_dwFvF & (D3DFVF_XYZ|D3DFVF_NORMAL|D3DFVF_TEX1)) == m_dwFvF);
#ifdef DIRECTX9EX
	if (!m_pntVtxBuf.Create(m_rigidVtxCount, m_dwFvF, D3DUSAGE_WRITEONLY, D3DPOOL_DEFAULT))
#else
	if (!m_pntVtxBuf.Create(m_rigidVtxCount, m_dwFvF, D3DUSAGE_WRITEONLY, D3DPOOL_MANAGED))
#endif
		return false;

	void* vertices;
	if (!m_pntVtxBuf.Lock(&vertices))
		return false;

	for (int m = 0; m < m_pgrnModel->MeshBindingCount; ++m)
	{
		CGrannyMesh& rMesh = m_meshs[m];
		rMesh.NEW_LoadVertices(vertices);
	}

	m_pntVtxBuf.Unlock();
	return true;
}

void CGrannyModel::Initialize()
{
	memset(m_meshNodeLists, 0, sizeof(m_meshNodeLists));

	m_pgrnModel = NULL;
	m_meshs = NULL;
	m_meshNodes = NULL;

	m_meshNodeSize = 0;
	m_meshNodeCapacity = 0;

	m_rigidVtxCount = 0;
	m_deformVtxCount = 0;
	m_vtxCount = 0;
	m_idxCount = 0;

	m_canDeformPNVertices = false;

	m_dwFvF = 0;
	m_bIsMultiTexCoord = false;
	m_bHaveBlendThing = false;
#ifdef ENABLE_GPU_SKINNING
	m_lpd3dSkinnedVB = NULL;
#endif
}

#ifdef ENABLE_GPU_SKINNING
void CGrannyModel::DestroySkinnedVertexBuffer()
{
	if (m_lpd3dSkinnedVB)
	{
		m_lpd3dSkinnedVB->Release();
		m_lpd3dSkinnedVB = NULL;
	}
}

// GPU Skinning vertex type for GrannyCopyMeshVertices
// Matches TGPUSkinnedVertex structure exactly:
// - Position: float3 (12 bytes)
// - BoneWeights: NormalUInt8 x 4 (4 bytes, normalized to 0-1)
// - BoneIndices: UInt8 x 4 (4 bytes)
// - Normal: float3 (12 bytes)
// - TexCoord: float2 (8 bytes)
// Total: 40 bytes
static granny_data_type_definition s_GPUSkinnedVertexType[] =
{
	{GrannyReal32Member, GrannyVertexPositionName, 0, 3},
	{GrannyNormalUInt8Member, GrannyVertexBoneWeightsName, 0, 4},
	{GrannyUInt8Member, GrannyVertexBoneIndicesName, 0, 4},
	{GrannyReal32Member, GrannyVertexNormalName, 0, 3},
	{GrannyReal32Member, GrannyVertexTextureCoordinatesName "0", 0, 2},
	{GrannyEndMember},
};

bool CGrannyModel::CreateSkinnedVertexBuffer()
{
	GPUDebugLog("[SKINNED VB] CreateSkinnedVertexBuffer called");

	// Already created?
	if (m_lpd3dSkinnedVB)
	{
		GPUDebugLog("[SKINNED VB] Buffer already exists, returning true");
		return true;
	}

	if (!m_pgrnModel || m_deformVtxCount <= 0)
	{
		GPUDebugLog("[SKINNED VB] No model or no deform vertices (model=%p, deformCount=%d)", m_pgrnModel, m_deformVtxCount);
		return true;
	}

	// Check if D3D device is available
	if (!ms_lpd3dDevice)
	{
		GPUDebugLog("[SKINNED VB] ERROR: No D3D device!");
		return false;
	}

	// Use D3DPOOL_DEFAULT with proper device reset handling
	// TGPUSkinnedVertex = 40 bytes (matches s_GPUSkinnedVertexType)
	DWORD dwBufferSize = m_deformVtxCount * sizeof(TGPUSkinnedVertex);
	GPUDebugLog("[SKINNED VB] Creating buffer: deformVtxCount=%d, vtxSize=%d, totalSize=%d",
		m_deformVtxCount, (int)sizeof(TGPUSkinnedVertex), dwBufferSize);

	HRESULT hr = ms_lpd3dDevice->CreateVertexBuffer(
		dwBufferSize,
		D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC,
		0,  // No FVF - we use vertex declaration
		D3DPOOL_DEFAULT,
		&m_lpd3dSkinnedVB,
		NULL
	);

	if (FAILED(hr))
	{
		GPUDebugLog("[SKINNED VB] ERROR: CreateVertexBuffer FAILED (hr=0x%08X)", hr);
		TraceError("CGrannyModel::CreateSkinnedVertexBuffer - CreateVertexBuffer FAILED (hr=0x%08X)", hr);
		return false;
	}

	GPUDebugLog("[SKINNED VB] Buffer created successfully at %p", m_lpd3dSkinnedVB);

	// Lock buffer
	void* pVertices = NULL;
	hr = m_lpd3dSkinnedVB->Lock(0, dwBufferSize, (void**)&pVertices, 0);
	if (FAILED(hr))
	{
		GPUDebugLog("[SKINNED VB] ERROR: Lock failed (hr=0x%08X)", hr);
		TraceError("CGrannyModel::CreateSkinnedVertexBuffer - Lock failed (hr=0x%08X)", hr);
		m_lpd3dSkinnedVB->Release();
		m_lpd3dSkinnedVB = NULL;
		return false;
	}

	GPUDebugLog("[SKINNED VB] Buffer locked, filling vertex data...");

	// Reference approach: Use GrannyCopyMeshVertices with our target vertex type
	// This lets Granny handle all format conversion properly
	int currentVertex = 0;
	int meshCount = GetMeshCount();

	GPUDebugLog("[SKINNED VB] Processing %d meshes", meshCount);

	for (int iMesh = 0; iMesh < meshCount; ++iMesh)
	{
		granny_mesh* pGrnMesh = m_pgrnModel->MeshBindings[iMesh].Mesh;

		if (GrannyMeshIsRigid(pGrnMesh))
		{
			GPUDebugLog("[SKINNED VB] Mesh[%d] is RIGID, skipping", iMesh);
			continue;
		}

		int vertexCount = GrannyGetMeshVertexCount(pGrnMesh);
		GPUDebugLog("[SKINNED VB] Mesh[%d] DEFORMABLE: vertexCount=%d, startVertex=%d", iMesh, vertexCount, currentVertex);

		// Calculate destination pointer for this mesh's vertices
		TGPUSkinnedVertex* pDstVertices = ((TGPUSkinnedVertex*)pVertices) + currentVertex;

		// Use GrannyCopyMeshVertices like Reference
		// This properly converts from source format to our target format
		GrannyCopyMeshVertices(pGrnMesh, s_GPUSkinnedVertexType, pDstVertices);

		// DEBUG: Log first few vertices of each mesh
		int debugCount = min(3, vertexCount);
		for (int iVtx = 0; iVtx < debugCount; ++iVtx)
		{
			TGPUSkinnedVertex& vtx = pDstVertices[iVtx];
			GPUDebugLog("[SKINNED VB]   Vtx[%d]: Pos(%.2f,%.2f,%.2f) Weights(%d,%d,%d,%d) Indices(%d,%d,%d,%d) Sum=%d",
				iVtx,
				vtx.Position[0], vtx.Position[1], vtx.Position[2],
				vtx.BoneWeights[0], vtx.BoneWeights[1], vtx.BoneWeights[2], vtx.BoneWeights[3],
				vtx.BoneIndices[0], vtx.BoneIndices[1], vtx.BoneIndices[2], vtx.BoneIndices[3],
				vtx.BoneWeights[0] + vtx.BoneWeights[1] + vtx.BoneWeights[2] + vtx.BoneWeights[3]);
		}

		currentVertex += vertexCount;
	}

	m_lpd3dSkinnedVB->Unlock();
	GPUDebugLog("[SKINNED VB] Buffer unlocked, total vertices written: %d", currentVertex);
	GPUDebugLog("[SKINNED VB] CreateSkinnedVertexBuffer completed successfully");
	return true;
}
#endif // ENABLE_GPU_SKINNING



CGrannyModel::CGrannyModel()
{
	Initialize();
}

CGrannyModel::~CGrannyModel()
{
	Destroy();
}



//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
