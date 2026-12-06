#pragma once

#include "GameSimulation.h"
#include "../../Source/CN/MatchManagement/MatchRouter.h"

namespace IceBrawlerServer
{
	using FMatchSlotSummary = IceBrawlerNet::FMatchSlotSummary;

	class FMatchManager
	{
	public:
		explicit FMatchManager(FServerNetwork& InNetwork);
		~FMatchManager();

		void Tick(float DeltaSec, double CurrentTimeSec);

		int GetActiveMatchCount() const;
		int GetTotalPlayerCount() const;
		void GetSlotSummaries(FMatchSlotSummary OutSummaries[IceBrawlerNet::MAX_CONCURRENT_MATCHES]) const;
		const FGameSimulation* GetMatchById(uint32_t MatchId) const;
		const FGameSimulation* GetMatchAtSlot(int SlotIndex) const;

	private:
		void ProcessNetworkEvents(double CurrentTimeSec);
		void HandleConnectRequest(FServerPlayer* Player, const FIncomingNetEvent& Ev, double CurrentTimeSec);
		FGameSimulation* FindMatchById(uint32_t MatchId) const;
		FGameSimulation* FindOrCreateJoinableMatch();
		void CleanupStaleUnassignedConnections(double CurrentTimeSec);
		void ReclaimEmptySlots();

		FServerNetwork& Network;
		FGameSimulation* MatchSlots[IceBrawlerNet::MAX_CONCURRENT_MATCHES]{};
		IceBrawlerNet::TMatchRouter<FGameSimulation> MatchRouter;
		uint32_t NextMatchId = 1;
	};
}
