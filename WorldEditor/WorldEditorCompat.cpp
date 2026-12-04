#include "StdAfx.h"

#include "../GameLib/RaceMotionData.h"
#include "../UserInterface/PythonBackground.h"

DWORD GetUpdateFPS()
{
	return 60;
}

void GetDistanceSetInfo(int * peNum, float * pfStart, float * pfEnd, float * pfFarClip)
{
	if (peNum)
		*peNum = 4;
	if (pfStart)
		*pfStart = 10000.0f;
	if (pfEnd)
		*pfEnd = 15000.0f;
	if (pfFarClip)
		*pfFarClip = 50000.0f;
}

bool CPythonBackground::IsSnowMap(const std::string & c_rstrMapName) const
{
	return false;
}

bool CRaceMotionData::SaveMotionData(const char * c_szFileName)
{
	FILE * File = fopen(c_szFileName, "w");
	if (!File)
		return false;

	fprintf(File, "ScriptType               MotionData\n\n");
	fprintf(File, "MotionFileName           \"%s\"\n", m_strMotionFileName.c_str());
	fprintf(File, "MotionDuration           %f\n", m_fMotionDuration);

	if (m_isAccumulationMotion)
		fprintf(File, "Accumulation           %.2f\t%.2f\t%.2f\n", m_accumulationPosition.x, m_accumulationPosition.y, m_accumulationPosition.z);

	if (m_isLoopMotion)
	{
		fprintf(File, "\nGroup LoopData\n{\n");
		fprintf(File, "    MotionLoopCount          %d\n", m_iLoopCount);
		fprintf(File, "    LoopCancelEnable         %d\n", m_bCancelEnableSkill);
		fprintf(File, "    LoopStartTime            %f\n", m_fLoopStartTime);
		fprintf(File, "    LoopEndTime              %f\n", m_fLoopEndTime);
		fprintf(File, "}\n");
	}

	fclose(File);
	return true;
}
