#include "StdAfx.h"
#include "Mesh.h"
#include "Model.h"
#include "Material.h"

#ifdef ENABLE_MESH_SSE2_PERFORMANCE
#include "Deform.h"
#endif

granny_data_type_definition GrannyPNT3322VertexType[5] =
{
	{GrannyReal32Member, GrannyVertexPositionName, 0, 3},
	{GrannyReal32Member, GrannyVertexNormalName, 0, 3},
	{GrannyReal32Member, GrannyVertexTextureCoordinatesName"0", 0, 2},
	{GrannyReal32Member, GrannyVertexTextureCoordinatesName"1", 0, 2},
	{GrannyEndMember}
};



void CGrannyMesh::LoadIndices(void * dstBaseIndices)
{
	const granny_mesh * pgrnMesh = GetGrannyMeshPointer();

	TIndex * dstIndices = ((TIndex *)dstBaseIndices) + m_idxBasePos;
	GrannyCopyMeshIndices(pgrnMesh, sizeof(TIndex), dstIndices);
}

void CGrannyMesh::LoadPNTVertices(void * dstBaseVertices)
{
	const granny_mesh * pgrnMesh = GetGrannyMeshPointer();

	if (!GrannyMeshIsRigid(pgrnMesh))
		return;

	TPNTVertex * dstVertices = ((TPNTVertex *)dstBaseVertices) + m_vtxBasePos;
	GrannyCopyMeshVertices(pgrnMesh, m_pgrnMeshType, dstVertices);
}

void CGrannyMesh::NEW_LoadVertices(void * dstBaseVertices)
{
	const granny_mesh * pgrnMesh = GetGrannyMeshPointer();

	if (!GrannyMeshIsRigid(pgrnMesh))
		return;

	TPNTVertex * dstVertices = ((TPNTVertex *)dstBaseVertices) + m_vtxBasePos;
	GrannyCopyMeshVertices(pgrnMesh, m_pgrnMeshType, dstVertices);
}



void CGrannyMesh::DeformPNTVertices(void* dstBaseVertices, D3DXMATRIX* boneMatrices, int iBoneMatrixCount, granny_mesh_binding* pgrnMeshBinding) const
{
	assert(dstBaseVertices != NULL);
	assert(boneMatrices != NULL);
	assert(m_pgrnMeshDeformer != NULL);
	if (!dstBaseVertices || !boneMatrices || iBoneMatrixCount <= 0 || !pgrnMeshBinding || !m_pgrnMeshDeformer)
		return;

	const granny_mesh* pgrnMesh = GetGrannyMeshPointer();
	if (!pgrnMesh)
		return;


	TPNTVertex* srcVertices = (TPNTVertex*) GrannyGetMeshVertices(pgrnMesh);
	TPNTVertex* dstVertices = ((TPNTVertex*) dstBaseVertices) + m_vtxBasePos;

	int vtxCount = GrannyGetMeshVertexCount(pgrnMesh);
	// DEV: nie uruchamiamy deformera dla pustego mesha ani braku danych z Granny.
	if (!srcVertices || vtxCount <= 0)
		return;

	// WORK
#if GrannyProductMinorVersion==4
	int * boneIndices = GrannyGetMeshBindingToBoneIndices(pgrnMeshBinding);
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8 || GrannyProductMinorVersion==7
	const granny_int32x* boneIndices = GrannyGetMeshBindingToBoneIndices(pgrnMeshBinding);
#else
#error "unknown granny version"
#endif
	// END_OF_WORK

#ifdef ENABLE_MESH_SSE2_PERFORMANCE
	extern bool CPU_HAS_SSE2;
	const int iBoneBindingCount = GrannyGetMeshBindingBoneCount(pgrnMeshBinding);
	const bool bUseSSE2Deformer = CPU_HAS_SSE2 && m_canUseSSE2Deformer &&
		__CanUseSSE2Deformer(boneIndices, iBoneBindingCount, iBoneMatrixCount);
#ifdef __PERFORMANCE_CHECKER__
	const DWORD dwDeformStart = timeGetTime();
#endif
	if (bUseSSE2Deformer) {
		DeformPWNT3432toGrannyPNGBT33332(
			vtxCount,
			srcVertices,
			dstVertices,
			boneIndices,
			(granny_matrix_4x4 const*)boneMatrices,
			sizeof(granny_pwnt3432_vertex),
			sizeof(granny_pwnt3432_vertex),
			sizeof(granny_pnt332_vertex)
		);
	}
	else {
		GrannyDeformVertices(
			m_pgrnMeshDeformer,
			boneIndices,
			(float *)boneMatrices,
			vtxCount,
			srcVertices,
			dstVertices);
	}
#ifdef __PERFORMANCE_CHECKER__
	// DEV: profil jest aktywny tylko w buildzie diagnostycznym i sumuje wiele malych wywolan.
	static DWORD s_dwSSE2Elapsed = 0;
	static DWORD s_dwGrannyElapsed = 0;
	static DWORD s_dwSSE2Calls = 0;
	static DWORD s_dwGrannyCalls = 0;
	static DWORD s_dwSSE2Vertices = 0;
	static DWORD s_dwGrannyVertices = 0;
	if (bUseSSE2Deformer)
	{
		s_dwSSE2Elapsed += timeGetTime() - dwDeformStart;
		++s_dwSSE2Calls;
		s_dwSSE2Vertices += vtxCount;
	}
	else
	{
		s_dwGrannyElapsed += timeGetTime() - dwDeformStart;
		++s_dwGrannyCalls;
		s_dwGrannyVertices += vtxCount;
	}

	if (((s_dwSSE2Calls + s_dwGrannyCalls) % 2048) == 0)
		Tracef("MESH_DEFORM_PROFILE: SSE calls %u vertices %u time %u ms, Granny calls %u vertices %u time %u ms\\n", s_dwSSE2Calls, s_dwSSE2Vertices, s_dwSSE2Elapsed, s_dwGrannyCalls, s_dwGrannyVertices, s_dwGrannyElapsed);

	if (bUseSSE2Deformer)
	{
		static bool s_bSSE2DeformerValidated = false;
		if (!s_bSSE2DeformerValidated)
		{
			std::vector<granny_pnt332_vertex> referenceVertices(vtxCount);
			GrannyDeformVertices(
				m_pgrnMeshDeformer,
				boneIndices,
				(float *)boneMatrices,
				vtxCount,
				srcVertices,
				&referenceVertices[0]);

			const granny_pnt332_vertex* c_pSSE2Vertices = (const granny_pnt332_vertex*)dstVertices;
			bool bSameResult = true;
			float fMaxDifference = 0.0f;
			for (int iVertex = 0; iVertex < vtxCount && bSameResult; ++iVertex)
			{
				for (int iElement = 0; iElement < 3; ++iElement)
				{
					float fDifference = c_pSSE2Vertices[iVertex].Position[iElement] - referenceVertices[iVertex].Position[iElement];
					if (fDifference < 0.0f)
						fDifference = -fDifference;
					if (fDifference != fDifference || fDifference > 0.0001f)
					{
						bSameResult = false;
						break;
					}
					if (fMaxDifference < fDifference)
						fMaxDifference = fDifference;

					fDifference = c_pSSE2Vertices[iVertex].Normal[iElement] - referenceVertices[iVertex].Normal[iElement];
					if (fDifference < 0.0f)
						fDifference = -fDifference;
					if (fDifference != fDifference || fDifference > 0.0001f)
					{
						bSameResult = false;
						break;
					}
					if (fMaxDifference < fDifference)
						fMaxDifference = fDifference;
				}

				if (c_pSSE2Vertices[iVertex].UV[0] != referenceVertices[iVertex].UV[0] ||
					c_pSSE2Vertices[iVertex].UV[1] != referenceVertices[iVertex].UV[1])
					bSameResult = false;
			}

			// DEV: referencja Granny kontroluje pierwszy rzeczywisty przypadek bez obciazania builda produkcyjnego.
			if (bSameResult)
				Tracef("MESH_SSE_VALIDATE: Granny match, max difference %.7f\\n", fMaxDifference);
			else
				TraceError("MESH_SSE_VALIDATE: result differs from Granny");

			s_bSSE2DeformerValidated = true;
		}
	}
#endif
#else
	GrannyDeformVertices(
		m_pgrnMeshDeformer,
		boneIndices,
		(float *)boneMatrices,
		vtxCount,
		srcVertices,
		dstVertices);
#endif

}



bool CGrannyMesh::CanDeformPNTVertices() const
{
	return m_canDeformPNTVertex;
}

const granny_mesh * CGrannyMesh::GetGrannyMeshPointer() const
{
	return m_pgrnMesh;
}

const CGrannyMesh::TTriGroupNode * CGrannyMesh::GetTriGroupNodeList(CGrannyMaterial::EType eMtrlType) const
{
	return m_triGroupNodeLists[eMtrlType];
}

int CGrannyMesh::GetVertexCount() const
{
	assert(m_pgrnMesh!=NULL);
	return GrannyGetMeshVertexCount(m_pgrnMesh);
}

int CGrannyMesh::GetVertexBasePosition() const
{
	return m_vtxBasePos;
}

int CGrannyMesh::GetIndexBasePosition() const
{
	return m_idxBasePos;
}

// WORK
#if GrannyProductMinorVersion==4
int * CGrannyMesh::GetDefaultBoneIndices() const
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8 || GrannyProductMinorVersion==7
const granny_int32x * CGrannyMesh::GetDefaultBoneIndices() const
#else
#error "unknown granny version"
#endif
{
	return GrannyGetMeshBindingToBoneIndices(m_pgrnMeshBindingTemp);
}
// END_OF_WORK

bool CGrannyMesh::IsEmpty() const
{
	if (m_pgrnMesh)
		return false;

	return true;
}

bool CGrannyMesh::CreateFromGrannyMeshPointer(granny_skeleton * pgrnSkeleton, granny_mesh * pgrnMesh, int vtxBasePos, int idxBasePos, CGrannyMaterialPalette& rkMtrlPal)
{
	assert(IsEmpty());

	m_pgrnMesh = pgrnMesh;
	m_vtxBasePos = vtxBasePos;
	m_idxBasePos = idxBasePos;

	if (m_pgrnMesh->BoneBindingCount < 0)
		return true;

	// WORK
	m_pgrnMeshBindingTemp = GrannyNewMeshBinding(m_pgrnMesh, pgrnSkeleton, pgrnSkeleton);
	// END_OF_WORK

	if (!GrannyMeshIsRigid(m_pgrnMesh))
	{
		m_canDeformPNTVertex = true;

		granny_data_type_definition * pgrnInputType = GrannyGetMeshVertexType(m_pgrnMesh);
		granny_data_type_definition * pgrnOutputType = m_pgrnMeshType;

#ifdef ENABLE_MESH_SSE2_PERFORMANCE
		m_canUseSSE2Deformer =
			GrannyDataTypesAreEqual(pgrnInputType, GrannyPWNT3432VertexType) &&
		GrannyDataTypesAreEqual(pgrnOutputType, GrannyPNT332VertexType) &&
		__InitializeSSE2Deformer();
#endif

#if GrannyProductMinorVersion==4
		m_pgrnMeshDeformer = GrannyNewMeshDeformer(pgrnInputType, pgrnOutputType, GrannyDeformPositionNormal);
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8 || GrannyProductMinorVersion==7
		m_pgrnMeshDeformer = GrannyNewMeshDeformer(pgrnInputType, pgrnOutputType, GrannyDeformPositionNormal, GrannyDontAllowUncopiedTail);
		// m_pgrnMeshDeformer = GrannyNewMeshDeformer(pgrnInputType, pgrnOutputType, GrannyDeformPositionNormal, GrannyAllowUncopiedTail);
#else
#error "unknown granny version"
#endif
		assert(m_pgrnMeshDeformer != NULL && "Cannot create mesh deformer");
	}

	// Two Side Mesh
	if (!strncmp(m_pgrnMesh->Name, "2x", 2))
		m_isTwoSide = true;

	if (!LoadMaterials(rkMtrlPal))
		return false;

	if (!LoadTriGroupNodeList(rkMtrlPal))
		return false;

	return true;
}

bool CGrannyMesh::LoadTriGroupNodeList(CGrannyMaterialPalette& rkMtrlPal)
{
	assert(m_pgrnMesh != NULL);
	assert(m_triGroupNodes == NULL);

	int mtrlCount		= m_pgrnMesh->MaterialBindingCount;
	if (mtrlCount <= 0)
		return true;

	int GroupNodeCount	= GrannyGetMeshTriangleGroupCount(m_pgrnMesh);
	if (GroupNodeCount <= 0)
		return true;

	m_triGroupNodes		= new TTriGroupNode[GroupNodeCount];

	const granny_tri_material_group * c_pgrnTriGroups = GrannyGetMeshTriangleGroups(m_pgrnMesh);

	for (int g = 0; g < GroupNodeCount; ++g)
	{
		const granny_tri_material_group & c_rgrnTriGroup = c_pgrnTriGroups[g];
		TTriGroupNode * pTriGroupNode = m_triGroupNodes + g;

		pTriGroupNode->idxPos = m_idxBasePos + c_rgrnTriGroup.TriFirst * 3;
		pTriGroupNode->triCount = c_rgrnTriGroup.TriCount;

		int iMtrl = c_rgrnTriGroup.MaterialIndex;
		if (iMtrl < 0 || iMtrl >= mtrlCount)
		{
			pTriGroupNode->mtrlIndex=0;//m_mtrlIndexVector[iMtrl];
		}
		else
		{
			pTriGroupNode->mtrlIndex=m_mtrlIndexVector[iMtrl];
		}

		const CGrannyMaterial& rkMtrl=rkMtrlPal.GetMaterialRef(pTriGroupNode->mtrlIndex);
		pTriGroupNode->pNextTriGroupNode		= m_triGroupNodeLists[rkMtrl.GetType()];
		m_triGroupNodeLists[rkMtrl.GetType()]	= pTriGroupNode;

	}

	return true;
}

void CGrannyMesh::RebuildTriGroupNodeList()
{
	assert(!"CGrannyMesh::RebuildTriGroupNodeList() - Why should you rebuild it -?");
	/*
	int mtrlCount = m_pgrnMesh->MaterialBindingCount;
	int GroupNodeCount = GrannyGetMeshTriangleGroupCount(m_pgrnMesh);

	if (GroupNodeCount <= 0)
		return;

	const granny_tri_material_group * c_pgrnTriGroups = GrannyGetMeshTriangleGroups(m_pgrnMesh);

	for (int g = 0; g < GroupNodeCount; ++g)
	{
		const granny_tri_material_group& c_rgrnTriGroup = c_pgrnTriGroups[g];
		TTriGroupNode * pTriGroupNode = m_triGroupNodes + g;

		int iMtrl = c_rgrnTriGroup.MaterialIndex;

		if (iMtrl >= 0 && iMtrl < mtrlCount)
		{
			CGrannyMaterial & rMtrl = m_mtrls[iMtrl];

			pTriGroupNode->lpd3dTextures[0] = rMtrl.GetD3DTexture(0);
			pTriGroupNode->lpd3dTextures[1] = rMtrl.GetD3DTexture(1);

		}
	}
	*/
}

bool CGrannyMesh::LoadMaterials(CGrannyMaterialPalette& rkMtrlPal)
{
	assert(m_pgrnMesh != NULL);

	if (m_pgrnMesh->MaterialBindingCount <= 0)
		return true;

	int mtrlCount = m_pgrnMesh->MaterialBindingCount;
	bool bHaveBlendThing = false;

	for (int m = 0; m < mtrlCount; ++m)
	{
		granny_material* pgrnMaterial = m_pgrnMesh->MaterialBindings[m].Material;
		DWORD mtrlIndex=rkMtrlPal.RegisterMaterial(pgrnMaterial);
		m_mtrlIndexVector.push_back(mtrlIndex);
		bHaveBlendThing |= rkMtrlPal.GetMaterialRef(mtrlIndex).GetType() == CGrannyMaterial::TYPE_BLEND_PNT;
	}
	m_bHaveBlendThing = bHaveBlendThing;

	return true;
}

bool CGrannyMesh::IsTwoSide() const
{
	return m_isTwoSide;
}

void CGrannyMesh::SetPNT2Mesh()
{
	m_pgrnMeshType = GrannyPNT3322VertexType;
	m_canUseSSE2Deformer = false;
}

#ifdef ENABLE_MESH_SSE2_PERFORMANCE
bool CGrannyMesh::__InitializeSSE2Deformer()
{
	const int iVertexCount = GrannyGetMeshVertexCount(m_pgrnMesh);
	const int iBoneBindingCount = m_pgrnMesh->BoneBindingCount;
	const granny_pwnt3432_vertex* c_pVertices = (const granny_pwnt3432_vertex*)GrannyGetMeshVertices(m_pgrnMesh);
	if (!c_pVertices || iVertexCount <= 0 || iBoneBindingCount <= 0)
		return false;

	m_iSSE2MaxBoneIndex = -1;
	for (int iVertex = 0; iVertex < iVertexCount; ++iVertex)
	{
		const granny_pwnt3432_vertex& c_rVertex = c_pVertices[iVertex];
		for (int iWeight = 0; iWeight < 4; ++iWeight)
		{
			if (!c_rVertex.BoneWeights[iWeight])
				continue;

			const int iBoneIndex = c_rVertex.BoneIndices[iWeight];
			if (iBoneIndex >= iBoneBindingCount)
			{
				// DEV: uszkodzony indeks pozostaje na bezpiecznej sciezce deformera Granny.
				TraceError("CGrannyMesh::__InitializeSSE2Deformer: invalid bone index %d/%d", iBoneIndex, iBoneBindingCount);
				return false;
			}

			if (m_iSSE2MaxBoneIndex < iBoneIndex)
				m_iSSE2MaxBoneIndex = iBoneIndex;
		}
	}

	return true;
}

bool CGrannyMesh::__CanUseSSE2Deformer(const granny_int32x* c_pBoneIndices, int iBoneBindingCount, int iBoneMatrixCount) const
{
	if (m_iSSE2MaxBoneIndex < 0)
		return true;

	if (iBoneMatrixCount <= 0)
		return false;

	if (!c_pBoneIndices)
		return m_iSSE2MaxBoneIndex < iBoneMatrixCount;

	if (iBoneBindingCount <= m_iSSE2MaxBoneIndex)
		return false;

	// DEV: sprawdzamy tylko tablice kosci, a nie kazdy vertex w goracej petli SIMD.
	for (int iBone = 0; iBone <= m_iSSE2MaxBoneIndex; ++iBone)
	{
		if (c_pBoneIndices[iBone] < 0 || c_pBoneIndices[iBone] >= iBoneMatrixCount)
			return false;
	}

	return true;
}
#endif

void CGrannyMesh::Destroy()
{
	if (m_triGroupNodes)
		delete [] m_triGroupNodes;

	m_mtrlIndexVector.clear();

	// WORK
	if (m_pgrnMeshBindingTemp)
		GrannyFreeMeshBinding(m_pgrnMeshBindingTemp);
	// END_OF_WORK

    if (m_pgrnMeshDeformer)
		GrannyFreeMeshDeformer(m_pgrnMeshDeformer);

	Initialize();
}

void CGrannyMesh::Initialize()
{
	for (int r = 0; r < CGrannyMaterial::TYPE_MAX_NUM; ++r)
		m_triGroupNodeLists[r] = NULL;

	m_pgrnMeshType = GrannyPNT332VertexType;
	m_pgrnMesh = NULL;
	// WORK
	m_pgrnMeshBindingTemp = NULL;
	// END_OF_WORK
	m_pgrnMeshDeformer = NULL;

	m_triGroupNodes = NULL;

	m_vtxBasePos = 0;
	m_idxBasePos = 0;

	m_canDeformPNTVertex = false;
	m_canUseSSE2Deformer = false;
#ifdef ENABLE_MESH_SSE2_PERFORMANCE
	m_iSSE2MaxBoneIndex = -1;
#endif
	m_isTwoSide = false;
	m_bHaveBlendThing = false;
}

CGrannyMesh::CGrannyMesh()
{
	Initialize();
}

CGrannyMesh::~CGrannyMesh()
{
	Destroy();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
