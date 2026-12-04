#include "StdAfx.h"
#include "../eterbase/Debug.h"
#include "ModelInstance.h"
#include "Model.h"
#ifdef ENABLE_GPU_SKINNING
#include "ModelShader.h"
#endif
void CGrannyModelInstance::Update(DWORD dwAniFPS)
{
	if (!dwAniFPS)
		return;

	const DWORD c_dwCurUpdateFrame = (DWORD) (GetLocalTime() * ANIFPS_MAX);
	const DWORD ANIFPS_STEP = ANIFPS_MAX/dwAniFPS;
	if (c_dwCurUpdateFrame>ANIFPS_STEP && c_dwCurUpdateFrame/ANIFPS_STEP==m_dwOldUpdateFrame/ANIFPS_STEP)
		return;

	m_dwOldUpdateFrame=c_dwCurUpdateFrame;

	//DWORD t1=timeGetTime();
	GrannyFreeCompletedModelControls(m_pgrnModelInstance); //@fixme029
	GrannySetModelClock(m_pgrnModelInstance, GetLocalTime());
	//DWORD t2=timeGetTime();

#ifdef __PERFORMANCE_CHECKER__
	{
		static FILE* fp=fopen("perf_grn_setmodelclock.txt", "w");

		if (t2-t1>3)
		{
			fprintf(fp, "%f:%x:- GrannySetModelClock(time=%f) = %dms\n", timeGetTime()/1000.0f, this, GetLocalTime(), t2-t1);
			fflush(fp);
		}
	}
#endif
}

void CGrannyModelInstance::UpdateLocalTime(float fElapsedTime)
{
	m_fSecondsElapsed = fElapsedTime;
	m_fLocalTime += fElapsedTime;
}

void CGrannyModelInstance::UpdateTransform(D3DXMATRIX * pMatrix, float fSecondsElapsed)
{
	if (!m_pgrnModelInstance)
	{
		TraceError("CGrannyModelIstance::UpdateTransform - m_pgrnModelInstance = NULL");
		return;
	}
#if GrannyProductMinorVersion==4
	GrannyUpdateModelMatrix(m_pgrnModelInstance, fSecondsElapsed, (const float *) pMatrix, (float *) pMatrix);
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8 || GrannyProductMinorVersion==7
	GrannyUpdateModelMatrix(m_pgrnModelInstance, fSecondsElapsed, (const float *) pMatrix, (float *) pMatrix, false);
#else
#error "unknown granny version"
#endif
	//Tracef("%f %f %f",pMatrix->_41,pMatrix->_42,pMatrix->_43);
}

void CGrannyModelInstance::Deform(const D3DXMATRIX * c_pWorldMatrix)
{


	if (IsEmpty())
		return;

	// DELETED
	//m_pgrnWorldPose = m_pgrnWorldPoseReal;
	/////////////////////////////////////////////

	UpdateWorldPose();
	UpdateWorldMatrices(c_pWorldMatrix);

#ifdef ENABLE_GPU_SKINNING
	// Skip CPU deforming when GPU skinning is active
	// The GPU shader handles bone blending, so GrannyDeformVertices is not needed
	if (CanUseGPUSkinning())
		return;
#endif

	if (m_pModel->CanDeformPNTVertices())
	{
		// WORK
		CGraphicVertexBuffer& rkDeformableVertexBuffer = __GetDeformableVertexBufferRef();
		TPNTVertex* pntVertices;
		if (rkDeformableVertexBuffer.LockRange(m_pModel->GetDeformVertexCount(), (void **)&pntVertices))
		{
			DeformPNTVertices(pntVertices);
			rkDeformableVertexBuffer.Unlock();
		}
		else
		{
			TraceError("GRANNY DEFORM DYNAMIC BUFFER LOCK ERROR");
		}
		// END_OF_WORK
	}
}

//////////////////////////////////////////////////////
class CGrannyLocalPose
{
	public:
		CGrannyLocalPose()
		{
			m_pgrnLocalPose = NULL;
			m_boneCount = 0;
		}

		virtual ~CGrannyLocalPose()
		{
			if (m_pgrnLocalPose)
				GrannyFreeLocalPose(m_pgrnLocalPose);
		}

		granny_local_pose * Get(int boneCount)
		{
			if (m_pgrnLocalPose)
			{
				if (m_boneCount >= boneCount)
					return m_pgrnLocalPose;

				GrannyFreeLocalPose(m_pgrnLocalPose);
			}

			m_boneCount = boneCount;
			m_pgrnLocalPose = GrannyNewLocalPose(m_boneCount);
			return m_pgrnLocalPose;
		}

	private:
		granny_local_pose *	m_pgrnLocalPose;
		int					m_boneCount;
};
//////////////////////////////////////////////////////

void CGrannyModelInstance::UpdateSkeleton(const D3DXMATRIX * c_pWorldMatrix, float /*fLocalTime*/)
{
	// DELETED
	//m_pgrnWorldPose = m_pgrnWorldPoseReal;
	///////////////////////////////////////////
	UpdateWorldPose();
	UpdateWorldMatrices(c_pWorldMatrix);
}

void CGrannyModelInstance::UpdateWorldPose()
{
	// WEP	= m_iParentBoneIndex != 0 -> UpdateWorldPose(O)
	// LOD	= UpdateWorldPose(O)
	// Hair	= UpdateWorldPose(X)

	if (m_ppkSkeletonInst)
		if (*m_ppkSkeletonInst!=this)
			return;

	static CGrannyLocalPose s_SharedLocalPose;

	granny_skeleton * pgrnSkeleton = GrannyGetSourceSkeleton(m_pgrnModelInstance);
	granny_local_pose * pgrnLocalPose = s_SharedLocalPose.Get(pgrnSkeleton->BoneCount);

	const float * pAttachBoneMatrix = (mc_pParentInstance) ? mc_pParentInstance->GetBoneMatrixPointer(m_iParentBoneIndex) : NULL;

	GrannySampleModelAnimationsAccelerated(m_pgrnModelInstance, pgrnSkeleton->BoneCount, pAttachBoneMatrix, pgrnLocalPose, __GetWorldPosePtr());
	/*
	GrannySampleModelAnimations(m_pgrnModelInstance, 0, pgrnSkeleton->BoneCount, pgrnLocalPose);
	GrannyBuildWorldPose(pgrnSkeleton, 0, pgrnSkeleton->BoneCount, pgrnLocalPose, pAttachBoneMatrix, m_pgrnWorldPose);
	*/
	GrannyFreeCompletedModelControls(m_pgrnModelInstance);
}

void CGrannyModelInstance::UpdateWorldMatrices(const D3DXMATRIX* c_pWorldMatrix)
{
	// NO_MESH_BUG_FIX
	if (!m_meshMatrices)
		return;
	// END_OF_NO_MESH_BUG_FIX

	assert(m_pModel != NULL);
	assert(ms_lpd3dMatStack != NULL);

#ifdef ENABLE_GPU_SKINNING
	// Store the world transform for GPU skinning (like Reference: m_worldTransform)
	m_matWorldTransform = *c_pWorldMatrix;

	// DEBUG: Comprehensive logging
	static int s_iCallCount = 0;
	s_iCallCount++;
	if (s_iCallCount <= 20)
	{
		GPUDebugLog("[UPDATE] UpdateWorldMatrices call #%d", s_iCallCount);
		GPUDebugLog("  MeshCount: %d, BindingSize: %d", m_pModel->GetMeshCount(), (int)m_vct_pgrnMeshBinding.size());
		GPUDebugLog("  WorldMatrix translation: (%.2f, %.2f, %.2f)", c_pWorldMatrix->_41, c_pWorldMatrix->_42, c_pWorldMatrix->_43);
		GPUDebugMatrix("InputWorldMatrix", *c_pWorldMatrix);
	}
#endif

	int meshCount = m_pModel->GetMeshCount();

	granny_world_pose* pWorldPose = __GetWorldPosePtr();
	if (!pWorldPose)
	{
#ifdef ENABLE_GPU_SKINNING
		static int s_iNoSkeletonCount = 0;
		if (s_iNoSkeletonCount++ < 5)
		{
			GPUDebugLog("[UPDATE] No world pose (rigid-only model like weapon) - using passed world matrix directly");
		}
#endif
		// For rigid-only models (weapons) without a skeleton, use the passed world matrix directly
		// This is the attachment bone transform from the parent character
		for (int i = 0; i < meshCount; ++i)
		{
			m_meshMatrices[i] = *c_pWorldMatrix;
		}
		return;
	}

	granny_matrix_4x4 * pgrnMatCompositeBuffer = GrannyGetWorldPoseComposite4x4Array(pWorldPose);
	D3DXMATRIX * boneMatrices = (D3DXMATRIX *) pgrnMatCompositeBuffer;

#ifdef ENABLE_GPU_SKINNING
	if (s_iCallCount <= 5)
	{
		GPUDebugLog("  Granny bone matrices pointer: %p", boneMatrices);
		if (boneMatrices)
		{
			GPUDebugLog("  Granny bone[0] translation: (%.2f, %.2f, %.2f)", boneMatrices[0]._41, boneMatrices[0]._42, boneMatrices[0]._43);
		}
	}
#endif

	for (int i = 0; i < meshCount; ++i)
	{
		D3DXMATRIX & rWorldMatrix = m_meshMatrices[i];

		const CGrannyMesh * pMesh = m_pModel->GetMeshPointer(i);

		// WORK
#if GrannyProductMinorVersion==4
		int * boneIndices = __GetMeshBoneIndices(i);
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8 || GrannyProductMinorVersion==7
		const granny_int32x * boneIndices = __GetMeshBoneIndices(i);
#else
#error "unknown granny version"
#endif
		// END_OF_WORK

		if (pMesh->CanDeformPNTVertices())
		{
			rWorldMatrix = *c_pWorldMatrix;

#ifdef ENABLE_GPU_SKINNING
			// GPU Skinning: Pre-compute bone matrices for this deformable mesh
			// BUG #2 FIX: Skip GPU bone matrix computation when world matrix is identity
			// (Transform() hasn't been called yet, so position is wrong)
			bool bWorldMatrixValid = (c_pWorldMatrix->_41 != 0.0f ||
			                          c_pWorldMatrix->_42 != 0.0f ||
			                          c_pWorldMatrix->_43 != 0.0f);

			if (bWorldMatrixValid && i < (int)m_vct_pgrnMeshBinding.size() && m_vct_pgrnMeshBinding[i])
			{
				granny_mesh_binding* pMeshBinding = m_vct_pgrnMeshBinding[i];
				int numMeshBones = GrannyGetMeshBindingBoneCount(pMeshBinding);

				std::vector<D3DXMATRIX>& vecBoneMatrices = m_meshToMatrices[i];
				vecBoneMatrices.clear();

				if (s_iCallCount <= 5)
				{
					GPUDebugLog("  Mesh[%d] DEFORMABLE: numMeshBones=%d", i, numMeshBones);
				}

				for (int b = 0; b < numMeshBones; ++b)
				{
					int skelIdx = boneIndices[b];
					D3DXMATRIX matResult;
					D3DXMatrixMultiply(&matResult, &boneMatrices[skelIdx], c_pWorldMatrix);
					vecBoneMatrices.push_back(matResult);

					if (s_iCallCount <= 3 && b < 2)
					{
						GPUDebugLog("    Bone[%d] skelIdx=%d:", b, skelIdx);
						GPUDebugLog("      GrannyBone trans: (%.2f, %.2f, %.2f)", boneMatrices[skelIdx]._41, boneMatrices[skelIdx]._42, boneMatrices[skelIdx]._43);
						GPUDebugLog("      Result trans: (%.2f, %.2f, %.2f)", matResult._41, matResult._42, matResult._43);
					}
				}

				if (s_iCallCount <= 5)
				{
					GPUDebugLog("  -> Stored %d bone matrices in m_meshToMatrices[%d]", numMeshBones, i);
				}
			}
			else
			{
				// World matrix invalid OR no valid binding - clear matrices to force CPU fallback
				m_meshToMatrices.erase(i);
				if (s_iCallCount <= 5)
				{
					if (!bWorldMatrixValid)
					{
						GPUDebugLog("  Mesh[%d] DEFORMABLE but WORLD MATRIX INVALID (identity) - CPU fallback", i);
					}
					else
					{
						GPUDebugLog("  Mesh[%d] DEFORMABLE but NO BINDING (i=%d, bindSize=%d) - CPU fallback", i, i, (int)m_vct_pgrnMeshBinding.size());
					}
				}
			}
#endif
		}
		else
		{
#if GrannyProductMinorVersion==4
			int iBone = *boneIndices;
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8 || GrannyProductMinorVersion==7
			const granny_int32x iBone = *boneIndices;
#else
#error "unknown granny version"
#endif
			D3DXMatrixMultiply(&rWorldMatrix, &boneMatrices[iBone], c_pWorldMatrix);

#ifdef ENABLE_GPU_SKINNING
			if (s_iCallCount <= 5)
			{
				GPUDebugLog("  Mesh[%d] RIGID: boneIdx=%d, trans: (%.2f, %.2f, %.2f)", i, iBone, rWorldMatrix._41, rWorldMatrix._42, rWorldMatrix._43);
			}
#endif
		}
	}

#ifdef _TEST
	TEST_matWorld = *c_pWorldMatrix;
#endif
}
void CGrannyModelInstance::DeformPNTVertices(void * pvDest)
{
	assert(m_pModel != NULL);
	assert(m_pModel->CanDeformPNTVertices());
	if (!m_pModel || !m_pModel->CanDeformPNTVertices() || !pvDest)
		return;

	// WORK
	granny_world_pose* pgrnWorldPose = __GetWorldPosePtr();
	if (!pgrnWorldPose)
		return;

	D3DXMATRIX* boneMatrices = (D3DXMATRIX*)GrannyGetWorldPoseComposite4x4Array(pgrnWorldPose);
	const int iBoneMatrixCount = GrannyGetWorldPoseBoneCount(pgrnWorldPose);
	// DEV: tablica pozy musi zawierac przynajmniej jedna macierz przed deformacja CPU.
	if (!boneMatrices || iBoneMatrixCount <= 0)
		return;

	m_pModel->DeformPNTVertices(pvDest, boneMatrices, iBoneMatrixCount, m_vct_pgrnMeshBinding);
	// END_OF_WORK
}


//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
