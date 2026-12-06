#include "../include/ServerNetwork.h"
#include "../include/MatchManager.h"
#include "../include/ServerDashboard.h"
#include "../../Source/CN/ClientServer/ProtocolContract.h"
#include <mmsystem.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

int main(int argc, char* argv[])
{
	using namespace IceBrawlerServer;

	uint16_t TcpPort = IceBrawlerNet::DEFAULT_TCP_PORT;
	uint16_t UdpPort = IceBrawlerNet::DEFAULT_UDP_PORT;
	bool bHeadlessSolo = false;

	for (int i = 1; i < argc; ++i)
	{
		if (std::strcmp(argv[i], "--tcp") == 0 && (i + 1) < argc)
		{
			const int Parsed = std::atoi(argv[++i]);
			if (Parsed > 0 && Parsed <= 65535)
			{
				TcpPort = static_cast<uint16_t>(Parsed);
			}
		}
		else if (std::strcmp(argv[i], "--udp") == 0 && (i + 1) < argc)
		{
			const int Parsed = std::atoi(argv[++i]);
			if (Parsed > 0 && Parsed <= 65535)
			{
				UdpPort = static_cast<uint16_t>(Parsed);
			}
		}
		else if (std::strcmp(argv[i], "--solo") == 0)
		{
			bHeadlessSolo = true;
		}
	}

	FServerNetwork Network;
	Network.SetAllowLanDiscovery(!bHeadlessSolo);
	if (!Network.Start(TcpPort, UdpPort))
	{
		std::printf("Failed to start server on TCP %u / UDP %u\n", TcpPort, UdpPort);
		return 1;
	}

	FMatchManager MatchManager(Network);
	FServerDashboard Dashboard;
	if (!bHeadlessSolo)
	{
		Dashboard.Create(GetModuleHandleA(nullptr));
	}

	// Enable 1 ms Windows multimedia timer resolution so 60 Hz sleep loops do not jitter across 15.6 ms quanta
	const bool bHighResTimer = (timeBeginPeriod(1) == TIMERR_NOERROR);

	const auto StartClock = std::chrono::steady_clock::now();
	auto PrevClock = StartClock;
	double LastDashboardUpdate = 0.0;
	bool bEverHadClient = false;

	constexpr double FixedStepSec = IceBrawlerNet::FIXED_SIM_STEP_SEC;
	double Accumulator = 0.0;

	while (bHeadlessSolo || Dashboard.PumpMessages())
	{
		const auto NowClock = std::chrono::steady_clock::now();
		const double FrameDt = std::chrono::duration<double>(NowClock - PrevClock).count();
		PrevClock = NowClock;
		const double ElapsedSec = std::chrono::duration<double>(NowClock - StartClock).count();

		Accumulator += (FrameDt > 0.1) ? 0.1 : FrameDt;

		Network.PollNetwork(ElapsedSec);
		while (Accumulator >= FixedStepSec)
		{
			MatchManager.Tick(static_cast<float>(FixedStepSec), ElapsedSec);
			Accumulator -= FixedStepSec;
		}

		const size_t ClientCount = Network.GetPlayerList().Size();
		if (ClientCount > 0)
		{
			bEverHadClient = true;
		}
		if (bHeadlessSolo && ((bEverHadClient && ClientCount == 0) || (!bEverHadClient && ElapsedSec > 20.0)))
		{
			break;
		}

		if (!bHeadlessSolo && (ElapsedSec - LastDashboardUpdate >= 0.25))
		{
			Dashboard.UpdateAndRender(Network, MatchManager);
			LastDashboardUpdate = ElapsedSec;
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}

	if (!bHeadlessSolo)
	{
		Dashboard.Destroy();
	}
	Network.Stop();
	if (bHighResTimer)
	{
		timeEndPeriod(1);
	}
	return 0;
}
