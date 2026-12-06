#pragma once

#include "../../Source/CN/Packets/NetTypes.h"
#include "../../Source/CN/ClientServer/ProtocolContract.h"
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
		float TickRateHz = static_cast<float>(IceBrawlerNet::SERVER_TICK_RATE_HZ);

		// Movement & Ice Physics (UE units: cm/s)
		float WalkMaxSpeed = 480.0f;
		float SprintMaxSpeed = 820.0f;
		float GroundAccel = 2250.0f;
		float IceGroundFriction = 1.38f;    // Smooth alpine ice glide with controllable momentum
		float TurnBrakingBoost = 2.20f;     // Crisp counter-steering edge bite when reversing direction
		float AirControlAccel = 680.0f;
		float JumpVelocityZ = 620.0f;
		float GravityZ = -1850.0f;
		float CoyoteTimeSec = 0.13f;
		float InputBufferSec = 0.14f;

		// Combat & Health (Low damage ~3-4 HP; positioning & ring-outs decide rounds)
		uint8_t MaxHealth = 100;
		uint8_t PunchDamage = 3;
		uint8_t KickDamage = 4;
		uint8_t SprintCollisionDamage = 4;
		float AttackRangeCm = 162.0f;
		float AttackConeCos = 0.20f;        // ~78 degree forgiving forward cleave
		float AttackCooldownSec = 0.44f;
		float PunchLungeSpeed = 230.0f;
		float KickLungeSpeed = 320.0f;

		float DefendCooldownSec = 0.85f;
		float DefendMaxHoldSec = 2.20f;
		float ParryWindowSec = 0.26f;
		float DefendDamageScale = 0.25f;
		float DefendKnockbackScale = 0.28f;

		float DodgeCooldownSec = 1.45f;
		float DodgeDurationSec = 0.30f;
		float DodgeImpulseSpeed = 880.0f;

		// Knockback, Low-HP Scaling & Knockdown
		float PunchKnockback = 520.0f;
		float KickKnockback = 720.0f;
		float SprintCollisionKnockback = 840.0f;
		float SprintSelfMomentumKeep = 0.48f;
		float SprintChargeCooldownSec = 0.48f;
		float KnockdownThresholdSpeed = 820.0f;
		float KnockdownDurationSec = 0.95f;
		float MaxKnockbackSpeed2D = 1450.0f;
		float HitstunDurationSec = 0.22f;
		float ZeroHpRecoveryWindowSec = 1.80f;

		// Stamina & Fatigue
		float MaxStamina = 100.0f;
		float StaminaSprintDrainPerSec = 26.0f;      // ~3.85s continuous sprint from full to empty
		float StaminaPunchCost = 11.0f;
		float StaminaKickCost = 16.0f;
		float StaminaDodgeCost = 16.0f;
		float StaminaJumpCost = 6.0f;
		float StaminaIdleRegenPerSec = 26.0f;        // Fast recovery when catching breath standing still
		float StaminaWalkRegenPerSec = 15.0f;        // Moderate recovery while walking
		float StaminaRegenDelaySec = 0.55f;          // Delay after spending stamina
		float StaminaExhaustedDelaySec = 0.70f;      // Brief extra breath pause upon hitting 0
		float StaminaRecoverThreshold = 30.0f;       // Must recover to 30% to clear Exhausted state
		float StaminaLowThreshold = 25.0f;           // Mild fatigue ramp below 25% even before full exhaustion

		float ExhaustedWalkSpeedScale = 0.62f;       // Noticeably slower walking while exhausted
		float ExhaustedAccelScale = 0.72f;
		float ExhaustedAttackCooldownScale = 1.65f;  // Slower attack cadence while exhausted
		float ExhaustedAttackAnimScale = 1.60f;      // Slower attack swing duration while exhausted
		float ExhaustedAttackLungeScale = 0.60f;     // Weaker attack lunge while exhausted
		float ExhaustedDodgeSpeedScale = 0.72f;      // Shorter dodge dash while exhausted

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
