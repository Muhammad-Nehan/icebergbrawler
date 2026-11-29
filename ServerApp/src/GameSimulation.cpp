#include "../include/GameSimulation.h"
#include "../../Shared/DSA/CustomSort.h"
#include <cmath>
#include <cstring>

namespace IceBrawlerServer
{
	static constexpr float PI_F = 3.14159265f;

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
		PhaseTimerSec -= DeltaSec;
		StateBroadcastAccum += DeltaSec;
		if (StateBroadcastAccum >= 0.25)
		{
			StateBroadcastAccum = 0.0;
			BroadcastLobbyState();
		}

		if (PhaseTimerSec <= 0.0f)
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
			P->Health = Config.MaxHealth;
			P->IsEliminated = false;
			P->EliminationTime = 0.0;
			P->InZeroHpFinalChance = false;
			P->ActionState = IceBrawlerNet::EActionState::Idle;
			P->AttackCooldownEnd = CurrentTimeSec;
			P->DefendCooldownEnd = CurrentTimeSec;
			P->DodgeCooldownEnd = CurrentTimeSec;
			P->KnockdownEnd = 0.0;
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
		const bool IsKnockedDown = (CurrentTimeSec < P->KnockdownEnd);
		const bool IsDodging = (CurrentTimeSec < P->DodgeActiveEnd);
		const bool IsDefending = (CurrentTimeSec < P->DefendActiveEnd);

		if (!IsKnockedDown && !IsDodging)
		{
			const float YawRad = In.ControlYawDeg * (PI_F / 180.0f);
			const float FwdX = std::cos(YawRad);
			const float FwdY = std::sin(YawRad);
			const float RightX = -FwdY;
			const float RightY = FwdX;

			float WishX = FwdX * In.MoveForward + RightX * In.MoveRight;
			float WishY = FwdY * In.MoveForward + RightY * In.MoveRight;
			const float WishLen = std::sqrt(WishX * WishX + WishY * WishY);
			if (WishLen > 1.0f)
			{
				WishX /= WishLen;
				WishY /= WishLen;
			}

			const bool WantsSprint = (In.Buttons & IceBrawlerNet::BTN_Sprint) != 0 && WishLen > 0.1f && !IsDefending;
			const float MaxSpeed = WantsSprint ? Config.SprintMaxSpeed : Config.WalkMaxSpeed;
			const float Accel = P->IsGrounded ? Config.GroundAccel : Config.AirControlAccel;

			// Turning resistance on slippery ice
			const float Speed2D = std::sqrt(P->VelX * P->VelX + P->VelY * P->VelY);
			const float TurnScale = (Speed2D > 300.0f) ? Config.TurnResistanceFactor : 1.0f;

			P->VelX += WishX * Accel * TurnScale * DeltaSec;
			P->VelY += WishY * Accel * TurnScale * DeltaSec;

			// Clamp horizontal speed only when accelerating under own power (preserve knockback spikes momentarily)
			const float NewSpeed2D = std::sqrt(P->VelX * P->VelX + P->VelY * P->VelY);
			if (NewSpeed2D > MaxSpeed && NewSpeed2D < Config.KnockdownThresholdSpeed)
			{
				const float Scale = MaxSpeed / NewSpeed2D;
				P->VelX *= Scale;
				P->VelY *= Scale;
			}

			if (WishLen > 0.05f)
			{
				P->YawDeg = std::atan2(WishY, WishX) * (180.0f / PI_F);
			}

			// Jump
			if (P->IsGrounded && (In.Buttons & IceBrawlerNet::BTN_Jump) != 0)
			{
				P->VelZ = Config.JumpVelocityZ;
				P->IsGrounded = false;
				P->ActionState = IceBrawlerNet::EActionState::Jump;
			}

			// Defend & Dodge
			if ((In.Buttons & IceBrawlerNet::BTN_Defend) != 0 && CurrentTimeSec >= P->DefendCooldownEnd)
			{
				P->DefendActiveEnd = CurrentTimeSec + Config.DefendDurationSec;
				P->DefendCooldownEnd = CurrentTimeSec + Config.DefendCooldownSec;
				P->ActionState = IceBrawlerNet::EActionState::Defend;
			}
			else if ((In.Buttons & IceBrawlerNet::BTN_Dodge) != 0 && CurrentTimeSec >= P->DodgeCooldownEnd)
			{
				P->DodgeActiveEnd = CurrentTimeSec + Config.DodgeDurationSec;
				P->DodgeCooldownEnd = CurrentTimeSec + Config.DodgeCooldownSec;
				const float DodgeDirX = (WishLen > 0.1f) ? WishX : std::cos(P->YawDeg * PI_F / 180.0f);
				const float DodgeDirY = (WishLen > 0.1f) ? WishY : std::sin(P->YawDeg * PI_F / 180.0f);
				P->VelX = DodgeDirX * Config.DodgeImpulseSpeed;
				P->VelY = DodgeDirY * Config.DodgeImpulseSpeed;
				P->ActionState = IceBrawlerNet::EActionState::Dodge;
			}

			// Punch & Kick (disallowed while sprinting!)
			if (!WantsSprint && !IsDefending && CurrentTimeSec >= P->AttackCooldownEnd)
			{
				if ((In.Buttons & IceBrawlerNet::BTN_Punch) != 0)
				{
					PerformMeleeAttack(P, false, CurrentTimeSec);
				}
				else if ((In.Buttons & IceBrawlerNet::BTN_Kick) != 0)
				{
					PerformMeleeAttack(P, true, CurrentTimeSec);
				}
			}

			if (CurrentTimeSec >= P->ActionAnimEnd && !IsDefending)
			{
				if (!P->IsGrounded)
				{
					P->ActionState = (P->VelZ < -100.0f) ? IceBrawlerNet::EActionState::Fall : IceBrawlerNet::EActionState::Jump;
				}
				else if (WantsSprint)
				{
					P->ActionState = IceBrawlerNet::EActionState::Sprint;
				}
				else if (NewSpeed2D > 260.0f)
				{
					P->ActionState = IceBrawlerNet::EActionState::Run;
				}
				else if (NewSpeed2D > 25.0f)
				{
					P->ActionState = IceBrawlerNet::EActionState::Walk;
				}
				else
				{
					P->ActionState = IceBrawlerNet::EActionState::Idle;
				}
			}
		}

		// Apply slippery ice ground friction
		if (P->IsGrounded)
		{
			const float FrictionFactor = std::fmax(0.0f, 1.0f - Config.IceGroundFriction * DeltaSec);
			P->VelX *= FrictionFactor;
			P->VelY *= FrictionFactor;
		}
		else
		{
			P->VelZ += Config.GravityZ * DeltaSec;
		}

		// Integrate position
		P->PosX += P->VelX * DeltaSec;
		P->PosY += P->VelY * DeltaSec;
		P->PosZ += P->VelZ * DeltaSec;

		const float DistFromCenter = std::sqrt(P->PosX * P->PosX + P->PosY * P->PosY);

		// Iceberg floor support inside ARENA_RADIUS_CM
		if (DistFromCenter <= IceBrawlerNet::ARENA_RADIUS_CM)
		{
			if (P->PosZ <= 92.0f && P->VelZ <= 0.0f)
			{
				P->PosZ = 92.0f;
				P->VelZ = 0.0f;
				P->IsGrounded = true;
			}
		}
		else
		{
			// Outside iceberg rim: begin falling
			P->IsGrounded = false;
			if (!IsKnockedDown)
			{
				P->ActionState = IceBrawlerNet::EActionState::Fall;
			}
		}

		// Elimination boundary (falling into sea)
		if (DistFromCenter >= IceBrawlerNet::ELIMINATION_RADIUS_CM || P->PosZ <= IceBrawlerNet::ELIMINATION_Z_CM)
		{
			EliminatePlayer(P, CurrentTimeSec);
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
				if (std::fabs(A->PosZ - B->PosZ) > 140.0f)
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

				const float Nx = Dx / Dist;
				const float Ny = Dy / Dist;
				const float Overlap = (MinDist - Dist) * 0.5f;
				A->PosX -= Nx * Overlap;
				A->PosY -= Ny * Overlap;
				B->PosX += Nx * Overlap;
				B->PosY += Ny * Overlap;

				const bool ASprinting = (A->ActionState == IceBrawlerNet::EActionState::Sprint);
				const bool BSprinting = (B->ActionState == IceBrawlerNet::EActionState::Sprint);

				if (ASprinting && BSprinting)
				{
					// Scenario B: Symmetric opposing knockback
					ApplyKnockbackAndCheckKnockdown(A, -Nx, -Ny, Config.SprintCollisionKnockback * 0.85f, CurrentTimeSec);
					ApplyKnockbackAndCheckKnockdown(B, Nx, Ny, Config.SprintCollisionKnockback * 0.85f, CurrentTimeSec);
				}
				else if (ASprinting && !BSprinting)
				{
					// Scenario A: A knocks back B, A retains partial momentum
					ApplyKnockbackAndCheckKnockdown(B, Nx, Ny, Config.SprintCollisionKnockback, CurrentTimeSec);
					A->VelX *= Config.SprintSelfMomentumKeep;
					A->VelY *= Config.SprintSelfMomentumKeep;
				}
				else if (BSprinting && !ASprinting)
				{
					ApplyKnockbackAndCheckKnockdown(A, -Nx, -Ny, Config.SprintCollisionKnockback, CurrentTimeSec);
					B->VelX *= Config.SprintSelfMomentumKeep;
					B->VelY *= Config.SprintSelfMomentumKeep;
				}
				else
				{
					// Gentle elastic bump
					A->VelX -= Nx * 120.0f;
					A->VelY -= Ny * 120.0f;
					B->VelX += Nx * 120.0f;
					B->VelY += Ny * 120.0f;
				}
			}
		}
	}

	void FGameSimulation::PerformMeleeAttack(FServerPlayer* Attacker, bool IsKick, double CurrentTimeSec)
	{
		Attacker->AttackCooldownEnd = CurrentTimeSec + Config.AttackCooldownSec;
		Attacker->ActionAnimEnd = CurrentTimeSec + 0.30;
		Attacker->ActionState = IsKick ? IceBrawlerNet::EActionState::Kick : IceBrawlerNet::EActionState::Punch;

		const float YawRad = Attacker->YawDeg * (PI_F / 180.0f);
		const float FwdX = std::cos(YawRad);
		const float FwdY = std::sin(YawRad);

		Network.GetPlayerList().ForEach([&](FServerPlayer* Victim)
		{
			if (Victim == nullptr || Victim == Attacker || Victim->IsEliminated)
			{
				return;
			}
			if (CurrentTimeSec < Victim->DodgeActiveEnd)
			{
				return; // Dodged!
			}

			const float Dx = Victim->PosX - Attacker->PosX;
			const float Dy = Victim->PosY - Attacker->PosY;
			const float Dist = std::sqrt(Dx * Dx + Dy * Dy);
			if (Dist > Config.AttackRangeCm || Dist < 0.001f)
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

			const bool Defending = (CurrentTimeSec < Victim->DefendActiveEnd);
			uint8_t Dmg = IsKick ? Config.KickDamage : Config.PunchDamage;
			float Impulse = IsKick ? Config.KickKnockback : Config.PunchKnockback;
			if (Defending)
			{
				Dmg = static_cast<uint8_t>(std::fmax(1.0f, static_cast<float>(Dmg) * Config.DefendDamageScale));
				Impulse *= Config.DefendKnockbackScale;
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

			ApplyKnockbackAndCheckKnockdown(Victim, DirX, DirY, Impulse, CurrentTimeSec);

			IceBrawlerNet::FCombatEventPayload CombatEv{};
			CombatEv.AttackerId = Attacker->PlayerId;
			CombatEv.VictimId = Victim->PlayerId;
			CombatEv.EventKind = Defending ? 6 : (IsKick ? 2 : 1);
			CombatEv.DamageDealt = Dmg;
			Network.BroadcastTcp(IceBrawlerNet::EMessageType::TcpCombatEvent, &CombatEv, sizeof(CombatEv));
		});
	}

	void FGameSimulation::ApplyKnockbackAndCheckKnockdown(FServerPlayer* Target, float DirX, float DirY, float Impulse, double CurrentTimeSec)
	{
		Target->VelX += DirX * Impulse;
		Target->VelY += DirY * Impulse;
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
