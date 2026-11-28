#pragma once

#include "ServerNetwork.h"
#include "GameSimulation.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace IceBrawlerServer
{
	class FServerDashboard
	{
	public:
		bool Create(HINSTANCE Instance);
		void UpdateAndRender(const FServerNetwork& Net, const FGameSimulation& Sim);
		bool PumpMessages();
		void Destroy();

	private:
		static LRESULT CALLBACK WindowProc(HWND Hwnd, UINT Msg, WPARAM WParam, LPARAM LParam);

		HWND WindowHandle = nullptr;
		HFONT TitleFont = nullptr;
		HFONT MonoFont = nullptr;
		double LastRenderTime = 0.0;
	};
}
