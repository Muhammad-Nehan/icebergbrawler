#pragma once

#include "ServerConfig.h"
#include "ServerNetwork.h"
#include "../../Shared/DSA/CustomPriorityQueue.h"
#include "../../Shared/DSA/CustomDynamicArray.h"

namespace IceBrawlerServer
{
	enum class EScheduledEventType : uint8_t
	{
		KnockdownRecover = 1,
		ZeroHpExpire = 2
	};

	struct FScheduledEvent
	{
		double TriggerTimeSec = 0.0;
		uint32_t PlayerId = 0;
		EScheduledEventType Type = EScheduledEventType::KnockdownRecover;

		bool operator<(const FScheduledEvent& Other) const noexcept
		{
			return TriggerTimeSec < Other.TriggerTimeSec;
		}
	};

	class FGameSimulation
	{
	public:
		explicit FGameSimulation(FServerNetwork& InNetwork);

		void Tick(float DeltaSec, double CurrentTimeSec);

		IceBrawlerNet::EMatchPhase GetMatchPhase() const { return MatchPhase; }
		uint8_t GetCurrentRound() const { return CurrentRound; }
		float GetPhaseRemainingSec() const { return PhaseTimerSec; }
		const FServerPhysicsConfig& GetConfig() const { return Config; }

	private:
		void ProcessNetworkEvents(double CurrentTimeSec);
		void HandleTcpEvent(const FIncomingNetEvent& Ev, double CurrentTimeSec);
		void HandleUdpEvent(const FIncomingNetEvent& Ev, double CurrentTimeSec);

		void UpdateMatchmaking(float DeltaSec, double CurrentTimeSec);
		void UpdateLobby(float DeltaSec, double CurrentTimeSec);
		void UpdatePlaying(float DeltaSec, double CurrentTimeSec);
		void UpdateRoundResults(float DeltaSec, double CurrentTimeSec);

		void StartLobby();
		void AutoAssignRemainingAnimals();
		void StartRound(uint8_t RoundNum, double CurrentTimeSec);
		void EndRound(double CurrentTimeSec);
		void BroadcastLobbyState();
		void BroadcastWorldSnapshot(double CurrentTimeSec);

		void SimulatePlayerPhysics(FServerPlayer* P, float DeltaSec, double CurrentTimeSec);
		void SimulateWaterSink(FServerPlayer* P, float DeltaSec, double CurrentTimeSec);
		void ResolvePlayerCollisions(double CurrentTimeSec);
		void PerformMeleeAttack(FServerPlayer* Attacker, bool IsKick, double CurrentTimeSec);
		void ApplyKnockbackAndCheckKnockdown(FServerPlayer* Target, float DirX, float DirY, float Impulse, float UpwardPopZ, double CurrentTimeSec);
		void EliminatePlayer(FServerPlayer* Player, double CurrentTimeSec);
		void ProcessScheduledEvents(double CurrentTimeSec);
		uint8_t GetLockedAnimalsMask() const;
		bool AreAllPlayersLocked() const;
		bool ValidateAndAssignPlayerName(FServerPlayer* Player, const char* RequestedName, char* OutError, size_t OutErrorCap);

		FServerNetwork& Network;
		FServerPhysicsConfig Config{};
		IceBrawlerDSA::TCustomPriorityQueue<FScheduledEvent> ScheduledEvents;

		IceBrawlerNet::EMatchPhase MatchPhase = IceBrawlerNet::EMatchPhase::Matchmaking;
		uint8_t CurrentRound = 1;
		bool bSoloPracticeMode = false;
		uint32_t ServerTickCounter = 0;
		float PhaseTimerSec = IceBrawlerNet::MATCHMAKING_DURATION_SEC;
		float RoundEndDelayTimer = -1.0f;
		double StateBroadcastAccum = 0.0;
		double FinalResultsSnapshotAccum = 0.0;
	};
}
