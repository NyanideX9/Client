#include "StdAfx.h"
#include "Resource.h"
#include "PythonApplication.h"
#include "../EterLib/GrpImageTexture.h"
#include "PythonSystem.h"
#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
#include "PythonPlayerSettingsModule.h"
#endif
#ifdef ENABLE_LOGIN_FLOW_PROFILING
#include "LoginFlowProfiler.h"
#endif
#ifdef TELEMETRIA_TELEPORT
#include "../EterBase/TeleportTiming.h"
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
#include "../EterBase/MapLoadingProfiler.h"
#endif
#include "../EterLib/Camera.h"
#include "Locale.h"
#include "../GameLib/GameLibDefines.h"

#define ENABLE_CAMERA_ZOOM_OPTIMIZE
#ifdef ENABLE_CAMERA_ZOOM_OPTIMIZE
#include <unordered_map>
#endif

#ifdef ENABLE_GPU_SKINNING
#include "../EterGrnLib/ModelShader.h"
#include "../EterGrnLib/ModelInstance.h"
#endif

extern bool PERF_CHECKER_RENDER_GAME;
extern D3DXCOLOR g_fSpecularColor;
extern BOOL bVisibleNotice = true;
extern BOOL bTestServerFlag = FALSE;
extern int TWOHANDED_WEWAPON_ATT_SPEED_DECREASE_VALUE = 0;

#ifdef ENABLE_LOGIN_FLOW_PROFILING
PyObject* appLoginFlowPerfStart(PyObject* poSelf, PyObject* poArgs)
{
	CLoginFlowProfiler::Start();
	return Py_BuildNone();
}

PyObject* appLoginFlowPerfStartSelectToGame(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CLoginFlowProfiler::StartSelectToGame() ? 1 : 0);
}

PyObject* appLoginFlowPerfMark(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	CLoginFlowProfiler::Mark(szName);
	return Py_BuildNone();
}

PyObject* appLoginFlowPerfAbort(PyObject* poSelf, PyObject* poArgs)
{
	char* szReason;
	if (!PyTuple_GetString(poArgs, 0, &szReason))
		return Py_BuildException();

	CLoginFlowProfiler::Abort(szReason);
	return Py_BuildNone();
}

PyObject* appLoginFlowPerfArmFirstFrame(PyObject* poSelf, PyObject* poArgs)
{
	int iFirstFrameType;
	if (!PyTuple_GetInteger(poArgs, 0, &iFirstFrameType))
		return Py_BuildException();

	CLoginFlowProfiler::ArmFirstFrame(iFirstFrameType);
	return Py_BuildNone();
}

PyObject* appLoginFlowPerfIsSelectToGameActive(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CLoginFlowProfiler::IsSelectToGameActive() ? 1 : 0);
}
#endif

#ifdef ENABLE_LOADING_SCREEN_PROFILING
PyObject* appLoadingScreenProfileLoadBegin(PyObject* poSelf, PyObject* poArgs)
{
	char* szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();
	CLoadingScreenProfiler::LoadBegin(szFileName);
	return Py_BuildNone();
}

PyObject* appLoadingScreenProfileLoadEnd(PyObject* poSelf, PyObject* poArgs)
{
	char* szFileName;
	int iSucceeded;
	if (!PyTuple_GetString(poArgs, 0, &szFileName) || !PyTuple_GetInteger(poArgs, 1, &iSucceeded))
		return Py_BuildException();
	CLoadingScreenProfiler::LoadEnd(szFileName, iSucceeded != 0);
	return Py_BuildNone();
}

PyObject* appLoadingScreenProfileImageReady(PyObject* poSelf, PyObject* poArgs)
{
	char* szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();
	CLoadingScreenProfiler::ImageReady(szFileName);
	return Py_BuildNone();
}
#endif

#ifdef TELEMETRIA_TELEPORT
PyObject* appTeleportTimingMark(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	TeleportTiming::Mark(szName);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
PyObject* appMapLoadingProfileMark(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	MapLoadingProfiler::Mark(szName);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_TWEENY_LIBRARY
PyObject* appSetWindowAnimation(PyObject* poSelf, PyObject* poArgs)
{
	int nEnable;
	if (!PyTuple_GetInteger(poArgs, 0, &nEnable))
		return Py_BuildException();

	CPythonSystem::Instance().SetWindowAnimation(nEnable != 0);
	return Py_BuildNone();
}

PyObject* appGetWindowAnimation(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetWindowAnimation() ? 1 : 0);
}
#endif

PyObject* appShowWebPage(PyObject* poSelf, PyObject* poArgs)
{
	char* szWebPage;
	if (!PyTuple_GetString(poArgs, 0, &szWebPage))
		return Py_BuildException();

	PyObject* poRect=PyTuple_GetItem(poArgs, 1);
	if (!PyTuple_Check(poRect))
		return Py_BuildException();

	RECT rcWebPage;
	rcWebPage.left=PyInt_AsLong(PyTuple_GetItem(poRect, 0));
	rcWebPage.top=PyInt_AsLong(PyTuple_GetItem(poRect, 1));
	rcWebPage.right=PyInt_AsLong(PyTuple_GetItem(poRect, 2));
	rcWebPage.bottom=PyInt_AsLong(PyTuple_GetItem(poRect, 3));

	CPythonApplication::Instance().ShowWebPage(
		szWebPage,
		rcWebPage
	);
	return Py_BuildNone();
}

PyObject* appMoveWebPage(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poRect=PyTuple_GetItem(poArgs, 0);
	if (!PyTuple_Check(poRect))
		return Py_BuildException();

	RECT rcWebPage;
	rcWebPage.left=PyInt_AsLong(PyTuple_GetItem(poRect, 0));
	rcWebPage.top=PyInt_AsLong(PyTuple_GetItem(poRect, 1));
	rcWebPage.right=PyInt_AsLong(PyTuple_GetItem(poRect, 2));
	rcWebPage.bottom=PyInt_AsLong(PyTuple_GetItem(poRect, 3));

	CPythonApplication::Instance().MoveWebPage(rcWebPage);
	return Py_BuildNone();
}

PyObject* appHideWebPage(PyObject* poSelf, PyObject* poArgs)
{
	CPythonApplication::Instance().HideWebPage();
	return Py_BuildNone();
}

PyObject * appIsWebPageMode(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonApplication::Instance().IsWebPageMode());
}

PyObject* appEnablePerformanceTime(PyObject* poSelf, PyObject* poArgs)
{
	char* szMode;
	if (!PyTuple_GetString(poArgs, 0, &szMode))
		return Py_BuildException();

	int nEnable;
	if (!PyTuple_GetInteger(poArgs, 1, &nEnable))
		return Py_BuildException();

	bool isEnable=nEnable ? true : false;

	if (strcmp(szMode, "RENDER_GAME")==0)
		PERF_CHECKER_RENDER_GAME = isEnable;

	return Py_BuildNone();
}

/////////////////////////////////////////////////////

extern BOOL HAIR_COLOR_ENABLE;
extern BOOL USE_ARMOR_SPECULAR;
extern BOOL USE_WEAPON_SPECULAR;
extern BOOL SKILL_EFFECT_UPGRADE_ENABLE;
extern BOOL RIDE_HORSE_ENABLE;
#ifdef ENABLE_STEPTIMER_FPS
extern float g_specularSpd;
#else
extern double g_specularSpd;
#endif

// TEXTTAIL_LIVINGTIME_CONTROL
extern void TextTail_SetLivingTime(long livingTime);

PyObject* appSetTextTailLivingTime(PyObject* poSelf, PyObject* poArgs)
{
	float livingTime;
	if (!PyTuple_GetFloat(poArgs, 0, &livingTime))
		return Py_BuildException();

	TextTail_SetLivingTime(livingTime*1000);

	return Py_BuildNone();
}
// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

#ifdef NEW_FONT_UI_GAME
PyObject* appSetNPCNameFont(PyObject* poSelf, PyObject* poArgs)
{
	char* szFontName;
	if (!PyTuple_GetString(poArgs, 0, &szFontName))
		return Py_BuildException();

	CPythonTextTail::Instance().SetNPCNameFont(szFontName);
	return Py_BuildNone();
}

PyObject* appSetMobNameStyle(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwMobVnum;
	char* szFontName;
	DWORD dwColor;
	if (!PyTuple_GetUnsignedLong(poArgs, 0, &dwMobVnum) ||
		!PyTuple_GetString(poArgs, 1, &szFontName) ||
		!PyTuple_GetUnsignedLong(poArgs, 2, &dwColor))
		return Py_BuildException();

	CPythonTextTail::Instance().SetMobNameStyle(dwMobVnum, szFontName, dwColor);
	return Py_BuildNone();
}
#endif

PyObject* appSetHairColorEnable(PyObject* poSelf, PyObject* poArgs)
{
	int nEnable;
	if (!PyTuple_GetInteger(poArgs, 0, &nEnable))
		return Py_BuildException();

	HAIR_COLOR_ENABLE=nEnable;

	return Py_BuildNone();
}

PyObject* appSetArmorSpecularEnable(PyObject* poSelf, PyObject* poArgs)
{
	int nEnable;
	if (!PyTuple_GetInteger(poArgs, 0, &nEnable))
		return Py_BuildException();

	USE_ARMOR_SPECULAR=nEnable;

	return Py_BuildNone();
}

PyObject* appSetWeaponSpecularEnable(PyObject* poSelf, PyObject* poArgs)
{
	int nEnable;
	if (!PyTuple_GetInteger(poArgs, 0, &nEnable))
		return Py_BuildException();

	USE_WEAPON_SPECULAR=nEnable;

	return Py_BuildNone();
}

PyObject* appSetSkillEffectUpgradeEnable(PyObject* poSelf, PyObject* poArgs)
{
	int nEnable;
	if (!PyTuple_GetInteger(poArgs, 0, &nEnable))
		return Py_BuildException();

	SKILL_EFFECT_UPGRADE_ENABLE=nEnable;

	return Py_BuildNone();
}

PyObject* SetTwoHandedWeaponAttSpeedDecreaseValue(PyObject* poSelf, PyObject* poArgs)
{
	int iValue;
	if (!PyTuple_GetInteger(poArgs, 0, &iValue))
		return Py_BuildException();

	TWOHANDED_WEWAPON_ATT_SPEED_DECREASE_VALUE = iValue;

	return Py_BuildNone();
}

PyObject* appSetRideHorseEnable(PyObject* poSelf, PyObject* poArgs)
{
	int nEnable;
	if (!PyTuple_GetInteger(poArgs, 0, &nEnable))
		return Py_BuildException();

	RIDE_HORSE_ENABLE=nEnable;

	return Py_BuildNone();
}



PyObject* appSetCameraMaxDistance(PyObject* poSelf, PyObject* poArgs)
{
	float fMax{};
	if (!PyTuple_GetFloat(poArgs, 0, &fMax))
		return Py_BuildException();

#ifdef ENABLE_CAMERA_ZOOM_OPTIMIZE
	static const std::unordered_map<std::string, float> mapCameraZoom = {
		{"metin2_map_n_flame_dragon", 6000.0f},
		{"metin2_12zi_stage", 5000.0f},
		{"metin2_map_defensewave", 5000.0f},
		{"metin2_map_miniboss_01", 5000.0f},
		{"metin2_map_miniboss_02", 5000.0f},
		{"metin2_map_mists_of_island", 5000.0f},
	};
	const std::string c_rstrMapFileName = CPythonBackground::Instance().GetWarpMapName();
	const auto it = mapCameraZoom.find(c_rstrMapFileName);
	if (it != mapCameraZoom.end())
		fMax = it->second;
#endif

	CCamera::SetCameraMaxDistance(fMax);
	return Py_BuildNone();
}



PyObject* appSetControlFP(PyObject* poSelf, PyObject* poArgs)
{
	_controlfp( _PC_24, _MCW_PC );
	return Py_BuildNone();
}

PyObject* appSetSpecularSpeed(PyObject* poSelf, PyObject* poArgs)
{
	float fSpeed;
	if (!PyTuple_GetFloat(poArgs, 0, &fSpeed))
		return Py_BuildException();

	g_specularSpd = fSpeed;

	return Py_BuildNone();
}

PyObject * appSetMinFog(PyObject * poSelf, PyObject * poArgs)
{
	float fMinFog;
	if (!PyTuple_GetFloat(poArgs, 0, &fMinFog))
		return Py_BuildException();

	CPythonApplication::Instance().SetMinFog(fMinFog);
	return Py_BuildNone();
}

PyObject* appSetFrameSkip(PyObject* poSelf, PyObject* poArgs)
{
	int nFrameSkip;
	if (!PyTuple_GetInteger(poArgs, 0, &nFrameSkip))
		return Py_BuildException();

	CPythonApplication::Instance().SetFrameSkip(nFrameSkip ? true : false);
	return Py_BuildNone();
}

#ifdef ENABLE_BORDERLESS_WINDOW
PyObject* appSetBorderlessWindow(PyObject* poSelf, PyObject* poArgs)
{
	int iEnable;
	if (!PyTuple_GetInteger(poArgs, 0, &iEnable))
		return Py_BuildException();

	CPythonApplication::Instance().SetBorderlessWindow(iEnable != 0);
	return Py_BuildNone();
}
#endif

// LOCALE

PyObject* appForceSetLocale(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	char* szLocalePath;
	if (!PyTuple_GetString(poArgs, 1, &szLocalePath))
		return Py_BuildException();

	LocaleService_ForceSetLocale(szName, szLocalePath);

	return Py_BuildNone();
}

PyObject* appGetLocaleServiceName(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("s", LocaleService_GetName());
}

//
bool LoadLocaleData(const char* localePath);

#ifdef ENABLE_SERVER_LOTTERY
PyObject* appSendServerLotteryOpen(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::instance().SendServerLotteryOpen();
	return Py_BuildNone();
}

PyObject* appSendServerLotteryDonate(PyObject* poSelf, PyObject* poArgs)
{
	int count = 1;

	if (!PyTuple_GetInteger(poArgs, 0, &count))
		count = 1;

	if (count < 1)
		count = 1;

	CPythonNetworkStream::instance().SendServerLotteryDonate(static_cast<WORD>(count));
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_SOUL_STONE_EXCHANGE
PyObject* appSendSoulStoneExchangePacket(PyObject* poSelf, PyObject* poArgs)
{
	int count = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &count))
		return Py_BuildNone();

	if (count < 1 || count > 18)
		return Py_BuildNone();

	if (PyTuple_Size(poArgs) < count + 1)
		return Py_BuildNone();

	WORD positions[18] = { 0 };
	for (int i = 0; i < count; ++i)
	{
		int pos = 0;
		if (!PyTuple_GetInteger(poArgs, i + 1, &pos))
			return Py_BuildNone();

		positions[i] = static_cast<WORD>(pos);
	}

	CPythonNetworkStream::instance().SendSoulStoneExchangePacket(static_cast<BYTE>(count), positions);
	return Py_BuildNone();
}
#endif

PyObject* appSetCHEONMA(PyObject* poSelf, PyObject* poArgs)
{
	int enable;
	if (!PyTuple_GetInteger(poArgs, 0, &enable))
		return Py_BuildException();

	LocaleService_SetCHEONMA(enable ? true : false);
	return Py_BuildNone();
}

PyObject* appIsCHEONMA(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", LocaleService_IsCHEONMA());
}

#include "../eterBase/tea.h"

PyObject* appLoadLocaleAddr(PyObject* poSelf, PyObject* poArgs)
{
	char* addrPath;
	if (!PyTuple_GetString(poArgs, 0, &addrPath))
		return Py_BuildException();

	FILE* fp = fopen(addrPath, "rb");
	if (!fp)
		return Py_BuildException();

	fseek(fp, 0, SEEK_END);

	int size = ftell(fp);
	char* enc = (char*)_alloca(size);
	fseek(fp, 0, SEEK_SET);
	fread(enc, size, 1, fp);
	fclose(fp);

	static const unsigned char key[16] = {
		0x82, 0x1b, 0x34, 0xae,
		0x12, 0x3b, 0xfb, 0x17,
		0xd7, 0x2c, 0x39, 0xae,
		0x41, 0x98, 0xf1, 0x63
	};

	char* buf = (char*)_alloca(size);
	//int decSize =
	tea_decrypt((unsigned long*)buf, (const unsigned long*)enc, (const unsigned long*)key, size);
	unsigned int retSize = *(unsigned int*)buf;
	char* ret = buf + sizeof(unsigned int);
	return Py_BuildValue("s#", ret, retSize);
}

PyObject* appLoadLocaleData(PyObject* poSelf, PyObject* poArgs)
{
	char* localePath;
	if (!PyTuple_GetString(poArgs, 0, &localePath))
		return Py_BuildException();

	return Py_BuildValue("i", LoadLocaleData(localePath));
}

PyObject* appGetLocaleName(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("s", LocaleService_GetLocaleName());
}

PyObject* appGetLocalePath(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("s", LocaleService_GetLocalePath());
}
// END_OF_LOCALE

PyObject* appGetDefaultCodePage(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", LocaleService_GetCodePage());
}

#ifdef ENABLE_FREETYPE_SWITCH
PyObject* appSetUseFreeType(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetUseFreeType(iFlag != 0);
	return Py_BuildNone();
}

PyObject* appGetUseFreeType(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetUseFreeType() ? 1 : 0);
}
#endif

#include <il/il.h>

PyObject* appGetImageInfo(PyObject* poSelf, PyObject* poArgs)
{
	char* szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	BOOL canLoad=FALSE;
	ILuint uWidth=0;
	ILuint uHeight=0;

	ILuint uImg;
	ilGenImages(1, &uImg);
	ilBindImage(uImg);
	if (ilLoad(IL_TYPE_UNKNOWN, szFileName))
	{
		canLoad=TRUE;
		uWidth=ilGetInteger(IL_IMAGE_WIDTH);
		uHeight=ilGetInteger(IL_IMAGE_HEIGHT);
	}

	ilDeleteImages(1, &uImg);

	return Py_BuildValue("iii", canLoad, uWidth, uHeight);
}

#include "../EterPack/EterPackManager.h"

PyObject* appIsExistFile(PyObject* poSelf, PyObject* poArgs)
{
	char* szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	bool isExist=CEterPackManager::Instance().isExist(szFileName);

	return Py_BuildValue("i", isExist);
}

PyObject* appGetFileList(PyObject* poSelf, PyObject* poArgs)
{
	char* szFilter;
	if (!PyTuple_GetString(poArgs, 0, &szFilter))
		return Py_BuildException();

	PyObject* poList=PyList_New(0);

	WIN32_FIND_DATA wfd;
	memset(&wfd, 0, sizeof(wfd));

	HANDLE hFind = FindFirstFile(szFilter, &wfd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do
		{
			PyObject* poFileName=PyString_FromString(wfd.cFileName) ;
			PyList_Append(poList, poFileName);
		}
		while (FindNextFile(hFind, &wfd));

		FindClose(hFind);
	}

	return poList;
}

PyObject* appUpdateGame(PyObject* poSelf, PyObject* poArgs)
{
	CPythonApplication::Instance().UpdateGame();
	return Py_BuildNone();
}

PyObject* appRenderGame(PyObject* poSelf, PyObject* poArgs)
{
	CPythonApplication::Instance().RenderGame();
	return Py_BuildNone();
}

PyObject* appSetMouseHandler(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poHandler;
	if (!PyTuple_GetObject(poArgs, 0, &poHandler))
		return Py_BuildException();

	CPythonApplication::Instance().SetMouseHandler(poHandler);
	return Py_BuildNone();
}

PyObject* appCreate(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	int width;
	if (!PyTuple_GetInteger(poArgs, 1, &width))
		return Py_BuildException();

	int height;
	if (!PyTuple_GetInteger(poArgs, 2, &height))
		return Py_BuildException();

	int Windowed;
	if (!PyTuple_GetInteger(poArgs, 3, &Windowed))
		return Py_BuildException();

	CPythonApplication& rkApp=CPythonApplication::Instance();
	if (!rkApp.Create(poSelf, szName, width, height, Windowed))
	{
		//return Py_BuildNone();
		return NULL;
	}

	return Py_BuildNone();
}

PyObject* appLoop(PyObject* poSelf, PyObject* poArgs)
{
	CPythonApplication::Instance().Loop();

	return Py_BuildNone();
}

PyObject* appGetInfo(PyObject* poSelf, PyObject* poArgs)
{
	int nInfo;
	if (!PyTuple_GetInteger(poArgs, 0, &nInfo))
		return Py_BuildException();

	std::string stInfo;
	CPythonApplication::Instance().GetInfo(nInfo, &stInfo);
	return Py_BuildValue("s", stInfo.c_str());
}

PyObject* appProcess(PyObject* poSelf, PyObject* poArgs)
{
	if (CPythonApplication::Instance().Process())
		return Py_BuildValue("i", 1);

	return Py_BuildValue("i", 0);
}

PyObject* appAbort(PyObject* poSelf, PyObject* poArgs)
{
	CPythonApplication::Instance().Abort();
	return Py_BuildNone();
}

PyObject* appExit(PyObject* poSelf, PyObject* poArgs)
{
	CPythonApplication::Instance().Exit();
	return Py_BuildNone();
}

PyObject * appSetCamera(PyObject * poSelf, PyObject * poArgs)
{
	float Distance;
	if (!PyTuple_GetFloat(poArgs, 0, &Distance))
		return Py_BuildException();

	float Pitch;
	if (!PyTuple_GetFloat(poArgs, 1, &Pitch))
		return Py_BuildException();

	float Rotation;
	if (!PyTuple_GetFloat(poArgs, 2, &Rotation))
		return Py_BuildException();

	float fDestinationHeight;
	if (!PyTuple_GetFloat(poArgs, 3, &fDestinationHeight))
		return Py_BuildException();

	CPythonApplication::Instance().SetCamera(Distance, Pitch, Rotation, fDestinationHeight);
	return Py_BuildNone();
}

PyObject * appGetCamera(PyObject * poSelf, PyObject * poArgs)
{
	float Distance, Pitch, Rotation, DestinationHeight;
    CPythonApplication::Instance().GetCamera(&Distance, &Pitch, &Rotation, &DestinationHeight);

	return Py_BuildValue("ffff", Distance, Pitch, Rotation, DestinationHeight);
}

PyObject * appGetCameraPitch(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("f", CPythonApplication::Instance().GetPitch());
}

PyObject * appGetCameraRotation(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("f", CPythonApplication::Instance().GetRotation());
}

PyObject * appGetTime(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("f", CPythonApplication::Instance().GetGlobalTime());
}

PyObject * appGetGlobalTime(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonApplication::Instance().GetServerTime());
}

PyObject * appGetGlobalTimeStamp(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonApplication::Instance().GetServerTimeStamp());
}

PyObject * appGetUpdateFPS(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonApplication::Instance().GetUpdateFPS());
}

PyObject * appGetRenderFPS(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonApplication::Instance().GetRenderFPS());
}

PyObject * appRotateCamera(PyObject * poSelf, PyObject * poArgs)
{
	int iDirection;
	if (!PyTuple_GetInteger(poArgs, 0, &iDirection))
		return Py_BuildException();
	CPythonApplication::Instance().RotateCamera(iDirection);
	return Py_BuildNone();
}

PyObject * appPitchCamera(PyObject * poSelf, PyObject * poArgs)
{
	int iDirection;
	if (!PyTuple_GetInteger(poArgs, 0, &iDirection))
		return Py_BuildException();
	CPythonApplication::Instance().PitchCamera(iDirection);
	return Py_BuildNone();
}

PyObject * appZoomCamera(PyObject * poSelf, PyObject * poArgs)
{
	int iDirection;
	if (!PyTuple_GetInteger(poArgs, 0, &iDirection))
		return Py_BuildException();
	CPythonApplication::Instance().ZoomCamera(iDirection);
	return Py_BuildNone();
}

PyObject * appMovieRotateCamera(PyObject * poSelf, PyObject * poArgs)
{
	int iDirection;
	if (!PyTuple_GetInteger(poArgs, 0, &iDirection))
		return Py_BuildException();
	CPythonApplication::Instance().MovieRotateCamera(iDirection);
	return Py_BuildNone();
}

PyObject * appMoviePitchCamera(PyObject * poSelf, PyObject * poArgs)
{
	int iDirection;
	if (!PyTuple_GetInteger(poArgs, 0, &iDirection))
		return Py_BuildException();
	CPythonApplication::Instance().MoviePitchCamera(iDirection);
	return Py_BuildNone();
}

PyObject * appMovieZoomCamera(PyObject * poSelf, PyObject * poArgs)
{
	int iDirection;
	if (!PyTuple_GetInteger(poArgs, 0, &iDirection))
		return Py_BuildException();
	CPythonApplication::Instance().MovieZoomCamera(iDirection);
	return Py_BuildNone();
}

PyObject * appMovieResetCamera(PyObject * poSelf, PyObject * poArgs)
{
	CPythonApplication::Instance().MovieResetCamera();
	return Py_BuildNone();
}

PyObject * appGetFaceSpeed(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("f", CPythonApplication::Instance().GetFaceSpeed());
}

PyObject * appGetRenderTime(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("fi",
		CPythonApplication::Instance().GetAveRenderTime(),
		CPythonApplication::Instance().GetCurRenderTime());
}

PyObject * appGetUpdateTime(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonApplication::Instance().GetCurUpdateTime());
}

PyObject * appGetLoad(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonApplication::Instance().GetLoad());
}
PyObject * appGetFaceCount(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonApplication::Instance().GetFaceCount());
}

PyObject * appGetAvaiableTextureMememory(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CGraphicBase::GetAvailableTextureMemory());
}

#ifdef ENABLE_TEST_BENCHMARK
PyObject * appSetTestBenchmarkEnabled(PyObject * poSelf, PyObject * poArgs)
{
	int iEnabled;
	if (!PyTuple_GetInteger(poArgs, 0, &iEnabled))
		return Py_BuildException();

	CPythonApplication::Instance().SetTestBenchmarkEnabled(iEnabled != 0);
	return Py_BuildNone();
}

PyObject * appGetTestBenchmarkData(PyObject * poSelf, PyObject * poArgs)
{
	CPythonApplication& c_rkApp = CPythonApplication::Instance();
	const CPythonApplication::STestBenchmarkData& c_rkData = c_rkApp.GetTestBenchmarkData();
	DWORD adwValues[] =
	{
		c_rkApp.GetUpdateFPS(),
		c_rkApp.GetRenderFPS(),
		c_rkData.dwFrameTime,
		c_rkData.dwWorstFrameTime,
		c_rkData.dwUpdateTime,
		c_rkData.dwRenderTime,
		c_rkData.dwGameUpdateTime,
		c_rkData.dwGameRenderTime,
		c_rkData.dwWorldRenderTime,
		c_rkData.dwCharacterRenderTime,
		c_rkData.dwEffectRenderTime,
		c_rkData.dwItemRenderTime,
		c_rkData.dwPlayerUpdateTime,
		c_rkData.dwNetworkTime,
		c_rkData.dwInputTime,
		c_rkData.dwResourceTime,
		c_rkData.dwUIUpdateTime,
		c_rkData.dwCullingTime,
		c_rkData.dwUIRenderTime,
		c_rkData.dwDrawCalls,
		c_rkData.dwTriangles,
		c_rkData.dwTextureBinds,
		c_rkData.dwFaceCount,
		c_rkData.dwTextureMemory,
		c_rkData.dwOnePercentLowFPS,
		c_rkData.dwMaxFPS,
		static_cast<DWORD>(c_rkApp.GetWidth()),
		static_cast<DWORD>(c_rkApp.GetHeight()),
		static_cast<DWORD>(c_rkApp.GetFPS()),
	};

	PyObject* poResult = PyTuple_New(sizeof(adwValues) / sizeof(adwValues[0]));
	if (!poResult)
		return NULL;

	for (DWORD i = 0; i < sizeof(adwValues) / sizeof(adwValues[0]); ++i)
		PyTuple_SetItem(poResult, i, Py_BuildValue("i", adwValues[i]));

	return poResult;
}

PyObject * appGetTestBenchmarkSystemInfo(PyObject * poSelf, PyObject * poArgs)
{
	const CPythonApplication::STestBenchmarkData& c_rkData = CPythonApplication::Instance().GetTestBenchmarkData();
	return Py_BuildValue("(sssi)", "Direct3D 9Ex", c_rkData.szGPUName, c_rkData.szCPUName, c_rkData.dwSystemMemory);
}

PyObject * appGetTestBenchmarkCommandCounters(PyObject * poSelf, PyObject * poArgs)
{
	DWORD dwDrawCalls;
	DWORD dwTextureBinds;
	DWORD dwVertexBuffers;
	DWORD dwIndexBuffers;
	unsigned __int64 ullDrawCalls;
	unsigned __int64 ullTextureBinds;
	unsigned __int64 ullVertexBuffers;
	unsigned __int64 ullIndexBuffers;
	CPythonApplication::Instance().GetTestBenchmarkCommandCounters(&dwDrawCalls, &ullDrawCalls,
		&dwTextureBinds, &ullTextureBinds, &dwVertexBuffers, &ullVertexBuffers,
		&dwIndexBuffers, &ullIndexBuffers);

	PyObject* poResult = PyTuple_New(4);
	if (!poResult)
		return NULL;

	const DWORD adwFrameValues[] = { dwDrawCalls, dwTextureBinds, dwVertexBuffers, dwIndexBuffers };
	const unsigned __int64 aullTotalValues[] = { ullDrawCalls, ullTextureBinds, ullVertexBuffers, ullIndexBuffers };
	for (DWORD i = 0; i < 4; ++i)
	{
		PyObject* poCounter = PyTuple_New(2);
		if (!poCounter)
		{
			Py_DECREF(poResult);
			return NULL;
		}

		PyTuple_SetItem(poCounter, 0, PyInt_FromLong(adwFrameValues[i]));
		PyTuple_SetItem(poCounter, 1, PyLong_FromUnsignedLongLong(aullTotalValues[i]));
		PyTuple_SetItem(poResult, i, poCounter);
	}

	return poResult;
}
#endif

#ifdef ENABLE_PREDICTIVE_LOGIN_PREWARMING
PyObject* appResetPredictiveLoginPrewarm(PyObject* poSelf, PyObject* poArgs)
{
	CPythonPlayerSettingsModule::Instance().ResetPredictiveLoginPrewarm();
	return Py_BuildNone();
}

PyObject* appSetPredictiveLoginPrewarmCandidate(PyObject* poSelf, PyObject* poArgs)
{
	int iSlot;
	if (!PyTuple_GetInteger(poArgs, 0, &iSlot))
		return Py_BuildException();
	return Py_BuildValue("i", CPythonPlayerSettingsModule::Instance().SetPredictiveLoginPrewarmCandidate(iSlot));
}

PyObject* appProcessPredictiveLoginPrewarmCandidate(PyObject* poSelf, PyObject* poArgs)
{
	CPythonPlayerSettingsModule::Instance().ProcessPredictiveLoginPrewarmCandidate();
	return Py_BuildNone();
}

PyObject* appStopPredictiveLoginPrewarm(PyObject* poSelf, PyObject* poArgs)
{
	CPythonPlayerSettingsModule::Instance().StopPredictiveLoginPrewarm();
	return Py_BuildNone();
}

PyObject* appRecordPredictiveLoginActualPosition(PyObject* poSelf, PyObject* poArgs)
{
	int iX, iY;
	if (!PyTuple_GetInteger(poArgs, 0, &iX) || !PyTuple_GetInteger(poArgs, 1, &iY))
		return Py_BuildException();
	CPythonPlayerSettingsModule::Instance().RecordPredictiveLoginActualPosition(static_cast<LONG>(iX), static_cast<LONG>(iY));
	return Py_BuildNone();
}
#endif

#if defined(ENABLE_RACE_RESOURCE_MANIFEST_PREWARMING) && defined(ENABLE_TEST_BENCHMARK) && defined(ENABLE_PERFORMANCE_IMPROVEMENTS_NEW)
PyObject * appPrewarmRaceResourceManifest(PyObject * poSelf, PyObject * poArgs)
{
	int iRace;
	if (!PyTuple_GetInteger(poArgs, 0, &iRace))
		return Py_BuildException();

	if (iRace < 0)
		return Py_BuildValue("i", -1);

	return Py_BuildValue("i", CPythonPlayerSettingsModule::Instance().PrewarmRaceResourceManifest(static_cast<DWORD>(iRace)));
}
#endif
#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
PyObject * appQueueDeferredPlayerResources(PyObject * poSelf, PyObject * poArgs)
{
	CPythonPlayerSettingsModule::Instance().QueueDeferredPreCache();
	return Py_BuildNone();
}

PyObject * appQueueSelectedCharacterResources(PyObject * poSelf, PyObject * poArgs)
{
	int iRace;
	if (!PyTuple_GetInteger(poArgs, 0, &iRace))
		return Py_BuildException();

	if (iRace < 0)
		return Py_BuildValue("i", -1);

	return Py_BuildValue("i", CPythonPlayerSettingsModule::Instance().QueueSelectedCharacterPreCache(static_cast<DWORD>(iRace)));
}
#endif
#if defined(ENABLE_MAP_RESOURCE_MANIFEST_PREWARMING) && defined(ENABLE_TEST_BENCHMARK) && defined(ENABLE_PERFORMANCE_IMPROVEMENTS_NEW)
PyObject * appPrewarmMapResourceManifest(PyObject * poSelf, PyObject * poArgs)
{
	int iSubmitted = 0, iQueued = 0, iDuplicates = 0, iRejected = 0;
	const int iResult = CPythonPlayerSettingsModule::Instance().PrewarmMapResourceManifest(&iSubmitted, &iQueued, &iDuplicates, &iRejected);
	return Py_BuildValue("(iiiii)", iResult, iSubmitted, iQueued, iDuplicates, iRejected);
}
#endif
#ifdef ENABLE_MAP_RESOURCE_MANIFEST_PREWARMING
PyObject * appQueueVerifiedLoginMapResourceManifest(PyObject * poSelf, PyObject * poArgs)
{
	int iX, iY;
	if (!PyTuple_GetInteger(poArgs, 0, &iX) || !PyTuple_GetInteger(poArgs, 1, &iY))
		return Py_BuildException();

	return Py_BuildValue("i", CPythonPlayerSettingsModule::Instance().QueueVerifiedLoginMapResourceManifest(
		static_cast<LONG>(iX), static_cast<LONG>(iY)));
}
#endif
#ifdef ENABLE_RESOURCE_STREAMING_STRESS_TEST
PyObject * appQueueResourceStreamingStressTest(PyObject * poSelf, PyObject * poArgs)
{
	int iSubmitted = 0, iQueued = 0, iDuplicates = 0, iRejected = 0;
	CPythonPlayerSettingsModule::Instance().QueueResourceStreamingStressTest(&iSubmitted, &iQueued, &iDuplicates, &iRejected);
	return Py_BuildValue("(iiii)", iSubmitted, iQueued, iDuplicates, iRejected);
}
#endif

PyObject * appSetFPS(PyObject * poSelf, PyObject * poArgs)
{
	int	iFPS;
	if (!PyTuple_GetInteger(poArgs, 0, &iFPS))
		return Py_BuildException();

	CPythonApplication::Instance().SetFPS(iFPS);

	return Py_BuildNone();
}

PyObject * appSetGlobalCenterPosition(PyObject * poSelf, PyObject * poArgs)
{
	int x;
	if (!PyTuple_GetInteger(poArgs, 0, &x))
		return Py_BuildException();

	int y;
	if (!PyTuple_GetInteger(poArgs, 1, &y))
		return Py_BuildException();

	CPythonApplication::Instance().SetGlobalCenterPosition(x, y);
	return Py_BuildNone();
}

PyObject * appSetCenterPosition(PyObject * poSelf, PyObject * poArgs)
{
	float fx;
	if (!PyTuple_GetFloat(poArgs, 0, &fx))
		return Py_BuildException();

	float fy;
	if (!PyTuple_GetFloat(poArgs, 1, &fy))
		return Py_BuildException();

	float fz;
	if (!PyTuple_GetFloat(poArgs, 2, &fz))
		return Py_BuildException();

	CPythonApplication::Instance().SetCenterPosition(fx, -fy, fz);
	return Py_BuildNone();
}

PyObject * appGetCursorPosition(PyObject * poSelf, PyObject * poArgs)
{
	long lx, ly;
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.GetMousePosition(lx, ly);

	return Py_BuildValue("ii", lx, ly);
}

PyObject * appRunPythonFile(PyObject * poSelf, PyObject * poArgs)
{
	char *szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	bool ret = CPythonLauncher::Instance().RunFile(szFileName);
	return Py_BuildValue("i", ret);
}

PyObject * appIsPressed(PyObject * poSelf, PyObject * poArgs)
{
	int iKey;
	if (!PyTuple_GetInteger(poArgs, 0, &iKey))
		return Py_BuildException();

	return Py_BuildValue("i", CPythonApplication::Instance().IsPressed(iKey));
}

PyObject * appSetCursor(PyObject * poSelf, PyObject * poArgs)
{
/*
	char * szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	if (!CPythonApplication::Instance().SetHardwareCursor(szName))
		return Py_BuildException("Wrong Cursor Name [%s]", szName);
*/
	int iCursorNum;
	if (!PyTuple_GetInteger(poArgs, 0, &iCursorNum))
		return Py_BuildException();

	if (!CPythonApplication::Instance().SetCursorNum(iCursorNum))
		return Py_BuildException("Wrong Cursor Name [%d]", iCursorNum);

	return Py_BuildNone();
}

PyObject * appGetCursor(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonApplication::Instance().GetCursorNum());
}

PyObject * appShowCursor(PyObject * poSelf, PyObject * poArgs)
{
	CPythonApplication::Instance().SetCursorVisible(TRUE);

	return Py_BuildNone();
}

PyObject * appHideCursor(PyObject * poSelf, PyObject * poArgs)
{
	CPythonApplication::Instance().SetCursorVisible(FALSE);

	return Py_BuildNone();
}

PyObject * appIsShowCursor(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", TRUE == CPythonApplication::Instance().GetCursorVisible());
}

PyObject * appIsLiarCursorOn(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", TRUE == CPythonApplication::Instance().GetLiarCursorOn());
}

PyObject * appSetSoftwareCursor(PyObject * poSelf, PyObject * poArgs)
{
	CPythonApplication::Instance().SetCursorMode(CPythonApplication::CURSOR_MODE_SOFTWARE);
	return Py_BuildNone();
}

PyObject * appSetHardwareCursor(PyObject * poSelf, PyObject * poArgs)
{
	CPythonApplication::Instance().SetCursorMode(CPythonApplication::CURSOR_MODE_HARDWARE);
	return Py_BuildNone();
}

PyObject * appSetConnectData(PyObject * poSelf, PyObject * poArgs)
{
	char * szIP;
	if (!PyTuple_GetString(poArgs, 0, &szIP))
		return Py_BuildException();

	int	iPort;
	if (!PyTuple_GetInteger(poArgs, 1, &iPort))
		return Py_BuildException();

	CPythonApplication::Instance().SetConnectData(szIP, iPort);

	return Py_BuildNone();
}

PyObject * appGetConnectData(PyObject * poSelf, PyObject * poArgs)
{
	std::string strIP;
	int iPort;

	CPythonApplication::Instance().GetConnectData(strIP, iPort);

	return Py_BuildValue("si", strIP.c_str(), iPort);
}

PyObject * appGetRandom(PyObject * poSelf, PyObject * poArgs)
{
	int from;
	if (!PyTuple_GetInteger(poArgs, 0, &from))
		return Py_BuildException();

	int	to;
	if (!PyTuple_GetInteger(poArgs, 1, &to))
		return Py_BuildException();

	if (from > to)
	{
		int tmp = from;
		from = to;
		to = tmp;
	}

	return Py_BuildValue("i", random_range(from, to));
}

PyObject * appGetRotatingDirection(PyObject * poSelf, PyObject * poArgs)
{
	float fSource;
	if (!PyTuple_GetFloat(poArgs, 0, &fSource))
		return Py_BuildException();
	float fTarget;
	if (!PyTuple_GetFloat(poArgs, 1, &fTarget))
		return Py_BuildException();

	return Py_BuildValue("i", GetRotatingDirection(fSource, fTarget));
}

PyObject * appGetDegreeDifference(PyObject * poSelf, PyObject * poArgs)
{
	float fSource;
	if (!PyTuple_GetFloat(poArgs, 0, &fSource))
		return Py_BuildException();
	float fTarget;
	if (!PyTuple_GetFloat(poArgs, 1, &fTarget))
		return Py_BuildException();

	return Py_BuildValue("f", GetDegreeDifference(fSource, fTarget));
}

PyObject * appSleep(PyObject * poSelf, PyObject * poArgs)
{
	int	iTime;
	if (!PyTuple_GetInteger(poArgs, 0, &iTime))
		return Py_BuildException();

	Sleep(iTime);

	return Py_BuildNone();
}

PyObject * appSetDefaultFontName(PyObject * poSelf, PyObject * poArgs)
{
	char * szFontName;
	if (!PyTuple_GetString(poArgs, 0, &szFontName))
		return Py_BuildException();

#ifdef ENABLE_DYNAMIC_FONTS
	bool flag = false;
	PyTuple_GetBoolean(poArgs, 1, &flag);
	DefaultFont_SetName(szFontName, flag);
#else
	// DEFAULT_FONT
	DefaultFont_SetName(szFontName);
	// END_OF_DEFAULT_FONT
#endif

	return Py_BuildNone();
}

PyObject * appSetGuildSymbolPath(PyObject * poSelf, PyObject * poArgs)
{
	char * szPathName;
	if (!PyTuple_GetString(poArgs, 0, &szPathName))
		return Py_BuildException();

	SetGuildSymbolPath(szPathName);

	return Py_BuildNone();
}

PyObject * appEnableSpecialCameraMode(PyObject * poSelf, PyObject * poArgs)
{
	CPythonApplication::Instance().EnableSpecialCameraMode();
	return Py_BuildNone();
}

PyObject * appSetCameraSpeed(PyObject * poSelf, PyObject * poArgs)
{
	int iPercentage;
	if (!PyTuple_GetInteger(poArgs, 0, &iPercentage))
		return Py_BuildException();

	CPythonApplication::Instance().SetCameraSpeed(iPercentage);

	CCamera * pCamera = CCameraManager::Instance().GetCurrentCamera();
	if (pCamera)
		pCamera->SetResistance(float(iPercentage) / 100.0f);
	return Py_BuildNone();
}

PyObject * appIsFileExist(PyObject * poSelf, PyObject * poArgs)
{
	char * szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	return Py_BuildValue("i", -1 != _access(szFileName, 0));
}

PyObject * appSetCameraSetting(PyObject * poSelf, PyObject * poArgs)
{
	int ix;
	if (!PyTuple_GetInteger(poArgs, 0, &ix))
		return Py_BuildException();
	int iy;
	if (!PyTuple_GetInteger(poArgs, 1, &iy))
		return Py_BuildException();
	int iz;
	if (!PyTuple_GetInteger(poArgs, 2, &iz))
		return Py_BuildException();

	int iZoom;
	if (!PyTuple_GetInteger(poArgs, 3, &iZoom))
		return Py_BuildException();
	int iRotation;
	if (!PyTuple_GetInteger(poArgs, 4, &iRotation))
		return Py_BuildException();
	int iPitch;
	if (!PyTuple_GetInteger(poArgs, 5, &iPitch))
		return Py_BuildException();

	CPythonApplication::SCameraSetting CameraSetting;
	ZeroMemory(&CameraSetting, sizeof(CameraSetting));
	CameraSetting.v3CenterPosition.x = float(ix);
	CameraSetting.v3CenterPosition.y = float(iy);
	CameraSetting.v3CenterPosition.z = float(iz);
	CameraSetting.fZoom = float(iZoom);
	CameraSetting.fRotation = float(iRotation);
	CameraSetting.fPitch = float(iPitch);
	CPythonApplication::Instance().SetEventCamera(CameraSetting);
	return Py_BuildNone();
}

PyObject * appSaveCameraSetting(PyObject * poSelf, PyObject * poArgs)
{
	char * szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	CPythonApplication::Instance().SaveCameraSetting(szFileName);
	return Py_BuildNone();
}

PyObject * appLoadCameraSetting(PyObject * poSelf, PyObject * poArgs)
{
	char * szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	bool bResult = CPythonApplication::Instance().LoadCameraSetting(szFileName);
	return Py_BuildValue("i", bResult);
}

PyObject * appSetDefaultCamera(PyObject * poSelf, PyObject * poArgs)
{
	CPythonApplication::Instance().SetDefaultCamera();
	return Py_BuildNone();
}

PyObject * appSetSightRange(PyObject * poSelf, PyObject * poArgs)
{
	int iRange;
	if (!PyTuple_GetInteger(poArgs, 0, &iRange))
		return Py_BuildException();

	CPythonApplication::Instance().SetForceSightRange(iRange);
	return Py_BuildNone();
}

extern int g_iAccumulationTime;

PyObject * apptestGetAccumulationTime(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", g_iAccumulationTime);
}

PyObject * apptestResetAccumulationTime(PyObject * poSelf, PyObject * poArgs)
{
	g_iAccumulationTime = 0;
	return Py_BuildNone();
}

PyObject * apptestSetSpecularColor(PyObject * poSelf, PyObject * poArgs)
{
	float fr;
	if (!PyTuple_GetFloat(poArgs, 0, &fr))
		return Py_BuildException();
	float fg;
	if (!PyTuple_GetFloat(poArgs, 1, &fg))
		return Py_BuildException();
	float fb;
	if (!PyTuple_GetFloat(poArgs, 2, &fb))
		return Py_BuildException();
	g_fSpecularColor = D3DXCOLOR(fr, fg, fb, 1.0f);
	return Py_BuildNone();
}

PyObject * appSetVisibleNotice(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();
	bVisibleNotice = iFlag;
	return Py_BuildNone();
}

PyObject * appIsVisibleNotice(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", bVisibleNotice);
}

PyObject * appEnableTestServerFlag(PyObject * poSelf, PyObject * poArgs)
{
	bTestServerFlag = TRUE;
	return Py_BuildNone();
}

PyObject * appIsEnableTestServerFlag(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", bTestServerFlag);
}

class CTextLineLoader
{
	public:
		CTextLineLoader(const char * c_szFileName)
		{
			const VOID* pvData;
			CMappedFile kFile;
			if (!CEterPackManager::Instance().Get(kFile, c_szFileName, &pvData))
				return;

			m_kTextFileLoader.Bind(kFile.Size(), pvData);
		}

		DWORD GetLineCount()
		{
			return m_kTextFileLoader.GetLineCount();
		}

		const char * GetLine(DWORD dwIndex)
		{
			if (dwIndex >= GetLineCount())
				return "";

			return m_kTextFileLoader.GetLineString(dwIndex).c_str();
		}

	protected:
		CMemoryTextFileLoader m_kTextFileLoader;
};

PyObject * appOpenTextFile(PyObject * poSelf, PyObject * poArgs)
{
	char * szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	CTextLineLoader * pTextLineLoader = new CTextLineLoader(szFileName);

	return Py_BuildValue("i", (int)pTextLineLoader);
}

PyObject * appCloseTextFile(PyObject * poSelf, PyObject * poArgs)
{
	int iHandle;
	if (!PyTuple_GetInteger(poArgs, 0, &iHandle))
		return Py_BuildException();

	CTextLineLoader * pTextFileLoader = (CTextLineLoader *)iHandle;
	delete pTextFileLoader;

	return Py_BuildNone();
}

PyObject * appGetTextFileLineCount(PyObject * poSelf, PyObject * poArgs)
{
	int iHandle;
	if (!PyTuple_GetInteger(poArgs, 0, &iHandle))
		return Py_BuildException();

	CTextLineLoader * pTextFileLoader = (CTextLineLoader *)iHandle;
	return Py_BuildValue("i", pTextFileLoader->GetLineCount());
}

PyObject * appGetTextFileLine(PyObject * poSelf, PyObject * poArgs)
{
	int iHandle;
	if (!PyTuple_GetInteger(poArgs, 0, &iHandle))
		return Py_BuildException();
	int iLineIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iLineIndex))
		return Py_BuildException();

	CTextLineLoader * pTextFileLoader = (CTextLineLoader *)iHandle;
	return Py_BuildValue("s", pTextFileLoader->GetLine(iLineIndex));
}

PyObject * appSetGuildMarkPath(PyObject * poSelf, PyObject * poArgs)
{
	char * path;
	if (!PyTuple_GetString(poArgs, 0, &path))
		return Py_BuildException();

    char newPath[256];
    char * ext = strstr(path, ".tga");

    if (ext)
    {
		int extPos = ext - path;
        strncpy(newPath, path, extPos);
        newPath[extPos] = '\0';
    }
    else
        strncpy(newPath, path, sizeof(newPath)-1);

	CGuildMarkManager::Instance().SetMarkPathPrefix(newPath);
	return Py_BuildNone();
}

PyObject* appIsDevStage(PyObject* poSelf, PyObject* poArgs)
{
	int nIsDevelopmentStage = 0;
#if defined(LOCALE_SERVICE_STAGE_DEVELOPMENT)
	nIsDevelopmentStage = 1;
#endif
	return Py_BuildValue("i", nIsDevelopmentStage);
}

PyObject* appIsTestStage(PyObject* poSelf, PyObject* poArgs)
{
	int nIsTestStage = 0;
#if defined(LOCALE_SERVICE_STAGE_TEST)
	nIsTestStage = 1;
#endif
	return Py_BuildValue("i", nIsTestStage);
}

PyObject* appIsLiveStage(PyObject* poSelf, PyObject* poArgs)
{
	int nIsLiveStage = 0;
#if !defined(LOCALE_SERVICE_STAGE_TEST) && !defined(LOCALE_SERVICE_STAGE_DEVELOPMENT)
	nIsLiveStage = 1;
#endif
	return Py_BuildValue("i", nIsLiveStage);
}

PyObject* appLogoOpen(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	int nIsSuccess = 1; //CPythonApplication::Instance().OnLogoOpen(szName);
	CMovieMan::Instance().PlayLogo(szName);

	return Py_BuildValue("i", nIsSuccess);
}

PyObject* appLogoUpdate(PyObject* poSelf, PyObject* poArgs)
{
	int nIsRun = 0; //CPythonApplication::Instance().OnLogoUpdate();
	return Py_BuildValue("i", nIsRun);
}

PyObject* appLogoRender(PyObject* poSelf, PyObject* poArgs)
{
	//CPythonApplication::Instance().OnLogoRender();
	return Py_BuildNone();
}

PyObject* appLogoClose(PyObject* poSelf, PyObject* poArgs)
{
	//CPythonApplication::Instance().OnLogoClose();
	return Py_BuildNone();
}

#ifdef KEYBOARD_LOADING_FIX
PyObject* appSetKeyboardUsed(PyObject* poSelf, PyObject* poArgs)
{
    bool bFlag = false;
    if (!PyTuple_GetBoolean(poArgs, 0, &bFlag))
        return Py_BuildException();

    CPythonApplication::Instance().ToggleUsedKeyboard(bFlag);

    return Py_BuildNone();
}
#endif

#ifdef ENABLE_GPU_SKINNING
PyObject* appSetGPUSkinning(PyObject* poSelf, PyObject* poArgs)
{
	int bEnable;
	if (!PyTuple_GetInteger(poArgs, 0, &bEnable))
		return Py_BuildException();

	bool bAvailable = CGrannyModelShader::Instance().IsGPUSkinningAvailable();
	bool bWasEnabled = CGrannyModelInstance::IsUsingGPUSkinning();
	
	CGrannyModelInstance::SetUseGPUSkinning(bEnable != 0);
	
	// Print current frame stats before switching
	CGrannyModelInstance::PrintGPUSkinningStats();
	
	TraceError("============================================");
	TraceError("GPU SKINNING STATUS CHANGE");
	TraceError("============================================");
	TraceError("  Shader Available: %s", bAvailable ? "YES" : "NO");
	TraceError("  Previous State: %s", bWasEnabled ? "GPU" : "CPU");
	TraceError("  New State: %s", bEnable ? "GPU" : "CPU");
	TraceError("  Max Bones: %d", MAX_GPU_BONES);
	if (bEnable && bAvailable)
		TraceError("  >> Now using GPU for skeletal animation");
	else if (bEnable && !bAvailable)
		TraceError("  >> WARNING: GPU requested but shader not available, using CPU");
	else
		TraceError("  >> Now using CPU for skeletal animation");
	TraceError("============================================");
	
	// Reset stats for new mode
	CGrannyModelInstance::ResetGPUSkinningStats();
	
	return Py_BuildNone();
}

PyObject* appIsGPUSkinningEnabled(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CGrannyModelInstance::IsUsingGPUSkinning() ? 1 : 0);
}

PyObject* appIsGPUSkinningAvailable(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CGrannyModelShader::Instance().IsGPUSkinningAvailable() ? 1 : 0);
}

PyObject* appGetGPUSkinningStats(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwGPURender, dwCPURender, dwGPUBlend, dwCPUBlend, dwSkinned, dwRigid, dwBones, dwNonSkinned, dwNoMatrices;
	CGrannyModelInstance::GetGPUSkinningStats(&dwGPURender, &dwCPURender, &dwGPUBlend, &dwCPUBlend, &dwSkinned, &dwRigid, &dwBones, &dwNonSkinned, &dwNoMatrices);

	return Py_BuildValue("{s:i,s:i,s:i,s:i,s:i,s:i,s:i,s:i,s:i}",
		"gpu_render", dwGPURender,
		"cpu_render", dwCPURender,
		"gpu_blend", dwGPUBlend,
		"cpu_blend", dwCPUBlend,
		"skinned_meshes", dwSkinned,
		"rigid_meshes", dwRigid,
		"bones_processed", dwBones,
		"non_skinned", dwNonSkinned,
		"no_matrices", dwNoMatrices);
}

PyObject* appResetGPUSkinningStats(PyObject* poSelf, PyObject* poArgs)
{
	CGrannyModelInstance::ResetGPUSkinningStats();
	return Py_BuildNone();
}

PyObject* appPrintGPUSkinningStats(PyObject* poSelf, PyObject* poArgs)
{
	CGrannyModelInstance::PrintGPUSkinningStats();
	return Py_BuildNone();
}
#endif

#if defined(ENABLE_MOUSE_CURSOR_RESET_FIX)
PyObject* appOnMouseMiddleButtonDown(PyObject* poSelf, PyObject* poArgs)
{
    int x, y;
    if (!PyTuple_GetInteger(poArgs, 0, &x))
        return Py_BuildException();
    if (!PyTuple_GetInteger(poArgs, 1, &y))
        return Py_BuildException();

    CPythonApplication::Instance().OnMouseMiddleButtonDown(x, y);
    return Py_BuildNone();
}

PyObject* appOnMouseMiddleButtonUp(PyObject* poSelf, PyObject* poArgs)
{
    int x, y;
    if (!PyTuple_GetInteger(poArgs, 0, &x))
        return Py_BuildException();
    if (!PyTuple_GetInteger(poArgs, 1, &y))
        return Py_BuildException();

    CPythonApplication::Instance().OnMouseMiddleButtonUp(x, y);
    return Py_BuildNone();
}
#endif

#ifdef GetLocalTime_GetTimeString
PyObject* appGetLocalTime(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwTime;
	if (!PyTuple_GetUnsignedLong(poArgs, 0, &dwTime))
		return Py_BuildException();

	const time_t time = static_cast<time_t>(dwTime);
	struct tm *t = localtime(&time);
	if (!t)
		return Py_BuildNone();

	PyObject* dict = PyTuple_New(6);
	PyTuple_SetItem(dict, 0, PyInt_FromLong(t->tm_year + 1900));
	PyTuple_SetItem(dict, 1, PyInt_FromLong(t->tm_mon + 1));
	PyTuple_SetItem(dict, 2, PyInt_FromLong(t->tm_mday));
	PyTuple_SetItem(dict, 3, PyInt_FromLong(t->tm_hour));
	PyTuple_SetItem(dict, 4, PyInt_FromLong(t->tm_min));
	PyTuple_SetItem(dict, 5, PyInt_FromLong(t->tm_sec));
	return dict;
}

PyObject* appGetTimeString(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwTime;
	if (!PyTuple_GetUnsignedLong(poArgs, 0, &dwTime))
		return Py_BuildException();

	const time_t time = static_cast<time_t>(dwTime);
	struct tm* t = localtime(&time);
	if (!t)
		return Py_BuildValue("s", "ERROR");

	char buf[256];
	snprintf(buf, sizeof(buf), "%04d/%02d/%02d %02d:%02d:%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
	return Py_BuildValue("s", buf);
}
#endif

void initapp()
{
	static PyMethodDef s_methods[] =
	{
	#ifdef ENABLE_PREDICTIVE_LOGIN_PREWARMING
		{ "ResetPredictiveLoginPrewarm", appResetPredictiveLoginPrewarm, METH_VARARGS },
		{ "SetPredictiveLoginPrewarmCandidate", appSetPredictiveLoginPrewarmCandidate, METH_VARARGS },
		{ "ProcessPredictiveLoginPrewarmCandidate", appProcessPredictiveLoginPrewarmCandidate, METH_VARARGS },
		{ "StopPredictiveLoginPrewarm", appStopPredictiveLoginPrewarm, METH_VARARGS },
		{ "RecordPredictiveLoginActualPosition", appRecordPredictiveLoginActualPosition, METH_VARARGS },
#endif
	#ifdef ENABLE_LOGIN_FLOW_PROFILING
		{ "LoginFlowPerfStart", 		appLoginFlowPerfStart, 		METH_VARARGS },
		{ "LoginFlowPerfStartSelectToGame", appLoginFlowPerfStartSelectToGame, METH_VARARGS },
		{ "LoginFlowPerfMark", 		appLoginFlowPerfMark, 		METH_VARARGS },
		{ "LoginFlowPerfAbort", 		appLoginFlowPerfAbort, 		METH_VARARGS },
		{ "LoginFlowPerfArmFirstFrame", appLoginFlowPerfArmFirstFrame, METH_VARARGS },
		{ "LoginFlowPerfIsSelectToGameActive", appLoginFlowPerfIsSelectToGameActive, METH_VARARGS },
	#endif
	#ifdef ENABLE_LOADING_SCREEN_PROFILING
		{ "LoadingScreenProfileImageReady", appLoadingScreenProfileImageReady, METH_VARARGS },
		{ "LoadingScreenProfileLoadBegin", appLoadingScreenProfileLoadBegin, METH_VARARGS },
		{ "LoadingScreenProfileLoadEnd", appLoadingScreenProfileLoadEnd, METH_VARARGS },
	#endif
	#ifdef TELEMETRIA_TELEPORT
		{ "TeleportTimingMark", 		appTeleportTimingMark, 		METH_VARARGS },
	#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		{ "MapLoadingProfileMark", appMapLoadingProfileMark, METH_VARARGS },
#endif
	#ifdef ENABLE_BORDERLESS_WINDOW
		{ "SetBorderlessWindow", appSetBorderlessWindow, METH_VARARGS },
	#endif
		{ "IsDevStage",					appIsDevStage,					METH_VARARGS },
		{ "IsTestStage",				appIsTestStage,					METH_VARARGS },
		{ "IsLiveStage",				appIsLiveStage,					METH_VARARGS },

		// TEXTTAIL_LIVINGTIME_CONTROL
		{ "SetTextTailLivingTime",		appSetTextTailLivingTime,		METH_VARARGS },
		// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

#ifdef NEW_FONT_UI_GAME
		{ "SetNPCNameFont", 				appSetNPCNameFont, 				METH_VARARGS },
		{ "SetMobNameStyle", 				appSetMobNameStyle, 				METH_VARARGS },
#endif

		{ "EnablePerformanceTime",		appEnablePerformanceTime,		METH_VARARGS },
		{ "SetHairColorEnable",			appSetHairColorEnable,			METH_VARARGS },

		{ "SetArmorSpecularEnable",		appSetArmorSpecularEnable,		METH_VARARGS },
		{ "SetWeaponSpecularEnable",	appSetWeaponSpecularEnable,		METH_VARARGS },
		{ "SetSkillEffectUpgradeEnable",appSetSkillEffectUpgradeEnable,	METH_VARARGS },
		{ "SetTwoHandedWeaponAttSpeedDecreaseValue", SetTwoHandedWeaponAttSpeedDecreaseValue, METH_VARARGS },
		{ "SetRideHorseEnable",			appSetRideHorseEnable,			METH_VARARGS },

		{ "SetCameraMaxDistance",		appSetCameraMaxDistance,		METH_VARARGS },
		{ "SetMinFog",					appSetMinFog,					METH_VARARGS },
		{ "SetFrameSkip",				appSetFrameSkip,				METH_VARARGS },
		{ "GetImageInfo",				appGetImageInfo,				METH_VARARGS },
		{ "GetInfo",					appGetInfo,						METH_VARARGS },
		{ "UpdateGame",					appUpdateGame,					METH_VARARGS },
		{ "RenderGame",					appRenderGame,					METH_VARARGS },
		{ "Loop",						appLoop,						METH_VARARGS },
		{ "Create",						appCreate,						METH_VARARGS },
		{ "Process",					appProcess,						METH_VARARGS },
		{ "Exit",						appExit,						METH_VARARGS },
		{ "Abort",						appAbort,						METH_VARARGS },
		{ "SetMouseHandler",			appSetMouseHandler,				METH_VARARGS },
		{ "IsExistFile",				appIsExistFile,					METH_VARARGS },
		{ "GetFileList",				appGetFileList,					METH_VARARGS },

#if defined(ENABLE_MOUSE_CURSOR_RESET_FIX)
		{ "OnMouseMiddleButtonDown",    appOnMouseMiddleButtonDown,     METH_VARARGS },
		{ "OnMouseMiddleButtonUp",      appOnMouseMiddleButtonUp,       METH_VARARGS },
#endif

		{ "SetCamera",					appSetCamera,					METH_VARARGS },
		{ "GetCamera",					appGetCamera,					METH_VARARGS },
		{ "GetCameraPitch",				appGetCameraPitch,				METH_VARARGS },
		{ "GetCameraRotation",			appGetCameraRotation,			METH_VARARGS },
		{ "GetTime",					appGetTime,						METH_VARARGS },
		{ "GetGlobalTime",				appGetGlobalTime,				METH_VARARGS },
		{ "GetGlobalTimeStamp",			appGetGlobalTimeStamp,			METH_VARARGS },
		{ "GetUpdateFPS",				appGetUpdateFPS,				METH_VARARGS },
		{ "GetRenderFPS",				appGetRenderFPS,				METH_VARARGS },
		{ "RotateCamera",				appRotateCamera,				METH_VARARGS },
		{ "PitchCamera",				appPitchCamera,					METH_VARARGS },
		{ "ZoomCamera",					appZoomCamera,					METH_VARARGS },
		{ "MovieRotateCamera",			appMovieRotateCamera,			METH_VARARGS },
		{ "MoviePitchCamera",			appMoviePitchCamera,			METH_VARARGS },
		{ "MovieZoomCamera",			appMovieZoomCamera,				METH_VARARGS },
		{ "MovieResetCamera",			appMovieResetCamera,			METH_VARARGS },

		{ "GetAvailableTextureMemory",	appGetAvaiableTextureMememory,	METH_VARARGS },
		{ "GetRenderTime",				appGetRenderTime,				METH_VARARGS },
		{ "GetUpdateTime",				appGetUpdateTime,				METH_VARARGS },
		{ "GetLoad",					appGetLoad,						METH_VARARGS },
		{ "GetFaceSpeed",				appGetFaceSpeed,				METH_VARARGS },
		{ "GetFaceCount",				appGetFaceCount,				METH_VARARGS },
#ifdef ENABLE_TEST_BENCHMARK
		{ "SetTestBenchmarkEnabled",		appSetTestBenchmarkEnabled,		METH_VARARGS },
		{ "GetTestBenchmarkData",			appGetTestBenchmarkData,			METH_VARARGS },
		{ "GetTestBenchmarkSystemInfo",	appGetTestBenchmarkSystemInfo,	METH_VARARGS },
		{ "GetTestBenchmarkCommandCounters", appGetTestBenchmarkCommandCounters, METH_VARARGS },
#endif
#if defined(ENABLE_RACE_RESOURCE_MANIFEST_PREWARMING) && defined(ENABLE_TEST_BENCHMARK) && defined(ENABLE_PERFORMANCE_IMPROVEMENTS_NEW)
		{ "PrewarmRaceResourceManifest", appPrewarmRaceResourceManifest, METH_VARARGS },
#endif
#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
		{ "QueueDeferredPlayerResources", appQueueDeferredPlayerResources, METH_VARARGS },
		{ "QueueSelectedCharacterResources", appQueueSelectedCharacterResources, METH_VARARGS },
#endif
#if defined(ENABLE_MAP_RESOURCE_MANIFEST_PREWARMING) && defined(ENABLE_TEST_BENCHMARK) && defined(ENABLE_PERFORMANCE_IMPROVEMENTS_NEW)
		{ "PrewarmMapResourceManifest", appPrewarmMapResourceManifest, METH_VARARGS },
#endif
#ifdef ENABLE_MAP_RESOURCE_MANIFEST_PREWARMING
		{ "QueueVerifiedLoginMapResourceManifest", appQueueVerifiedLoginMapResourceManifest, METH_VARARGS },
#endif
#ifdef ENABLE_RESOURCE_STREAMING_STRESS_TEST
		{ "QueueResourceStreamingStressTest", appQueueResourceStreamingStressTest, METH_VARARGS },
#endif
		{ "SetFPS",						appSetFPS,						METH_VARARGS },
		{ "SetGlobalCenterPosition",	appSetGlobalCenterPosition,		METH_VARARGS },
		{ "SetCenterPosition",			appSetCenterPosition,			METH_VARARGS },
		{ "GetCursorPosition",			appGetCursorPosition,			METH_VARARGS },

		{ "GetRandom",					appGetRandom,					METH_VARARGS },
		{ "RunPythonFile",				appRunPythonFile,				METH_VARARGS },
		{ "IsWebPageMode",				appIsWebPageMode,				METH_VARARGS },
		{ "ShowWebPage",				appShowWebPage,					METH_VARARGS },
		{ "MoveWebPage",				appMoveWebPage,					METH_VARARGS },
		{ "HideWebPage",				appHideWebPage,					METH_VARARGS },
		{ "IsPressed",					appIsPressed,					METH_VARARGS },
		{ "SetCursor",					appSetCursor,					METH_VARARGS },
		{ "GetCursor",					appGetCursor,					METH_VARARGS },
		{ "ShowCursor",					appShowCursor,					METH_VARARGS },
		{ "HideCursor",					appHideCursor,					METH_VARARGS },
		{ "IsShowCursor",				appIsShowCursor,				METH_VARARGS },
		{ "IsLiarCursorOn",				appIsLiarCursorOn,				METH_VARARGS },
		{ "SetSoftwareCursor",			appSetSoftwareCursor,			METH_VARARGS },
		{ "SetHardwareCursor",			appSetHardwareCursor,			METH_VARARGS },

		{ "SetConnectData",				appSetConnectData,				METH_VARARGS },
		{ "GetConnectData",				appGetConnectData,				METH_VARARGS },

		{ "GetRotatingDirection",		appGetRotatingDirection,		METH_VARARGS },
		{ "GetDegreeDifference",		appGetDegreeDifference,			METH_VARARGS },
		{ "Sleep",						appSleep,						METH_VARARGS },
		{ "SetDefaultFontName",			appSetDefaultFontName,			METH_VARARGS },
		{ "SetGuildSymbolPath",			appSetGuildSymbolPath,			METH_VARARGS },
#ifdef ENABLE_FREETYPE_SWITCH
		{ "SetUseFreeType",				appSetUseFreeType,				METH_VARARGS },
		{ "GetUseFreeType",				appGetUseFreeType,				METH_VARARGS },
#endif
#ifdef ENABLE_TWEENY_LIBRARY
		{ "SetWindowAnimation",			appSetWindowAnimation,			METH_VARARGS },
		{ "GetWindowAnimation",			appGetWindowAnimation,			METH_VARARGS },
#endif

		{ "EnableSpecialCameraMode",	appEnableSpecialCameraMode,		METH_VARARGS },
		{ "SetCameraSpeed",				appSetCameraSpeed,				METH_VARARGS },

		{ "SaveCameraSetting",			appSaveCameraSetting,			METH_VARARGS },
		{ "LoadCameraSetting",			appLoadCameraSetting,			METH_VARARGS },
		{ "SetDefaultCamera",			appSetDefaultCamera,			METH_VARARGS },
		{ "SetCameraSetting",			appSetCameraSetting,			METH_VARARGS },

		{ "SetSightRange",				appSetSightRange,				METH_VARARGS },

		{ "IsFileExist",				appIsFileExist,					METH_VARARGS },
		{ "OpenTextFile",				appOpenTextFile,				METH_VARARGS },
		{ "CloseTextFile",				appCloseTextFile,				METH_VARARGS },
		{ "GetTextFileLineCount",		appGetTextFileLineCount,		METH_VARARGS },
		{ "GetTextFileLine",			appGetTextFileLine,				METH_VARARGS },

		// LOCALE
		{ "GetLocaleServiceName",		appGetLocaleServiceName,		METH_VARARGS },
		{ "GetLocaleName",				appGetLocaleName,				METH_VARARGS },
		{ "GetLocalePath",				appGetLocalePath,				METH_VARARGS },
		{ "ForceSetLocale",				appForceSetLocale,				METH_VARARGS },
		// END_OF_LOCALE

		// CHEONMA
		{ "LoadLocaleAddr",				appLoadLocaleAddr,				METH_VARARGS },
		{ "LoadLocaleData",				appLoadLocaleData,				METH_VARARGS },
		{ "SetCHEONMA",					appSetCHEONMA,					METH_VARARGS },
		{ "IsCHEONMA",					appIsCHEONMA,					METH_VARARGS },
		// END_OF_CHEONMA

#ifdef ENABLE_SERVER_LOTTERY
		{ "SendServerLotteryOpen",		appSendServerLotteryOpen,		METH_VARARGS },
		{ "SendServerLotteryDonate",	appSendServerLotteryDonate,		METH_VARARGS },
#endif
#ifdef ENABLE_SOUL_STONE_EXCHANGE
		{ "SendSoulStoneExchangePacket",	appSendSoulStoneExchangePacket,	METH_VARARGS },
#endif

		{ "GetDefaultCodePage",			appGetDefaultCodePage,			METH_VARARGS },
		{ "SetControlFP",				appSetControlFP,				METH_VARARGS },
		{ "SetSpecularSpeed",			appSetSpecularSpeed,			METH_VARARGS },

		{ "testGetAccumulationTime",	apptestGetAccumulationTime,		METH_VARARGS },
		{ "testResetAccumulationTime",	apptestResetAccumulationTime,	METH_VARARGS },
		{ "testSetSpecularColor",		apptestSetSpecularColor,		METH_VARARGS },

		{ "SetVisibleNotice",			appSetVisibleNotice,			METH_VARARGS },
		{ "IsVisibleNotice",			appIsVisibleNotice,				METH_VARARGS },
		{ "EnableTestServerFlag",		appEnableTestServerFlag,		METH_VARARGS },
		{ "IsEnableTestServerFlag",		appIsEnableTestServerFlag,		METH_VARARGS },

		{ "SetGuildMarkPath",			appSetGuildMarkPath,			METH_VARARGS },

		{ "OnLogoUpdate",				appLogoUpdate,					METH_VARARGS },
		{ "OnLogoRender",				appLogoRender,					METH_VARARGS },
		{ "OnLogoOpen",					appLogoOpen,					METH_VARARGS },
		{ "OnLogoClose",				appLogoClose,					METH_VARARGS },

#ifdef KEYBOARD_LOADING_FIX
        { "SetKeyboardUsed",             appSetKeyboardUsed,                METH_VARARGS },
#endif

#ifdef GetLocalTime_GetTimeString
		{ "GetLocalTime",					appGetLocalTime,					METH_VARARGS },
		{ "GetTimeString",					appGetTimeString,					METH_VARARGS },
#endif

#ifdef ENABLE_GPU_SKINNING
		{ "SetGPUSkinning",					appSetGPUSkinning,					METH_VARARGS },
		{ "IsGPUSkinningEnabled",			appIsGPUSkinningEnabled,			METH_VARARGS },
		{ "IsGPUSkinningAvailable",			appIsGPUSkinningAvailable,			METH_VARARGS },
		{ "GetGPUSkinningStats",			appGetGPUSkinningStats,				METH_VARARGS },
		{ "ResetGPUSkinningStats",			appResetGPUSkinningStats,			METH_VARARGS },
		{ "PrintGPUSkinningStats",			appPrintGPUSkinningStats,			METH_VARARGS },
#endif

		{ NULL, NULL },
	};

	PyObject * poModule = Py_InitModule("app", s_methods);

	PyModule_AddIntConstant(poModule, "INFO_ITEM",		CPythonApplication::INFO_ITEM);
	PyModule_AddIntConstant(poModule, "INFO_ACTOR",		CPythonApplication::INFO_ACTOR);
	PyModule_AddIntConstant(poModule, "INFO_EFFECT",	CPythonApplication::INFO_EFFECT);
	PyModule_AddIntConstant(poModule, "INFO_TEXTTAIL",	CPythonApplication::INFO_TEXTTAIL);

	PyModule_AddIntConstant(poModule, "DEGREE_DIRECTION_SAME",		DEGREE_DIRECTION_SAME);
	PyModule_AddIntConstant(poModule, "DEGREE_DIRECTION_RIGHT",		DEGREE_DIRECTION_RIGHT);
	PyModule_AddIntConstant(poModule, "DEGREE_DIRECTION_LEFT",		DEGREE_DIRECTION_LEFT);

	PyModule_AddIntConstant(poModule, "VK_LEFT",	     VK_LEFT);
	PyModule_AddIntConstant(poModule, "VK_RIGHT",	     VK_RIGHT);
	PyModule_AddIntConstant(poModule, "VK_UP",		     VK_UP);
	PyModule_AddIntConstant(poModule, "VK_DOWN",	     VK_DOWN);
	PyModule_AddIntConstant(poModule, "VK_HOME",	     VK_HOME);
	PyModule_AddIntConstant(poModule, "VK_END",          VK_END);
	PyModule_AddIntConstant(poModule, "VK_DELETE",	     VK_DELETE);

	PyModule_AddIntConstant(poModule, "DIK_ESCAPE",      DIK_ESCAPE);
	PyModule_AddIntConstant(poModule, "DIK_ESC",         DIK_ESCAPE);
	PyModule_AddIntConstant(poModule, "DIK_1",           DIK_1);
	PyModule_AddIntConstant(poModule, "DIK_2",           DIK_2);
	PyModule_AddIntConstant(poModule, "DIK_3",           DIK_3);
	PyModule_AddIntConstant(poModule, "DIK_4",           DIK_4);
	PyModule_AddIntConstant(poModule, "DIK_5",           DIK_5);
	PyModule_AddIntConstant(poModule, "DIK_6",           DIK_6);
	PyModule_AddIntConstant(poModule, "DIK_7",           DIK_7);
	PyModule_AddIntConstant(poModule, "DIK_8",           DIK_8);
	PyModule_AddIntConstant(poModule, "DIK_9",           DIK_9);
	PyModule_AddIntConstant(poModule, "DIK_0",           DIK_0);
	PyModule_AddIntConstant(poModule, "DIK_MINUS",       DIK_MINUS);        /* - on main keyboard */
	PyModule_AddIntConstant(poModule, "DIK_EQUALS",      DIK_EQUALS);
	PyModule_AddIntConstant(poModule, "DIK_BACK",        DIK_BACK);           /* backspace */
	PyModule_AddIntConstant(poModule, "DIK_TAB",         DIK_TAB);
	PyModule_AddIntConstant(poModule, "DIK_Q",           DIK_Q);
	PyModule_AddIntConstant(poModule, "DIK_W",           DIK_W);
	PyModule_AddIntConstant(poModule, "DIK_E",           DIK_E);
	PyModule_AddIntConstant(poModule, "DIK_R",           DIK_R);
	PyModule_AddIntConstant(poModule, "DIK_T",           DIK_T);
	PyModule_AddIntConstant(poModule, "DIK_Y",           DIK_Y);
	PyModule_AddIntConstant(poModule, "DIK_U",           DIK_U);
	PyModule_AddIntConstant(poModule, "DIK_I",           DIK_I);
	PyModule_AddIntConstant(poModule, "DIK_O",           DIK_O);
	PyModule_AddIntConstant(poModule, "DIK_P",           DIK_P);
	PyModule_AddIntConstant(poModule, "DIK_LBRACKET",    DIK_LBRACKET);
	PyModule_AddIntConstant(poModule, "DIK_RBRACKET",    DIK_RBRACKET);
	PyModule_AddIntConstant(poModule, "DIK_RETURN",      DIK_RETURN);         /* Enter on main keyboard */
	PyModule_AddIntConstant(poModule, "DIK_LCONTROL",    DIK_LCONTROL);
	PyModule_AddIntConstant(poModule, "DIK_A",           DIK_A);
	PyModule_AddIntConstant(poModule, "DIK_S",           DIK_S);
	PyModule_AddIntConstant(poModule, "DIK_D",           DIK_D);
	PyModule_AddIntConstant(poModule, "DIK_F",           DIK_F);
	PyModule_AddIntConstant(poModule, "DIK_G",           DIK_G);
	PyModule_AddIntConstant(poModule, "DIK_H",           DIK_H);
	PyModule_AddIntConstant(poModule, "DIK_J",           DIK_J);
	PyModule_AddIntConstant(poModule, "DIK_K",           DIK_K);
	PyModule_AddIntConstant(poModule, "DIK_L",           DIK_L);
	PyModule_AddIntConstant(poModule, "DIK_SEMICOLON",   DIK_SEMICOLON);
	PyModule_AddIntConstant(poModule, "DIK_APOSTROPHE",  DIK_APOSTROPHE);
	PyModule_AddIntConstant(poModule, "DIK_GRAVE",       DIK_GRAVE);          /* accent grave */
	PyModule_AddIntConstant(poModule, "DIK_LSHIFT",      DIK_LSHIFT);
	PyModule_AddIntConstant(poModule, "DIK_BACKSLASH",   DIK_BACKSLASH);
	PyModule_AddIntConstant(poModule, "DIK_Z",           DIK_Z);
	PyModule_AddIntConstant(poModule, "DIK_X",           DIK_X);
	PyModule_AddIntConstant(poModule, "DIK_C",           DIK_C);
	PyModule_AddIntConstant(poModule, "DIK_V",           DIK_V);
	PyModule_AddIntConstant(poModule, "DIK_B",           DIK_B);
	PyModule_AddIntConstant(poModule, "DIK_N",           DIK_N);
	PyModule_AddIntConstant(poModule, "DIK_M",           DIK_M);
	PyModule_AddIntConstant(poModule, "DIK_COMMA",       DIK_COMMA);
	PyModule_AddIntConstant(poModule, "DIK_PERIOD",      DIK_PERIOD);         /* . on main keyboard */
	PyModule_AddIntConstant(poModule, "DIK_SLASH",       DIK_SLASH);          /* / on main keyboard */
	PyModule_AddIntConstant(poModule, "DIK_RSHIFT",      DIK_RSHIFT);
	PyModule_AddIntConstant(poModule, "DIK_MULTIPLY",    DIK_MULTIPLY);       /* * on numeric keypad */
	PyModule_AddIntConstant(poModule, "DIK_LALT",        DIK_LMENU);          /* left Alt */
	PyModule_AddIntConstant(poModule, "DIK_SPACE",       DIK_SPACE);
	PyModule_AddIntConstant(poModule, "DIK_CAPITAL",     DIK_CAPITAL);
	PyModule_AddIntConstant(poModule, "DIK_F1",          DIK_F1);
	PyModule_AddIntConstant(poModule, "DIK_F2",          DIK_F2);
	PyModule_AddIntConstant(poModule, "DIK_F3",          DIK_F3);
	PyModule_AddIntConstant(poModule, "DIK_F4",          DIK_F4);
	PyModule_AddIntConstant(poModule, "DIK_F5",          DIK_F5);
	PyModule_AddIntConstant(poModule, "DIK_F6",          DIK_F6);
	PyModule_AddIntConstant(poModule, "DIK_F7",          DIK_F7);
	PyModule_AddIntConstant(poModule, "DIK_F8",          DIK_F8);
	PyModule_AddIntConstant(poModule, "DIK_F9",          DIK_F9);
	PyModule_AddIntConstant(poModule, "DIK_F10",         DIK_F10);
	PyModule_AddIntConstant(poModule, "DIK_NUMLOCK",     DIK_NUMLOCK);
	PyModule_AddIntConstant(poModule, "DIK_SCROLL",      DIK_SCROLL);         /* Scroll Lock */
	PyModule_AddIntConstant(poModule, "DIK_NUMPAD7",     DIK_NUMPAD7);
	PyModule_AddIntConstant(poModule, "DIK_NUMPAD8",     DIK_NUMPAD8);
	PyModule_AddIntConstant(poModule, "DIK_NUMPAD9",     DIK_NUMPAD9);
	PyModule_AddIntConstant(poModule, "DIK_SUBTRACT",    DIK_SUBTRACT);       /* - on numeric keypad */
	PyModule_AddIntConstant(poModule, "DIK_NUMPAD4",     DIK_NUMPAD4);
	PyModule_AddIntConstant(poModule, "DIK_NUMPAD5",     DIK_NUMPAD5);
	PyModule_AddIntConstant(poModule, "DIK_NUMPAD6",     DIK_NUMPAD6);
	PyModule_AddIntConstant(poModule, "DIK_ADD",         DIK_ADD);            /* + on numeric keypad */
	PyModule_AddIntConstant(poModule, "DIK_NUMPAD1",     DIK_NUMPAD1);
	PyModule_AddIntConstant(poModule, "DIK_NUMPAD2",     DIK_NUMPAD2);
	PyModule_AddIntConstant(poModule, "DIK_NUMPAD3",     DIK_NUMPAD3);
	PyModule_AddIntConstant(poModule, "DIK_NUMPAD0",     DIK_NUMPAD0);
	PyModule_AddIntConstant(poModule, "DIK_DECIMAL",     DIK_DECIMAL);        /* . on numeric keypad */
	PyModule_AddIntConstant(poModule, "DIK_F11",         DIK_F11);
	PyModule_AddIntConstant(poModule, "DIK_F12",         DIK_F12);
	PyModule_AddIntConstant(poModule, "DIK_NEXTTRACK",   DIK_NEXTTRACK);      /* Next Track */
	PyModule_AddIntConstant(poModule, "DIK_NUMPADENTER", DIK_NUMPADENTER);    /* Enter on numeric keypad */
	PyModule_AddIntConstant(poModule, "DIK_RCONTROL",    DIK_RCONTROL);
	PyModule_AddIntConstant(poModule, "DIK_MUTE",        DIK_MUTE);           /* Mute */
	PyModule_AddIntConstant(poModule, "DIK_CALCULATOR",  DIK_CALCULATOR);     /* Calculator */
	PyModule_AddIntConstant(poModule, "DIK_PLAYPAUSE",   DIK_PLAYPAUSE);      /* Play / Pause */
	PyModule_AddIntConstant(poModule, "DIK_MEDIASTOP",   DIK_MEDIASTOP);      /* Media Stop */
	PyModule_AddIntConstant(poModule, "DIK_VOLUMEDOWN",  DIK_VOLUMEDOWN);     /* Volume - */
	PyModule_AddIntConstant(poModule, "DIK_VOLUMEUP",    DIK_VOLUMEUP);       /* Volume + */
	PyModule_AddIntConstant(poModule, "DIK_WEBHOME",     DIK_WEBHOME);        /* Web home */
	PyModule_AddIntConstant(poModule, "DIK_NUMPADCOMMA", DIK_NUMPADCOMMA);    /* , on numeric keypad (NEC PC98) */
	PyModule_AddIntConstant(poModule, "DIK_DIVIDE",      DIK_DIVIDE);         /* / on numeric keypad */
	PyModule_AddIntConstant(poModule, "DIK_SYSRQ",       DIK_SYSRQ);
	PyModule_AddIntConstant(poModule, "DIK_RALT",        DIK_RMENU);          /* right Alt */
	PyModule_AddIntConstant(poModule, "DIK_PAUSE",       DIK_PAUSE);          /* Pause */
	PyModule_AddIntConstant(poModule, "DIK_HOME",        DIK_HOME);           /* Home on arrow keypad */
	PyModule_AddIntConstant(poModule, "DIK_UP",          DIK_UP);             /* UpArrow on arrow keypad */
	PyModule_AddIntConstant(poModule, "DIK_PGUP",        DIK_PRIOR);          /* PgUp on arrow keypad */
	PyModule_AddIntConstant(poModule, "DIK_LEFT",        DIK_LEFT);           /* LeftArrow on arrow keypad */
	PyModule_AddIntConstant(poModule, "DIK_RIGHT",       DIK_RIGHT);          /* RightArrow on arrow keypad */
	PyModule_AddIntConstant(poModule, "DIK_END",         DIK_END);            /* End on arrow keypad */
	PyModule_AddIntConstant(poModule, "DIK_DOWN",        DIK_DOWN);           /* DownArrow on arrow keypad */
	PyModule_AddIntConstant(poModule, "DIK_PGDN",        DIK_NEXT);           /* PgDn on arrow keypad */
	PyModule_AddIntConstant(poModule, "DIK_INSERT",      DIK_INSERT);         /* Insert on arrow keypad */
	PyModule_AddIntConstant(poModule, "DIK_DELETE",      DIK_DELETE);         /* Delete on arrow keypad */
	PyModule_AddIntConstant(poModule, "DIK_LWIN",        DIK_LWIN);           /* Left Windows key */
	PyModule_AddIntConstant(poModule, "DIK_RWIN",        DIK_RWIN);           /* Right Windows key */
	PyModule_AddIntConstant(poModule, "DIK_APPS",        DIK_APPS);           /* AppMenu key */

	// Cursor
	PyModule_AddIntConstant(poModule, "NORMAL",			CPythonApplication::CURSOR_SHAPE_NORMAL);
	PyModule_AddIntConstant(poModule, "ATTACK",			CPythonApplication::CURSOR_SHAPE_ATTACK);
	PyModule_AddIntConstant(poModule, "TARGET",			CPythonApplication::CURSOR_SHAPE_TARGET);
	PyModule_AddIntConstant(poModule, "TALK",			CPythonApplication::CURSOR_SHAPE_TALK);
	PyModule_AddIntConstant(poModule, "CANT_GO",		CPythonApplication::CURSOR_SHAPE_CANT_GO);
	PyModule_AddIntConstant(poModule, "PICK",			CPythonApplication::CURSOR_SHAPE_PICK);

	PyModule_AddIntConstant(poModule, "DOOR",			CPythonApplication::CURSOR_SHAPE_DOOR);
	PyModule_AddIntConstant(poModule, "CHAIR",			CPythonApplication::CURSOR_SHAPE_CHAIR);
	PyModule_AddIntConstant(poModule, "MAGIC",			CPythonApplication::CURSOR_SHAPE_MAGIC);
	PyModule_AddIntConstant(poModule, "BUY",			CPythonApplication::CURSOR_SHAPE_BUY);
	PyModule_AddIntConstant(poModule, "SELL",			CPythonApplication::CURSOR_SHAPE_SELL);

	PyModule_AddIntConstant(poModule, "CAMERA_ROTATE",	CPythonApplication::CURSOR_SHAPE_CAMERA_ROTATE);
	PyModule_AddIntConstant(poModule, "HSIZE",			CPythonApplication::CURSOR_SHAPE_HSIZE);
	PyModule_AddIntConstant(poModule, "VSIZE",			CPythonApplication::CURSOR_SHAPE_VSIZE);
	PyModule_AddIntConstant(poModule, "HVSIZE",			CPythonApplication::CURSOR_SHAPE_HVSIZE);

	PyModule_AddIntConstant(poModule, "CAMERA_TO_POSITIVE",		CPythonApplication::CAMERA_TO_POSITIVE);
	PyModule_AddIntConstant(poModule, "CAMERA_TO_NEGATIVE",		CPythonApplication::CAMERA_TO_NEGITIVE);
	PyModule_AddIntConstant(poModule, "CAMERA_STOP",			CPythonApplication::CAMERA_STOP);

#if defined(ENABLE_FOV_OPTION)
	PyModule_AddIntConstant(poModule, "ENABLE_FOV_OPTION", 1);
	PyModule_AddIntConstant(poModule, "DEFAULT_CAMERA_PERSPECTIVE", c_fDefaultCameraPerspective);
	PyModule_AddIntConstant(poModule, "MIN_CAMERA_PERSPECTIVE", c_fMinCameraPerspective);
	PyModule_AddIntConstant(poModule, "MAX_CAMERA_PERSPECTIVE", c_fMaxCameraPerspective);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_FOV_OPTION", 0);
#endif

#ifdef ENABLE_SPRINT_SHIFT
	PyModule_AddIntConstant(poModule, "ENABLE_SPRINT_SHIFT", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SPRINT_SHIFT", 0);
#endif

#ifdef ENABLE_ZIELARSTWO_MT2009
	PyModule_AddIntConstant(poModule, "ENABLE_ZIELARSTWO_MT2009", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_ZIELARSTWO_MT2009", 0);
#endif

#ifdef ENABLE_STONE_SCALE
	PyModule_AddIntConstant(poModule, "ENABLE_STONE_SCALE", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_STONE_SCALE", 0);
#endif

#ifdef ENABLE_FIRST_PERSON_CAMERA
	PyModule_AddIntConstant(poModule, "ENABLE_FIRST_PERSON_CAMERA", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_FIRST_PERSON_CAMERA", 0);
#endif

#ifdef ENABLE_STEPTIMER_FPS
	PyModule_AddIntConstant(poModule, "ENABLE_STEPTIMER_FPS", 1);
	PyModule_AddIntConstant(poModule, "STEPTIMER_FPS_LIMIT", STEPTIMER_FPS_LIMIT);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_STEPTIMER_FPS", 0);
	PyModule_AddIntConstant(poModule, "STEPTIMER_FPS_LIMIT", 0);
#endif

#ifdef ENABLE_PREDICTIVE_LOGIN_PREWARMING
	PyModule_AddIntConstant(poModule, "ENABLE_PREDICTIVE_LOGIN_PREWARMING", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_PREDICTIVE_LOGIN_PREWARMING", 0);
#endif

#ifdef ENABLE_TEST_BENCHMARK
	PyModule_AddIntConstant(poModule, "ENABLE_TEST_BENCHMARK", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_TEST_BENCHMARK", 0);
#endif

#if defined(ENABLE_RACE_RESOURCE_MANIFEST_PREWARMING) && defined(ENABLE_TEST_BENCHMARK) && defined(ENABLE_PERFORMANCE_IMPROVEMENTS_NEW)
	PyModule_AddIntConstant(poModule, "ENABLE_RACE_RESOURCE_MANIFEST_PREWARMING", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_RACE_RESOURCE_MANIFEST_PREWARMING", 0);
#endif
#if defined(ENABLE_MAP_RESOURCE_MANIFEST_PREWARMING) && defined(ENABLE_TEST_BENCHMARK) && defined(ENABLE_PERFORMANCE_IMPROVEMENTS_NEW)
	PyModule_AddIntConstant(poModule, "ENABLE_MAP_RESOURCE_MANIFEST_PREWARMING", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_MAP_RESOURCE_MANIFEST_PREWARMING", 0);
#endif
#ifdef ENABLE_RESOURCE_STREAMING_STRESS_TEST
	PyModule_AddIntConstant(poModule, "ENABLE_RESOURCE_STREAMING_STRESS_TEST", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_RESOURCE_STREAMING_STRESS_TEST", 0);
#endif

#ifdef ENABLE_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_COSTUME_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_COSTUME_SYSTEM",	0);
#endif


#ifdef ENABLE_DRAGON_SOUL_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_DRAGON_SOUL_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_DRAGON_SOUL_SYSTEM",	0);
#endif

#ifdef ENABLE_NEW_EQUIPMENT_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_NEW_EQUIPMENT_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_NEW_EQUIPMENT_SYSTEM",	0);
#endif

#ifdef ENABLE_SOULBIND_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_SOULBIND_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SOULBIND_SYSTEM",	0);
#endif

#ifdef ENABLE_PLAYER_PER_ACCOUNT5
	PyModule_AddIntConstant(poModule, "ENABLE_PLAYER_PER_ACCOUNT5",	1);
	PyModule_AddIntConstant(poModule, "PLAYER_PER_ACCOUNT",	PLAYER_PER_ACCOUNT5);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_PLAYER_PER_ACCOUNT5",	0);
	PyModule_AddIntConstant(poModule, "PLAYER_PER_ACCOUNT",	PLAYER_PER_ACCOUNT4);
#endif

#ifdef ENABLE_WOLFMAN_CHARACTER
	PyModule_AddIntConstant(poModule, "ENABLE_WOLFMAN_CHARACTER",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_WOLFMAN_CHARACTER",	0);
#endif

#ifdef DISABLE_WOLFMAN_ON_CREATE
	PyModule_AddIntConstant(poModule, "DISABLE_WOLFMAN_ON_CREATE",	1);
#else
	PyModule_AddIntConstant(poModule, "DISABLE_WOLFMAN_ON_CREATE",	0);
#endif

#ifdef ENABLE_QUIVER_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_QUIVER_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_QUIVER_SYSTEM",	0);
#endif

#ifdef ENABLE_LEVEL_IN_TRADE
	PyModule_AddIntConstant(poModule, "ENABLE_LEVEL_IN_TRADE",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_LEVEL_IN_TRADE",	0);
#endif

#ifdef ENABLE_678TH_SKILL
	PyModule_AddIntConstant(poModule, "ENABLE_678TH_SKILL",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_678TH_SKILL",	0);
#endif

#ifdef LOGIN_COUNT_DOWN_UI_MODIFY
	PyModule_AddIntConstant(poModule, "LOGIN_COUNT_DOWN_UI_MODIFY",	1);
#else
	PyModule_AddIntConstant(poModule, "LOGIN_COUNT_DOWN_UI_MODIFY",	0);
#endif

#ifdef ENABLE_MOUNT_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_MOUNT_COSTUME_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_MOUNT_COSTUME_SYSTEM",	0);
#endif

#ifdef ENABLE_FREETYPE_SWITCH
	PyModule_AddIntConstant(poModule, "ENABLE_FREETYPE_SWITCH", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_FREETYPE_SWITCH", 0);
#endif

#ifdef ENABLE_TEXT_SHADOW
	PyModule_AddIntConstant(poModule, "ENABLE_TEXT_SHADOW", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_TEXT_SHADOW", 0);
#endif

#ifdef ENABLE_SKYBOX_CHANGE
	PyModule_AddIntConstant(poModule, "ENABLE_SKYBOX_CHANGE", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SKYBOX_CHANGE", 0);
#endif
#ifdef ENABLE_TEXTURE_CHANGER
	PyModule_AddIntConstant(poModule, "ENABLE_TEXTURE_CHANGER", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_TEXTURE_CHANGER", 0);
#endif

#ifdef ENABLE_MOB_DEATH_DISSOLVE
	PyModule_AddIntConstant(poModule, "ENABLE_MOB_DEATH_DISSOLVE", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_MOB_DEATH_DISSOLVE", 0);
#endif

#ifdef ENABLE_BORDERLESS_WINDOW
	PyModule_AddIntConstant(poModule, "ENABLE_BORDERLESS_WINDOW", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_BORDERLESS_WINDOW", 0);
#endif

#ifdef ENABLE_EQ_SEARCH
	PyModule_AddIntConstant(poModule, "ENABLE_EQ_SEARCH", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_EQ_SEARCH", 0);
#endif

#ifdef ENABLE_ACCE_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_ACCE_SYSTEM",	1);
	PyModule_AddIntConstant(poModule, "ENABLE_ACCE_COSTUME_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_ACCE_SYSTEM",	0);
	PyModule_AddIntConstant(poModule, "ENABLE_ACCE_COSTUME_SYSTEM",	0);
#endif

#ifdef USE_ACCE_ABSORB_WITH_NO_NEGATIVE_BONUS
	PyModule_AddIntConstant(poModule, "USE_ACCE_ABSORB_WITH_NO_NEGATIVE_BONUS", 1);
#else
	PyModule_AddIntConstant(poModule, "USE_ACCE_ABSORB_WITH_NO_NEGATIVE_BONUS", 0);
#endif

#ifdef ENABLE_ENVIRONMENT_EFFECT_OPTION
	PyModule_AddIntConstant(poModule, "ENABLE_ENVIRONMENT_EFFECT_OPTION",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_ENVIRONMENT_EFFECT_OPTION",	0);
#endif

#ifdef WJ_SHOW_MOB_INFO
	PyModule_AddIntConstant(poModule, "WJ_SHOW_MOB_INFO",	1);
#else
	PyModule_AddIntConstant(poModule, "WJ_SHOW_MOB_INFO",	0);
#endif

#ifdef ENABLE_HIDDEN_SHOW_LEVEL
	PyModule_AddIntConstant(poModule, "ENABLE_HIDDEN_SHOW_LEVEL", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_HIDDEN_SHOW_LEVEL", 0);
#endif

#ifdef NEW_SELECT_CHARACTER
	PyModule_AddIntConstant(poModule, "NEW_SELECT_CHARACTER",	1);
#else
	PyModule_AddIntConstant(poModule, "NEW_SELECT_CHARACTER",	0);
#endif

#ifdef ENABLE_GROWTH_PET_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_GROWTH_PET_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_GROWTH_PET_SYSTEM",	0);
#endif

#ifdef ENABLE_AUTO_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_AUTO_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_AUTO_SYSTEM",	0);
#endif

#ifdef ENABLE_MONSTER_CARD
	PyModule_AddIntConstant(poModule, "ENABLE_MONSTER_CARD",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_MONSTER_CARD",	0);
#endif

#ifdef ENABLE_HELP_RENEWAL
	PyModule_AddIntConstant(poModule, "ENABLE_HELP_RENEWAL",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_HELP_RENEWAL",	0);
#endif

#ifdef ENABLE_MAGIC_REDUCTION_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_MAGIC_REDUCTION_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_MAGIC_REDUCTION_SYSTEM",	0);
#endif

#ifdef ENABLE_CHEQUE_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_CHEQUE_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_CHEQUE_SYSTEM",	0);
#endif

#ifdef ENABLE_NEW_EXCHANGE_UI
	PyModule_AddIntConstant(poModule, "ENABLE_NEW_EXCHANGE_UI", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_NEW_EXCHANGE_UI", 0);
#endif

#ifdef ENABLE_EXTEND_INVEN_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_EXTEND_INVEN_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_EXTEND_INVEN_SYSTEM",	0);
#endif

#ifdef ENABLE_WEAPON_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_WEAPON_COSTUME_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_WEAPON_COSTUME_SYSTEM",	0);
#endif

#ifdef ENABLE_LVL115_ARMOR_EFFECT
	PyModule_AddIntConstant(poModule, "ENABLE_LVL115_ARMOR_EFFECT",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_LVL115_ARMOR_EFFECT",	0);
#endif

#ifdef ENABLE_USE_COSTUME_ATTR
	PyModule_AddIntConstant(poModule, "ENABLE_USE_COSTUME_ATTR",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_USE_COSTUME_ATTR",	0);
#endif

#ifdef ENABLE_SLOT_WINDOW_EX
	PyModule_AddIntConstant(poModule, "ENABLE_SLOT_WINDOW_EX",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SLOT_WINDOW_EX",	0);
#endif

#ifdef USE_OPENID
	PyModule_AddIntConstant(poModule, "USE_OPENID",	1);
	if (openid_test)
		PyModule_AddIntConstant(poModule, "OPENID_TEST",	1);
	else
		PyModule_AddIntConstant(poModule, "OPENID_TEST",	0);
#else
	PyModule_AddIntConstant(poModule, "USE_OPENID",	0);
	PyModule_AddIntConstant(poModule, "OPENID_TEST",	0);
#endif /* USE_OPENID */

#ifdef ENABLE_HIGHLIGHT_NEW_ITEM
	PyModule_AddIntConstant(poModule, "ENABLE_HIGHLIGHT_NEW_ITEM",	1);
	PyModule_AddIntConstant(poModule, "BL_ENABLE_PICKUP_ITEM_EFFECT",	1);
	PyModule_AddIntConstant(poModule, "__BL_ENABLE_PICKUP_ITEM_EFFECT__",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_HIGHLIGHT_NEW_ITEM",	0);
	PyModule_AddIntConstant(poModule, "BL_ENABLE_PICKUP_ITEM_EFFECT",	0);
	PyModule_AddIntConstant(poModule, "__BL_ENABLE_PICKUP_ITEM_EFFECT__",	0);
#endif

#ifdef ENABLE_MOUSEWHEEL_EVENT
	PyModule_AddIntConstant(poModule, "ENABLE_MOUSEWHEEL_EVENT",   1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_MOUSEWHEEL_EVENT",   0);
#endif

#ifdef ENABLE_WINDOW_RESIZE
	PyModule_AddIntConstant(poModule, "ENABLE_WINDOW_RESIZE",   1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_WINDOW_RESIZE",   0);
#endif

#ifdef ENABLE_TWEENY_LIBRARY
	PyModule_AddIntConstant(poModule, "ENABLE_TWEENY_LIBRARY",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_TWEENY_LIBRARY",	0);
#endif

#ifdef ENABLE_EMOJI_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_EMOJI_SYSTEM",   1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_EMOJI_SYSTEM",   0);
#endif

#ifdef ENABLE_PET_SYSTEM_EX
	PyModule_AddIntConstant(poModule, "ENABLE_PET_SYSTEM_EX",   1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_PET_SYSTEM_EX",   0);
#endif

#ifdef ENABLE_LOCALE_COMMON
	PyModule_AddIntConstant(poModule, "ENABLE_LOCALE_COMMON",   1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_LOCALE_COMMON",   0);
#endif



#ifdef ENABLE_NO_SELL_PRICE_DIVIDED_BY_5
	PyModule_AddIntConstant(poModule, "ENABLE_NO_SELL_PRICE_DIVIDED_BY_5",   1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_NO_SELL_PRICE_DIVIDED_BY_5",   0);
#endif

#ifdef ENABLE_GOLD_FIELD_AS_SELL_PRICE
	PyModule_AddIntConstant(poModule, "ENABLE_GOLD_FIELD_AS_SELL_PRICE",   1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_GOLD_FIELD_AS_SELL_PRICE",   0);
#endif

#ifdef ENABLE_PENDANT_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_PENDANT_SYSTEM",   1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_PENDANT_SYSTEM",   0);
#endif

#ifdef ENABLE_GLOVE_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_GLOVE_SYSTEM",   1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_GLOVE_SYSTEM",   0);
#endif



#ifdef ENABLE_MOVE_CHANNEL
	PyModule_AddIntConstant(poModule, "ENABLE_MOVE_CHANNEL",   1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_MOVE_CHANNEL",   0);
#endif

#ifdef ENABLE_SAVED_LOCATIONS
	PyModule_AddIntConstant(poModule, "ENABLE_SAVED_LOCATIONS", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SAVED_LOCATIONS", 0);
#endif

#ifdef ENABLE_LRN_LOCATION_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_LRN_LOCATION_SYSTEM", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_LRN_LOCATION_SYSTEM", 0);
#endif



#ifdef ENABLE_RACE_HEIGHT
	PyModule_AddIntConstant(poModule, "ENABLE_RACE_HEIGHT", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_RACE_HEIGHT", 0);
#endif

#ifdef MESSENGER_LAST_PLAYER_TIME
	PyModule_AddIntConstant(poModule, "MESSENGER_LAST_PLAYER_TIME", 1);
#else
	PyModule_AddIntConstant(poModule, "MESSENGER_LAST_PLAYER_TIME", 0);
#endif

#ifdef ENABLE_ELEMENTAL_TARGET
	PyModule_AddIntConstant(poModule, "ENABLE_ELEMENTAL_TARGET", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_ELEMENTAL_TARGET", 0);
#endif

#ifdef ENABLE_BONUS_TARGET
	PyModule_AddIntConstant(poModule, "ENABLE_BONUS_TARGET", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_BONUS_TARGET", 0);
#endif

#ifdef WJ_SHOW_MOB_INFO_EX
	PyModule_AddIntConstant(poModule, "WJ_SHOW_MOB_INFO_EX", 1);
#else
	PyModule_AddIntConstant(poModule, "WJ_SHOW_MOB_INFO_EX", 0);
#endif

#if defined(__BL_MOUSE_WHEEL_TOP_WINDOW__)
	PyModule_AddIntConstant(poModule, "__BL_MOUSE_WHEEL_TOP_WINDOW__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_MOUSE_WHEEL_TOP_WINDOW__", false);
#endif

#ifdef ENABLE_UI_CIRCLE
	PyModule_AddIntConstant(poModule, "ENABLE_UI_CIRCLE", true);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_UI_CIRCLE", false);
#endif

#ifdef ENABLE_UI_MOVING
	PyModule_AddIntConstant(poModule, "ENABLE_UI_MOVING", true);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_UI_MOVING", false);
#endif

#if defined(__BL_CLIP_MASK__)
	PyModule_AddIntConstant(poModule, "__BL_CLIP_MASK__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_CLIP_MASK__", false);
#endif

#ifdef ENABLE_AUTO_L2R
	PyModule_AddIntConstant(poModule, "ENABLE_AUTO_L2R", true);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_AUTO_L2R", false);
#endif

#if defined(__BL_OFFICIAL_LOOT_FILTER__)
	PyModule_AddIntConstant(poModule, "__BL_OFFICIAL_LOOT_FILTER__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_OFFICIAL_LOOT_FILTER__", false);
#endif

#if defined(ENABLE_PREMIUM_LOOT_FILTER)
	PyModule_AddIntConstant(poModule, "ENABLE_PREMIUM_LOOT_FILTER", true);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_PREMIUM_LOOT_FILTER", false);
#endif

#if defined(ENABLE_CONQUEROR_LEVEL)
	PyModule_AddIntConstant(poModule, "ENABLE_CONQUEROR_LEVEL", true);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_CONQUEROR_LEVEL", false);
#endif



#ifdef DISABLE_CHEQUE_DROP
	PyModule_AddIntConstant(poModule, "DISABLE_CHEQUE_DROP", 1);
#else
	PyModule_AddIntConstant(poModule, "DISABLE_CHEQUE_DROP", 0);
#endif

#ifdef ENABLE_WON_EXCHANGE_WINDOW
	PyModule_AddIntConstant(poModule, "ENABLE_WON_EXCHANGE_WINDOW", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_WON_EXCHANGE_WINDOW", 0);
#endif

#ifdef ENABLE_MINIMAP_TELEPORT_CLICK
	PyModule_AddIntConstant(poModule, "ENABLE_MINIMAP_TELEPORT_CLICK", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_MINIMAP_TELEPORT_CLICK", 0);
#endif



//////////////////////////////////////////////////////////////////


#ifdef ENABLE_SKILL_DESCRIPTION_RENEWAL
	PyModule_AddIntConstant(poModule, "ENABLE_SKILL_DESCRIPTION_RENEWAL", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SKILL_DESCRIPTION_RENEWAL", 0);
#endif

#ifdef ENABLE_SKILE_PASYWNE
	PyModule_AddIntConstant(poModule, "ENABLE_SKILE_PASYWNE", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SKILE_PASYWNE", 0);
#endif

#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
	PyModule_AddIntConstant(poModule, "ENABLE_PERFORMANCE_IMPROVEMENTS_NEW", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_PERFORMANCE_IMPROVEMENTS_NEW", 0);
#endif

#ifdef ENABLE_LOGIN_FLOW_PROFILING
	PyModule_AddIntConstant(poModule, "ENABLE_LOGIN_FLOW_PROFILING", 1);
	PyModule_AddIntConstant(poModule, "LOGIN_FLOW_FIRST_FRAME_CONTENT", CLoginFlowProfiler::FIRST_FRAME_SELECT_CONTENT);
	PyModule_AddIntConstant(poModule, "LOGIN_FLOW_FIRST_FRAME_INTERACTIVE", CLoginFlowProfiler::FIRST_FRAME_SELECT_INTERACTIVE);
	PyModule_AddIntConstant(poModule, "LOGIN_FLOW_FIRST_FRAME_GAME", CLoginFlowProfiler::FIRST_FRAME_GAME_INTERACTIVE);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_LOGIN_FLOW_PROFILING", 0);
	PyModule_AddIntConstant(poModule, "LOGIN_FLOW_FIRST_FRAME_CONTENT", 1);
	PyModule_AddIntConstant(poModule, "LOGIN_FLOW_FIRST_FRAME_INTERACTIVE", 2);
	PyModule_AddIntConstant(poModule, "LOGIN_FLOW_FIRST_FRAME_GAME", 3);
#endif

#ifdef ENABLE_LOADING_SCREEN_PROFILING
	PyModule_AddIntConstant(poModule, "ENABLE_LOADING_SCREEN_PROFILING", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_LOADING_SCREEN_PROFILING", 0);
#endif

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	PyModule_AddIntConstant(poModule, "ENABLE_MAP_LOADING_PERFORMANCE_PROFILING", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_MAP_LOADING_PERFORMANCE_PROFILING", 0);
#endif

#ifdef TELEMETRIA_TELEPORT
PyModule_AddIntConstant(poModule, "ENABLE_TELEPORT_TIMING_DEBUG", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_TELEPORT_TIMING_DEBUG", 0);
#endif

#ifdef ENABLE_LOGIN_FLOW_OPTIMIZATION
	PyModule_AddIntConstant(poModule, "ENABLE_LOGIN_FLOW_OPTIMIZATION", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_LOGIN_FLOW_OPTIMIZATION", 0);
#endif

#ifdef ENABLE_EFFECT_UPDATE_OPTIMIZATION
	PyModule_AddIntConstant(poModule, "ENABLE_EFFECT_UPDATE_OPTIMIZATION", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_EFFECT_UPDATE_OPTIMIZATION", 0);
#endif

#ifdef ENABLE_FIRST_FAST_LOADING
	PyModule_AddIntConstant(poModule, "ENABLE_FIRST_FAST_LOADING", 1);
#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
	PyModule_AddObject(poModule, "FIRST_FAST_LOADING_SELECT_DELAY", Py_BuildValue("f", CPythonPlayerSettingsModule::GetFirstFastLoadingSelectDelay()));
	PyModule_AddObject(poModule, "FIRST_FAST_LOADING_SELECT_BLEND_TIME", Py_BuildValue("f", CPythonPlayerSettingsModule::GetFirstFastLoadingSelectBlendTime()));
	PyModule_AddObject(poModule, "FIRST_FAST_LOADING_SELECT_MOTION_SPEED_RATIO", Py_BuildValue("f", CPythonPlayerSettingsModule::GetFirstFastLoadingSelectMotionSpeedRatio()));
#endif
#else
	PyModule_AddIntConstant(poModule, "ENABLE_FIRST_FAST_LOADING", 0);
#endif

#ifdef ENABLE_FAST_WARP
	PyModule_AddIntConstant(poModule, "ENABLE_FAST_WARP", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_FAST_WARP", 0);
#endif

#ifdef ENABLE_ALIGN_RENEWAL
	PyModule_AddIntConstant(poModule, "ENABLE_ALIGN_RENEWAL", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_ALIGN_RENEWAL", 0);
#endif

#ifdef ENABLE_ULTIMATE_REGEN
	PyModule_AddIntConstant(poModule, "ENABLE_ULTIMATE_REGEN", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_ULTIMATE_REGEN", 0);
#endif
#ifdef ENABLE_GUILD_BONUSES
	PyModule_AddIntConstant(poModule, "ENABLE_GUILD_BONUSES", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_GUILD_BONUSES", 0);
#endif

#ifdef ENABLE_GUILD_REQUEST
	PyModule_AddIntConstant(poModule, "ENABLE_GUILD_REQUEST", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_GUILD_REQUEST", 0);
#endif

#ifdef ENABLE_SIDE_MENU_UI
	PyModule_AddIntConstant(poModule, "ENABLE_SIDE_MENU_UI", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SIDE_MENU_UI", 0);
#endif

#ifdef BONUS_PAGE_RENEWAL
	PyModule_AddIntConstant(poModule, "BONUS_PAGE_RENEWAL", 1);
#else
	PyModule_AddIntConstant(poModule, "BONUS_PAGE_RENEWAL", 0);
#endif

#ifdef ENABLE_TRASH_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_TRASH_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_TRASH_SYSTEM",	0);
#endif

#ifdef ENABLE_SERVER_LOTTERY
	PyModule_AddIntConstant(poModule, "ENABLE_SERVER_LOTTERY", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SERVER_LOTTERY", 0);
#endif



#ifdef ENABLE_EXTENDED_COIN
	PyModule_AddIntConstant(poModule, "ENABLE_EXTENDED_COIN", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_EXTENDED_COIN", 0);
#endif

#ifdef ENABLE_EXTENDED_COIN_SPLIT_CATEGORY
	PyModule_AddIntConstant(poModule, "ENABLE_EXTENDED_COIN_SPLIT_CATEGORY", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_EXTENDED_COIN_SPLIT_CATEGORY", 0);
#endif

#ifdef ENABLE_TOMBOLA
	PyModule_AddIntConstant(poModule, "ENABLE_TOMBOLA", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_TOMBOLA", 0);
#endif

#ifdef ENABLE_TOMBOLA_PERCENTAGE
	PyModule_AddIntConstant(poModule, "ENABLE_TOMBOLA_PERCENTAGE", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_TOMBOLA_PERCENTAGE", 0);
#endif

#ifdef ENABLE_EXPRESSING_EMOTION
	PyModule_AddIntConstant(poModule, "ENABLE_EXPRESSING_EMOTION", 1);
	PyModule_AddIntConstant(poModule, "SLOT_EMOTION_START", 60);
	PyModule_AddIntConstant(poModule, "SLOT_EMOTION_END", 77);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_EXPRESSING_EMOTION", 0);
	PyModule_AddIntConstant(poModule, "SLOT_EMOTION_START", 0);
	PyModule_AddIntConstant(poModule, "SLOT_EMOTION_END", 0);
#endif

#ifdef ENABLE_SOUL_STONE_EXCHANGE
	PyModule_AddIntConstant(poModule, "ENABLE_SOUL_STONE_EXCHANGE", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SOUL_STONE_EXCHANGE", 0);
#endif

#ifdef WEEKLY_RANK_NEW_BYLUZER
	PyModule_AddIntConstant(poModule, "WEEKLY_RANK_NEW_BYLUZER", 1);
#else
	PyModule_AddIntConstant(poModule, "WEEKLY_RANK_NEW_BYLUZER", 0);
#endif

#ifdef ENABLE_DYNAMIC_FONTS
	PyModule_AddIntConstant(poModule, "ENABLE_DYNAMIC_FONTS", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_DYNAMIC_FONTS", 0);
#endif

#ifdef NEW_FONT_UI_GAME
	PyModule_AddIntConstant(poModule, "NEW_FONT_UI_GAME", 1);
#else
	PyModule_AddIntConstant(poModule, "NEW_FONT_UI_GAME", 0);
#endif

#ifdef ENABLE_BOLD_FONTS
	PyModule_AddIntConstant(poModule, "ENABLE_BOLD_FONTS", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_BOLD_FONTS", 0);
#endif

#if defined(__BL_SLOT_TIME_INFO__)
	PyModule_AddIntConstant(poModule, "__BL_SLOT_TIME_INFO__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_SLOT_TIME_INFO__", false);
#endif

#if defined(__BL_HYPERLINK_ITEM_ICON__)
	PyModule_AddIntConstant(poModule, "__BL_HYPERLINK_ITEM_ICON__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_HYPERLINK_ITEM_ICON__", false);
#endif

#if defined(ENABLE_AFFECT_POLYMORPH_REMOVE)
    PyModule_AddIntConstant(poModule, "ENABLE_AFFECT_POLYMORPH_REMOVE",    1);
#else
    PyModule_AddIntConstant(poModule, "ENABLE_AFFECT_POLYMORPH_REMOVE",    0);
#endif


#ifdef KEYBOARD_LOADING_FIX
    PyModule_AddIntConstant(poModule, "KEYBOARD_LOADING_FIX", 1);
#else
    PyModule_AddIntConstant(poModule, "KEYBOARD_LOADING_FIX", 0);
#endif

#if defined(ENABLE_MOUSE_CURSOR_RESET_FIX)
	PyModule_AddIntConstant(poModule, "ENABLE_MOUSE_CURSOR_RESET_FIX", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_MOUSE_CURSOR_RESET_FIX", 0);
#endif

#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
	PyModule_AddIntConstant(poModule, "__BL_ENVIRONMENT_EFFECT_OPTION__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_ENVIRONMENT_EFFECT_OPTION__", false);
#endif

#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
	PyModule_AddIntConstant(poModule, "__BL_SHADOW_RENDER_QUALITY_OPTION__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_SHADOW_RENDER_QUALITY_OPTION__", false);
#endif

#if defined(KULKI_EXPA_OFF_ON)
	PyModule_AddIntConstant(poModule, "KULKI_EXPA_OFF_ON", true);
#else
	PyModule_AddIntConstant(poModule, "KULKI_EXPA_OFF_ON", false);
#endif

#if defined(__BL_MIDDLE_BOARD_WINDOW__)
	PyModule_AddIntConstant(poModule, "__BL_MIDDLE_BOARD_WINDOW__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_MIDDLE_BOARD_WINDOW__", false);
#endif

#if defined(__BL_OUTLINE_WINDOW__)
	PyModule_AddIntConstant(poModule, "__BL_OUTLINE_WINDOW__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_OUTLINE_WINDOW__", false);
#endif

#if defined(__BL_ON_END_KEY_FRAME__)
	PyModule_AddIntConstant(poModule, "__BL_ON_END_KEY_FRAME__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_ON_END_KEY_FRAME__", false);
#endif

#if defined(__BL_MOUSE_WHEEL_TOP_WINDOW__)
	PyModule_AddIntConstant(poModule, "__BL_MOUSE_WHEEL_TOP_WINDOW__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_MOUSE_WHEEL_TOP_WINDOW__", false);
#endif

#if defined(__BL_TELEPORT__)
	PyModule_AddIntConstant(poModule, "__BL_TELEPORT__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_TELEPORT__", false);
#endif

#if defined(ITEM_CHECKINOUT_UPDATE)
	PyModule_AddIntConstant(poModule, "ITEM_CHECKINOUT_UPDATE", true);
#else
	PyModule_AddIntConstant(poModule, "ITEM_CHECKINOUT_UPDATE", false);
#endif

#ifdef ENABLE_SWITCHBOT
	PyModule_AddIntConstant(poModule, "ENABLE_SWITCHBOT", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SWITCHBOT", 0);
#endif

#ifdef ENABLE_TARGET_HP_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_TARGET_HP_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_TARGET_HP_SYSTEM",	0);
#endif

#if defined(ENABLE_NEW_STONE_DETACH)
	PyModule_AddIntConstant(poModule, "ENABLE_NEW_STONE_DETACH", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_NEW_STONE_DETACH", 0);
#endif

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_OFFLINE_SHOP_SYSTEM", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_OFFLINE_SHOP_SYSTEM", 0);
#endif

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING)
	PyModule_AddIntConstant(poModule, "ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING", 0);
#endif

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_SHOP_OFFLINE_TELEPORT)
	PyModule_AddIntConstant(poModule, "ENABLE_SHOP_OFFLINE_TELEPORT", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SHOP_OFFLINE_TELEPORT", 0);
#endif

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_SHOP_OFFLINE_HISTORY)
	PyModule_AddIntConstant(poModule, "ENABLE_SHOP_OFFLINE_HISTORY", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SHOP_OFFLINE_HISTORY", 0);
#endif

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_SEARCH_SHOP)
	PyModule_AddIntConstant(poModule, "ENABLE_SEARCH_SHOP", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SEARCH_SHOP", 0);
#endif

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_PRZENIES_SKLEP)
	PyModule_AddIntConstant(poModule, "ENABLE_PRZENIES_SKLEP", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_PRZENIES_SKLEP", 0);
#endif

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_SHOP_OFFLINE_LOCK)
	PyModule_AddIntConstant(poModule, "ENABLE_SHOP_OFFLINE_LOCK", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SHOP_OFFLINE_LOCK", 0);
#endif

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_OFFLINE_SHOP_STATUS_SKLEPU)
	PyModule_AddIntConstant(poModule, "ENABLE_OFFLINE_SHOP_STATUS_SKLEPU", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_OFFLINE_SHOP_STATUS_SKLEPU", 0);
#endif

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_OFFLINE_SHOP_ZAROBEK)
	PyModule_AddIntConstant(poModule, "ENABLE_OFFLINE_SHOP_ZAROBEK", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_OFFLINE_SHOP_ZAROBEK", 0);
#endif

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_SHOP_OFFLINE_MESSAGE)
	PyModule_AddIntConstant(poModule, "ENABLE_SHOP_OFFLINE_MESSAGE", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SHOP_OFFLINE_MESSAGE", 0);
#endif


#ifdef ENABLE_ANTY_EXP
	PyModule_AddIntConstant(poModule, "ENABLE_ANTY_EXP",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_ANTY_EXP",	0);
#endif

#if defined(KD_MANAGE_INV)
	PyModule_AddIntConstant(poModule, "KD_MANAGE_INV", true);
#else
	PyModule_AddIntConstant(poModule, "KD_MANAGE_INV", false);
#endif

#if defined(RENEWAL_SPLIT_ITEMS)
	PyModule_AddIntConstant(poModule, "RENEWAL_SPLIT_ITEMS", true);
#else
	PyModule_AddIntConstant(poModule, "RENEWAL_SPLIT_ITEMS", false);
#endif

#ifdef ENABLE_EXTENDED_SELL
	PyModule_AddIntConstant(poModule, "ENABLE_EXTENDED_SELL",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_EXTENDED_SELL",	0);
#endif

#ifdef ENABLE_SPECIAL_STORAGE
	PyModule_AddIntConstant(poModule, "ENABLE_SPECIAL_STORAGE", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SPECIAL_STORAGE",	0);
#endif


#ifdef LOTERIA_MOJA
	PyModule_AddIntConstant(poModule, "LOTERIA_MOJA",	1);
#else
	PyModule_AddIntConstant(poModule, "LOTERIA_MOJA",	0);
#endif

#if defined(__BL_AFFECTSHOWER_TOOLTIP_RENEWAL__)
	PyModule_AddIntConstant(poModule, "__BL_AFFECTSHOWER_TOOLTIP_RENEWAL__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_AFFECTSHOWER_TOOLTIP_RENEWAL__", false);
#endif

#if defined(EFFECT_TEXT_END_AFFECT)
	PyModule_AddIntConstant(poModule, "EFFECT_TEXT_END_AFFECT", true);
#else
	PyModule_AddIntConstant(poModule, "EFFECT_TEXT_END_AFFECT", false);
#endif


#ifdef WJ_SHOW_ALL_CHANNEL
	PyModule_AddIntConstant(poModule, "WJ_SHOW_ALL_CHANNEL", 1);
#else
	PyModule_AddIntConstant(poModule, "WJ_SHOW_ALL_CHANNEL", 0);
#endif

#if defined(ENABLE_QUEST_WIDTH_EXPANSION)
	PyModule_AddIntConstant(poModule, "ENABLE_QUEST_WIDTH_EXPANSION", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_QUEST_WIDTH_EXPANSION", 0);
#endif

#ifdef __SAVE_BLOCK_ATTR__
	PyModule_AddIntConstant(poModule, "__SAVE_BLOCK_ATTR__", 1);
#else
	PyModule_AddIntConstant(poModule, "__SAVE_BLOCK_ATTR__", 0);
#endif

#ifdef ENABLE_EXTEND_INVEN_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_EXTEND_INVEN_SYSTEM",	1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_EXTEND_INVEN_SYSTEM",	0);
#endif

#ifdef ENABLE_ITEMSHOP
	// 1.1: Root Python sprawdza ten sam przelacznik co kod klienta.
	PyModule_AddIntConstant(poModule, "ENABLE_ITEMSHOP", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_ITEMSHOP", 0);
#endif

#ifdef ENABLE_SKILLBOOK_COMB_SYSTEM
	PyModule_AddIntConstant(poModule, "ENABLE_SKILLBOOK_COMB_SYSTEM", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_SKILLBOOK_COMB_SYSTEM", 0);
#endif

#ifdef ENABLE_UI_BACKGROUND_BLUR
	PyModule_AddIntConstant(poModule, "ENABLE_UI_BACKGROUND_BLUR", 1);
#else
	PyModule_AddIntConstant(poModule, "ENABLE_UI_BACKGROUND_BLUR", 0);
#endif

#if defined(__BL_FOG_FIX__)
	PyModule_AddIntConstant(poModule, "__BL_FOG_FIX__", true);
#else
	PyModule_AddIntConstant(poModule, "__BL_FOG_FIX__", false);
#endif

#ifdef DROP_WIKI
	PyModule_AddIntConstant(poModule, "DROP_WIKI", 1);
#else
	PyModule_AddIntConstant(poModule, "DROP_WIKI", 0);
#endif

}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
