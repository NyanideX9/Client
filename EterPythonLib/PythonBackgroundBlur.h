/*
 * File Name : PythonBackgroundBlur.h
 * Author    : BestStudio
 * Version   : 1.0
 * Date      : 2026-11-13
 */
#pragma once

#ifdef ENABLE_UI_BACKGROUND_BLUR
class CPythonBackgroundBlur
{
	public:
		static CPythonBackgroundBlur& Instance();

		void	SetEnabled(bool bEnabled)	{ m_bEnabled = bEnabled; }
		bool	IsEnabled() const			{ return m_bEnabled; }

		void	Draw(const RECT& rcWindow);

	private:
		CPythonBackgroundBlur();
		bool	CreateResources(UINT uWidth, UINT uHeight, D3DFORMAT format);
		void	ReleaseResources();

	private:
		bool					m_bEnabled;
		bool					m_bShaderFailed;
		UINT					m_uWidth;
		UINT					m_uHeight;
		D3DFORMAT				m_format;
		LPDIRECT3DTEXTURE9		m_pFull;
		LPDIRECT3DTEXTURE9		m_pHalf;
		LPDIRECT3DTEXTURE9		m_pQuarter;
		LPDIRECT3DPIXELSHADER9	m_pShader;
};
#endif
