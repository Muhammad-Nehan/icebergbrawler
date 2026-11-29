#pragma once

#include "../../Shared/Net/NetTypes.h"
#include <cstdint>

namespace IceBrawlerServer
{
	struct FAnimalPhysicsProfile
	{
		float Mass = 1.0f;
		float SpeedScale = 1.0f;
		float AccelScale = 1.0f;
		float JumpScale = 1.0f;
		float PowerScale = 1.0f;
		float RangeBonusCm = 0.0f;
	};

	struct FServerPhysicsConfig
	{
		float TickRateHz = 60.0f;

		// Movement & Ice Physics (UE units: cm/s)
		float WalkMaxSpeed = 480.0f;
		float SprintMaxSpeed = 820.0f;
		float GroundAccel = 2450.0f;
		float IceGroundFriction = 1.95f;    // Slick alpine ice with crisp counter-steering
		float TurnBrakingBoost = 1.85f;     // Extra bite when digging edges to reverse/turn cleanly
		float AirControlAccel = 680.0f;
		float JumpVelocityZ = 620.0f;
		float GravityZ = -1850.0f;
		float CoyoteTimeSec = 0.13f;
		float InputBufferSec = 0.14f;

		// Combat & Health
		uint8_t MaxHealth = 100;
		uint8_t PunchDamage = 6;
		uint8_t KickDamage = 9;
		float AttackRangeCm = 155.0f;
		float AttackConeCos = 0.25f;        // ~75 degree forgiving forward cleave
		float AttackCooldownSec = 0.44f;
		float PunchLungeSpeed = 230.0f;
		float KickLungeSpeed = 320.0f;

		float DefendCooldownSec = 0.85f;
		float DefendMaxHoldSec = 2.20f;
		float ParryWindowSec = 0.26f;
		float DefendDamageScale = 0.20f;
		float DefendKnockbackScale = 0.30f;

		float DodgeCooldownSec = 1.45f;
		float DodgeDurationSec = 0.30f;
		float DodgeImpulseSpeed = 880.0f;

		// Knockback, Low-HP Scaling & Knockdown
		float PunchKnockback = 580.0f;
		float KickKnockback = 790.0f;
		float SprintCollisionKnockback = 960.0f;
		float SprintSelfMomentumKeep = 0.48f;
		float SprintChargeCooldownSec = 0.48f;
		float KnockdownThresholdSpeed = 760.0f;
		float KnockdownDurationSec = 1.25f;
		float HitstunDurationSec = 0.22f;
		float ZeroHpRecoveryWindowSec = 1.80f;

		static inline FAnimalPhysicsProfile GetProfileForAnimal(IceBrawlerNet::EAnimalType Animal)
		{
			switch (Animal)
			{
			case IceBrawlerNet::EAnimalType::PolarBear:
				return { 1.18f, 0.99f, 1.00f, 0.97f, 1.12f, 12.0f };
			case IceBrawlerNet::EAnimalType::GrizzlyBear:
				return { 1.34f, 0.92f, 0.94f, 0.93f, 1.24f, 16.0f };
			case IceBrawlerNet::EAnimalType::ArcticWolf:
				return { 0.96f, 1.07f, 1.08f, 1.04f, 1.02f, 8.0f };
			case IceBrawlerNet::EAnimalType::ArcticFox:
				return { 0.80f, 1.15f, 1.22f, 1.08f, 0.88f, 0.0f };
			case IceBrawlerNet::EAnimalType::SnowLeopard:
				return { 0.88f, 1.12f, 1.15f, 1.14f, 0.96f, 6.0f };
			default:
				return {};
			}
		}
	};
}
