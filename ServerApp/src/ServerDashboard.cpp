#include "../include/ServerDashboard.h"
#include <cstdio>

namespace IceBrawlerServer
{
	static const char* AnimalToName(IceBrawlerNet::EAnimalType Animal)
	{
		switch (Animal)
		{
		case IceBrawlerNet::EAnimalType::PolarBear:   return "Polar Bear";
		case IceBrawlerNet::EAnimalType::GrizzlyBear: return "Grizzly Bear";
		case IceBrawlerNet::EAnimalType::ArcticWolf:  return "Arctic Wolf";
		case IceBrawlerNet::EAnimalType::ArcticFox:   return "Arctic Fox";
		case IceBrawlerNet::EAnimalType::SnowLeopard: return "Snow Leopard";
		default:                                      return "Unassigned";
		}
	}

	static const char* PhaseToName(IceBrawlerNet::EMatchPhase Phase)
	{
		switch (Phase)
		{
		case IceBrawlerNet::EMatchPhase::Matchmaking:  return "MATCHMAKING";
		case IceBrawlerNet::EMatchPhase::Lobby:        return "PRE-MATCH LOBBY";
		case IceBrawlerNet::EMatchPhase::Playing:      return "IN PROGRESS";
		case IceBrawlerNet::EMatchPhase::RoundResults: return "ROUND RESULTS";
		case IceBrawlerNet::EMatchPhase::FinalResults: return "FINAL RESULTS";
		case IceBrawlerNet::EMatchPhase::MatchFailed:  return "MATCH FAILED (<3 PLAYERS)";
		default:                                       return "UNKNOWN";
		}
	}

	LRESULT CALLBACK FServerDashboard::WindowProc(HWND Hwnd, UINT Msg, WPARAM WParam, LPARAM LParam)
	{
		if (Msg == WM_DESTROY)
		{
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProcA(Hwnd, Msg, WParam, LParam);
	}

	bool FServerDashboard::Create(HINSTANCE Instance)
	{
		WNDCLASSA Wc{};
		Wc.lpfnWndProc = WindowProc;
		Wc.hInstance = Instance;
		Wc.lpszClassName = "IceBrawlerServerDashboard";
		Wc.hbrBackground = CreateSolidBrush(RGB(14, 24, 38));
		Wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		RegisterClassA(&Wc);

		WindowHandle = CreateWindowExA(
			0,
			Wc.lpszClassName,
			"Iceberg Brawler - Authoritative Dedicated Server Dashboard",
			WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX,
			CW_USEDEFAULT, CW_USEDEFAULT, 820, 540,
			nullptr, nullptr, Instance, nullptr);

		if (WindowHandle == nullptr)
		{
			return false;
		}

		TitleFont = CreateFontA(22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
		MonoFont = CreateFontA(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");

		ShowWindow(WindowHandle, SW_SHOW);
		UpdateWindow(WindowHandle);
		return true;
	}

	bool FServerDashboard::PumpMessages()
	{
		MSG Msg{};
		while (PeekMessageA(&Msg, nullptr, 0, 0, PM_REMOVE))
		{
			if (Msg.message == WM_QUIT)
			{
				return false;
			}
			TranslateMessage(&Msg);
			DispatchMessageA(&Msg);
		}
		return true;
	}

	void FServerDashboard::UpdateAndRender(const FServerNetwork& Net, const FGameSimulation& Sim)
	{
		if (WindowHandle == nullptr)
		{
			return;
		}

		HDC Hdc = GetDC(WindowHandle);
		RECT Rect{};
		GetClientRect(WindowHandle, &Rect);

		// Double-buffer in memory to avoid flicker
		HDC MemDc = CreateCompatibleDC(Hdc);
		HBITMAP MemBmp = CreateCompatibleBitmap(Hdc, Rect.right, Rect.bottom);
		HGDIOBJ OldBmp = SelectObject(MemDc, MemBmp);

		HBRUSH BgBrush = CreateSolidBrush(RGB(14, 24, 38));
		FillRect(MemDc, &Rect, BgBrush);
		DeleteObject(BgBrush);

		SetBkMode(MemDc, TRANSPARENT);
		SelectObject(MemDc, TitleFont);
		SetTextColor(MemDc, RGB(145, 220, 255));
		TextOutA(MemDc, 20, 16, "ICEBERG BRAWLER - DEDICATED SERVER DASHBOARD", 44);

		SelectObject(MemDc, MonoFont);
		SetTextColor(MemDc, RGB(230, 244, 255));

		char Line[256];
		int Y = 58;
		std::snprintf(Line, sizeof(Line),
			"Status: %s   |   LAN IP: %s   |   TCP Port: %u   |   UDP Port: %u",
			Net.IsRunning() ? "ONLINE" : "OFFLINE",
			Net.GetLocalIpString(),
			Net.GetTcpPort(),
			Net.GetUdpPort());
		TextOutA(MemDc, 20, Y, Line, static_cast<int>(std::strlen(Line)));
		Y += 26;

		std::snprintf(Line, sizeof(Line),
			"Match Phase: %-22s | Round: %u / %d | Time Left: %.1fs",
			PhaseToName(Sim.GetMatchPhase()),
			Sim.GetCurrentRound(),
			IceBrawlerNet::TOTAL_ROUNDS,
			Sim.GetPhaseRemainingSec());
		TextOutA(MemDc, 20, Y, Line, static_cast<int>(std::strlen(Line)));
		Y += 32;

		const auto& Stats = Net.GetStats();
		float SumLat = 0.0f;
		int LatCount = 0;
		Net.GetPlayerList().ForEach([&](FServerPlayer* P)
		{
			if (P != nullptr && P->IsConnected)
			{
				SumLat += P->AverageLatencyMs;
				++LatCount;
			}
		});
		const float AvgPing = (LatCount > 0) ? (SumLat / static_cast<float>(LatCount)) : 0.0f;

		SetTextColor(MemDc, RGB(130, 205, 245));
		std::snprintf(Line, sizeof(Line),
			"NET STATS -> Sent: %llu pkts (%llu B) | Recv: %llu pkts (%llu B) | Drop: %llu | OOO: %llu | Avg RTT: %.1f ms",
			static_cast<unsigned long long>(Stats.PacketsSent),
			static_cast<unsigned long long>(Stats.BytesSent),
			static_cast<unsigned long long>(Stats.PacketsReceived),
			static_cast<unsigned long long>(Stats.BytesReceived),
			static_cast<unsigned long long>(Stats.DroppedPackets),
			static_cast<unsigned long long>(Stats.OutOfOrderPackets),
			AvgPing);
		TextOutA(MemDc, 20, Y, Line, static_cast<int>(std::strlen(Line)));
		Y += 36;

		SetTextColor(MemDc, RGB(255, 255, 255));
		const char* Header = "ID  | Name             | Status    | Animal        | HP  | Score | Ping(ms)";
		TextOutA(MemDc, 20, Y, Header, static_cast<int>(std::strlen(Header)));
		Y += 20;
		const char* Sep = "----+------------------+-----------+---------------+-----+-------+---------";
		TextOutA(MemDc, 20, Y, Sep, static_cast<int>(std::strlen(Sep)));
		Y += 22;

		Net.GetPlayerList().ForEach([&](FServerPlayer* P)
		{
			if (P == nullptr)
			{
				return;
			}
			const char* StatusStr = P->IsEliminated ? "ELIM" : (P->IsConnected ? "ACTIVE" : "DISC");
			SetTextColor(MemDc, P->IsEliminated ? RGB(255, 130, 130) : RGB(195, 255, 210));
			std::snprintf(Line, sizeof(Line),
				"%-3u | %-16s | %-9s | %-13s | %-3u | %-5d | %.1f",
				P->PlayerId,
				P->PlayerName,
				StatusStr,
				AnimalToName(P->Animal),
				P->Health,
				P->TotalScore,
				P->AverageLatencyMs);
			TextOutA(MemDc, 20, Y, Line, static_cast<int>(std::strlen(Line)));
			Y += 22;
		});

		BitBlt(Hdc, 0, 0, Rect.right, Rect.bottom, MemDc, 0, 0, SRCCOPY);
		SelectObject(MemDc, OldBmp);
		DeleteObject(MemBmp);
		DeleteDC(MemDc);
		ReleaseDC(WindowHandle, Hdc);
	}

	void FServerDashboard::Destroy()
	{
		if (TitleFont != nullptr)
		{
			DeleteObject(TitleFont);
			TitleFont = nullptr;
		}
		if (MonoFont != nullptr)
		{
			DeleteObject(MonoFont);
			MonoFont = nullptr;
		}
		if (WindowHandle != nullptr)
		{
			DestroyWindow(WindowHandle);
			WindowHandle = nullptr;
		}
	}
}
