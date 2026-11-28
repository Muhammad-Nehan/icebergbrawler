#pragma once

#include <cstdint>

namespace IceBrawlerServer
{
	struct FServerPhysicsConfig
	{
		float TickRateHz = 60.0f;

		// Movement & Ice Physics (UE units: cm/s)
		float WalkMaxSpeed = 460.0f;
		float SprintMaxSpeed = 760.0f;
		float GroundAccel = 1800.0f;
		float IceGroundFriction = 1.6f;     // Slippery but controllable
		float AirControlAccel = 520.0f;
		float TurnResistanceFactor = 0.65f; // Harder to turn sharply at high speed
		float JumpVelocityZ = 560.0f;
		float GravityZ = -1400.0f;

		// Combat & Health
		uint8_t MaxHealth = 100;
		uint8_t PunchDamage = 4;
		uint8_t KickDamage = 4;
		float AttackRangeCm = 135.0f;
		float AttackConeCos = 0.35f;        // ~70 degree forward cone
		float AttackCooldownSec = 0.50f;
		float DefendCooldownSec = 2.0f;
		float DefendDurationSec = 1.0f;
		float DefendDamageScale = 0.25f;
		float DefendKnockbackScale = 0.35f;
		float DodgeCooldownSec = 1.8f;
		float DodgeDurationSec = 0.35f;
		float DodgeImpulseSpeed = 780.0f;

		// Knockback & Knockdown
		float PunchKnockback = 520.0f;
		float KickKnockback = 660.0f;
		float SprintCollisionKnockback = 920.0f;
		float SprintSelfMomentumKeep = 0.55f;
		float KnockdownThresholdSpeed = 720.0f;
		float KnockdownDurationSec = 1.5f;
		float ZeroHpRecoveryWindowSec = 1.8f;
	};
}
