#include "../include/ServerNetwork.h"
#include "../include/GameSimulation.h"
#include "../include/ServerDashboard.h"

#include <chrono>
#include <cstdio>
#include <thread>

int main()
{
	using namespace IceBrawlerServer;

	FServerNetwork Network;
	if (!Network.Start(IceBrawlerNet::DEFAULT_TCP_PORT, IceBrawlerNet::DEFAULT_UDP_PORT))
	{
		std::printf("Failed to start server on TCP %u / UDP %u\n",
			IceBrawlerNet::DEFAULT_TCP_PORT, IceBrawlerNet::DEFAULT_UDP_PORT);
		return 1;
	}

	FGameSimulation Simulation(Network);
	FServerDashboard Dashboard;
	Dashboard.Create(GetModuleHandleA(nullptr));

	const auto StartClock = std::chrono::steady_clock::now();
	auto PrevClock = StartClock;
	double LastDashboardUpdate = 0.0;

	constexpr double FixedStepSec = 1.0 / 60.0;
	double Accumulator = 0.0;

	while (Dashboard.PumpMessages())
	{
		const auto NowClock = std::chrono::steady_clock::now();
		const double FrameDt = std::chrono::duration<double>(NowClock - PrevClock).count();
		PrevClock = NowClock;
		const double ElapsedSec = std::chrono::duration<double>(NowClock - StartClock).count();

		Accumulator += (FrameDt > 0.1) ? 0.1 : FrameDt;

		Network.PollNetwork(ElapsedSec);
		while (Accumulator >= FixedStepSec)
		{
			Simulation.Tick(static_cast<float>(FixedStepSec), ElapsedSec);
			Accumulator -= FixedStepSec;
		}

		if (ElapsedSec - LastDashboardUpdate >= 0.1)
		{
			Dashboard.UpdateAndRender(Network, Simulation);
			LastDashboardUpdate = ElapsedSec;
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}

	Dashboard.Destroy();
	Network.Stop();
	return 0;
}
