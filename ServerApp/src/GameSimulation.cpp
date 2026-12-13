#include "../include/GameSimulation.h"
#include "../../Source/DSA/Algorithms/Sorting/Sort.h"
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace IceBrawlerServer
{
	static constexpr float PI_F = 3.14159265f;

	static float NormalizeAngleDeg(float Deg)
	{
		while (Deg > 180.0f) Deg -= 360.0f;
		while (Deg < -180.0f) Deg += 360.0f;
		return Deg;
	}

	static float MoveTowardAngleDeg(float CurrentDeg, float TargetDeg, float MaxStepDeg)
	{
		const float Delta = NormalizeAngleDeg(TargetDeg - CurrentDeg);
		if (std::fabs(Delta) <= MaxStepDeg)
		{
			return NormalizeAngleDeg(TargetDeg);
		}
		return NormalizeAngleDeg(CurrentDeg + (Delta > 0.0f ? MaxStepDeg : -MaxStepDeg));
	}

	static void SpendStamina(FServerPlayer* P, float Cost, double CurrentTimeSec, const FServerPhysicsConfig& Config)
	{
		if (P == nullptr || Cost <= 0.0f)
		{
			return;
		}
		P->Stamina -= Cost;
		if (P->Stamina <= 0.0f)
		{
			P->Stamina = 0.0f;
			P->IsExhausted = true;
			const double Resume = CurrentTimeSec + Config.StaminaExhaustedDelaySec;
			if (Resume > P->StaminaRegenResumeTime)
			{
				P->StaminaRegenResumeTime = Resume;
			}
		}
		else
		{
			const double Resume = CurrentTimeSec + Config.StaminaRegenDelaySec;
			if (Resume > P->StaminaRegenResumeTime)
			{
				P->StaminaRegenResumeTime = Resume;
			}
		}
	}

	FGameSimulation::FGameSimulation(FServerNetwork& InNetwork, uint32_t InMatchId)
		: Network(InNetwork)
		, MatchId(InMatchId)
	{
	}

	bool FGameSimulation::IsAcceptingNewPlayers() const
	{
		return !bSoloPracticeMode
			&& MatchPhase == IceBrawlerNet::EMatchPhase::Matchmaking
			&& GetPlayerCount() < IceBrawlerNet::MAX_PLAYERS;
	}

	void FGameSimulation::Tick(float DeltaSec, double CurrentTimeSec)
	{
		ProcessNetworkEvents(CurrentTimeSec);
		TickMatch(DeltaSec, CurrentTimeSec);
	}

	void FGameSimulation::TickMatch(float DeltaSec, double CurrentTimeSec)
	{
		++ServerTickCounter;

		// Auto-reset match to Matchmaking whenever all players disconnect
		if (GetPlayerCount() == 0)
		{
			if (MatchPhase != IceBrawlerNet::EMatchPhase::Matchmaking || bSoloPracticeMode)
			{
				MatchPhase = IceBrawlerNet::EMatchPhase::Matchmaking;
				CurrentRound = 1;
				bSoloPracticeMode = false;
				PhaseTimerSec = IceBrawlerNet::MATCHMAKING_DURATION_SEC;
				RoundEndDelayTimer = -1.0f;
				StateBroadcastAccum = 0.0;
				FinalResultsSnapshotAccum = 0.0;
				ScheduledEvents.Clear();
			}
			return;
		}

		switch (MatchPhase)
		{
		case IceBrawlerNet::EMatchPhase::Matchmaking:
			UpdateMatchmaking(DeltaSec, CurrentTimeSec);
			break;
		case IceBrawlerNet::EMatchPhase::Lobby:
			UpdateLobby(DeltaSec, CurrentTimeSec);
			break;
		case IceBrawlerNet::EMatchPhase::Playing:
			UpdatePlaying(DeltaSec, CurrentTimeSec);
			break;
		case IceBrawlerNet::EMatchPhase::RoundResults:
			UpdateRoundResults(DeltaSec, CurrentTimeSec);
			break;
		case IceBrawlerNet::EMatchPhase::FinalResults:
			Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
			{
				if (P != nullptr && P->IsEliminated)
				{
					SimulateWaterSink(P, DeltaSec, CurrentTimeSec);
				}
			});
			FinalResultsSnapshotAccum += DeltaSec;
			if (FinalResultsSnapshotAccum >= 0.10)
			{
				FinalResultsSnapshotAccum = 0.0;
				BroadcastWorldSnapshot(CurrentTimeSec);
			}
			break;
		case IceBrawlerNet::EMatchPhase::MatchFailed:
		default:
			break;
		}
	}

	void FGameSimulation::OnPlayerDisconnected()
	{
		if (IsEmpty())
		{
			return;
		}
		if (MatchPhase == IceBrawlerNet::EMatchPhase::Matchmaking ||
			MatchPhase == IceBrawlerNet::EMatchPhase::Lobby ||
			MatchPhase == IceBrawlerNet::EMatchPhase::Playing ||
			MatchPhase == IceBrawlerNet::EMatchPhase::RoundResults)
		{
			BroadcastLobbyState();
		}
	}

	static bool EqualsIgnoreCase(const char* A, const char* B)
	{
		if (A == nullptr || B == nullptr)
		{
			return false;
		}
		while (*A != '\0' && *B != '\0')
		{
			if (std::tolower(static_cast<unsigned char>(*A)) != std::tolower(static_cast<unsigned char>(*B)))
			{
				return false;
			}
			++A;
			++B;
		}
		return *A == '\0' && *B == '\0';
	}

	bool FGameSimulation::ValidateAndAssignPlayerName(FServerPlayer* Player, const char* RequestedName, char* OutError, size_t OutErrorCap)
	{
		if (Player == nullptr)
		{
			return false;
		}
		char CleanName[24]{};
		if (RequestedName != nullptr)
		{
			size_t Start = 0;
			while (RequestedName[Start] == ' ' || RequestedName[Start] == '\t' || RequestedName[Start] == '\r' || RequestedName[Start] == '\n')
			{
				++Start;
			}
			size_t End = std::strlen(RequestedName);
			while (End > Start && (RequestedName[End - 1] == ' ' || RequestedName[End - 1] == '\t' || RequestedName[End - 1] == '\r' || RequestedName[End - 1] == '\n'))
			{
				--End;
			}
			size_t CopyLen = End - Start;
			if (CopyLen > 23) CopyLen = 23;
			if (CopyLen > 0)
			{
				std::memcpy(CleanName, RequestedName + Start, CopyLen);
				CleanName[CopyLen] = '\0';
			}
		}

		if (CleanName[0] == '\0')
		{
			if (OutError != nullptr && OutErrorCap > 0)
			{
				std::snprintf(OutError, OutErrorCap, "Please enter your name before joining.");
			}
			return false;
		}

		bool bDuplicate = false;
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* Other)
		{
			if (Other != nullptr && Other != Player && Other->NameValidated && EqualsIgnoreCase(Other->PlayerName, CleanName))
			{
				bDuplicate = true;
			}
		});
		if (bDuplicate)
		{
			if (OutError != nullptr && OutErrorCap > 0)
			{
				std::snprintf(OutError, OutErrorCap, "The name \"%s\" is already in use. Please enter a different name.", CleanName);
			}
			return false;
		}

		std::memcpy(Player->PlayerName, CleanName, sizeof(Player->PlayerName));
		Player->NameValidated = true;
		return true;
	}

	void FGameSimulation::ProcessNetworkEvents(double CurrentTimeSec)
	{
		FIncomingNetEvent Ev{};
		while (Network.PopEvent(Ev))
		{
			if (FServerPlayer* Player = Network.FindPlayer(Ev.PlayerId))
			{
				if (Player->MatchId == 0 && Ev.IsTcp &&
					static_cast<IceBrawlerNet::EMessageType>(Ev.Header.MessageType) == IceBrawlerNet::EMessageType::TcpConnectReq)
				{
					Player->MatchId = MatchId;
				}
			}
			if (Ev.IsTcp)
			{
				HandleTcpEvent(Ev, CurrentTimeSec);
			}
			else
			{
				HandleUdpEvent(Ev, CurrentTimeSec);
			}
		}
	}

	void FGameSimulation::HandleTcpEvent(const FIncomingNetEvent& Ev, double CurrentTimeSec)
	{
		FServerPlayer* Player = Network.FindPlayer(Ev.PlayerId);
		if (Player == nullptr || Player->MatchId != MatchId)
		{
			return;
		}

		const auto Type = static_cast<IceBrawlerNet::EMessageType>(Ev.Header.MessageType);
		if (Type == IceBrawlerNet::EMessageType::TcpConnectReq)
		{
			char RequestedName[24]{};
			if (Ev.RawPayload.Size() > 0 && Ev.RawPayload.Size() <= 24)
			{
				const size_t CopyLen = (Ev.RawPayload.Size() > 23) ? 23 : Ev.RawPayload.Size();
				std::memcpy(RequestedName, Ev.RawPayload.RawData(), CopyLen);
				RequestedName[CopyLen] = '\0';
			}
			char ErrorMsg[128]{};
			if (!ValidateAndAssignPlayerName(Player, RequestedName, ErrorMsg, sizeof(ErrorMsg)))
			{
				const uint16_t ErrLen = static_cast<uint16_t>(std::strlen(ErrorMsg) + 1);
				Network.SendTcpToPlayer(Player->PlayerId, IceBrawlerNet::EMessageType::TcpConnectReject, ErrorMsg, ErrLen);
				Network.DisconnectPlayer(Player->PlayerId);
				return;
			}
			Player->Animal = IceBrawlerNet::EAnimalType::None;
			Player->IsReady = false;
			Player->TotalScore = 0;
			Player->FirstPlaces = 0;
			Player->SecondPlaces = 0;
			Player->ThirdPlaces = 0;
			Player->IsEliminated = false;

			if (GetPlayerCount() > 1)
			{
				bSoloPracticeMode = false;
			}
			if (MatchPhase == IceBrawlerNet::EMatchPhase::MatchFailed ||
				MatchPhase == IceBrawlerNet::EMatchPhase::FinalResults ||
				MatchPhase == IceBrawlerNet::EMatchPhase::RoundResults)
			{
				MatchPhase = IceBrawlerNet::EMatchPhase::Matchmaking;
				CurrentRound = 1;
				bSoloPracticeMode = false;
				PhaseTimerSec = IceBrawlerNet::MATCHMAKING_DURATION_SEC;
				RoundEndDelayTimer = -1.0f;
				FinalResultsSnapshotAccum = 0.0;
				ScheduledEvents.Clear();
			}
			BroadcastLobbyState();
		}
		else if (Type == IceBrawlerNet::EMessageType::TcpStartSoloPractice)
		{
			if (GetPlayerCount() == 1 && MatchPhase != IceBrawlerNet::EMatchPhase::Playing)
			{
				bSoloPracticeMode = true;
				Player->TotalScore = 0;
				Player->FirstPlaces = 0;
				Player->SecondPlaces = 0;
				Player->ThirdPlaces = 0;
				Player->IsEliminated = false;
				StartLobby();
			}
		}
		else if (Type == IceBrawlerNet::EMessageType::TcpSelectCharacterReq &&
				 MatchPhase == IceBrawlerNet::EMatchPhase::Lobby &&
				 Ev.RawPayload.Size() >= 1)
		{
			const uint8_t RequestedAnimal = Ev.RawPayload[0];
			const uint8_t LockFlag = (Ev.RawPayload.Size() >= 2) ? Ev.RawPayload[1] : 1;
			bool Accepted = false;
			if (!Player->IsReady && RequestedAnimal >= 1 && RequestedAnimal <= 5)
			{
				const uint8_t LockedMask = GetLockedAnimalsMask();
				const uint8_t Bit = static_cast<uint8_t>(1 << RequestedAnimal);
				if ((LockedMask & Bit) == 0)
				{
					Player->Animal = static_cast<IceBrawlerNet::EAnimalType>(RequestedAnimal);
					Player->IsReady = (LockFlag != 0);
					Accepted = true;
					if (Player->IsReady)
					{
						// Clear any other player's tentative un-locked preview of this newly reserved fighter
						Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* Other)
						{
							if (Other != nullptr && Other != Player && !Other->IsReady &&
								static_cast<uint8_t>(Other->Animal) == RequestedAnimal)
							{
								Other->Animal = IceBrawlerNet::EAnimalType::None;
							}
						});
					}
				}
			}
			uint8_t AckData[3] = {
				Accepted ? uint8_t(1) : uint8_t(0),
				static_cast<uint8_t>(Player->Animal),
				Player->IsReady ? uint8_t(1) : uint8_t(0)
			};
			Network.SendTcpToPlayer(Player->PlayerId, IceBrawlerNet::EMessageType::TcpSelectCharacterAck, AckData, 3);
			BroadcastLobbyState();

			if (!bSoloPracticeMode &&
				GetValidatedPlayerCount() >= IceBrawlerNet::MIN_PLAYERS_TO_START &&
				AreAllPlayersLocked())
			{
				if (PhaseTimerSec > 1.5f)
				{
					PhaseTimerSec = 1.5f;
				}
			}
		}
		else if (Type == IceBrawlerNet::EMessageType::TcpForceStart)
		{
			const int Count = GetValidatedPlayerCount();
			const bool bCanStartMultiplayer = (!bSoloPracticeMode && Count >= IceBrawlerNet::MIN_PLAYERS_TO_START);
			const bool bCanStartSolo = (bSoloPracticeMode && Count == 1);

			if (MatchPhase == IceBrawlerNet::EMatchPhase::Lobby)
			{
				if (bCanStartSolo)
				{
					AutoAssignRemainingAnimals();
					BroadcastLobbyState();
					StartRound(1, CurrentTimeSec);
				}
				else if (bCanStartMultiplayer && AreAllPlayersLocked())
				{
					BroadcastLobbyState();
					StartRound(1, CurrentTimeSec);
				}
				else
				{
					BroadcastLobbyState();
				}
			}
			else if (MatchPhase != IceBrawlerNet::EMatchPhase::Playing)
			{
				if (bCanStartSolo || bCanStartMultiplayer)
				{
					Network.ForEachPlayerInMatch(MatchId, [](FServerPlayer* P)
					{
						if (P != nullptr)
						{
							P->TotalScore = 0;
							P->FirstPlaces = 0;
							P->SecondPlaces = 0;
							P->ThirdPlaces = 0;
							P->IsEliminated = false;
						}
					});
					StartLobby();
				}
				else
				{
					BroadcastLobbyState();
				}
			}
		}
		else if (Type == IceBrawlerNet::EMessageType::TcpPing)
		{
			uint32_t ClientTs = Ev.Header.TimestampMs;
			Network.SendTcpToPlayer(Player->PlayerId, IceBrawlerNet::EMessageType::TcpPong, &ClientTs, sizeof(ClientTs));
		}
		else if (Type == IceBrawlerNet::EMessageType::TcpPong && Ev.RawPayload.Size() >= sizeof(uint32_t))
		{
			uint32_t SentTs = 0;
			std::memcpy(&SentTs, Ev.RawPayload.RawData(), sizeof(uint32_t));
			const uint32_t NowMs = static_cast<uint32_t>(CurrentTimeSec * 1000.0);
			if (NowMs >= SentTs)
			{
				Player->RecordLatencySample(static_cast<float>(NowMs - SentTs));
			}
		}
	}

	void FGameSimulation::HandleUdpEvent(const FIncomingNetEvent& Ev, double CurrentTimeSec)
	{
		if (static_cast<IceBrawlerNet::EMessageType>(Ev.Header.MessageType) != IceBrawlerNet::EMessageType::UdpClientInput)
		{
			return;
		}
		if (Ev.RawPayload.Size() != sizeof(IceBrawlerNet::FClientInputPayload))
		{
			return;
		}
		FServerPlayer* Player = Network.FindPlayer(Ev.PlayerId);
		if (Player == nullptr || Player->MatchId != MatchId)
		{
			return;
		}
		std::memcpy(&Player->LatestInput, Ev.RawPayload.RawData(), sizeof(IceBrawlerNet::FClientInputPayload));

		// Clamp input axes for server authority
		if (Player->LatestInput.MoveForward > 1.0f) Player->LatestInput.MoveForward = 1.0f;
		if (Player->LatestInput.MoveForward < -1.0f) Player->LatestInput.MoveForward = -1.0f;
		if (Player->LatestInput.MoveRight > 1.0f) Player->LatestInput.MoveRight = 1.0f;
		if (Player->LatestInput.MoveRight < -1.0f) Player->LatestInput.MoveRight = -1.0f;

		// Buffer rising-edge action inputs so clicks just before landing or cooldown completion always feel crisp
		const uint8_t CurBtn = Player->LatestInput.Buttons;
		const uint8_t Rising = static_cast<uint8_t>(CurBtn & ~Player->PrevInputButtons);
		const uint8_t Falling = static_cast<uint8_t>(~CurBtn & Player->PrevInputButtons);
		Player->PrevInputButtons = CurBtn;

		if ((Rising & IceBrawlerNet::BTN_Jump) != 0)   Player->JumpBufferEnd = CurrentTimeSec + Config.InputBufferSec;
		if ((Rising & IceBrawlerNet::BTN_Punch) != 0)  Player->PunchBufferEnd = CurrentTimeSec + Config.InputBufferSec;
		if ((Rising & IceBrawlerNet::BTN_Kick) != 0)   Player->KickBufferEnd = CurrentTimeSec + Config.InputBufferSec;
		if ((Rising & IceBrawlerNet::BTN_Dodge) != 0)  Player->DodgeBufferEnd = CurrentTimeSec + Config.InputBufferSec;
		if ((Rising & IceBrawlerNet::BTN_Defend) != 0 &&
			CurrentTimeSec >= Player->DefendCooldownEnd &&
			CurrentTimeSec >= Player->KnockdownEnd &&
			CurrentTimeSec >= Player->DodgeActiveEnd)
		{
			Player->DefendStartTime = CurrentTimeSec;
			Player->DefendActiveEnd = CurrentTimeSec + Config.DefendMaxHoldSec;
		}
		if ((Falling & IceBrawlerNet::BTN_Defend) != 0 && Player->DefendActiveEnd > CurrentTimeSec)
		{
			Player->DefendActiveEnd = CurrentTimeSec;
			Player->DefendCooldownEnd = CurrentTimeSec + Config.DefendCooldownSec;
		}

		const uint32_t NowMs = static_cast<uint32_t>(CurrentTimeSec * 1000.0);
		if (Ev.Header.TimestampMs > 0 && NowMs >= Ev.Header.TimestampMs && (NowMs - Ev.Header.TimestampMs) < 2000)
		{
			Player->RecordLatencySample(static_cast<float>(NowMs - Ev.Header.TimestampMs));
		}
	}

	void FGameSimulation::UpdateMatchmaking(float DeltaSec, double /*CurrentTimeSec*/)
	{
		const int Count = GetValidatedPlayerCount();
		if (Count >= IceBrawlerNet::MAX_PLAYERS)
		{
			StartLobby();
			return;
		}

		PhaseTimerSec -= DeltaSec;
		StateBroadcastAccum += DeltaSec;
		if (StateBroadcastAccum >= 0.25)
		{
			StateBroadcastAccum = 0.0;
			BroadcastLobbyState();
		}

		if (PhaseTimerSec <= 0.0f)
		{
			if (Count >= IceBrawlerNet::MIN_PLAYERS_TO_START)
			{
				StartLobby();
			}
			else
			{
				MatchPhase = IceBrawlerNet::EMatchPhase::MatchFailed;
				PhaseTimerSec = 0.0f;
				BroadcastLobbyState();
			}
		}
	}

	void FGameSimulation::StartLobby()
	{
		Network.ForEachPlayerInMatch(MatchId, [](FServerPlayer* P)
		{
			if (P != nullptr)
			{
				P->Animal = IceBrawlerNet::EAnimalType::None;
				P->IsReady = false;
			}
		});
		MatchPhase = IceBrawlerNet::EMatchPhase::Lobby;
		PhaseTimerSec = IceBrawlerNet::LOBBY_DURATION_SEC;
		StateBroadcastAccum = 0.0;
		BroadcastLobbyState();
	}

	void FGameSimulation::UpdateLobby(float DeltaSec, double CurrentTimeSec)
	{
		const int Count = GetPlayerCount();

		// Enforce minimum 3 players for multiplayer drafts; return to matchmaking if someone leaves below 3
		if (!bSoloPracticeMode && Count < IceBrawlerNet::MIN_PLAYERS_TO_START)
		{
			Network.ForEachPlayerInMatch(MatchId, [](FServerPlayer* P)
			{
				if (P != nullptr)
				{
					P->Animal = IceBrawlerNet::EAnimalType::None;
					P->IsReady = false;
				}
			});
			MatchPhase = IceBrawlerNet::EMatchPhase::Matchmaking;
			PhaseTimerSec = IceBrawlerNet::MATCHMAKING_DURATION_SEC;
			StateBroadcastAccum = 0.0;
			BroadcastLobbyState();
			return;
		}

		// In Solo Arena (1 player), keep draft open indefinitely until player locks & clicks Start
		if (bSoloPracticeMode && Count <= 1)
		{
			PhaseTimerSec = IceBrawlerNet::LOBBY_DURATION_SEC;
		}
		else
		{
			PhaseTimerSec -= DeltaSec;
		}

		StateBroadcastAccum += DeltaSec;
		if (StateBroadcastAccum >= 0.25)
		{
			StateBroadcastAccum = 0.0;
			BroadcastLobbyState();
		}

		if (!bSoloPracticeMode && Count >= IceBrawlerNet::MIN_PLAYERS_TO_START && PhaseTimerSec <= 0.0f)
		{
			AutoAssignRemainingAnimals();
			BroadcastLobbyState();
			StartRound(1, CurrentTimeSec);
		}
	}

	uint8_t FGameSimulation::GetLockedAnimalsMask() const
	{
		uint8_t Mask = 0;
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P != nullptr && P->IsReady && P->Animal != IceBrawlerNet::EAnimalType::None)
			{
				Mask |= static_cast<uint8_t>(1 << static_cast<uint8_t>(P->Animal));
			}
		});
		return Mask;
	}

	bool FGameSimulation::AreAllPlayersLocked() const
	{
		const int Count = GetValidatedPlayerCount();
		if (Count == 0)
		{
			return false;
		}
		bool bAllLocked = true;
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P == nullptr || !P->IsReady || P->Animal == IceBrawlerNet::EAnimalType::None)
			{
				bAllLocked = false;
			}
		});
		return bAllLocked;
	}

	void FGameSimulation::AutoAssignRemainingAnimals()
	{
		uint8_t Mask = GetLockedAnimalsMask();
		// First lock any unlocked player's valid tentative preview if still free
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P != nullptr && !P->IsReady && P->Animal != IceBrawlerNet::EAnimalType::None)
			{
				const uint8_t Bit = static_cast<uint8_t>(1 << static_cast<uint8_t>(P->Animal));
				if ((Mask & Bit) == 0)
				{
					P->IsReady = true;
					Mask |= Bit;
				}
				else
				{
					P->Animal = IceBrawlerNet::EAnimalType::None;
				}
			}
		});
		// Then fill any remaining unassigned players from open slots
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P != nullptr && (!P->IsReady || P->Animal == IceBrawlerNet::EAnimalType::None))
			{
				for (uint8_t A = 1; A <= 5; ++A)
				{
					const uint8_t Bit = static_cast<uint8_t>(1 << A);
					if ((Mask & Bit) == 0)
					{
						P->Animal = static_cast<IceBrawlerNet::EAnimalType>(A);
						P->IsReady = true;
						Mask |= Bit;
						break;
					}
				}
			}
		});
	}

	void FGameSimulation::StartRound(uint8_t RoundNum, double CurrentTimeSec)
	{
		CurrentRound = RoundNum;
		MatchPhase = IceBrawlerNet::EMatchPhase::Playing;
		PhaseTimerSec = IceBrawlerNet::ROUND_DURATION_SEC;
		RoundEndDelayTimer = -1.0f;
		FinalResultsSnapshotAccum = 0.0;
		ScheduledEvents.Clear();

		uint8_t Index = 0;
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P == nullptr)
			{
				return;
			}
			if (RoundNum == 1)
			{
				P->SpawnIndex = Index;
			}
			const float AngleRad = (2.0f * PI_F * static_cast<float>(P->SpawnIndex)) / 5.0f;
			const float SpawnRadius = 950.0f;
			P->PosX = std::cos(AngleRad) * SpawnRadius;
			P->PosY = std::sin(AngleRad) * SpawnRadius;
			P->PosZ = 92.0f;
			P->VelX = 0.0f;
			P->VelY = 0.0f;
			P->VelZ = 0.0f;
			P->YawDeg = (AngleRad * 180.0f / PI_F) + 180.0f;
			P->IsGrounded = true;
			P->LastGroundedTime = CurrentTimeSec;
			P->Health = Config.MaxHealth;
			P->IsEliminated = false;
			P->EliminationTime = 0.0;
			P->Stamina = Config.MaxStamina;
			P->IsExhausted = false;
			P->StaminaRegenResumeTime = 0.0;
			P->InZeroHpFinalChance = false;
			P->ZeroHpRecoveryEnd = 0.0;
			P->ActionState = IceBrawlerNet::EActionState::Idle;
			P->LatestInput = {};
			P->PrevInputButtons = 0;
			P->JumpBufferEnd = 0.0;
			P->PunchBufferEnd = 0.0;
			P->KickBufferEnd = 0.0;
			P->DodgeBufferEnd = 0.0;
			P->AttackCooldownEnd = CurrentTimeSec;
			P->DefendStartTime = 0.0;
			P->DefendCooldownEnd = CurrentTimeSec;
			P->DefendActiveEnd = 0.0;
			P->DodgeCooldownEnd = CurrentTimeSec;
			P->DodgeActiveEnd = 0.0;
			P->SprintChargeCooldownEnd = 0.0;
			P->HitstunEnd = 0.0;
			P->KnockdownEnd = 0.0;
			P->ActionAnimEnd = 0.0;
			++Index;
		});

		Network.BroadcastTcpToMatch(MatchId, IceBrawlerNet::EMessageType::TcpRoundStart, &CurrentRound, sizeof(CurrentRound));
		BroadcastWorldSnapshot(CurrentTimeSec);
	}

	void FGameSimulation::UpdatePlaying(float DeltaSec, double CurrentTimeSec)
	{
		const bool bIsSoloPractice = bSoloPracticeMode && (GetPlayerCount() <= 1);
		if (!bIsSoloPractice)
		{
			PhaseTimerSec -= DeltaSec;
			if (PhaseTimerSec < 0.0f)
			{
				PhaseTimerSec = 0.0f;
			}
		}
		ProcessScheduledEvents(CurrentTimeSec);

		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P == nullptr)
			{
				return;
			}
			if (!P->IsEliminated)
			{
				SimulatePlayerPhysics(P, DeltaSec, CurrentTimeSec);
			}
			else
			{
				SimulateWaterSink(P, DeltaSec, CurrentTimeSec);
			}
		});

		ResolvePlayerCollisions(CurrentTimeSec);

		int ActiveCount = 0;
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P != nullptr && !P->IsEliminated)
			{
				++ActiveCount;
			}
		});

		if (!bIsSoloPractice && PhaseTimerSec <= 0.0f)
		{
			EndRound(CurrentTimeSec);
			return;
		}

		const bool ShouldEndByElim = (!bIsSoloPractice && ActiveCount <= 1) ||
			(bIsSoloPractice && ActiveCount == 0);
		if (ShouldEndByElim)
		{
			if (RoundEndDelayTimer < 0.0f)
			{
				// Let players watch the plunge & splash before showing Round Results / Victory
				RoundEndDelayTimer = 1.35f;
			}
			else
			{
				RoundEndDelayTimer -= DeltaSec;
				if (RoundEndDelayTimer <= 0.0f)
				{
					EndRound(CurrentTimeSec);
					return;
				}
			}
		}

		BroadcastWorldSnapshot(CurrentTimeSec);
	}

	void FGameSimulation::SimulatePlayerPhysics(FServerPlayer* P, float DeltaSec, double CurrentTimeSec)
	{
		const auto& In = P->LatestInput;
		const FAnimalPhysicsProfile Prof = FServerPhysicsConfig::GetProfileForAnimal(P->Animal);

		const bool IsKnockedDown = (CurrentTimeSec < P->KnockdownEnd);
		const bool IsDodging = (CurrentTimeSec < P->DodgeActiveEnd);
		const bool IsHitstunned = (CurrentTimeSec < P->HitstunEnd);
		const bool WantsDefendHold = (In.Buttons & IceBrawlerNet::BTN_Defend) != 0;
		const bool IsDefending = !IsKnockedDown && !IsDodging && WantsDefendHold && (CurrentTimeSec < P->DefendActiveEnd);

		if (WantsDefendHold && CurrentTimeSec >= P->DefendActiveEnd && P->DefendActiveEnd > P->DefendStartTime && CurrentTimeSec >= P->DefendCooldownEnd)
		{
			// Auto-trigger guard cooldown if max guard duration expired while held
			P->DefendCooldownEnd = CurrentTimeSec + Config.DefendCooldownSec;
		}

		if (P->IsGrounded)
		{
			P->LastGroundedTime = CurrentTimeSec;
		}

		const float YawRad = In.ControlYawDeg * (PI_F / 180.0f);
		const float FwdX = std::cos(YawRad);
		const float FwdY = std::sin(YawRad);
		const float RightX = -FwdY;
		const float RightY = FwdX;

		float WishX = FwdX * In.MoveForward + RightX * In.MoveRight;
		float WishY = FwdY * In.MoveForward + RightY * In.MoveRight;
		float WishLen = std::sqrt(WishX * WishX + WishY * WishY);
		float WishDirX = 0.0f;
		float WishDirY = 0.0f;
		if (WishLen > 0.02f)
		{
			const float Inv = 1.0f / WishLen;
			WishDirX = WishX * Inv;
			WishDirY = WishY * Inv;
			if (WishLen > 1.0f)
			{
				WishLen = 1.0f;
			}
		}

		const bool SprintInput = (In.Buttons & IceBrawlerNet::BTN_Sprint) != 0 && WishLen > 0.1f && !IsDefending && !IsKnockedDown;
		const bool CanSprint = !P->IsExhausted && P->Stamina > 0.0f;
		const bool WantsSprint = SprintInput && CanSprint;

		if (WantsSprint && !IsDodging)
		{
			SpendStamina(P, Config.StaminaSprintDrainPerSec * DeltaSec, CurrentTimeSec, Config);
		}
		else if (!IsDodging && CurrentTimeSec >= P->StaminaRegenResumeTime && P->Stamina < Config.MaxStamina)
		{
			const float RegenRate = (WishLen > 0.1f) ? Config.StaminaWalkRegenPerSec : Config.StaminaIdleRegenPerSec;
			P->Stamina = std::fmin(Config.MaxStamina, P->Stamina + RegenRate * DeltaSec);
			if (P->IsExhausted && P->Stamina >= Config.StaminaRecoverThreshold)
			{
				P->IsExhausted = false;
			}
		}

		float MoveFatigueScale = 1.0f;
		float AccelFatigueScale = 1.0f;
		if (P->IsExhausted)
		{
			MoveFatigueScale = Config.ExhaustedWalkSpeedScale;
			AccelFatigueScale = Config.ExhaustedAccelScale;
		}
		else if (!WantsSprint && P->Stamina < Config.StaminaLowThreshold)
		{
			const float T = P->Stamina / Config.StaminaLowThreshold;
			MoveFatigueScale = 0.85f + 0.15f * T;
			AccelFatigueScale = 0.88f + 0.12f * T;
		}

		const float MaxSpeed = (WantsSprint ? Config.SprintMaxSpeed : (Config.WalkMaxSpeed * MoveFatigueScale)) * Prof.SpeedScale * (IsDefending ? 0.48f : 1.0f);
		const float TargetSpeed = MaxSpeed * WishLen;

		if (!IsKnockedDown && !IsDodging)
		{
			// Directional Quake-style wish-velocity projection so knockback spikes are preserved instead of clamped away
			if (WishLen > 0.02f)
			{
				const float ControlScale = IsHitstunned ? 0.25f : 1.0f;
				const float BaseAccel = (P->IsGrounded ? Config.GroundAccel : Config.AirControlAccel) * Prof.AccelScale * AccelFatigueScale * ControlScale;
				const float ProjSpeed = P->VelX * WishDirX + P->VelY * WishDirY;
				const float AddSpeed = TargetSpeed - ProjSpeed;
				if (AddSpeed > 0.0f)
				{
					// Carve harder when counter-steering against current slide direction on ice
					const float TurnBoost = (P->IsGrounded && ProjSpeed < -40.0f) ? Config.TurnBrakingBoost : 1.0f;
					float AccelSpeed = BaseAccel * TurnBoost * DeltaSec;
					if (AccelSpeed > AddSpeed)
					{
						AccelSpeed = AddSpeed;
					}
					P->VelX += WishDirX * AccelSpeed;
					P->VelY += WishDirY * AccelSpeed;
				}

				// Smooth facing rotation (slower wide carving arcs during full-speed sprint)
				const float TargetYaw = std::atan2(WishDirY, WishDirX) * (180.0f / PI_F);
				const float TurnRate = WantsSprint ? 460.0f : 780.0f;
				P->YawDeg = MoveTowardAngleDeg(P->YawDeg, TargetYaw, TurnRate * DeltaSec);
			}

			// Jump with coyote time & buffered jump press
			const bool CanCoyoteJump = P->IsGrounded || ((CurrentTimeSec - P->LastGroundedTime) <= Config.CoyoteTimeSec && P->VelZ <= 40.0f);
			const bool WantsJump = (CurrentTimeSec <= P->JumpBufferEnd) || (P->IsGrounded && (In.Buttons & IceBrawlerNet::BTN_Jump) != 0);
			if (CanCoyoteJump && WantsJump)
			{
				P->JumpBufferEnd = 0.0;
				P->LastGroundedTime = -10.0;
				SpendStamina(P, Config.StaminaJumpCost, CurrentTimeSec, Config);
				P->VelZ = Config.JumpVelocityZ * Prof.JumpScale;
				P->IsGrounded = false;
				P->ActionState = IceBrawlerNet::EActionState::Jump;
				P->ActionAnimEnd = CurrentTimeSec + 0.18;
			}

			// Dodge dash (buffered, crisp burst + micro-hop over sweeps)
			if ((CurrentTimeSec <= P->DodgeBufferEnd || (In.Buttons & IceBrawlerNet::BTN_Dodge) != 0) &&
				CurrentTimeSec >= P->DodgeCooldownEnd && !IsHitstunned)
			{
				const bool WasExhausted = P->IsExhausted;
				SpendStamina(P, Config.StaminaDodgeCost, CurrentTimeSec, Config);
				const float DodgeScale = WasExhausted ? Config.ExhaustedDodgeSpeedScale : 1.0f;
				P->DodgeBufferEnd = 0.0;
				P->DodgeActiveEnd = CurrentTimeSec + Config.DodgeDurationSec;
				P->DodgeCooldownEnd = CurrentTimeSec + Config.DodgeCooldownSec;
				const float DodgeDirX = (WishLen > 0.08f) ? WishDirX : std::cos(P->YawDeg * PI_F / 180.0f);
				const float DodgeDirY = (WishLen > 0.08f) ? WishDirY : std::sin(P->YawDeg * PI_F / 180.0f);
				P->YawDeg = std::atan2(DodgeDirY, DodgeDirX) * (180.0f / PI_F);
				P->VelX = DodgeDirX * Config.DodgeImpulseSpeed * Prof.SpeedScale * DodgeScale;
				P->VelY = DodgeDirY * Config.DodgeImpulseSpeed * Prof.SpeedScale * DodgeScale;
				if (P->IsGrounded)
				{
					P->VelZ = std::fmax(P->VelZ, 165.0f);
					P->IsGrounded = false;
				}
				P->ActionState = IceBrawlerNet::EActionState::Dodge;
				P->ActionAnimEnd = P->DodgeActiveEnd;
			}
			// Melee attacks (buffered, allowed out of walk/idle/air/sprint-cancel into lunge)
			else if (!IsDefending && !IsHitstunned && CurrentTimeSec >= P->AttackCooldownEnd)
			{
				const bool WantsKick = (CurrentTimeSec <= P->KickBufferEnd) || ((In.Buttons & IceBrawlerNet::BTN_Kick) != 0);
				const bool WantsPunch = (CurrentTimeSec <= P->PunchBufferEnd) || ((In.Buttons & IceBrawlerNet::BTN_Punch) != 0);
				if (WantsPunch || WantsKick)
				{
					// Aim toward active directional wish or current facing before strike lunge
					if (WishLen > 0.12f)
					{
						P->YawDeg = std::atan2(WishDirY, WishDirX) * (180.0f / PI_F);
					}
					if (WantsKick)
					{
						P->KickBufferEnd = 0.0;
						PerformMeleeAttack(P, true, CurrentTimeSec);
					}
					else
					{
						P->PunchBufferEnd = 0.0;
						PerformMeleeAttack(P, false, CurrentTimeSec);
					}
				}
			}

			const float PostSpeed2D = std::sqrt(P->VelX * P->VelX + P->VelY * P->VelY);
			if (IsDefending)
			{
				P->ActionState = IceBrawlerNet::EActionState::Defend;
			}
			else if (CurrentTimeSec >= P->ActionAnimEnd)
			{
				if (!P->IsGrounded)
				{
					P->ActionState = (P->VelZ < -90.0f) ? IceBrawlerNet::EActionState::Fall : IceBrawlerNet::EActionState::Jump;
				}
				else if (WantsSprint && PostSpeed2D > Config.WalkMaxSpeed * Prof.SpeedScale * 0.85f)
				{
					P->ActionState = IceBrawlerNet::EActionState::Sprint;
				}
				else if (P->IsExhausted && PostSpeed2D > 28.0f && PostSpeed2D <= Config.WalkMaxSpeed * Prof.SpeedScale * 0.72f)
				{
					P->ActionState = IceBrawlerNet::EActionState::Walk;
				}
				else if (PostSpeed2D > 270.0f)
				{
					P->ActionState = IceBrawlerNet::EActionState::Run;
				}
				else if (PostSpeed2D > 28.0f)
				{
					P->ActionState = IceBrawlerNet::EActionState::Walk;
				}
				else
				{
					P->ActionState = IceBrawlerNet::EActionState::Idle;
				}
			}
		}

		// Exponential ice surface friction or gravity
		if (P->IsGrounded)
		{
			float EffFriction = Config.IceGroundFriction;
			if (IsKnockedDown || IsHitstunned)
			{
				// Knocked bodies skid across the slick ice without crossing the whole arena in one hit
				EffFriction *= 0.78f;
			}
			else if (IsDefending)
			{
				// Planted guard digs claws into the snow
				EffFriction *= 2.15f;
			}
			else if (WishLen < 0.05f && !IsDodging)
			{
				// Smooth glide deceleration to rest when releasing movement keys
				EffFriction *= 1.35f;
			}
			else if (P->IsExhausted && !IsDodging && (P->VelX * P->VelX + P->VelY * P->VelY) > (MaxSpeed * MaxSpeed * 1.15f))
			{
				// Exhausted fighters lose excess sprint momentum cleanly on the ice
				EffFriction *= 2.35f;
			}
			const float FrictionFactor = std::exp(-EffFriction * DeltaSec);
			P->VelX *= FrictionFactor;
			P->VelY *= FrictionFactor;
			if (WishLen < 0.05f && !IsHitstunned && !IsKnockedDown && !IsDodging && (P->VelX * P->VelX + P->VelY * P->VelY) < 256.0f)
			{
				P->VelX = 0.0f;
				P->VelY = 0.0f;
			}
		}
		else
		{
			const float AirDrag = std::exp(-0.28f * DeltaSec);
			P->VelX *= AirDrag;
			P->VelY *= AirDrag;
			P->VelZ += Config.GravityZ * DeltaSec;
		}

		// Integrate position & guard against passing through the cliff wall below deck
		const float PrevZ = P->PosZ;
		P->PosX += P->VelX * DeltaSec;
		P->PosY += P->VelY * DeltaSec;
		P->PosZ += P->VelZ * DeltaSec;

		const float PlayableRim = IceBrawlerNet::ARENA_RADIUS_CM + 12.0f;
		const float DistFromCenter = std::sqrt(P->PosX * P->PosX + P->PosY * P->PosY);

		if (DistFromCenter <= PlayableRim && PrevZ >= 68.0f)
		{
			if (P->PosZ <= 92.0f && P->VelZ <= 0.0f)
			{
				P->PosZ = 92.0f;
				P->VelZ = 0.0f;
				P->IsGrounded = true;
			}
		}
		else if (DistFromCenter > PlayableRim)
		{
			// Outside iceberg rim: begin falling off the edge
			P->IsGrounded = false;
			if (!IsKnockedDown && !IsDodging)
			{
				P->ActionState = (P->VelZ > 60.0f) ? IceBrawlerNet::EActionState::Jump : IceBrawlerNet::EActionState::Fall;
			}
		}

		// Solid icy cliff wall collision when already fallen below top deck (never snap back up to Z=92!)
		const float CliffWallRadius = PlayableRim + IceBrawlerNet::PLAYER_CAPSULE_RADIUS_CM * 0.65f;
		if (P->PosZ < 68.0f && DistFromCenter < CliffWallRadius && DistFromCenter > 0.001f)
		{
			const float Nx = P->PosX / DistFromCenter;
			const float Ny = P->PosY / DistFromCenter;
			P->PosX = Nx * CliffWallRadius;
			P->PosY = Ny * CliffWallRadius;
			const float RadialVn = P->VelX * Nx + P->VelY * Ny;
			if (RadialVn < 0.0f)
			{
				// Smooth damped scrape off the icy cliff face without sudden bounce spikes
				P->VelX -= 1.05f * RadialVn * Nx;
				P->VelY -= 1.05f * RadialVn * Ny;
			}
		}

		// Elimination boundary (falling into the Antarctic sea)
		if (DistFromCenter >= IceBrawlerNet::ELIMINATION_RADIUS_CM ||
			P->PosZ <= IceBrawlerNet::ELIMINATION_Z_CM ||
			(DistFromCenter > PlayableRim + 160.0f && P->PosZ <= -55.0f))
		{
			EliminatePlayer(P, CurrentTimeSec);
		}
	}

	static uint8_t ApplyCombatDamage(
		FServerPlayer* Victim,
		uint8_t RawDamage,
		bool bDefending,
		const FServerPhysicsConfig& Config,
		IceBrawlerDSA::BinaryHeap<FScheduledEvent>& ScheduledEvents,
		double CurrentTimeSec)
	{
		const uint8_t Dmg = bDefending
			? static_cast<uint8_t>(std::fmax(1.0f, static_cast<float>(RawDamage) * Config.DefendDamageScale))
			: RawDamage;
		if (Victim->Health > Dmg)
		{
			Victim->Health -= Dmg;
		}
		else
		{
			Victim->Health = 0;
			if (!Victim->InZeroHpFinalChance)
			{
				Victim->InZeroHpFinalChance = true;
				Victim->ZeroHpRecoveryEnd = CurrentTimeSec + Config.ZeroHpRecoveryWindowSec;
				ScheduledEvents.Push({Victim->ZeroHpRecoveryEnd, Victim->PlayerId, EScheduledEventType::ZeroHpExpire});
			}
		}
		return Dmg;
	}

	void FGameSimulation::ResolvePlayerCollisions(double CurrentTimeSec)
	{
		IceBrawlerDSA::DynamicArray<FServerPlayer*> List;
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P != nullptr && !P->IsEliminated)
			{
				List.PushBack(P);
			}
		});

		const float MinDist = IceBrawlerNet::PLAYER_CAPSULE_RADIUS_CM * 2.0f;
		for (size_t i = 0; i < List.Size(); ++i)
		{
			for (size_t j = i + 1; j < List.Size(); ++j)
			{
				FServerPlayer* A = List[i];
				FServerPlayer* B = List[j];
				if (std::fabs(A->PosZ - B->PosZ) > 135.0f)
				{
					continue;
				}
				// Active dodge phase passes cleanly through other brawlers
				if (CurrentTimeSec < A->DodgeActiveEnd || CurrentTimeSec < B->DodgeActiveEnd)
				{
					continue;
				}

				const float Dx = B->PosX - A->PosX;
				const float Dy = B->PosY - A->PosY;
				const float Dist = std::sqrt(Dx * Dx + Dy * Dy);
				if (Dist >= MinDist || Dist < 0.001f)
				{
					continue;
				}

				const FAnimalPhysicsProfile ProfA = FServerPhysicsConfig::GetProfileForAnimal(A->Animal);
				const FAnimalPhysicsProfile ProfB = FServerPhysicsConfig::GetProfileForAnimal(B->Animal);
				const float InvMassA = 1.0f / ProfA.Mass;
				const float InvMassB = 1.0f / ProfB.Mass;
				const float InvMassSum = InvMassA + InvMassB;

				const float Nx = Dx / Dist;
				const float Ny = Dy / Dist;
				const float Overlap = (MinDist - Dist);
				A->PosX -= Nx * Overlap * (InvMassA / InvMassSum);
				A->PosY -= Ny * Overlap * (InvMassA / InvMassSum);
				B->PosX += Nx * Overlap * (InvMassB / InvMassSum);
				B->PosY += Ny * Overlap * (InvMassB / InvMassSum);

				const float RelVx = B->VelX - A->VelX;
				const float RelVy = B->VelY - A->VelY;
				const float RelVn = RelVx * Nx + RelVy * Ny;

				const float SpeedA = std::sqrt(A->VelX * A->VelX + A->VelY * A->VelY);
				const float SpeedB = std::sqrt(B->VelX * B->VelX + B->VelY * B->VelY);
				const bool ASprinting = (A->ActionState == IceBrawlerNet::EActionState::Sprint) ||
					((A->LatestInput.Buttons & IceBrawlerNet::BTN_Sprint) != 0 && !A->IsExhausted && SpeedA >= 560.0f);
				const bool BSprinting = (B->ActionState == IceBrawlerNet::EActionState::Sprint) ||
					((B->LatestInput.Buttons & IceBrawlerNet::BTN_Sprint) != 0 && !B->IsExhausted && SpeedB >= 560.0f);

				const bool ACanCharge = ASprinting && (CurrentTimeSec >= A->SprintChargeCooldownEnd);
				const bool BCanCharge = BSprinting && (CurrentTimeSec >= B->SprintChargeCooldownEnd);

				auto ApplySingleSprintTackle = [&](FServerPlayer* Charger, FServerPlayer* Target, float DirX, float DirY,
					const FAnimalPhysicsProfile& ProfC, const FAnimalPhysicsProfile& ProfT)
				{
					Charger->SprintChargeCooldownEnd = CurrentTimeSec + Config.SprintChargeCooldownSec;
					const bool TDef = (CurrentTimeSec < Target->DefendActiveEnd) && ((Target->LatestInput.Buttons & IceBrawlerNet::BTN_Defend) != 0);
					const float HpScale = 1.00f + 0.45f * (1.0f - static_cast<float>(Target->Health) / 100.0f);
					float Imp = Config.SprintCollisionKnockback * (ProfC.PowerScale / ProfT.Mass) * HpScale;
					if (TDef)
					{
						Imp *= Config.DefendKnockbackScale * 1.4f;
					}
					const uint8_t Dmg = ApplyCombatDamage(Target, Config.SprintCollisionDamage, TDef, Config, ScheduledEvents, CurrentTimeSec);
					ApplyKnockbackAndCheckKnockdown(Target, DirX, DirY, Imp, TDef ? 60.0f : std::fmin(230.0f, Imp * 0.22f), CurrentTimeSec);
					Charger->VelX *= Config.SprintSelfMomentumKeep;
					Charger->VelY *= Config.SprintSelfMomentumKeep;

					IceBrawlerNet::FCombatEventPayload TackleEv{Charger->PlayerId, Target->PlayerId, static_cast<uint8_t>(TDef ? 6 : 3), Dmg};
					Network.BroadcastTcpToMatch(MatchId, IceBrawlerNet::EMessageType::TcpCombatEvent, &TackleEv, sizeof(TackleEv));
				};

				if (ACanCharge && BCanCharge)
				{
					// Head-on sprint clash! Symmetric shockwave scaled by opposing masses
					A->SprintChargeCooldownEnd = CurrentTimeSec + Config.SprintChargeCooldownSec;
					B->SprintChargeCooldownEnd = CurrentTimeSec + Config.SprintChargeCooldownSec;
					const float ImpA = Config.SprintCollisionKnockback * 0.85f * (ProfB.PowerScale / ProfA.Mass);
					const float ImpB = Config.SprintCollisionKnockback * 0.85f * (ProfA.PowerScale / ProfB.Mass);
					const uint8_t DmgA = ApplyCombatDamage(A, Config.SprintCollisionDamage, false, Config, ScheduledEvents, CurrentTimeSec);
					ApplyCombatDamage(B, Config.SprintCollisionDamage, false, Config, ScheduledEvents, CurrentTimeSec);
					ApplyKnockbackAndCheckKnockdown(A, -Nx, -Ny, ImpA, std::fmin(220.0f, ImpA * 0.22f), CurrentTimeSec);
					ApplyKnockbackAndCheckKnockdown(B, Nx, Ny, ImpB, std::fmin(220.0f, ImpB * 0.22f), CurrentTimeSec);

					IceBrawlerNet::FCombatEventPayload ClashEv{A->PlayerId, B->PlayerId, 3, DmgA};
					Network.BroadcastTcpToMatch(MatchId, IceBrawlerNet::EMessageType::TcpCombatEvent, &ClashEv, sizeof(ClashEv));
				}
				else if (ACanCharge && (A->VelX * Nx + A->VelY * Ny) > 180.0f)
				{
					ApplySingleSprintTackle(A, B, Nx, Ny, ProfA, ProfB);
				}
				else if (BCanCharge && (B->VelX * -Nx + B->VelY * -Ny) > 180.0f)
				{
					ApplySingleSprintTackle(B, A, -Nx, -Ny, ProfB, ProfA);
				}
				else if (RelVn < 0.0f)
				{
					// Mass-weighted rigid-body collision impulse
					const float Restitution = 0.30f;
					const float J = -(1.0f + Restitution) * RelVn / InvMassSum;
					A->VelX -= J * InvMassA * Nx;
					A->VelY -= J * InvMassA * Ny;
					B->VelX += J * InvMassB * Nx;
					B->VelY += J * InvMassB * Ny;
				}
			}
		}
	}

	void FGameSimulation::PerformMeleeAttack(FServerPlayer* Attacker, bool IsKick, double CurrentTimeSec)
	{
		const FAnimalPhysicsProfile ProfA = FServerPhysicsConfig::GetProfileForAnimal(Attacker->Animal);
		const float FatigueRatio = Attacker->IsExhausted
			? 1.0f
			: (Attacker->Stamina < Config.StaminaLowThreshold
				? (1.0f - Attacker->Stamina / Config.StaminaLowThreshold) * 0.45f
				: 0.0f);
		const float CooldownMul = 1.0f + (Config.ExhaustedAttackCooldownScale - 1.0f) * FatigueRatio;
		const float AnimMul = 1.0f + (Config.ExhaustedAttackAnimScale - 1.0f) * FatigueRatio;
		const float LungeMul = 1.0f - (1.0f - Config.ExhaustedAttackLungeScale) * FatigueRatio;

		SpendStamina(Attacker, IsKick ? Config.StaminaKickCost : Config.StaminaPunchCost, CurrentTimeSec, Config);

		Attacker->AttackCooldownEnd = CurrentTimeSec + Config.AttackCooldownSec * CooldownMul;
		Attacker->ActionAnimEnd = CurrentTimeSec + (IsKick ? 0.42 : 0.36) * AnimMul;
		Attacker->ActionState = IsKick ? IceBrawlerNet::EActionState::Kick : IceBrawlerNet::EActionState::Punch;

		const float YawRad = Attacker->YawDeg * (PI_F / 180.0f);
		const float FwdX = std::cos(YawRad);
		const float FwdY = std::sin(YawRad);

		// Forward combat step lunge so strikes feel weighty and reach across the ice
		const float Lunge = (IsKick ? Config.KickLungeSpeed : Config.PunchLungeSpeed) * ProfA.PowerScale * LungeMul;
		const float ForwardVel = Attacker->VelX * FwdX + Attacker->VelY * FwdY;
		if (ForwardVel < Lunge)
		{
			const float Add = Lunge - ForwardVel;
			Attacker->VelX += FwdX * Add;
			Attacker->VelY += FwdY * Add;
		}

		const float EffectiveRange = Config.AttackRangeCm + ProfA.RangeBonusCm;

		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* Victim)
		{
			if (Victim == nullptr || Victim == Attacker || Victim->IsEliminated)
			{
				return;
			}
			if (CurrentTimeSec < Victim->DodgeActiveEnd)
			{
				return; // Dodged cleanly!
			}
			if (std::fabs(Victim->PosZ - Attacker->PosZ) > 130.0f)
			{
				return;
			}

			const float Dx = Victim->PosX - Attacker->PosX;
			const float Dy = Victim->PosY - Attacker->PosY;
			const float Dist = std::sqrt(Dx * Dx + Dy * Dy);
			if (Dist > EffectiveRange || Dist < 0.001f)
			{
				return;
			}

			const float DirX = Dx / Dist;
			const float DirY = Dy / Dist;
			const float Dot = FwdX * DirX + FwdY * DirY;
			if (Dot < Config.AttackConeCos)
			{
				return;
			}

			const FAnimalPhysicsProfile ProfV = FServerPhysicsConfig::GetProfileForAnimal(Victim->Animal);
			const bool Defending = ((Victim->LatestInput.Buttons & IceBrawlerNet::BTN_Defend) != 0) && (CurrentTimeSec < Victim->DefendActiveEnd);
			const bool Parried = Defending && ((CurrentTimeSec - Victim->DefendStartTime) <= Config.ParryWindowSec);

			if (Parried)
			{
				// Perfect timed parry deflects momentum back onto the attacker!
				ApplyKnockbackAndCheckKnockdown(Attacker, -DirX, -DirY, 540.0f / ProfA.Mass, 110.0f, CurrentTimeSec);
				IceBrawlerNet::FCombatEventPayload ParryEv{Attacker->PlayerId, Victim->PlayerId, 6, 0};
				Network.BroadcastTcpToMatch(MatchId, IceBrawlerNet::EMessageType::TcpCombatEvent, &ParryEv, sizeof(ParryEv));
				return;
			}

			const uint8_t RawDmg = IsKick ? Config.KickDamage : Config.PunchDamage;
			const float HpScale = 1.00f + 0.45f * (1.0f - static_cast<float>(Victim->Health) / 100.0f);
			const float AttackerFwdSpeed = std::fmax(0.0f, Attacker->VelX * DirX + Attacker->VelY * DirY);
			const float MomentumBonus = AttackerFwdSpeed * 0.30f;
			float Impulse = ((IsKick ? Config.KickKnockback : Config.PunchKnockback) + MomentumBonus) * (ProfA.PowerScale / ProfV.Mass) * HpScale;
			float UpPopZ = IsKick ? std::fmin(240.0f, Impulse * 0.22f) : std::fmin(110.0f, Impulse * 0.10f);

			if (Defending)
			{
				Impulse *= Config.DefendKnockbackScale;
				UpPopZ = 0.0f;
			}

			const uint8_t Dmg = ApplyCombatDamage(Victim, RawDmg, Defending, Config, ScheduledEvents, CurrentTimeSec);
			ApplyKnockbackAndCheckKnockdown(Victim, DirX, DirY, Impulse, UpPopZ, CurrentTimeSec);

			IceBrawlerNet::FCombatEventPayload CombatEv{};
			CombatEv.AttackerId = Attacker->PlayerId;
			CombatEv.VictimId = Victim->PlayerId;
			CombatEv.EventKind = Defending ? 6 : (IsKick ? 2 : 1);
			CombatEv.DamageDealt = Dmg;
			Network.BroadcastTcpToMatch(MatchId, IceBrawlerNet::EMessageType::TcpCombatEvent, &CombatEv, sizeof(CombatEv));
		});
	}

	void FGameSimulation::ApplyKnockbackAndCheckKnockdown(FServerPlayer* Target, float DirX, float DirY, float Impulse, float UpwardPopZ, double CurrentTimeSec)
	{
		Target->VelX += DirX * Impulse;
		Target->VelY += DirY * Impulse;
		const float Speed2D = std::sqrt(Target->VelX * Target->VelX + Target->VelY * Target->VelY);
		if (Speed2D > Config.MaxKnockbackSpeed2D && Speed2D > 0.001f)
		{
			const float Scale = Config.MaxKnockbackSpeed2D / Speed2D;
			Target->VelX *= Scale;
			Target->VelY *= Scale;
		}
		Target->HitstunEnd = std::fmax(Target->HitstunEnd, CurrentTimeSec + Config.HitstunDurationSec);

		if (UpwardPopZ > 60.0f)
		{
			Target->VelZ = std::fmax(Target->VelZ, UpwardPopZ);
			Target->IsGrounded = false;
		}

		if (Impulse >= Config.KnockdownThresholdSpeed && CurrentTimeSec >= Target->KnockdownEnd)
		{
			Target->KnockdownEnd = CurrentTimeSec + Config.KnockdownDurationSec;
			Target->ActionState = IceBrawlerNet::EActionState::Knockdown;
			ScheduledEvents.Push({Target->KnockdownEnd, Target->PlayerId, EScheduledEventType::KnockdownRecover});
		}
	}

	void FGameSimulation::EliminatePlayer(FServerPlayer* Player, double CurrentTimeSec)
	{
		if (Player == nullptr || Player->IsEliminated)
		{
			return;
		}
		Player->IsEliminated = true;
		Player->EliminationTime = CurrentTimeSec;
		Player->ActionState = IceBrawlerNet::EActionState::Eliminated;

		const float DistFromCenter = std::hypot(Player->PosX, Player->PosY);
		if (Player->PosZ >= 20.0f && DistFromCenter <= IceBrawlerNet::ARENA_RADIUS_CM + 40.0f)
		{
			// Zero-HP KO while still standing on the iceberg deck
			Player->VelX = 0.0f;
			Player->VelY = 0.0f;
			Player->VelZ = 0.0f;
		}
		else
		{
			// Preserve damped splash momentum so ringed-out fighters plunge cleanly into the water
			Player->VelX *= 0.35f;
			Player->VelY *= 0.35f;
			Player->VelZ = std::fmin(Player->VelZ * 0.45f, -240.0f);
		}

		const uint32_t ElimId = Player->PlayerId;
		Network.BroadcastTcpToMatch(MatchId, IceBrawlerNet::EMessageType::TcpPlayerEliminated, &ElimId, sizeof(ElimId));
	}

	void FGameSimulation::SimulateWaterSink(FServerPlayer* P, float DeltaSec, double CurrentTimeSec)
	{
		const float DistFromCenter = std::hypot(P->PosX, P->PosY);
		// Only skip sinking for 0-HP KOs still standing inside the iceberg deck
		if (P->PosZ >= 20.0f && DistFromCenter <= IceBrawlerNet::ARENA_RADIUS_CM + 40.0f)
		{
			return;
		}

		// If eliminated outside the deck while still airborne/falling above water, apply gravity down to sea level!
		if (P->PosZ > IceBrawlerNet::SEA_SURFACE_Z_CM - 10.0f)
		{
			const float AirDrag = std::exp(-0.5f * DeltaSec);
			P->VelX *= AirDrag;
			P->VelY *= AirDrag;
			P->VelZ += Config.GravityZ * DeltaSec;
			P->PosX += P->VelX * DeltaSec;
			P->PosY += P->VelY * DeltaSec;
			P->PosZ = std::fmax(-420.0f, P->PosZ + P->VelZ * DeltaSec);
			return;
		}

		const float Drag = std::exp(-4.5f * DeltaSec);
		P->VelX *= Drag;
		P->VelY *= Drag;
		P->VelZ *= Drag;

		const double SinceElim = CurrentTimeSec - P->EliminationTime;
		if (SinceElim < 0.85)
		{
			// Brief splash plunge followed by buoyant bob around SEA_SURFACE_Z_CM - 25
			const float TargetBobZ = IceBrawlerNet::SEA_SURFACE_Z_CM - 25.0f + 14.0f * std::sin(static_cast<float>(SinceElim) * 9.0f);
			P->VelZ += (TargetBobZ - P->PosZ) * 14.0f * DeltaSec;
		}
		else
		{
			// Sink beneath the arctic waves
			P->VelZ += (-150.0f - P->VelZ) * 2.8f * DeltaSec;
		}

		P->PosX += P->VelX * DeltaSec;
		P->PosY += P->VelY * DeltaSec;
		P->PosZ = std::fmax(-420.0f, P->PosZ + P->VelZ * DeltaSec);
	}

	void FGameSimulation::ProcessScheduledEvents(double CurrentTimeSec)
	{
		while (!ScheduledEvents.IsEmpty())
		{
			const FScheduledEvent* Top = ScheduledEvents.Top();
			if (Top == nullptr || Top->TriggerTimeSec > CurrentTimeSec)
			{
				break;
			}
			FScheduledEvent Ev{};
			ScheduledEvents.Pop(Ev);

			FServerPlayer* P = Network.FindPlayer(Ev.PlayerId);
			if (P == nullptr || P->MatchId != MatchId || P->IsEliminated)
			{
				continue;
			}
			if (Ev.Type == EScheduledEventType::KnockdownRecover)
			{
				P->ActionState = IceBrawlerNet::EActionState::Recovery;
				P->ActionAnimEnd = CurrentTimeSec + 0.35;
			}
			else if (Ev.Type == EScheduledEventType::ZeroHpExpire && P->InZeroHpFinalChance && P->Health == 0)
			{
				EliminatePlayer(P, CurrentTimeSec);
			}
		}
	}

	void FGameSimulation::EndRound(double CurrentTimeSec)
	{
		IceBrawlerDSA::DynamicArray<FServerPlayer*> Ranked;
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P != nullptr)
			{
				Ranked.PushBack(P);
			}
		});

		// Rank players for this round using MergeSort
		IceBrawlerDSA::Sort::MergeSort(Ranked, [](const FServerPlayer* A, const FServerPlayer* B)
		{
			if (A->IsEliminated != B->IsEliminated)
			{
				return !A->IsEliminated; // Survivors rank above eliminated
			}
			if (!A->IsEliminated)
			{
				if (A->Health != B->Health)
				{
					return A->Health > B->Health;
				}
			}
			else
			{
				// Last player eliminated ranks higher
				if (A->EliminationTime != B->EliminationTime)
				{
					return A->EliminationTime > B->EliminationTime;
				}
			}
			return A->PlayerId < B->PlayerId;
		});

		static constexpr uint8_t PLACEMENT_POINTS[5] = {100, 80, 60, 40, 20};
		IceBrawlerNet::FRoundEndPayload RoundPayload{};
		RoundPayload.RoundNumber = CurrentRound;
		RoundPayload.PlayerCount = static_cast<uint8_t>(Ranked.Size());
		RoundPayload.WinnerPlayerId = (Ranked.Size() > 0) ? Ranked[0]->PlayerId : 0;

		for (size_t i = 0; i < Ranked.Size() && i < IceBrawlerNet::MAX_PLAYERS; ++i)
		{
			FServerPlayer* P = Ranked[i];
			const uint8_t Pts = PLACEMENT_POINTS[i];
			P->TotalScore += Pts;
			if (i == 0) P->FirstPlaces++;
			else if (i == 1) P->SecondPlaces++;
			else if (i == 2) P->ThirdPlaces++;

			auto& Entry = RoundPayload.Entries[i];
			Entry.PlayerId = P->PlayerId;
			Entry.AnimalType = static_cast<uint8_t>(P->Animal);
			Entry.Placement = static_cast<uint8_t>(i + 1);
			Entry.RemainingHealth = P->IsEliminated ? 0 : P->Health;
			Entry.PointsAwarded = Pts;
			Entry.TotalScore = P->TotalScore;
			Entry.FirstPlaces = P->FirstPlaces;
			Entry.SecondPlaces = P->SecondPlaces;
			Entry.ThirdPlaces = P->ThirdPlaces;
			Entry.WasEliminated = P->IsEliminated ? 1 : 0;
			std::memcpy(Entry.PlayerName, P->PlayerName, sizeof(Entry.PlayerName));
		}

		if (CurrentRound >= IceBrawlerNet::TOTAL_ROUNDS)
		{
			// Final Match End sorted by cumulative score + tie-breakers, keeping Round 3 points/vitals per player
			uint8_t Round3Pts[IceBrawlerNet::MAX_PLAYERS]{};
			uint32_t Round3Ids[IceBrawlerNet::MAX_PLAYERS]{};
			for (size_t i = 0; i < RoundPayload.PlayerCount && i < IceBrawlerNet::MAX_PLAYERS; ++i)
			{
				Round3Ids[i] = RoundPayload.Entries[i].PlayerId;
				Round3Pts[i] = RoundPayload.Entries[i].PointsAwarded;
			}

			IceBrawlerDSA::Sort::MergeSort(Ranked, [](const FServerPlayer* A, const FServerPlayer* B)
			{
				if (A->TotalScore != B->TotalScore) return A->TotalScore > B->TotalScore;
				if (A->FirstPlaces != B->FirstPlaces) return A->FirstPlaces > B->FirstPlaces;
				if (A->SecondPlaces != B->SecondPlaces) return A->SecondPlaces > B->SecondPlaces;
				if (A->ThirdPlaces != B->ThirdPlaces) return A->ThirdPlaces > B->ThirdPlaces;
				return A->PlayerId < B->PlayerId;
			});

			RoundPayload.WinnerPlayerId = (Ranked.Size() > 0) ? Ranked[0]->PlayerId : 0;
			for (size_t i = 0; i < Ranked.Size() && i < IceBrawlerNet::MAX_PLAYERS; ++i)
			{
				FServerPlayer* P = Ranked[i];
				auto& Entry = RoundPayload.Entries[i];
				Entry.PlayerId = P->PlayerId;
				Entry.AnimalType = static_cast<uint8_t>(P->Animal);
				Entry.Placement = static_cast<uint8_t>(i + 1);
				Entry.RemainingHealth = P->IsEliminated ? 0 : P->Health;
				Entry.WasEliminated = P->IsEliminated ? 1 : 0;
				Entry.PointsAwarded = 0;
				for (size_t k = 0; k < RoundPayload.PlayerCount && k < IceBrawlerNet::MAX_PLAYERS; ++k)
				{
					if (Round3Ids[k] == P->PlayerId)
					{
						Entry.PointsAwarded = Round3Pts[k];
						break;
					}
				}
				Entry.TotalScore = P->TotalScore;
				Entry.FirstPlaces = P->FirstPlaces;
				Entry.SecondPlaces = P->SecondPlaces;
				Entry.ThirdPlaces = P->ThirdPlaces;
				std::memcpy(Entry.PlayerName, P->PlayerName, sizeof(Entry.PlayerName));
			}

			MatchPhase = IceBrawlerNet::EMatchPhase::FinalResults;
			PhaseTimerSec = 0.0f;
			FinalResultsSnapshotAccum = 0.0;
			Network.BroadcastTcpToMatch(MatchId, IceBrawlerNet::EMessageType::TcpMatchEnd, &RoundPayload, sizeof(RoundPayload));
			BroadcastWorldSnapshot(CurrentTimeSec);
		}
		else
		{
			MatchPhase = IceBrawlerNet::EMatchPhase::RoundResults;
			PhaseTimerSec = IceBrawlerNet::ROUND_RESULTS_DURATION_SEC;
			Network.BroadcastTcpToMatch(MatchId, IceBrawlerNet::EMessageType::TcpRoundEnd, &RoundPayload, sizeof(RoundPayload));
			BroadcastWorldSnapshot(CurrentTimeSec);
		}
	}

	void FGameSimulation::UpdateRoundResults(float DeltaSec, double CurrentTimeSec)
	{
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P != nullptr && P->IsEliminated)
			{
				SimulateWaterSink(P, DeltaSec, CurrentTimeSec);
			}
		});

		PhaseTimerSec -= DeltaSec;
		if (PhaseTimerSec < 0.0f)
		{
			PhaseTimerSec = 0.0f;
		}
		BroadcastWorldSnapshot(CurrentTimeSec);
		if (PhaseTimerSec <= 0.0f)
		{
			StartRound(static_cast<uint8_t>(CurrentRound + 1), CurrentTimeSec);
		}
	}

	void FGameSimulation::BroadcastLobbyState()
	{
		IceBrawlerNet::FLobbyStatePayload Payload{};
		Payload.MatchId = MatchId;
		Payload.MatchPhase = static_cast<uint8_t>(MatchPhase);
		Payload.LockedCharactersMask = GetLockedAnimalsMask();
		Payload.IsSoloPractice = bSoloPracticeMode ? 1 : 0;
		Payload.CountdownSec = PhaseTimerSec;

		uint8_t Idx = 0;
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P != nullptr && P->NameValidated && Idx < IceBrawlerNet::MAX_PLAYERS)
			{
				auto& Info = Payload.Players[Idx];
				Info.PlayerId = P->PlayerId;
				Info.AnimalType = static_cast<uint8_t>(P->Animal);
				Info.IsReady = P->IsReady ? 1 : 0;
				Info.IsConnected = P->IsConnected ? 1 : 0;
				std::memcpy(Info.PlayerName, P->PlayerName, sizeof(Info.PlayerName));
				++Idx;
			}
		});
		Payload.PlayerCount = Idx;

		const auto MsgType = (MatchPhase == IceBrawlerNet::EMatchPhase::Matchmaking || MatchPhase == IceBrawlerNet::EMatchPhase::MatchFailed)
			? IceBrawlerNet::EMessageType::TcpMatchmakingState
			: IceBrawlerNet::EMessageType::TcpLobbyState;
		Network.BroadcastTcpToMatch(MatchId, MsgType, &Payload, sizeof(Payload));
	}

	void FGameSimulation::BroadcastWorldSnapshot(double /*CurrentTimeSec*/)
	{
		IceBrawlerNet::FWorldSnapshotPayload Snap{};
		Snap.ServerTick = ServerTickCounter;
		Snap.MatchId = MatchId;
		Snap.MatchPhase = static_cast<uint8_t>(MatchPhase);
		Snap.CurrentRound = CurrentRound;
		Snap.RemainingTimeSec = PhaseTimerSec;

		uint8_t Idx = 0;
		uint8_t Active = 0;
		Network.ForEachPlayerInMatch(MatchId, [&](FServerPlayer* P)
		{
			if (P != nullptr && P->NameValidated && Idx < IceBrawlerNet::MAX_PLAYERS)
			{
				auto& S = Snap.Players[Idx];
				S.PlayerId = P->PlayerId;
				S.AnimalType = static_cast<uint8_t>(P->Animal);
				S.ActionState = static_cast<uint8_t>(P->ActionState);
				S.Health = P->Health;
				S.IsEliminated = P->IsEliminated ? 1 : 0;
				S.Stamina = static_cast<uint8_t>(std::fmax(0.0f, std::fmin(100.0f, std::round(P->Stamina))));
				S.IsExhausted = P->IsExhausted ? 1 : 0;
				S.PosX = P->PosX;
				S.PosY = P->PosY;
				S.PosZ = P->PosZ;
				S.VelX = P->VelX;
				S.VelY = P->VelY;
				S.VelZ = P->VelZ;
				S.YawDeg = P->YawDeg;
				S.TotalScore = P->TotalScore;
				if (!P->IsEliminated)
				{
					++Active;
				}
				++Idx;
			}
		});
		Snap.PlayerCount = Idx;
		Snap.ActivePlayers = Active;
		// Sort snapshot entries ascending by PlayerId in-place via QuickSort so clients can lookup in O(log n)
		if (Snap.PlayerCount > 1)
		{
			IceBrawlerDSA::Sort::QuickSort(
				Snap.Players,
				static_cast<size_t>(Snap.PlayerCount),
				[](const IceBrawlerNet::FPlayerSnapshot& A, const IceBrawlerNet::FPlayerSnapshot& B)
				{
					return A.PlayerId < B.PlayerId;
				});
		}
		Network.BroadcastUdpSnapshotToMatch(MatchId, Snap);
	}
}
