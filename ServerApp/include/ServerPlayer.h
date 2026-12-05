#pragma once

#include "../../Shared/Net/NetTypes.h"
#include "../../Shared/DSA/CustomCircularQueue.h"
#include "../../Shared/DSA/CustomDynamicArray.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <cstdint>
#include <cstring>

namespace IceBrawlerServer
{
	struct FServerPlayer
	{
		uint32_t PlayerId = 0;
		uint8_t SpawnIndex = 0;
		char PlayerName[24]{};

		// Networking
		SOCKET TcpSocket = INVALID_SOCKET;
		sockaddr_in UdpAddr{};
		bool HasUdpAddr = false;
		bool IsConnected = true;
		bool NameValidated = false;
		uint32_t LastUdpInputSeq = 0;
		uint32_t LastTcpSeq = 0;
		double LastHeartbeatTime = 0.0;
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> TcpRecvBuffer;
		IceBrawlerDSA::TCustomCircularQueue<float, 16> LatencySamplesMs;
		float AverageLatencyMs = 0.0f;

		// Lobby & Character
		IceBrawlerNet::EAnimalType Animal = IceBrawlerNet::EAnimalType::None;
		bool IsReady = false;

		// Physics & Combat State
		float PosX = 0.0f;
		float PosY = 0.0f;
		float PosZ = 0.0f;
		float VelX = 0.0f;
		float VelY = 0.0f;
		float VelZ = 0.0f;
		float YawDeg = 0.0f;
		bool IsGrounded = true;

		uint8_t Health = 100;
		bool IsEliminated = false;
		double EliminationTime = 0.0;
		float Stamina = 100.0f;
		bool IsExhausted = false;
		double StaminaRegenResumeTime = 0.0;
		IceBrawlerNet::EActionState ActionState = IceBrawlerNet::EActionState::Idle;

		// Latest validated input & edge/buffer helpers
		IceBrawlerNet::FClientInputPayload LatestInput{};
		uint8_t PrevInputButtons = 0;
		double JumpBufferEnd = 0.0;
		double PunchBufferEnd = 0.0;
		double KickBufferEnd = 0.0;
		double DodgeBufferEnd = 0.0;

		// Cooldowns & Timers
		double LastGroundedTime = 0.0;
		double AttackCooldownEnd = 0.0;
		double DefendStartTime = 0.0;
		double DefendCooldownEnd = 0.0;
		double DefendActiveEnd = 0.0;
		double DodgeCooldownEnd = 0.0;
		double DodgeActiveEnd = 0.0;
		double SprintChargeCooldownEnd = 0.0;
		double HitstunEnd = 0.0;
		double KnockdownEnd = 0.0;
		double ActionAnimEnd = 0.0;
		bool InZeroHpFinalChance = false;
		double ZeroHpRecoveryEnd = 0.0;

		// Match Scoring
		int32_t TotalScore = 0;
		uint8_t FirstPlaces = 0;
		uint8_t SecondPlaces = 0;
		uint8_t ThirdPlaces = 0;

		void RecordLatencySample(float SampleMs)
		{
			LatencySamplesMs.OverwriteEnqueue(SampleMs);
			float Sum = 0.0f;
			const size_t Count = LatencySamplesMs.Size();
			for (size_t i = 0; i < Count; ++i)
			{
				const float* Val = LatencySamplesMs.At(i);
				if (Val != nullptr)
				{
					Sum += *Val;
				}
			}
			AverageLatencyMs = (Count > 0) ? (Sum / static_cast<float>(Count)) : 0.0f;
		}
	};
}
