#include "../include/GameSimulation.h"
#include "../../Shared/DSA/CustomSort.h"
#include <cmath>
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

	FGameSimulation::FGameSimulation(FServerNetwork& InNetwork)
		: Network(InNetwork)
	{
	}

	void FGameSimulation::Tick(float DeltaSec, double CurrentTimeSec)
	{
		++ServerTickCounter;
		ProcessNetworkEvents(CurrentTimeSec);

		// Auto-reset server to Matchmaking whenever all players disconnect
		if (Network.GetPlayerList().Size() == 0)
		{
			if (MatchPhase != IceBrawlerNet::EMatchPhase::Matchmaking)
			{
				MatchPhase = IceBrawlerNet::EMatchPhase::Matchmaking;
				CurrentRound = 1;
				PhaseTimerSec = IceBrawlerNet::MATCHMAKING_DURATION_SEC;
				StateBroadcastAccum = 0.0;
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
		case IceBrawlerNet::EMatchPhase::MatchFailed:
		default:
			break;
		}
	}

	void FGameSimulation::ProcessNetworkEvents(double CurrentTimeSec)
	{
		FIncomingNetEvent Ev{};
		while (Network.PopEvent(Ev))
		{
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
		if (Player == nullptr)
		{
			return;
		}

		const auto Type = static_cast<IceBrawlerNet::EMessageType>(Ev.Header.MessageType);
		if (Type == IceBrawlerNet::EMessageType::TcpConnectReq)
		{
			if (Ev.RawPayload.Size() > 0 && Ev.RawPayload.Size() <= 24)
			{
				std::memset(Player->PlayerName, 0, sizeof(Player->PlayerName));
				std::memcpy(Player->PlayerName, Ev.RawPayload.RawData(), Ev.RawPayload.Size());
				Player->PlayerName[23] = '\0';
			}
			if (MatchPhase == IceBrawlerNet::EMatchPhase::MatchFailed ||
				MatchPhase == IceBrawlerNet::EMatchPhase::FinalResults ||
				MatchPhase == IceBrawlerNet::EMatchPhase::RoundResults)
			{
				MatchPhase = IceBrawlerNet::EMatchPhase::Matchmaking;
				CurrentRound = 1;
				PhaseTimerSec = IceBrawlerNet::MATCHMAKING_DURATION_SEC;
				ScheduledEvents.Clear();
			}
			BroadcastLobbyState();
		}
		else if (Type == IceBrawlerNet::EMessageType::TcpSelectCharacterReq &&
				 MatchPhase == IceBrawlerNet::EMatchPhase::Lobby &&
				 Ev.RawPayload.Size() >= 1)
		{
			const uint8_t RequestedAnimal = Ev.RawPayload[0];
			bool Accepted = false;
			if (RequestedAnimal >= 1 && RequestedAnimal <= 5)
			{
				const uint8_t Mask = GetLockedAnimalsMask();
				const uint8_t Bit = static_cast<uint8_t>(1 << RequestedAnimal);
				if ((Mask & Bit) == 0 || static_cast<uint8_t>(Player->Animal) == RequestedAnimal)
				{
					Player->Animal = static_cast<IceBrawlerNet::EAnimalType>(RequestedAnimal);
					Player->IsReady = true;
					Accepted = true;
				}
			}
			uint8_t AckData[2] = {Accepted ? uint8_t(1) : uint8_t(0), static_cast<uint8_t>(Player->Animal)};
			Network.SendTcpToPlayer(Player->PlayerId, IceBrawlerNet::EMessageType::TcpSelectCharacterAck, AckData, 2);
			BroadcastLobbyState();
		}
		else if (Type == IceBrawlerNet::EMessageType::TcpForceStart)
		{
			if (MatchPhase == IceBrawlerNet::EMatchPhase::Lobby)
			{
				AutoAssignRemainingAnimals();
				BroadcastLobbyState();
				StartRound(1, CurrentTimeSec);
			}
			else if (MatchPhase != IceBrawlerNet::EMatchPhase::Playing)
			{
				Network.GetPlayerList().ForEach([](FServerPlayer* P)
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
		if (Player == nullptr)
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
		const size_t Count = Network.GetPlayerList().Size();
		if (Count >= static_cast<size_t>(IceBrawlerNet::MAX_PLAYERS))
		{
			StartLobby();
			return;
		}

		PhaseTimerSec -= DeltaSec;
		StateBroadcastAccum += DeltaSec;
		if (StateBroadcastAccum >= 0.5)
		{
			StateBroadcastAccum = 0.0;
			BroadcastLobbyState();
		}

		if (PhaseTimerSec <= 0.0f)
		{
			if (Count >= static_cast<size_t>(IceBrawlerNet::MIN_PLAYERS_TO_START))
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
		MatchPhase = IceBrawlerNet::EMatchPhase::Lobby;
		PhaseTimerSec = IceBrawlerNet::LOBBY_DURATION_SEC;
		StateBroadcastAccum = 0.0;
		BroadcastLobbyState();
	}

	void FGameSimulation::UpdateLobby(float DeltaSec, double CurrentTimeSec)
	{
		// In Solo Arena (1 player), keep draft open indefinitely until player clicks Start Match
		if (Network.GetPlayerList().Size() <= 1)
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

		if (Network.GetPlayerList().Size() > 1 && PhaseTimerSec <= 0.0f)
		{
			AutoAssignRemainingAnimals();
			BroadcastLobbyState();
			StartRound(1, CurrentTimeSec);
		}
	}

	uint8_t FGameSimulation::GetLockedAnimalsMask() const
	{
		uint8_t Mask = 0;
		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
		{
			if (P != nullptr && P->Animal != IceBrawlerNet::EAnimalType::None)
			{
				Mask |= static_cast<uint8_t>(1 << static_cast<uint8_t>(P->Animal));
			}
		});
		return Mask;
	}

	void FGameSimulation::AutoAssignRemainingAnimals()
	{
		uint8_t Mask = GetLockedAnimalsMask();
		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
		{
			if (P != nullptr && P->Animal == IceBrawlerNet::EAnimalType::None)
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
		BrokenRopesMask = 0;
		ScheduledEvents.Clear();

		uint8_t Index = 0;
		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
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
			P->InZeroHpFinalChance = false;
			P->ActionState = IceBrawlerNet::EActionState::Idle;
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

		Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpRoundStart, &CurrentRound, sizeof(CurrentRound));
		BroadcastWorldSnapshot(CurrentTimeSec);
	}

	void FGameSimulation::UpdatePlaying(float DeltaSec, double CurrentTimeSec)
	{
		PhaseTimerSec -= DeltaSec;
		ProcessScheduledEvents(CurrentTimeSec);

		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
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

		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
		{
			if (P != nullptr && !P->IsEliminated)
			{
				ResolveArenaObstacleCollisions(P, CurrentTimeSec);
			}
		});

		int ActiveCount = 0;
		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
		{
			if (P != nullptr && !P->IsEliminated)
			{
				++ActiveCount;
			}
		});

		BroadcastWorldSnapshot(CurrentTimeSec);

		if (PhaseTimerSec <= 0.0f)
		{
			EndRound(CurrentTimeSec);
			return;
		}

		const bool ShouldEndByElim = (Network.GetPlayerList().Size() > 1 && ActiveCount <= 1) ||
			(Network.GetPlayerList().Size() == 1 && ActiveCount == 0);
		if (ShouldEndByElim)
		{
			if (RoundEndDelayTimer < 0.0f)
			{
				// Let players watch the final plunge, splash, and bob before Round Results
				RoundEndDelayTimer = 2.2f;
			}
			else
			{
				RoundEndDelayTimer -= DeltaSec;
				if (RoundEndDelayTimer <= 0.0f)
				{
					EndRound(CurrentTimeSec);
				}
			}
		}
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

		const bool WantsSprint = (In.Buttons & IceBrawlerNet::BTN_Sprint) != 0 && WishLen > 0.1f && !IsDefending && !IsKnockedDown;
		const float MaxSpeed = (WantsSprint ? Config.SprintMaxSpeed : Config.WalkMaxSpeed) * Prof.SpeedScale * (IsDefending ? 0.48f : 1.0f);
		const float TargetSpeed = MaxSpeed * WishLen;

		if (!IsKnockedDown && !IsDodging)
		{
			// Directional Quake-style wish-velocity projection so knockback spikes are preserved instead of clamped away
			if (WishLen > 0.02f)
			{
				const float ControlScale = IsHitstunned ? 0.25f : 1.0f;
				const float BaseAccel = (P->IsGrounded ? Config.GroundAccel : Config.AirControlAccel) * Prof.AccelScale * ControlScale;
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
				P->VelZ = Config.JumpVelocityZ * Prof.JumpScale;
				P->IsGrounded = false;
				P->ActionState = IceBrawlerNet::EActionState::Jump;
				P->ActionAnimEnd = CurrentTimeSec + 0.18;
			}

			// Dodge dash (buffered, crisp burst + micro-hop over sweeps)
			if ((CurrentTimeSec <= P->DodgeBufferEnd || (In.Buttons & IceBrawlerNet::BTN_Dodge) != 0) &&
				CurrentTimeSec >= P->DodgeCooldownEnd && !IsHitstunned)
			{
				P->DodgeBufferEnd = 0.0;
				P->DodgeActiveEnd = CurrentTimeSec + Config.DodgeDurationSec;
				P->DodgeCooldownEnd = CurrentTimeSec + Config.DodgeCooldownSec;
				const float DodgeDirX = (WishLen > 0.08f) ? WishDirX : std::cos(P->YawDeg * PI_F / 180.0f);
				const float DodgeDirY = (WishLen > 0.08f) ? WishDirY : std::sin(P->YawDeg * PI_F / 180.0f);
				P->YawDeg = std::atan2(DodgeDirY, DodgeDirX) * (180.0f / PI_F);
				P->VelX = DodgeDirX * Config.DodgeImpulseSpeed * Prof.SpeedScale;
				P->VelY = DodgeDirY * Config.DodgeImpulseSpeed * Prof.SpeedScale;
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
				// Knocked bodies skid impressively across slick ice
				EffFriction *= 0.62f;
			}
			else if (IsDefending)
			{
				// Planted guard digs claws into the snow
				EffFriction *= 2.25f;
			}
			else if (WishLen < 0.05f && !IsDodging)
			{
				// Subtle boot dig-in when intentionally stopping so idle doesn't drift forever
				EffFriction *= 1.45f;
			}
			const float FrictionFactor = std::exp(-EffFriction * DeltaSec);
			P->VelX *= FrictionFactor;
			P->VelY *= FrictionFactor;
			if (WishLen < 0.05f && !IsHitstunned && !IsKnockedDown && !IsDodging && (P->VelX * P->VelX + P->VelY * P->VelY) < 64.0f)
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

		ResolveArenaObstacleCollisions(P, CurrentTimeSec);

		const float DistFromCenter = std::sqrt(P->PosX * P->PosX + P->PosY * P->PosY);

		if (DistFromCenter <= IceBrawlerNet::ARENA_RADIUS_CM && PrevZ >= 62.0f)
		{
			if (P->PosZ <= 92.0f && P->VelZ <= 0.0f)
			{
				P->PosZ = 92.0f;
				P->VelZ = 0.0f;
				P->IsGrounded = true;
			}
		}
		else if (DistFromCenter > IceBrawlerNet::ARENA_RADIUS_CM)
		{
			// Outside iceberg rim: begin falling off the edge
			P->IsGrounded = false;
			if (!IsKnockedDown && !IsDodging)
			{
				P->ActionState = (P->VelZ > 60.0f) ? IceBrawlerNet::EActionState::Jump : IceBrawlerNet::EActionState::Fall;
			}
		}

		// Solid icy cliff wall collision when already fallen below top deck (never snap back up to Z=92!)
		const float CliffWallRadius = IceBrawlerNet::ARENA_RADIUS_CM + IceBrawlerNet::PLAYER_CAPSULE_RADIUS_CM * 0.65f;
		if (P->PosZ < 62.0f && DistFromCenter < CliffWallRadius && DistFromCenter > 0.001f)
		{
			const float Nx = P->PosX / DistFromCenter;
			const float Ny = P->PosY / DistFromCenter;
			P->PosX = Nx * CliffWallRadius;
			P->PosY = Ny * CliffWallRadius;
			const float RadialVn = P->VelX * Nx + P->VelY * Ny;
			if (RadialVn < 0.0f)
			{
				// Deflect/scrape off the icy cliff face smoothly instead of tunneling inside
				P->VelX -= 1.25f * RadialVn * Nx;
				P->VelY -= 1.25f * RadialVn * Ny;
			}
		}

		// Elimination boundary (falling into the Antarctic sea)
		if (DistFromCenter >= IceBrawlerNet::ELIMINATION_RADIUS_CM || P->PosZ <= IceBrawlerNet::ELIMINATION_Z_CM)
		{
			EliminatePlayer(P, CurrentTimeSec);
		}
	}

	static float CollideVerticalCylinder(
		FServerPlayer* P,
		float Cx,
		float Cy,
		float ObsRadius,
		float MaxFootZ,
		float Restitution,
		float MinBounceSpeed,
		float* OutNx = nullptr,
		float* OutNy = nullptr)
	{
		const float FootZ = P->PosZ - 92.0f;
		if (FootZ > MaxFootZ || P->PosZ < -60.0f)
		{
			return -1.0f;
		}
		const float MinDist = ObsRadius + IceBrawlerNet::PLAYER_CAPSULE_RADIUS_CM;
		const float Dx = P->PosX - Cx;
		const float Dy = P->PosY - Cy;
		const float DistSq = Dx * Dx + Dy * Dy;
		if (DistSq >= MinDist * MinDist)
		{
			return -1.0f;
		}
		const float Dist = std::sqrt(DistSq);
		const float Nx = (Dist > 0.001f) ? (Dx / Dist) : (P->PosX / std::fmax(1.0f, std::sqrt(P->PosX * P->PosX + P->PosY * P->PosY)));
		const float Ny = (Dist > 0.001f) ? (Dy / Dist) : (P->PosY / std::fmax(1.0f, std::sqrt(P->PosX * P->PosX + P->PosY * P->PosY)));
		P->PosX = Cx + Nx * MinDist;
		P->PosY = Cy + Ny * MinDist;
		if (OutNx) *OutNx = Nx;
		if (OutNy) *OutNy = Ny;

		const float Vn = P->VelX * Nx + P->VelY * Ny;
		const float ImpactSpeed = (Vn < 0.0f) ? -Vn : 0.0f;
		if (Vn < 0.0f)
		{
			P->VelX -= (1.0f + Restitution) * Vn * Nx;
			P->VelY -= (1.0f + Restitution) * Vn * Ny;
			if (MinBounceSpeed > 0.0f && ImpactSpeed > 75.0f)
			{
				const float PostVn = P->VelX * Nx + P->VelY * Ny;
				if (PostVn < MinBounceSpeed)
				{
					P->VelX += (MinBounceSpeed - PostVn) * Nx;
					P->VelY += (MinBounceSpeed - PostVn) * Ny;
				}
			}
		}
		return ImpactSpeed;
	}

	static bool TestAndCollideRopeSpan(
		FServerPlayer* P,
		float Ax,
		float Ay,
		float Bx,
		float By,
		float HalfThick,
		float MaxFootZ,
		bool bShouldBreak,
		float Restitution,
		float MinBounceSpeed)
	{
		const float FootZ = P->PosZ - 92.0f;
		if (FootZ > MaxFootZ || P->PosZ < 20.0f)
		{
			return false;
		}
		const float AbX = Bx - Ax;
		const float AbY = By - Ay;
		const float AbLenSq = AbX * AbX + AbY * AbY;
		if (AbLenSq < 0.001f)
		{
			return false;
		}
		float T = ((P->PosX - Ax) * AbX + (P->PosY - Ay) * AbY) / AbLenSq;
		if (T < 0.0f) T = 0.0f;
		if (T > 1.0f) T = 1.0f;
		const float Cx = Ax + AbX * T;
		const float Cy = Ay + AbY * T;

		const float MinDist = HalfThick + IceBrawlerNet::PLAYER_CAPSULE_RADIUS_CM;
		const float Dx = P->PosX - Cx;
		const float Dy = P->PosY - Cy;
		const float DistSq = Dx * Dx + Dy * Dy;
		if (DistSq >= MinDist * MinDist)
		{
			return false;
		}
		const float Dist = std::sqrt(DistSq);
		const float Nx = (Dist > 0.001f) ? (Dx / Dist) : (-Cx / std::fmax(1.0f, std::sqrt(Cx * Cx + Cy * Cy)));
		const float Ny = (Dist > 0.001f) ? (Dy / Dist) : (-Cy / std::fmax(1.0f, std::sqrt(Cx * Cx + Cy * Cy)));
		const float Vn = P->VelX * Nx + P->VelY * Ny;
		const float ApproachSpeed = (Vn < 0.0f) ? -Vn : 0.0f;
		const float Speed2D = std::sqrt(P->VelX * P->VelX + P->VelY * P->VelY);

		if (bShouldBreak &&
			(Speed2D >= 360.0f || ApproachSpeed >= 210.0f ||
			 P->ActionState == IceBrawlerNet::EActionState::Sprint ||
			 P->ActionState == IceBrawlerNet::EActionState::Dodge ||
			 P->ActionState == IceBrawlerNet::EActionState::Knockdown))
		{
			// Snap! High-momentum runner/dodger bursts straight through the safety rope
			P->VelX *= 0.72f;
			P->VelY *= 0.72f;
			return true;
		}

		// Slow walk against intact rope: taut elastic bounce back inside
		P->PosX = Cx + Nx * MinDist;
		P->PosY = Cy + Ny * MinDist;
		if (Vn < 0.0f)
		{
			P->VelX -= (1.0f + Restitution) * Vn * Nx;
			P->VelY -= (1.0f + Restitution) * Vn * Ny;
			if (ApproachSpeed > 60.0f)
			{
				const float PostVn = P->VelX * Nx + P->VelY * Ny;
				if (PostVn < MinBounceSpeed)
				{
					P->VelX += (MinBounceSpeed - PostVn) * Nx;
					P->VelY += (MinBounceSpeed - PostVn) * Ny;
				}
			}
		}
		return false;
	}

	void FGameSimulation::ResolveArenaObstacleCollisions(FServerPlayer* P, double CurrentTimeSec)
	{
		if (P == nullptr || P->IsEliminated)
		{
			return;
		}

		auto HandleBounceFeedback = [&](float ImpactVn, float MinEventSpeed, float KnockThreshold, uint8_t EventScale = 25)
		{
			if (ImpactVn > MinEventSpeed && CurrentTimeSec >= P->ObstacleBounceCooldownEnd)
			{
				P->ObstacleBounceCooldownEnd = CurrentTimeSec + 0.24;
				if (KnockThreshold > 0.0f && ImpactVn > KnockThreshold)
				{
					P->VelZ = std::fmax(P->VelZ, 125.0f);
					P->IsGrounded = false;
					P->HitstunEnd = std::fmax(P->HitstunEnd, CurrentTimeSec + 0.16);
				}
				IceBrawlerNet::FCombatEventPayload BounceEv{};
				BounceEv.AttackerId = P->PlayerId;
				BounceEv.VictimId = 0;
				BounceEv.EventKind = 8; // ObstacleBounce
				const uint8_t Scaled = static_cast<uint8_t>(std::fmin(255.0f, ImpactVn * 0.25f));
				BounceEv.DamageDealt = (Scaled > EventScale) ? Scaled : EventScale;
				Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpCombatEvent, &BounceEv, sizeof(BounceEv));
			}
		};

		// 1. 4 Sculpted Multi-Lobe Rim Glacial Peaks (solid non-passable walls matching all 3 Blender lobes!)
		struct FGlacialPeakSpec { float Deg; float Dist; float Height; float BaseWidth; };
		static const FGlacialPeakSpec Peaks[4] = {
			{  42.0f, 1560.0f, 460.0f, 225.0f },
			{  68.0f, 1590.0f, 620.0f, 265.0f },
			{  96.0f, 1550.0f, 480.0f, 235.0f },
			{ 132.0f, 1540.0f, 390.0f, 195.0f },
		};
		const float FootZ = std::fmax(0.0f, P->PosZ - 92.0f);
		for (const auto& Peak : Peaks)
		{
			const float Rad = Peak.Deg * (PI_F / 180.0f);
			const float Ux = std::cos(Rad);
			const float Uy = std::sin(Rad);
			const float Vx = -Uy;
			const float Vy = Ux;
			const float Cx = Ux * Peak.Dist;
			const float Cy = Uy * Peak.Dist;

			struct FLobeSpec { float LocalR; float LocalT; float RadiusScale; float HeightScale; };
			const FLobeSpec Lobes[3] = {
				{  0.00f,  0.00f, 1.06f, 1.00f },
				{ -0.48f,  0.28f, 0.70f, 0.72f },
				{  0.45f, -0.26f, 0.62f, 0.60f },
			};
			for (const auto& Lobe : Lobes)
			{
				const float LobeH = Peak.Height * Lobe.HeightScale;
				const float EffectiveZ = std::fmax(0.0f, FootZ - 90.0f);
				const float Taper = std::fmax(0.40f, 1.0f - (EffectiveZ / LobeH) * 0.58f);
				const float Lx = Cx + Ux * (Peak.BaseWidth * Lobe.LocalR) + Vx * (Peak.BaseWidth * Lobe.LocalT);
				const float Ly = Cy + Uy * (Peak.BaseWidth * Lobe.LocalR) + Vy * (Peak.BaseWidth * Lobe.LocalT);
				const float ImpactVn = CollideVerticalCylinder(
					P,
					Lx,
					Ly,
					Peak.BaseWidth * Lobe.RadiusScale * Taper,
					LobeH,
					0.82f,
					340.0f);
				HandleBounceFeedback(ImpactVn, 120.0f, 260.0f, 32);
			}
		}

		// 2. 6 Arctic Brazier Torches ("candle sticks") at radius 1320 cm (solid wide brazier + timber stand)
		static const float TorchDegs[6] = { -65.0f, -20.0f, 25.0f, 70.0f, 120.0f, 200.0f };
		for (float Deg : TorchDegs)
		{
			const float Rad = Deg * (PI_F / 180.0f);
			const float ImpactVn = CollideVerticalCylinder(P, std::cos(Rad) * 1320.0f, std::sin(Rad) * 1320.0f, 38.0f, 225.0f, 0.72f, 240.0f);
			HandleBounceFeedback(ImpactVn, 110.0f, 0.0f, 24);
		}

		// 3. 3 Nordic Banner Flags at radius 1365 cm (solid pole + full 88 cm waving banner cloth & 115 cm crossbar)
		static const float BannerDegs[3] = { 52.0f, 84.0f, 112.0f };
		for (float Deg : BannerDegs)
		{
			const float Rad = Deg * (PI_F / 180.0f);
			const float Ux = std::cos(Rad);
			const float Uy = std::sin(Rad);
			const float Vx = -Uy;
			const float Vy = Ux;

			// Center timber mast
			const float PoleImpact = CollideVerticalCylinder(P, Ux * 1365.0f, Uy * 1365.0f, 34.0f, 340.0f, 0.74f, 250.0f);
			HandleBounceFeedback(PoleImpact, 110.0f, 0.0f, 24);

			// Left & Right banner cloth / crossbar wings so characters cannot clip sideways through flags
			for (float SideSign : {-1.0f, 1.0f})
			{
				const float WingImpact = CollideVerticalCylinder(
					P,
					Ux * 1354.0f + Vx * (SideSign * 36.0f),
					Uy * 1354.0f + Vy * (SideSign * 36.0f),
					28.0f,
					330.0f,
					0.74f,
					250.0f);
				HandleBounceFeedback(WingImpact, 110.0f, 0.0f, 24);
			}
		}

		// 4. 2 Safety Rope Barrier Arcs (6 solid wooden posts + 4 breakable horizontal rope spans!)
		static const float RopeArcs[2][3] = {
			{ 140.0f, 158.0f, 176.0f },
			{ 222.0f, 240.0f, 258.0f },
		};
		for (int a = 0; a < 2; ++a)
		{
			float Px[3]{};
			float Py[3]{};
			for (int k = 0; k < 3; ++k)
			{
				const float Rad = RopeArcs[a][k] * (PI_F / 180.0f);
				Px[k] = std::cos(Rad) * 1335.0f;
				Py[k] = std::sin(Rad) * 1335.0f;
				const float PostImpact = CollideVerticalCylinder(P, Px[k], Py[k], 30.0f, 155.0f, 0.70f, 220.0f);
				HandleBounceFeedback(PostImpact, 110.0f, 0.0f, 22);
			}
			for (int k = 0; k < 2; ++k)
			{
				const uint8_t SpanIdx = static_cast<uint8_t>(a * 2 + k);
				const uint8_t Bit = static_cast<uint8_t>(1 << SpanIdx);
				if ((BrokenRopesMask & Bit) != 0)
				{
					continue;
				}
				if (TestAndCollideRopeSpan(P, Px[k], Py[k], Px[k + 1], Py[k + 1], 12.0f, 96.0f, true, 0.78f, 220.0f))
				{
					BrokenRopesMask |= Bit;
					IceBrawlerNet::FCombatEventPayload RopeEv{};
					RopeEv.AttackerId = P->PlayerId;
					RopeEv.VictimId = SpanIdx;
					RopeEv.EventKind = 7; // RopeBroken
					RopeEv.DamageDealt = BrokenRopesMask;
					Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpCombatEvent, &RopeEv, sizeof(RopeEv));
				}
			}
		}
	}

	void FGameSimulation::ResolvePlayerCollisions(double CurrentTimeSec)
	{
		IceBrawlerDSA::TCustomDynamicArray<FServerPlayer*> List;
		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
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

				const bool ACanCharge = (A->ActionState == IceBrawlerNet::EActionState::Sprint) && (CurrentTimeSec >= A->SprintChargeCooldownEnd);
				const bool BCanCharge = (B->ActionState == IceBrawlerNet::EActionState::Sprint) && (CurrentTimeSec >= B->SprintChargeCooldownEnd);

				if (ACanCharge && BCanCharge)
				{
					// Head-on sprint clash! Symmetric shockwave scaled by opposing masses
					A->SprintChargeCooldownEnd = CurrentTimeSec + Config.SprintChargeCooldownSec;
					B->SprintChargeCooldownEnd = CurrentTimeSec + Config.SprintChargeCooldownSec;
					const float ImpA = Config.SprintCollisionKnockback * 0.85f * (ProfB.PowerScale / ProfA.Mass);
					const float ImpB = Config.SprintCollisionKnockback * 0.85f * (ProfA.PowerScale / ProfB.Mass);
					ApplyKnockbackAndCheckKnockdown(A, -Nx, -Ny, ImpA, ImpA * 0.28f, CurrentTimeSec);
					ApplyKnockbackAndCheckKnockdown(B, Nx, Ny, ImpB, ImpB * 0.28f, CurrentTimeSec);

					IceBrawlerNet::FCombatEventPayload ClashEv{A->PlayerId, B->PlayerId, 3, 6};
					Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpCombatEvent, &ClashEv, sizeof(ClashEv));
				}
				else if (ACanCharge && (A->VelX * Nx + A->VelY * Ny) > 220.0f)
				{
					A->SprintChargeCooldownEnd = CurrentTimeSec + Config.SprintChargeCooldownSec;
					const bool BDef = (CurrentTimeSec < B->DefendActiveEnd) && ((B->LatestInput.Buttons & IceBrawlerNet::BTN_Defend) != 0);
					const float HpScale = 0.85f + 0.65f * (1.0f - static_cast<float>(B->Health) / 100.0f);
					float Imp = Config.SprintCollisionKnockback * (ProfA.PowerScale / ProfB.Mass) * HpScale;
					if (BDef) Imp *= Config.DefendKnockbackScale * 1.4f;
					ApplyKnockbackAndCheckKnockdown(B, Nx, Ny, Imp, BDef ? 90.0f : Imp * 0.30f, CurrentTimeSec);
					A->VelX *= Config.SprintSelfMomentumKeep;
					A->VelY *= Config.SprintSelfMomentumKeep;

					IceBrawlerNet::FCombatEventPayload TackleEv{A->PlayerId, B->PlayerId, static_cast<uint8_t>(BDef ? 6 : 3), static_cast<uint8_t>(BDef ? 2 : 5)};
					Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpCombatEvent, &TackleEv, sizeof(TackleEv));
				}
				else if (BCanCharge && (B->VelX * -Nx + B->VelY * -Ny) > 220.0f)
				{
					B->SprintChargeCooldownEnd = CurrentTimeSec + Config.SprintChargeCooldownSec;
					const bool ADef = (CurrentTimeSec < A->DefendActiveEnd) && ((A->LatestInput.Buttons & IceBrawlerNet::BTN_Defend) != 0);
					const float HpScale = 0.85f + 0.65f * (1.0f - static_cast<float>(A->Health) / 100.0f);
					float Imp = Config.SprintCollisionKnockback * (ProfB.PowerScale / ProfA.Mass) * HpScale;
					if (ADef) Imp *= Config.DefendKnockbackScale * 1.4f;
					ApplyKnockbackAndCheckKnockdown(A, -Nx, -Ny, Imp, ADef ? 90.0f : Imp * 0.30f, CurrentTimeSec);
					B->VelX *= Config.SprintSelfMomentumKeep;
					B->VelY *= Config.SprintSelfMomentumKeep;

					IceBrawlerNet::FCombatEventPayload TackleEv{B->PlayerId, A->PlayerId, static_cast<uint8_t>(ADef ? 6 : 3), static_cast<uint8_t>(ADef ? 2 : 5)};
					Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpCombatEvent, &TackleEv, sizeof(TackleEv));
				}
				else if (RelVn < 0.0f)
				{
					// Proper mass-weighted rigid-body impulse when moving together (zero infinite stacking!)
					const float Restitution = 0.38f;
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
		Attacker->AttackCooldownEnd = CurrentTimeSec + Config.AttackCooldownSec;
		Attacker->ActionAnimEnd = CurrentTimeSec + (IsKick ? 0.36 : 0.28);
		Attacker->ActionState = IsKick ? IceBrawlerNet::EActionState::Kick : IceBrawlerNet::EActionState::Punch;

		const float YawRad = Attacker->YawDeg * (PI_F / 180.0f);
		const float FwdX = std::cos(YawRad);
		const float FwdY = std::sin(YawRad);

		// Forward combat step lunge so strikes feel weighty and reach across the ice
		const float Lunge = (IsKick ? Config.KickLungeSpeed : Config.PunchLungeSpeed) * ProfA.PowerScale;
		const float ForwardVel = Attacker->VelX * FwdX + Attacker->VelY * FwdY;
		if (ForwardVel < Lunge)
		{
			const float Add = Lunge - ForwardVel;
			Attacker->VelX += FwdX * Add;
			Attacker->VelY += FwdY * Add;
		}

		const float EffectiveRange = Config.AttackRangeCm + ProfA.RangeBonusCm;

		Network.GetPlayerList().ForEach([&](FServerPlayer* Victim)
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
				ApplyKnockbackAndCheckKnockdown(Attacker, -DirX, -DirY, 540.0f / ProfA.Mass, 140.0f, CurrentTimeSec);
				IceBrawlerNet::FCombatEventPayload ParryEv{Attacker->PlayerId, Victim->PlayerId, 6, 0};
				Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpCombatEvent, &ParryEv, sizeof(ParryEv));
				return;
			}

			uint8_t Dmg = IsKick ? Config.KickDamage : Config.PunchDamage;
			const float HpScale = 0.85f + 0.65f * (1.0f - static_cast<float>(Victim->Health) / 100.0f);
			float Impulse = (IsKick ? Config.KickKnockback : Config.PunchKnockback) * (ProfA.PowerScale / ProfV.Mass) * HpScale;
			float UpPopZ = IsKick ? (Impulse * 0.28f) : (Impulse * 0.14f);

			if (Defending)
			{
				Dmg = static_cast<uint8_t>(std::fmax(1.0f, static_cast<float>(Dmg) * Config.DefendDamageScale));
				Impulse *= Config.DefendKnockbackScale;
				UpPopZ = 0.0f;
			}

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

			ApplyKnockbackAndCheckKnockdown(Victim, DirX, DirY, Impulse, UpPopZ, CurrentTimeSec);

			IceBrawlerNet::FCombatEventPayload CombatEv{};
			CombatEv.AttackerId = Attacker->PlayerId;
			CombatEv.VictimId = Victim->PlayerId;
			CombatEv.EventKind = Defending ? 6 : (IsKick ? 2 : 1);
			CombatEv.DamageDealt = Dmg;
			Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpCombatEvent, &CombatEv, sizeof(CombatEv));
		});
	}

	void FGameSimulation::ApplyKnockbackAndCheckKnockdown(FServerPlayer* Target, float DirX, float DirY, float Impulse, float UpwardPopZ, double CurrentTimeSec)
	{
		Target->VelX += DirX * Impulse;
		Target->VelY += DirY * Impulse;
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
		// Preserve damped splash momentum so the fighter plunges into the water rather than halting in mid-air
		Player->VelX *= 0.35f;
		Player->VelY *= 0.35f;
		Player->VelZ = std::fmin(Player->VelZ * 0.45f, -200.0f);

		const uint32_t ElimId = Player->PlayerId;
		Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpPlayerEliminated, &ElimId, sizeof(ElimId));
	}

	void FGameSimulation::SimulateWaterSink(FServerPlayer* P, float DeltaSec, double CurrentTimeSec)
	{
		// Only apply water plunge/buoyancy to players who fell off the iceberg (not 0-HP KOs on the ice)
		if (P->PosZ >= 20.0f)
		{
			return;
		}

		const float Drag = std::exp(-4.5f * DeltaSec);
		P->VelX *= Drag;
		P->VelY *= Drag;
		P->VelZ *= Drag;

		const double SinceElim = CurrentTimeSec - P->EliminationTime;
		if (SinceElim < 0.90)
		{
			// Brief splash plunge followed by buoyant bob around SEA_SURFACE_Z_CM - 25
			const float TargetBobZ = IceBrawlerNet::SEA_SURFACE_Z_CM - 25.0f + 14.0f * std::sin(static_cast<float>(SinceElim) * 9.0f);
			P->VelZ += (TargetBobZ - P->PosZ) * 14.0f * DeltaSec;
		}
		else
		{
			// Gently sink beneath the arctic waves
			P->VelZ += (-120.0f - P->VelZ) * 2.5f * DeltaSec;
		}

		P->PosX += P->VelX * DeltaSec;
		P->PosY += P->VelY * DeltaSec;
		P->PosZ = std::fmax(-380.0f, P->PosZ + P->VelZ * DeltaSec);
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
			if (P == nullptr || P->IsEliminated)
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

	void FGameSimulation::EndRound(double /*CurrentTimeSec*/)
	{
		IceBrawlerDSA::TCustomDynamicArray<FServerPlayer*> Ranked;
		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
		{
			if (P != nullptr)
			{
				Ranked.PushBack(P);
			}
		});

		// Rank players for this round using Custom MergeSort
		IceBrawlerDSA::FCustomSort::MergeSort(Ranked, [](const FServerPlayer* A, const FServerPlayer* B)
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
			Entry.RemainingHealth = P->Health;
			Entry.PointsAwarded = Pts;
			Entry.TotalScore = P->TotalScore;
			Entry.FirstPlaces = P->FirstPlaces;
			Entry.SecondPlaces = P->SecondPlaces;
			Entry.ThirdPlaces = P->ThirdPlaces;
			std::memcpy(Entry.PlayerName, P->PlayerName, sizeof(Entry.PlayerName));
		}

		Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpRoundEnd, &RoundPayload, sizeof(RoundPayload));

		if (CurrentRound >= IceBrawlerNet::TOTAL_ROUNDS)
		{
			// Final Match End sorted by cumulative score + tie-breakers
			IceBrawlerDSA::FCustomSort::MergeSort(Ranked, [](const FServerPlayer* A, const FServerPlayer* B)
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
				Entry.TotalScore = P->TotalScore;
				Entry.FirstPlaces = P->FirstPlaces;
				Entry.SecondPlaces = P->SecondPlaces;
				Entry.ThirdPlaces = P->ThirdPlaces;
				std::memcpy(Entry.PlayerName, P->PlayerName, sizeof(Entry.PlayerName));
			}

			MatchPhase = IceBrawlerNet::EMatchPhase::FinalResults;
			Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpMatchEnd, &RoundPayload, sizeof(RoundPayload));
		}
		else
		{
			MatchPhase = IceBrawlerNet::EMatchPhase::RoundResults;
			PhaseTimerSec = IceBrawlerNet::ROUND_RESULTS_DURATION_SEC;
		}
	}

	void FGameSimulation::UpdateRoundResults(float DeltaSec, double CurrentTimeSec)
	{
		PhaseTimerSec -= DeltaSec;
		if (PhaseTimerSec <= 0.0f)
		{
			StartRound(static_cast<uint8_t>(CurrentRound + 1), CurrentTimeSec);
		}
	}

	void FGameSimulation::BroadcastLobbyState()
	{
		IceBrawlerNet::FLobbyStatePayload Payload{};
		Payload.MatchPhase = static_cast<uint8_t>(MatchPhase);
		Payload.LockedCharactersMask = GetLockedAnimalsMask();
		Payload.CountdownSec = PhaseTimerSec;

		uint8_t Idx = 0;
		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
		{
			if (P != nullptr && Idx < IceBrawlerNet::MAX_PLAYERS)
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
		Network.BroadcastTcp(MsgType, &Payload, sizeof(Payload));
	}

	void FGameSimulation::BroadcastWorldSnapshot(double /*CurrentTimeSec*/)
	{
		IceBrawlerNet::FWorldSnapshotPayload Snap{};
		Snap.ServerTick = ServerTickCounter;
		Snap.MatchPhase = static_cast<uint8_t>(MatchPhase);
		Snap.CurrentRound = CurrentRound;
		Snap.RemainingTimeSec = PhaseTimerSec;

		uint8_t Idx = 0;
		uint8_t Active = 0;
		Network.GetPlayerList().ForEach([&](FServerPlayer* P)
		{
			if (P != nullptr && Idx < IceBrawlerNet::MAX_PLAYERS)
			{
				auto& S = Snap.Players[Idx];
				S.PlayerId = P->PlayerId;
				S.AnimalType = static_cast<uint8_t>(P->Animal);
				S.ActionState = static_cast<uint8_t>(P->ActionState);
				S.Health = P->Health;
				S.IsEliminated = P->IsEliminated ? 1 : 0;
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
		Network.BroadcastUdpSnapshot(Snap);
	}
}
