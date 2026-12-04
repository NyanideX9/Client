#pragma once

#include "../eterlib/GrpVertexBuffer.h"
#include "../eterlib/GrpIndexBuffer.h"
#include "../eterlib/GrpBase.h"
#include "Mesh.h"

class CGrannyModel : public CReferenceObject, public CGraphicBase
{
	public:
		typedef struct SMeshNode
		{
			int					iMesh;
			const CGrannyMesh * pMesh;
			SMeshNode *			pNextMeshNode;
		} TMeshNode;

	public:
		CGrannyModel();
		virtual ~CGrannyModel();

		bool IsEmpty() const;
		bool CreateFromGrannyModelPointer(granny_model* pgrnModel);
		bool CreateDeviceObjects();
		void DestroyDeviceObjects();
		void Destroy();

		int GetRigidVertexCount() const;
		int GetDeformVertexCount() const;
		int GetVertexCount() const;

		bool CanDeformPNTVertices() const;
		void DeformPNTVertices(void* dstBaseVertices, D3DXMATRIX* boneMatrices, int iBoneMatrixCount, const std::vector<granny_mesh_binding*>& c_rvct_pgrnMeshBinding) const;

		int GetIdxCount();
		int GetMeshCount() const;
		CGrannyMesh * GetMeshPointer(int iMesh);
		granny_model * GetGrannyModelPointer();
		const CGrannyMesh* GetMeshPointer(int iMesh) const;

		LPDIRECT3DVERTEXBUFFER8 GetPNTD3DVertexBuffer() const;
		LPDIRECT3DINDEXBUFFER8 GetD3DIndexBuffer() const;
		DWORD GetRigidVertexFVF() const { return m_dwFvF; }
		UINT GetRigidVertexStride() const;
		bool IsMultiTexCoord() const { return m_bIsMultiTexCoord; }

		const CGrannyModel::TMeshNode*  GetMeshNodeList(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType) const;

		bool LockVertices(void** indicies, void** vertices) const;
		void UnlockVertices() const;

		const CGrannyMaterialPalette& GetMaterialPalette() const;

#ifdef ENABLE_GPU_SKINNING
		// GPU Skinning Support
		LPDIRECT3DVERTEXBUFFER8 GetSkinnedD3DVertexBuffer() const { return m_lpd3dSkinnedVB; }
		bool CreateSkinnedVertexBuffer();
		void DestroySkinnedVertexBuffer();
		bool HasSkinnedVertexBuffer() const { return m_lpd3dSkinnedVB != NULL; }
#endif


	protected:
		bool LoadMeshs();
		bool LoadPNTVertices();
		bool LoadIndices();
		void Initialize();

		BOOL CheckMeshIndex(int iIndex) const;
		void AppendMeshNode(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType, int iMesh);

	protected:
		// Granny Data
		granny_model *			m_pgrnModel;

		// Static Data
		CGrannyMesh *			m_meshs;

		CGraphicVertexBuffer	m_pntVtxBuf;	// for rigid mesh
		CGraphicIndexBuffer		m_idxBuf;

#ifdef ENABLE_GPU_SKINNING
		LPDIRECT3DVERTEXBUFFER8	m_lpd3dSkinnedVB;	// GPU skinning vertex buffer
#endif

		TMeshNode *				m_meshNodes;
		TMeshNode *				m_meshNodeLists[CGrannyMesh::TYPE_MAX_NUM][CGrannyMaterial::TYPE_MAX_NUM];

		int						m_deformVtxCount;
		int						m_rigidVtxCount;
		int						m_vtxCount;
		int						m_idxCount;

		int						m_meshNodeSize;
		int						m_meshNodeCapacity;

		bool					m_canDeformPNVertices;

		CGrannyMaterialPalette	m_kMtrlPal;
	private:
		bool					m_bHaveBlendThing;
	public:
		bool					HaveBlendThing() { return m_bHaveBlendThing; }

	//////////////////////////////////////////////////////////////////////////
	// New members to support PNT2 type models
	protected:
		bool __LoadVertices();
	protected:
		DWORD m_dwFvF;
		bool m_bIsMultiTexCoord;
	// New members to support PNT2 type models
	//////////////////////////////////////////////////////////////////////////
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
