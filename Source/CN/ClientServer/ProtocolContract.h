#pragma once

#include <cstddef>

namespace IceBrawlerNet
{
	/**
	 * Client-Server Authoritative Protocol Contract for Iceberg Brawler.
	 *
	 * Hybrid Transport Architecture:
	 * - TCP Control Plane: Connection handshake, duplicate-name / capacity rejection, character draft locks,
	 *   round transitions, combat/elimination notifications, score podiums, and RTT Ping/Pong.
	 * - UDP State Plane (60 Hz): Unreliable low-latency FClientInputPayload (client -> server) and
	 *   authoritative FWorldSnapshotPayload (server -> clients of the same MatchId).
	 *
	 * Server Authority:
	 * All movement integration, melee hit detection, stamina consumption, knockback impulses, ring-out
	 * eliminations, character locks, and match state transitions execute exclusively on IcebergServer.exe.
	 */
	constexpr int SERVER_TICK_RATE_HZ = 60;
	constexpr double FIXED_SIM_STEP_SEC = 1.0 / 60.0;
	constexpr double CLIENT_INTERP_BUFFER_SEC = 0.035;
	constexpr double HANDSHAKE_TIMEOUT_SEC = 5.0;
	constexpr double PING_INTERVAL_SEC = 1.0;
	constexpr size_t MAX_FRAMED_TCP_PAYLOAD_BYTES = 4096;
}
