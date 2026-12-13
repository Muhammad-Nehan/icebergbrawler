#include "../include/MatchManager.h"
#include "../../Source/CN/ClientServer/ProtocolContract.h"
#include "../../Source/DSA/DataStructures/LinkedList/SinglyLinkedList.h"
#include <cstdio>
#include <cstring>

namespace IceBrawlerServer
{
	FMatchManager::FMatchManager(FServerNetwork& InNetwork)
		: Network(InNetwork)
	{
	}

	FMatchManager::~FMatchManager()
	{
		MatchRouter.Clear();
		for (int i = 0; i < IceBrawlerNet::MAX_CONCURRENT_MATCHES; ++i)
		{
			delete MatchSlots[i];
			MatchSlots[i] = nullptr;
		}
	}

	void FMatchManager::Tick(float DeltaSec, double CurrentTimeSec)
	{
		CleanupStaleUnassignedConnections(CurrentTimeSec);
		ProcessNetworkEvents(CurrentTimeSec);

		for (int i = 0; i < IceBrawlerNet::MAX_CONCURRENT_MATCHES; ++i)
		{
			if (MatchSlots[i] != nullptr)
			{
				MatchSlots[i]->TickMatch(DeltaSec, CurrentTimeSec);
			}
		}

		ReclaimEmptySlots();
	}

	void FMatchManager::ProcessNetworkEvents(double CurrentTimeSec)
	{
		FIncomingNetEvent Ev{};
		while (Network.PopEvent(Ev))
		{
			FServerPlayer* Player = Network.FindPlayer(Ev.PlayerId);
			if (Player == nullptr)
			{
				continue;
			}

			if (!Ev.IsTcp)
			{
				if (Player->MatchId != 0)
				{
					if (FGameSimulation* Match = FindMatchById(Player->MatchId))
					{
						Match->HandleUdpEvent(Ev, CurrentTimeSec);
					}
				}
				continue;
			}

			const auto Type = static_cast<IceBrawlerNet::EMessageType>(Ev.Header.MessageType);
			if (Type == IceBrawlerNet::EMessageType::TcpPing)
			{
				uint32_t ClientTs = Ev.Header.TimestampMs;
				Network.SendTcpToPlayer(Player->PlayerId, IceBrawlerNet::EMessageType::TcpPong, &ClientTs, sizeof(ClientTs));
				continue;
			}

			if (Type == IceBrawlerNet::EMessageType::TcpConnectReq)
			{
				HandleConnectRequest(Player, Ev, CurrentTimeSec);
				continue;
			}

			if (Type == IceBrawlerNet::EMessageType::TcpDisconnect)
			{
				const uint32_t LeftMatchId = Player->MatchId;
				Network.DisconnectPlayer(Player->PlayerId);
				if (LeftMatchId != 0)
				{
					if (FGameSimulation* Match = FindMatchById(LeftMatchId))
					{
						Match->OnPlayerDisconnected();
					}
				}
				continue;
			}

			if (Player->MatchId != 0)
			{
				if (FGameSimulation* Match = FindMatchById(Player->MatchId))
				{
					Match->HandleTcpEvent(Ev, CurrentTimeSec);
				}
			}
		}

		uint32_t DroppedMatchId = 0;
		while (Network.PopDisconnectedMatch(DroppedMatchId))
		{
			if (FGameSimulation* Match = FindMatchById(DroppedMatchId))
			{
				Match->OnPlayerDisconnected();
			}
		}
	}

	void FMatchManager::HandleConnectRequest(FServerPlayer* Player, const FIncomingNetEvent& Ev, double CurrentTimeSec)
	{
		if (Player == nullptr)
		{
			return;
		}

		// If the player was already placed in a match, simply let that match re-handle the event.
		if (Player->MatchId != 0)
		{
			if (FGameSimulation* Existing = FindMatchById(Player->MatchId))
			{
				Existing->HandleTcpEvent(Ev, CurrentTimeSec);
			}
			return;
		}

		FGameSimulation* TargetMatch = FindOrCreateJoinableMatch();
		if (TargetMatch == nullptr)
		{
			char RejectMsg[128]{};
			std::snprintf(
				RejectMsg,
				sizeof(RejectMsg),
				"Server has reached maximum capacity (%d/%d active matches). Please try again shortly.",
				IceBrawlerNet::MAX_CONCURRENT_MATCHES,
				IceBrawlerNet::MAX_CONCURRENT_MATCHES);
			const uint16_t Len = static_cast<uint16_t>(std::strlen(RejectMsg) + 1);
			Network.SendTcpToPlayer(Player->PlayerId, IceBrawlerNet::EMessageType::TcpConnectReject, RejectMsg, Len);
			Network.DisconnectPlayer(Player->PlayerId);
			return;
		}

		Player->MatchId = TargetMatch->GetMatchId();
		TargetMatch->HandleTcpEvent(Ev, CurrentTimeSec);
	}

	FGameSimulation* FMatchManager::FindMatchById(uint32_t MatchId) const
	{
		return MatchRouter.FindMatch(MatchId);
	}

	FGameSimulation* FMatchManager::FindOrCreateJoinableMatch()
	{
		// Prefer an existing open Matchmaking slot so players fill a lobby before starting another match
		for (int i = 0; i < IceBrawlerNet::MAX_CONCURRENT_MATCHES; ++i)
		{
			if (MatchSlots[i] != nullptr && MatchSlots[i]->IsAcceptingNewPlayers())
			{
				return MatchSlots[i];
			}
		}

		// Otherwise allocate the first available slot (up to MAX_CONCURRENT_MATCHES = 5)
		for (int i = 0; i < IceBrawlerNet::MAX_CONCURRENT_MATCHES; ++i)
		{
			if (MatchSlots[i] == nullptr)
			{
				const uint32_t AssignedId = NextMatchId++;
				if (NextMatchId == 0)
				{
					NextMatchId = 1;
				}
				MatchSlots[i] = new FGameSimulation(Network, AssignedId);
				MatchRouter.RegisterMatch(AssignedId, MatchSlots[i]);
				return MatchSlots[i];
			}
		}

		return nullptr;
	}

	void FMatchManager::CleanupStaleUnassignedConnections(double CurrentTimeSec)
	{
		IceBrawlerDSA::SinglyLinkedList<uint32_t> StaleIds;
		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
		{
			if (P != nullptr && P->MatchId == 0 && (CurrentTimeSec - P->ConnectedTimeSec) > IceBrawlerNet::HANDSHAKE_TIMEOUT_SEC)
			{
				StaleIds.PushBack(P->PlayerId);
			}
		});
		uint32_t Id = 0;
		while (StaleIds.PopFront(Id))
		{
			Network.DisconnectPlayer(Id);
		}
	}

	void FMatchManager::ReclaimEmptySlots()
	{
		for (int i = 0; i < IceBrawlerNet::MAX_CONCURRENT_MATCHES; ++i)
		{
			if (MatchSlots[i] != nullptr && MatchSlots[i]->IsEmpty())
			{
				MatchRouter.UnregisterMatch(MatchSlots[i]->GetMatchId());
				delete MatchSlots[i];
				MatchSlots[i] = nullptr;
			}
		}
	}

	int FMatchManager::GetActiveMatchCount() const
	{
		int Count = 0;
		for (int i = 0; i < IceBrawlerNet::MAX_CONCURRENT_MATCHES; ++i)
		{
			if (MatchSlots[i] != nullptr)
			{
				++Count;
			}
		}
		return Count;
	}

	int FMatchManager::GetTotalPlayerCount() const
	{
		return static_cast<int>(Network.GetPlayerList().Size());
	}

	void FMatchManager::GetSlotSummaries(FMatchSlotSummary OutSummaries[IceBrawlerNet::MAX_CONCURRENT_MATCHES]) const
	{
		for (int i = 0; i < IceBrawlerNet::MAX_CONCURRENT_MATCHES; ++i)
		{
			FMatchSlotSummary& S = OutSummaries[i];
			if (MatchSlots[i] != nullptr)
			{
				S.IsActive = true;
				S.MatchId = MatchSlots[i]->GetMatchId();
				S.Phase = MatchSlots[i]->GetMatchPhase();
				S.CurrentRound = MatchSlots[i]->GetCurrentRound();
				S.PlayerCount = MatchSlots[i]->GetPlayerCount();
				S.RemainingSec = MatchSlots[i]->GetPhaseRemainingSec();
				S.IsSoloPractice = MatchSlots[i]->IsSoloPracticeMode();
			}
			else
			{
				S = FMatchSlotSummary{};
			}
		}
	}

	const FGameSimulation* FMatchManager::GetMatchById(uint32_t MatchId) const
	{
		return FindMatchById(MatchId);
	}

	const FGameSimulation* FMatchManager::GetMatchAtSlot(int SlotIndex) const
	{
		if (SlotIndex < 0 || SlotIndex >= IceBrawlerNet::MAX_CONCURRENT_MATCHES)
		{
			return nullptr;
		}
		return MatchSlots[SlotIndex];
	}
}
