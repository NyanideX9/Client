#pragma once

#include "Model.h"
#include "Motion.h"
#include "../UserInterface/Locale_inc.h"
#ifdef natek_fix34
#include <vector>
#include <string>
#endif

class CGraphicThing : public CResource
{
	public:
		typedef CRef<CGraphicThing> TRef;

	public:
		static CGraphicThing::TType Type();

	public:
		CGraphicThing(const char * c_szFileName);
		virtual ~CGraphicThing();

		virtual bool			CreateDeviceObjects();
		virtual void			DestroyDeviceObjects();

		bool					CheckModelIndex(int iModel) const;
		CGrannyModel *			GetModelPointer(int iModel);
		int						GetModelCount() const;

		bool					CheckMotionIndex(int iMotion) const;
		CGrannyMotion *			GetMotionPointer(int iMotion);
		int						GetMotionCount() const;
#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
		bool					LoadNew(granny_file* file, bool cached);
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		struct TPerformanceStats
		{
			unsigned __int64 ullLoadModelsCalls;
			unsigned __int64 ullLoadModelsFailures;
			unsigned __int64 ullLoadModelsTimeMicroseconds;
			unsigned __int64 ullLoadModelsWorstMicroseconds;
			unsigned __int64 ullLoadMotionsCalls;
			unsigned __int64 ullLoadMotionsFailures;
			unsigned __int64 ullLoadMotionsTimeMicroseconds;
			unsigned __int64 ullLoadMotionsWorstMicroseconds;
		};

		static void SetPerformanceProfilingEnabled(bool bEnabled);
		static void ResetPerformanceStats();
		static const TPerformanceStats& GetPerformanceStats();
#endif

#ifdef natek_fix34
	int GetTextureCount() const;
	const char* GetTexturePath(int iTexture) const;
#endif




	protected:
		void					Initialize();

		bool					LoadModels();
		bool					LoadMotions();

	protected:
		bool					OnLoad(int iSize, const void* c_pvBuf);
		void					OnClear();
		bool					OnIsEmpty() const;
		bool					OnIsType(TType type);

	protected:
		granny_file *			m_pgrnFile;
		granny_file_info *		m_pgrnFileInfo;

		granny_animation *		m_pgrnAni;

		CGrannyModel *			m_models;
		CGrannyMotion *			m_motions;
#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
		bool					m_bIsCached;
#endif

#ifdef natek_fix34
	std::vector<std::string> m_texturePathVector;
#endif


};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
