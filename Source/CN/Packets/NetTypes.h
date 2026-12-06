#pragma once

#include <cstdint>

namespace IceBrawlerNet
{
	/** Wire protocol magic identifier ("IBW1") used to frame and validate every TCP/UDP datagram. */
	constexpr uint32_t PACKET_MAGIC = 0x49425731; // "IBW1"
	constexpr uint16_t DEFAULT_TCP_PORT = 7777;
	constexpr uint16_t DEFAULT_UDP_PORT = 7778;
	constexpr int MAX_PLAYERS = 5;
	constexpr int MAX_CONCURRENT_MATCHES = 5;
	constexpr int MAX_SERVER_PLAYERS = MAX_PLAYERS * MAX_CONCURRENT_MATCHES;
	constexpr int MIN_PLAYERS_TO_START = 3;
	constexpr int TOTAL_ROUNDS = 3;
	constexpr float MATCHMAKING_DURATION_SEC = 60.0f;
	constexpr float LOBBY_DURATION_SEC = 30.0f;
	constexpr float ROUND_DURATION_SEC = 180.0f;
	constexpr float ROUND_RESULTS_DURATION_SEC = 6.0f;

	// Arena constants (centimeters, matching Unreal Engine units)
	constexpr float ARENA_RADIUS_CM = 1400.0f;
	constexpr float ELIMINATION_RADIUS_CM = 4200.0f;
	constexpr float SEA_SURFACE_Z_CM = -140.0f;
	constexpr float ELIMINATION_Z_CM = -105.0f;
	constexpr float PLAYER_CAPSULE_RADIUS_CM = 42.0f;

	enum class EAnimalType : uint8_t
	{
		None = 0,
		PolarBear = 1,
		GrizzlyBear = 2,
		ArcticWolf = 3,
		ArcticFox = 4,
		SnowLeopard = 5
	};

	enum class EMatchPhase : uint8_t
	{
		Matchmaking = 0,
		Lobby = 1,
		Playing = 2,
		RoundResults = 3,
		FinalResults = 4,
		MatchFailed = 5
	};

	enum class EActionState : uint8_t
	{
		Idle = 0,
		Walk = 1,
		Run = 2,
		Sprint = 3,
		Jump = 4,
		Punch = 5,
		Kick = 6,
		Defend = 7,
		Dodge = 8,
		Fall = 9,
		Knockdown = 10,
		Recovery = 11,
		Eliminated = 12
	};

	enum EInputButtons : uint8_t
	{
		BTN_Sprint = 1 << 0,
		BTN_Jump   = 1 << 1,
		BTN_Punch  = 1 << 2,
		BTN_Kick   = 1 << 3,
		BTN_Defend = 1 << 4,
		BTN_Dodge  = 1 << 5
	};

	enum class EMessageType : uint16_t
	{
		// Reliable TCP control-plane messages (matchmaking, character locks, combat events, round results)
		TcpConnectReq = 1,
		TcpConnectAck = 2,
		TcpDisconnect = 3,
		TcpMatchmakingState = 4,
		TcpLobbyState = 5,
		TcpSelectCharacterReq = 6,
		TcpSelectCharacterAck = 7,
		TcpRoundStart = 8,
		TcpCombatEvent = 9,
		TcpPlayerEliminated = 10,
		TcpRoundEnd = 11,
		TcpMatchEnd = 12,
		TcpPing = 13,
		TcpPong = 14,
		TcpForceStart = 15,
		TcpStartSoloPractice = 16,
		TcpConnectReject = 17,

		// Real-time UDP state-plane messages (60 Hz client input & authoritative world snapshots + LAN discovery)
		UdpClientInput = 101,
		UdpWorldSnapshot = 102,
		UdpLanDiscoverReq = 103,
		UdpLanDiscoverAck = 104
	};

#pragma pack(push, 1)
	/** Fixed 20-byte packet header prepended to all TCP and UDP messages for framing and validation. */
	struct FPacketHeader
	{
		uint32_t Magic = PACKET_MAGIC;
		uint16_t MessageType = 0;
		uint16_t PayloadLength = 0;
		uint32_t PlayerId = 0;
		uint32_t SequenceNumber = 0;
		uint32_t TimestampMs = 0;
	};

	struct FClientInputPayload
	{
		float MoveForward = 0.0f;
		float MoveRight = 0.0f;
		float ControlYawDeg = 0.0f;
		uint8_t Buttons = 0;
		uint8_t Reserved[3] = {0, 0, 0};
	};

	struct FPlayerSnapshot
	{
		uint32_t PlayerId = 0;
		uint8_t AnimalType = 0;
		uint8_t ActionState = 0;
		uint8_t Health = 100;
		uint8_t IsEliminated = 0;
		uint8_t Stamina = 100;
		uint8_t IsExhausted = 0;
		float PosX = 0.0f;
		float PosY = 0.0f;
		float PosZ = 0.0f;
		float VelX = 0.0f;
		float VelY = 0.0f;
		float VelZ = 0.0f;
		float YawDeg = 0.0f;
		int32_t TotalScore = 0;
	};

	/** Authoritative 60 Hz per-match snapshot payload scoped by MatchId; Players[] is sorted by PlayerId. */
	struct FWorldSnapshotPayload
	{
		uint32_t ServerTick = 0;
		uint32_t MatchId = 0;
		uint8_t MatchPhase = 0;
		uint8_t CurrentRound = 1;
		uint8_t PlayerCount = 0;
		uint8_t ActivePlayers = 0;
		float RemainingTimeSec = 0.0f;
		FPlayerSnapshot Players[MAX_PLAYERS]{};
	};

	struct FLobbyPlayerInfo
	{
		uint32_t PlayerId = 0;
		uint8_t AnimalType = 0;
		uint8_t IsReady = 0;
		uint8_t IsConnected = 0;
		uint8_t Reserved = 0;
		char PlayerName[24]{};
	};

	struct FLobbyStatePayload
	{
		uint32_t MatchId = 0;
		uint8_t MatchPhase = 0;
		uint8_t PlayerCount = 0;
		uint8_t LockedCharactersMask = 0;
		uint8_t IsSoloPractice = 0;
		float CountdownSec = 0.0f;
		FLobbyPlayerInfo Players[MAX_PLAYERS]{};
	};

	struct FRoundResultEntry
	{
		uint32_t PlayerId = 0;
		uint8_t AnimalType = 0;
		uint8_t Placement = 0;
		uint8_t RemainingHealth = 0;
		uint8_t PointsAwarded = 0;
		int32_t TotalScore = 0;
		uint8_t FirstPlaces = 0;
		uint8_t SecondPlaces = 0;
		uint8_t ThirdPlaces = 0;
		uint8_t WasEliminated = 0;
		char PlayerName[24]{};
	};

	struct FRoundEndPayload
	{
		uint8_t RoundNumber = 1;
		uint8_t PlayerCount = 0;
		uint16_t Reserved = 0;
		uint32_t WinnerPlayerId = 0;
		FRoundResultEntry Entries[MAX_PLAYERS]{};
	};

	struct FCombatEventPayload
	{
		uint32_t AttackerId = 0;
		uint32_t VictimId = 0;
		uint8_t EventKind = 0; // 1=Punch, 2=Kick, 3=SprintCollision, 4=Knockdown, 5=Elimination, 6=DefendBlock
		uint8_t DamageDealt = 0;
		uint16_t Reserved = 0;
	};
#pragma pack(pop)

	struct FNetworkStats
	{
		uint64_t PacketsSent = 0;
		uint64_t PacketsReceived = 0;
		uint64_t BytesSent = 0;
		uint64_t BytesReceived = 0;
		uint64_t DroppedPackets = 0;
		uint64_t OutOfOrderPackets = 0;
		uint64_t InvalidPackets = 0;
		float AverageLatencyMs = 0.0f;
	};
}
