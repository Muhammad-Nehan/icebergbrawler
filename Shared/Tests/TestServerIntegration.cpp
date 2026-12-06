#include "../../ServerApp/include/ServerNetwork.h"
#include "../../ServerApp/include/GameSimulation.h"
#include "../../ServerApp/include/MatchManager.h"
#include "../../Source/CN/Serialization/PacketSerializer.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <ws2tcpip.h>

using namespace IceBrawlerServer;
using namespace IceBrawlerNet;

struct FTestClient
{
	SOCKET Tcp = INVALID_SOCKET;
	SOCKET Udp = INVALID_SOCKET;
	uint32_t PlayerId = 0;
	uint32_t TcpSeq = 1;
	uint32_t UdpSeq = 1;
	sockaddr_in ServerUdp{};
	std::vector<uint8_t> TcpBuf;
	bool bSawMatchEnd = false;
	uint32_t MatchWinnerId = 0;
	bool bSawLastLobbyState = false;
	FLobbyStatePayload LastLobbyState{};
	bool bSawSelectAck = false;
	uint8_t LastAckAccepted = 0;
	uint8_t LastAckAnimal = 0;
	uint8_t LastAckLocked = 0;
	bool bSawFinalUdp = false;
	uint8_t LastUdpPhase = 0;
	uint32_t LastUdpMatchId = 0;
	FWorldSnapshotPayload LastUdpSnap{};
	bool bSawWrongMatchUdp = false;
	bool bSawConnectReject = false;
	char RejectReason[128]{};
};

static bool ConnectTestClient(FTestClient& C, uint16_t TcpPort, uint16_t UdpPort, const char* Name)
{
	C.Tcp = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	sockaddr_in Addr{};
	Addr.sin_family = AF_INET;
	Addr.sin_port = htons(TcpPort);
	inet_pton(AF_INET, "127.0.0.1", &Addr.sin_addr);
	if (connect(C.Tcp, reinterpret_cast<sockaddr*>(&Addr), sizeof(Addr)) != 0)
	{
		return false;
	}
	u_long NonBlock = 1;
	ioctlsocket(C.Tcp, FIONBIO, &NonBlock);

	C.Udp = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	ioctlsocket(C.Udp, FIONBIO, &NonBlock);
	C.ServerUdp = Addr;
	C.ServerUdp.sin_port = htons(UdpPort);

	IceBrawlerDSA::TCustomDynamicArray<uint8_t> Buf;
	FPacketSerializer::Serialize(EMessageType::TcpConnectReq, 0, C.TcpSeq++, 0, Name, static_cast<uint16_t>(std::strlen(Name)), Buf);
	send(C.Tcp, reinterpret_cast<const char*>(Buf.RawData()), static_cast<int>(Buf.Size()), 0);
	return true;
}

static void CloseTestClient(FTestClient& C)
{
	if (C.Tcp != INVALID_SOCKET) closesocket(C.Tcp);
	if (C.Udp != INVALID_SOCKET) closesocket(C.Udp);
	C.Tcp = INVALID_SOCKET;
	C.Udp = INVALID_SOCKET;
}

static void SendTcpMsg(FTestClient& C, EMessageType Type, const void* Payload = nullptr, uint16_t Len = 0)
{
	IceBrawlerDSA::TCustomDynamicArray<uint8_t> Buf;
	FPacketSerializer::Serialize(Type, C.PlayerId, C.TcpSeq++, 0, Payload, Len, Buf);
	send(C.Tcp, reinterpret_cast<const char*>(Buf.RawData()), static_cast<int>(Buf.Size()), 0);
}

static void SendUdpInput(FTestClient& C, const FClientInputPayload& In, double TimeSec)
{
	IceBrawlerDSA::TCustomDynamicArray<uint8_t> Buf;
	FPacketSerializer::SerializeStruct(EMessageType::UdpClientInput, C.PlayerId, C.UdpSeq++, static_cast<uint32_t>(TimeSec * 1000.0), In, Buf);
	sendto(C.Udp, reinterpret_cast<const char*>(Buf.RawData()), static_cast<int>(Buf.Size()), 0,
		reinterpret_cast<sockaddr*>(&C.ServerUdp), sizeof(C.ServerUdp));
}

static void DrainClientTcp(FTestClient& C)
{
	uint8_t Temp[2048];
	while (true)
	{
		const int N = recv(C.Tcp, reinterpret_cast<char*>(Temp), sizeof(Temp), 0);
		if (N <= 0) break;
		C.TcpBuf.insert(C.TcpBuf.end(), Temp, Temp + N);
	}

	while (C.TcpBuf.size() >= sizeof(FPacketHeader))
	{
		FPacketHeader H{};
		std::memcpy(&H, C.TcpBuf.data(), sizeof(FPacketHeader));
		if (H.Magic != PACKET_MAGIC || H.PayloadLength > 4096)
		{
			C.TcpBuf.clear();
			break;
		}
		const size_t Total = sizeof(FPacketHeader) + H.PayloadLength;
		if (C.TcpBuf.size() < Total) break;

		const uint8_t* Payload = (H.PayloadLength > 0) ? (C.TcpBuf.data() + sizeof(FPacketHeader)) : nullptr;
		const auto Type = static_cast<EMessageType>(H.MessageType);
		if (Type == EMessageType::TcpConnectAck && H.PayloadLength >= sizeof(uint32_t))
		{
			std::memcpy(&C.PlayerId, Payload, sizeof(uint32_t));
		}
		else if (Type == EMessageType::TcpConnectReject)
		{
			C.bSawConnectReject = true;
			const size_t CopyLen = (Payload != nullptr && H.PayloadLength > 0)
				? (H.PayloadLength < (sizeof(C.RejectReason) - 1) ? H.PayloadLength : (sizeof(C.RejectReason) - 1))
				: 0;
			if (CopyLen > 0)
			{
				std::memcpy(C.RejectReason, Payload, CopyLen);
			}
			C.RejectReason[CopyLen] = '\0';
		}
		else if ((Type == EMessageType::TcpMatchmakingState || Type == EMessageType::TcpLobbyState) &&
			H.PayloadLength == sizeof(FLobbyStatePayload))
		{
			std::memcpy(&C.LastLobbyState, Payload, sizeof(FLobbyStatePayload));
			C.bSawLastLobbyState = true;
		}
		else if (Type == EMessageType::TcpSelectCharacterAck && H.PayloadLength >= 3)
		{
			C.bSawSelectAck = true;
			C.LastAckAccepted = Payload[0];
			C.LastAckAnimal = Payload[1];
			C.LastAckLocked = Payload[2];
		}
		else if (Type == EMessageType::TcpMatchEnd && H.PayloadLength == sizeof(FRoundEndPayload))
		{
			FRoundEndPayload End{};
			std::memcpy(&End, Payload, sizeof(End));
			C.bSawMatchEnd = true;
			C.MatchWinnerId = End.WinnerPlayerId;
		}

		C.TcpBuf.erase(C.TcpBuf.begin(), C.TcpBuf.begin() + Total);
	}
}

static void DrainClientUdp(FTestClient& C)
{
	uint8_t UdpBuf[2048];
	while (true)
	{
		sockaddr_in From{};
		int FromLen = sizeof(From);
		const int N = recvfrom(C.Udp, reinterpret_cast<char*>(UdpBuf), sizeof(UdpBuf), 0,
			reinterpret_cast<sockaddr*>(&From), &FromLen);
		if (N <= 0) break;
		FPacketHeader H{};
		FWorldSnapshotPayload Snap{};
		if (FPacketDeserializer::ExtractPayload(UdpBuf, static_cast<size_t>(N), H, Snap) &&
			static_cast<EMessageType>(H.MessageType) == EMessageType::UdpWorldSnapshot)
		{
			if (C.bSawLastLobbyState && C.LastLobbyState.MatchId != 0 && Snap.MatchId != C.LastLobbyState.MatchId)
			{
				C.bSawWrongMatchUdp = true;
			}
			C.LastUdpMatchId = Snap.MatchId;
			C.LastUdpSnap = Snap;
			C.LastUdpPhase = Snap.MatchPhase;
			if (Snap.MatchPhase == static_cast<uint8_t>(EMatchPhase::FinalResults))
			{
				C.bSawFinalUdp = true;
			}
		}
	}
}

static void StepManager(FServerNetwork& Net, FMatchManager& Manager, double& Time, int Ticks, FTestClient* Clients = nullptr, int NumClients = 0)
{
	for (int t = 0; t < Ticks; ++t)
	{
		Time += 1.0 / 60.0;
		Net.PollNetwork(Time);
		Manager.Tick(1.0f / 60.0f, Time);
		if (Clients != nullptr)
		{
			for (int i = 0; i < NumClients; ++i)
			{
				DrainClientTcp(Clients[i]);
				DrainClientUdp(Clients[i]);
			}
		}
	}
}

static void StepServer(FServerNetwork& Net, FGameSimulation& Sim, double& Time, int Ticks, FTestClient* Clients = nullptr, int NumClients = 0)
{
	for (int t = 0; t < Ticks; ++t)
	{
		Time += 1.0 / 60.0;
		Net.PollNetwork(Time);
		Sim.Tick(1.0f / 60.0f, Time);
		if (Clients != nullptr)
		{
			for (int i = 0; i < NumClients; ++i)
			{
				DrainClientTcp(Clients[i]);
				DrainClientUdp(Clients[i]);
			}
		}
	}
}

int main()
{
	// =========================================================================
	// TEST 1: LAN Discovery, Duplicate Name Rejection, Minimum 3-Player Requirement & Timeout
	// =========================================================================
	{
		FServerNetwork MinNet;
		assert(MinNet.Start(17771, 17772));
		FGameSimulation MinSim(MinNet);
		double T = 0.0;

		// Verify UDP LAN discovery replies with UdpLanDiscoverAck without being connected
		{
			SOCKET DiscUdp = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
			u_long NonBlock = 1;
			ioctlsocket(DiscUdp, FIONBIO, &NonBlock);
			sockaddr_in DiscAddr{};
			DiscAddr.sin_family = AF_INET;
			DiscAddr.sin_port = htons(17772);
			inet_pton(AF_INET, "127.0.0.1", &DiscAddr.sin_addr);

			IceBrawlerDSA::TCustomDynamicArray<uint8_t> ReqBuf;
			FPacketSerializer::Serialize(EMessageType::UdpLanDiscoverReq, 0, 1, 0, nullptr, 0, ReqBuf);
			sendto(DiscUdp, reinterpret_cast<const char*>(ReqBuf.RawData()), static_cast<int>(ReqBuf.Size()), 0,
				reinterpret_cast<sockaddr*>(&DiscAddr), sizeof(DiscAddr));

			StepServer(MinNet, MinSim, T, 5);

			uint8_t AckBuf[256];
			sockaddr_in FromAddr{};
			int FromLen = sizeof(FromAddr);
			const int N = recvfrom(DiscUdp, reinterpret_cast<char*>(AckBuf), sizeof(AckBuf), 0,
				reinterpret_cast<sockaddr*>(&FromAddr), &FromLen);
			assert(N >= static_cast<int>(sizeof(FPacketHeader)));
			FPacketHeader AckHdr{};
			std::memcpy(&AckHdr, AckBuf, sizeof(FPacketHeader));
			assert(AckHdr.Magic == PACKET_MAGIC);
			assert(static_cast<EMessageType>(AckHdr.MessageType) == EMessageType::UdpLanDiscoverAck);
			closesocket(DiscUdp);
		}

		FTestClient TwoClients[2]{};
		assert(ConnectTestClient(TwoClients[0], 17771, 17772, "GlacierOne"));
		StepServer(MinNet, MinSim, T, 15, TwoClients, 1);
		assert(TwoClients[0].PlayerId > 0);
		assert(MinSim.GetMatchPhase() == EMatchPhase::Matchmaking);
		assert(MinNet.GetPlayerList().Size() == 1);

		// Duplicate exact name must be rejected via TcpConnectReject and disconnected
		{
			FTestClient DupExact{};
			assert(ConnectTestClient(DupExact, 17771, 17772, "GlacierOne"));
			StepServer(MinNet, MinSim, T, 15, &DupExact, 1);
			assert(DupExact.bSawConnectReject);
			assert(std::strlen(DupExact.RejectReason) > 0);
			assert(MinNet.FindPlayer(DupExact.PlayerId) == nullptr);
			assert(MinNet.GetPlayerList().Size() == 1);
			CloseTestClient(DupExact);
		}

		// Duplicate case-insensitive name must also be rejected and disconnected
		{
			FTestClient DupCase{};
			assert(ConnectTestClient(DupCase, 17771, 17772, "glacierone"));
			StepServer(MinNet, MinSim, T, 15, &DupCase, 1);
			assert(DupCase.bSawConnectReject);
			assert(std::strlen(DupCase.RejectReason) > 0);
			assert(MinNet.FindPlayer(DupCase.PlayerId) == nullptr);
			assert(MinNet.GetPlayerList().Size() == 1);
			CloseTestClient(DupCase);
		}

		// Unique name connects cleanly
		assert(ConnectTestClient(TwoClients[1], 17771, 17772, "GlacierTwo"));
		StepServer(MinNet, MinSim, T, 15, TwoClients, 2);
		assert(TwoClients[1].PlayerId > 0);
		assert(!TwoClients[1].bSawConnectReject);
		assert(MinNet.GetPlayerList().Size() == 2);

		// Trying to force start with only 2 players in multiplayer must NOT enter Lobby!
		SendTcpMsg(TwoClients[0], EMessageType::TcpForceStart);
		StepServer(MinNet, MinSim, T, 10, TwoClients, 2);
		assert(MinSim.GetMatchPhase() == EMatchPhase::Matchmaking);

		// Advancing 1-minute matchmaking timer past 60s with < 3 players must enter MatchFailed
		StepServer(MinNet, MinSim, T, 61 * 60, TwoClients, 2);
		assert(MinSim.GetMatchPhase() == EMatchPhase::MatchFailed);

		CloseTestClient(TwoClients[0]);
		CloseTestClient(TwoClients[1]);
		MinNet.Stop();
	}

	// =========================================================================
	// TEST 2: 3-Player Full Matchmaking -> Preview vs Lock -> Ice/Combat Physics -> All 3 Rounds -> Victory
	// =========================================================================
	{
		FServerNetwork Net;
		assert(Net.Start(17777, 17778));
		FGameSimulation Sim(Net);

		FTestClient Clients[3]{};
		const char* Names[3] = {"Alpha", "Bravo", "Charlie"};
		for (int i = 0; i < 3; ++i)
		{
			assert(ConnectTestClient(Clients[i], 17777, 17778, Names[i]));
		}

		double Time = 0.0;
		StepServer(Net, Sim, Time, 20, Clients, 3);
		for (int i = 0; i < 3; ++i) assert(Clients[i].PlayerId > 0);
		assert(Net.GetPlayerList().Size() == 3);
		assert(Sim.GetMatchPhase() == EMatchPhase::Matchmaking);

		// With 3 players connected, waiting out the 1-minute matchmaking timer enters Lobby automatically
		StepServer(Net, Sim, Time, 61 * 60, Clients, 3);
		assert(Sim.GetMatchPhase() == EMatchPhase::Lobby);
		assert(Clients[0].bSawLastLobbyState && Clients[0].LastLobbyState.LockedCharactersMask == 0);

		// Previewing (Lock=0) does NOT reserve character or ready up
		uint8_t PreviewPolar[2] = { static_cast<uint8_t>(EAnimalType::PolarBear), 0 };
		SendTcpMsg(Clients[0], EMessageType::TcpSelectCharacterReq, PreviewPolar, 2);
		StepServer(Net, Sim, Time, 5, Clients, 3);
		assert(Clients[0].bSawSelectAck && Clients[0].LastAckAccepted == 1 && Clients[0].LastAckLocked == 0);
		assert(Clients[0].LastLobbyState.LockedCharactersMask == 0);

		// Player 1 can also preview PolarBear while nobody has locked it
		SendTcpMsg(Clients[1], EMessageType::TcpSelectCharacterReq, PreviewPolar, 2);
		StepServer(Net, Sim, Time, 5, Clients, 3);
		assert(Clients[1].bSawSelectAck && Clients[1].LastAckAccepted == 1 && Clients[1].LastAckLocked == 0);

		// Player 0 clicks LOCK (Lock=1) on PolarBear -> reserved & Player 1 cannot lock PolarBear!
		uint8_t LockPolar[2] = { static_cast<uint8_t>(EAnimalType::PolarBear), 1 };
		SendTcpMsg(Clients[0], EMessageType::TcpSelectCharacterReq, LockPolar, 2);
		StepServer(Net, Sim, Time, 5, Clients, 3);
		assert(Clients[0].LastAckAccepted == 1 && Clients[0].LastAckLocked == 1);
		assert((Clients[1].LastLobbyState.LockedCharactersMask & (1 << 1)) != 0);

		SendTcpMsg(Clients[1], EMessageType::TcpSelectCharacterReq, LockPolar, 2);
		StepServer(Net, Sim, Time, 5, Clients, 3);
		assert(Clients[1].LastAckAccepted == 0); // Rejected because PolarBear is locked!

		// Lock Player 1 (ArcticFox) and Player 2 (SnowLeopard) -> all 3 locked -> auto-starts Round 1!
		uint8_t LockFox[2] = { static_cast<uint8_t>(EAnimalType::ArcticFox), 1 };
		uint8_t LockLeopard[2] = { static_cast<uint8_t>(EAnimalType::SnowLeopard), 1 };
		SendTcpMsg(Clients[1], EMessageType::TcpSelectCharacterReq, LockFox, 2);
		SendTcpMsg(Clients[2], EMessageType::TcpSelectCharacterReq, LockLeopard, 2);
		StepServer(Net, Sim, Time, 120, Clients, 3); // ~2 seconds auto-launch after all locked
		assert(Sim.GetMatchPhase() == EMatchPhase::Playing);
		assert(Sim.GetCurrentRound() == 1);

		// Verify open iceberg arena (no invisible perimeter obstacles!) & ice sliding momentum
		FServerPlayer* PA = Net.FindPlayer(Clients[0].PlayerId);
		FServerPlayer* PB = Net.FindPlayer(Clients[1].PlayerId);
		FServerPlayer* PC = Net.FindPlayer(Clients[2].PlayerId);
		assert(PA && PB && PC);

		// Test sliding momentum & open 68-deg / 149-deg surface previously blocked by obstacles
		PA->PosX = 0.0f; PA->PosY = 0.0f; PA->PosZ = 92.0f;
		PA->VelX = 0.0f; PA->VelY = 0.0f; PA->VelZ = 0.0f;
		PB->PosX = -800.0f; PB->PosY = -800.0f;
		PC->PosX = -900.0f; PC->PosY = 0.0f;

		FClientInputPayload Walk68{};
		Walk68.MoveForward = 1.0f;
		Walk68.ControlYawDeg = 68.0f;
		for (int t = 0; t < 36; ++t)
		{
			SendUdpInput(Clients[0], Walk68, Time);
			StepServer(Net, Sim, Time, 1, Clients, 3);
		}
		// Release input and verify smooth ice glide persists after 0.25s
		FClientInputPayload ReleaseIn{};
		ReleaseIn.ControlYawDeg = 68.0f;
		for (int t = 0; t < 15; ++t)
		{
			SendUdpInput(Clients[0], ReleaseIn, Time);
			StepServer(Net, Sim, Time, 1, Clients, 3);
		}
		const float GlideSpeed = std::hypot(PA->VelX, PA->VelY);
		assert(GlideSpeed > 150.0f);

		// Test combat: Punch (3 HP), Kick (4 HP), and Sprint Collision knockback + low damage (4 HP)
		PA->PosX = 0.0f; PA->PosY = 0.0f; PA->PosZ = 92.0f; PA->VelX = 0.0f; PA->VelY = 0.0f; PA->YawDeg = 0.0f;
		PA->Stamina = 100.0f; PA->IsExhausted = false; PA->AttackCooldownEnd = 0.0; PA->ActionAnimEnd = 0.0;
		PB->PosX = 110.0f; PB->PosY = 0.0f; PB->PosZ = 92.0f; PB->VelX = 0.0f; PB->VelY = 0.0f; PB->Health = 100;
		PB->DodgeActiveEnd = 0.0; PB->DefendActiveEnd = 0.0; PB->KnockdownEnd = 0.0;

		FClientInputPayload PunchIn{};
		PunchIn.ControlYawDeg = 0.0f;
		PunchIn.Buttons = BTN_Punch;
		SendUdpInput(Clients[0], PunchIn, Time);
		StepServer(Net, Sim, Time, 2, Clients, 3);
		assert(PB->Health == 97); // 3 HP punch
		assert(PB->VelX > 350.0f);

		// Kick test (4 HP)
		PA->AttackCooldownEnd = 0.0; PA->ActionAnimEnd = 0.0;
		PB->PosX = 115.0f; PB->PosY = 0.0f; PB->PosZ = 92.0f; PB->VelX = 0.0f; PB->VelY = 0.0f;
		FClientInputPayload KickIn{};
		KickIn.ControlYawDeg = 0.0f;
		KickIn.Buttons = BTN_Kick;
		SendUdpInput(Clients[0], KickIn, Time);
		StepServer(Net, Sim, Time, 2, Clients, 3);
		assert(PB->Health == 93); // 4 HP kick
		assert(PB->VelX > 500.0f);

		// Sprint Collision test (strong shove + 4 HP)
		PA->PosX = 0.0f; PA->PosY = 0.0f; PA->PosZ = 92.0f; PA->VelX = 760.0f; PA->VelY = 0.0f;
		PA->ActionState = EActionState::Sprint; PA->SprintChargeCooldownEnd = 0.0;
		PB->PosX = 78.0f; PB->PosY = 0.0f; PB->PosZ = 92.0f; PB->VelX = 0.0f; PB->VelY = 0.0f;
		PB->KnockdownEnd = 0.0; PB->HitstunEnd = 0.0;
		StepServer(Net, Sim, Time, 1, Clients, 3);
		assert(PB->Health == 89); // 4 HP sprint collision
		assert(PB->VelX > 550.0f);

		// Re-anchor PB at safe deck position before 8-second Stamina test on PA
		PB->PosX = -500.0f; PB->PosY = -500.0f; PB->PosZ = 92.0f;
		PB->VelX = 0.0f; PB->VelY = 0.0f; PB->VelZ = 0.0f;
		PB->KnockdownEnd = 0.0; PB->HitstunEnd = 0.0;

		// Verify Stamina & Exhaustion: sprint until exhausted, verify speed cap & recovery
		PA->PosX = 0.0f; PA->PosY = 0.0f; PA->PosZ = 92.0f; PA->VelX = 0.0f; PA->VelY = 0.0f;
		PA->Stamina = 100.0f; PA->IsExhausted = false; PA->StaminaRegenResumeTime = 0.0;
		for (int t = 0; t < 280; ++t)
		{
			FClientInputPayload SprintLoop{};
			SprintLoop.MoveForward = 1.0f;
			SprintLoop.ControlYawDeg = static_cast<float>((t * 6) % 360);
			SprintLoop.Buttons = BTN_Sprint;
			SendUdpInput(Clients[0], SprintLoop, Time);
			StepServer(Net, Sim, Time, 1, Clients, 3);
			if (PA->IsExhausted) break;
		}
		assert(PA->IsExhausted && PA->Stamina <= 0.01f);
		for (int t = 0; t < 45; ++t)
		{
			FClientInputPayload ExhSprint{};
			ExhSprint.MoveForward = 1.0f;
			ExhSprint.ControlYawDeg = static_cast<float>((t * 6) % 360);
			ExhSprint.Buttons = BTN_Sprint;
			SendUdpInput(Clients[0], ExhSprint, Time);
			StepServer(Net, Sim, Time, 1, Clients, 3);
		}
		assert(PA->ActionState != EActionState::Sprint);
		for (int t = 0; t < 160; ++t)
		{
			FClientInputPayload IdleIn{};
			SendUdpInput(Clients[0], IdleIn, Time);
			StepServer(Net, Sim, Time, 1, Clients, 3);
		}
		assert(!PA->IsExhausted && PA->Stamina >= 30.0f);

		// Play through ALL 3 ROUNDS to verify elimination sinking, round transitions, and Round 3 -> FinalResults victory!
		for (int RoundIdx = 1; RoundIdx <= TOTAL_ROUNDS; ++RoundIdx)
		{
			assert(Sim.GetMatchPhase() == EMatchPhase::Playing);
			assert(Sim.GetCurrentRound() == RoundIdx);

			PA = Net.FindPlayer(Clients[0].PlayerId);
			PB = Net.FindPlayer(Clients[1].PlayerId);
			PC = Net.FindPlayer(Clients[2].PlayerId);
			assert(PA && PB && PC);
			assert(!PA->IsEliminated && !PB->IsEliminated && !PC->IsEliminated);
			if (RoundIdx > 1)
			{
				assert(PA->Health == 100 && PB->Health == 100 && PC->Health == 100);
			}
			assert(std::fabs(PA->PosZ - 92.0f) < 1.0f);

			// Client 0 holds steady at center; Client 1 & Client 2 sprint straight off exposed iceberg rim!
			PA->PosX = 0.0f; PA->PosY = 0.0f; PA->PosZ = 92.0f; PA->VelX = 0.0f; PA->VelY = 0.0f;
			PB->PosX = 1260.0f; PB->PosY = 0.0f; PB->PosZ = 92.0f;
			PC->PosX = -1260.0f; PC->PosY = 0.0f; PC->PosZ = 92.0f;

			for (int t = 0; t < 240 && Sim.GetMatchPhase() == EMatchPhase::Playing; ++t)
			{
				FClientInputPayload InHold{};
				SendUdpInput(Clients[0], InHold, Time);

				FClientInputPayload RunEast{};
				RunEast.MoveForward = 1.0f;
				RunEast.ControlYawDeg = 0.0f;
				RunEast.Buttons = BTN_Sprint;
				SendUdpInput(Clients[1], RunEast, Time);

				FClientInputPayload RunWest{};
				RunWest.MoveForward = 1.0f;
				RunWest.ControlYawDeg = 180.0f;
				RunWest.Buttons = BTN_Sprint;
				SendUdpInput(Clients[2], RunWest, Time);

				StepServer(Net, Sim, Time, 1, Clients, 3);
			}

			assert(PB->IsEliminated && PC->IsEliminated && !PA->IsEliminated);
			assert(PB->PosZ < -120.0f && PC->PosZ < -120.0f);

			if (RoundIdx < TOTAL_ROUNDS)
			{
				assert(Sim.GetMatchPhase() == EMatchPhase::RoundResults);
				// Advance 2s inside RoundResults and verify eliminated players sink deep underwater (never hang)
				StepServer(Net, Sim, Time, 2 * 60, Clients, 3);
				assert(Sim.GetMatchPhase() == EMatchPhase::RoundResults);
				assert(PB->PosZ <= -260.0f && PC->PosZ <= -260.0f);
				// Advance remaining 5s through intermission into next round
				StepServer(Net, Sim, Time, 5 * 60, Clients, 3);
				assert(Sim.GetMatchPhase() == EMatchPhase::Playing);
				assert(Sim.GetCurrentRound() == RoundIdx + 1);
			}
			else
			{
				// Round 3 MUST immediately reach FinalResults and deliver TcpMatchEnd + FinalResults UDP snapshots!
				assert(Sim.GetMatchPhase() == EMatchPhase::FinalResults);
				StepServer(Net, Sim, Time, 2 * 60, Clients, 3); // Let FinalResults UDP snapshots flush & sink finish
				assert(PB->PosZ <= -260.0f && PC->PosZ <= -260.0f);
				for (int i = 0; i < 3; ++i)
				{
					assert(Clients[i].bSawMatchEnd);
					assert(Clients[i].MatchWinnerId == Clients[0].PlayerId);
				}

				// Verify UDP world snapshot reports FinalResults (not stale Playing!)
				assert(Clients[0].bSawFinalUdp);
				assert(Clients[0].LastUdpPhase == static_cast<uint8_t>(EMatchPhase::FinalResults));
			}
		}

		for (int i = 0; i < 3; ++i) CloseTestClient(Clients[i]);
		Net.Stop();
	}

	// =========================================================================
	// TEST 3: Solo Practice Mode (TcpStartSoloPractice) Still Works Without Timer
	// =========================================================================
	{
		FServerNetwork SoloNet;
		assert(SoloNet.Start(17779, 17780));
		FGameSimulation SoloSim(SoloNet);
		FTestClient SoloClient{};
		assert(ConnectTestClient(SoloClient, 17779, 17780, "SoloTester"));

		double STime = 0.0;
		StepServer(SoloNet, SoloSim, STime, 10, &SoloClient, 1);
		assert(SoloClient.PlayerId > 0);

		SendTcpMsg(SoloClient, EMessageType::TcpStartSoloPractice);
		StepServer(SoloNet, SoloSim, STime, 5, &SoloClient, 1);
		assert(SoloSim.GetMatchPhase() == EMatchPhase::Lobby);

		uint8_t LockLeopard[2] = { static_cast<uint8_t>(EAnimalType::SnowLeopard), 1 };
		SendTcpMsg(SoloClient, EMessageType::TcpSelectCharacterReq, LockLeopard, 2);
		SendTcpMsg(SoloClient, EMessageType::TcpForceStart);
		StepServer(SoloNet, SoloSim, STime, 5, &SoloClient, 1);
		assert(SoloSim.GetMatchPhase() == EMatchPhase::Playing);

		const float SoloTimerStart = SoloSim.GetPhaseRemainingSec();
		StepServer(SoloNet, SoloSim, STime, 180, &SoloClient, 1);
		assert(SoloSim.GetMatchPhase() == EMatchPhase::Playing);
		assert(std::fabs(SoloSim.GetPhaseRemainingSec() - SoloTimerStart) < 0.01f);

		CloseTestClient(SoloClient);
		SoloNet.Stop();
	}

	// =========================================================================
	// TEST 4: Simultaneous Isolated Solo Servers (Same Name "Player", No LAN Discovery)
	// =========================================================================
	{
		FServerNetwork SoloNetA;
		FServerNetwork SoloNetB;
		SoloNetA.SetAllowLanDiscovery(false);
		SoloNetB.SetAllowLanDiscovery(false);
		assert(SoloNetA.Start(17781, 17782));
		assert(SoloNetB.Start(17783, 17784));
		FGameSimulation SoloSimA(SoloNetA);
		FGameSimulation SoloSimB(SoloNetB);

		// Headless solo server must NOT reply to UdpLanDiscoverReq
		{
			SOCKET Probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
			u_long NB = 1;
			ioctlsocket(Probe, FIONBIO, &NB);
			sockaddr_in AddrA{};
			AddrA.sin_family = AF_INET;
			AddrA.sin_port = htons(17782);
			inet_pton(AF_INET, "127.0.0.1", &AddrA.sin_addr);
			IceBrawlerDSA::TCustomDynamicArray<uint8_t> Req;
			FPacketSerializer::Serialize(EMessageType::UdpLanDiscoverReq, 0, 1, 0, nullptr, 0, Req);
			sendto(Probe, reinterpret_cast<const char*>(Req.RawData()), static_cast<int>(Req.Size()), 0,
				reinterpret_cast<sockaddr*>(&AddrA), sizeof(AddrA));
			double DummyT = 0.0;
			StepServer(SoloNetA, SoloSimA, DummyT, 5);
			uint8_t Ack[64];
			sockaddr_in From{};
			int FromLen = sizeof(From);
			const int Got = recvfrom(Probe, reinterpret_cast<char*>(Ack), sizeof(Ack), 0,
				reinterpret_cast<sockaddr*>(&From), &FromLen);
			assert(Got <= 0);
			closesocket(Probe);
		}

		FTestClient ClientA{};
		FTestClient ClientB{};
		assert(ConnectTestClient(ClientA, 17781, 17782, "Player"));
		assert(ConnectTestClient(ClientB, 17783, 17784, "Player"));
		double TA = 0.0;
		double TB = 0.0;
		StepServer(SoloNetA, SoloSimA, TA, 10, &ClientA, 1);
		StepServer(SoloNetB, SoloSimB, TB, 10, &ClientB, 1);
		assert(ClientA.PlayerId > 0 && !ClientA.bSawConnectReject);
		assert(ClientB.PlayerId > 0 && !ClientB.bSawConnectReject);

		SendTcpMsg(ClientA, EMessageType::TcpStartSoloPractice);
		SendTcpMsg(ClientB, EMessageType::TcpStartSoloPractice);
		StepServer(SoloNetA, SoloSimA, TA, 5, &ClientA, 1);
		StepServer(SoloNetB, SoloSimB, TB, 5, &ClientB, 1);
		assert(SoloSimA.GetMatchPhase() == EMatchPhase::Lobby);
		assert(SoloSimB.GetMatchPhase() == EMatchPhase::Lobby);

		CloseTestClient(ClientA);
		CloseTestClient(ClientB);
		SoloNetA.Stop();
		SoloNetB.Stop();
	}

	// =========================================================================
	// TEST 5: Multi-Match Manager (Concurrent Matches, Full Isolation, 5-Match Cap & Reclamation)
	// =========================================================================
	{
		FServerNetwork MultiNet;
		assert(MultiNet.Start(17785, 17786));
		FMatchManager Manager(MultiNet);
		double MT = 0.0;

		// 1) Group 1 (3 players) joins and enters Lobby for Match #1
		FTestClient G1[3]{};
		assert(ConnectTestClient(G1[0], 17785, 17786, "Alpha"));
		assert(ConnectTestClient(G1[1], 17785, 17786, "Bravo"));
		assert(ConnectTestClient(G1[2], 17785, 17786, "Charlie"));
		StepManager(MultiNet, Manager, MT, 15, G1, 3);
		assert(Manager.GetActiveMatchCount() == 1);
		for (int i = 0; i < 3; ++i)
		{
			assert(G1[i].bSawLastLobbyState);
			assert(G1[i].LastLobbyState.MatchId == 1);
			assert(G1[i].LastLobbyState.PlayerCount == 3);
		}

		// Duplicate name inside the SAME open match must still be rejected
		{
			FTestClient DupSameMatch{};
			assert(ConnectTestClient(DupSameMatch, 17785, 17786, "Alpha"));
			StepManager(MultiNet, Manager, MT, 10, &DupSameMatch, 1);
			assert(DupSameMatch.bSawConnectReject);
			assert(std::strstr(DupSameMatch.RejectReason, "already in use") != nullptr);
			CloseTestClient(DupSameMatch);
		}

		// Advance 61s so Group 1 enters Lobby #1 (no longer accepting new LAN applicants)
		StepManager(MultiNet, Manager, MT, 61 * 60, G1, 3);
		const FGameSimulation* Sim1 = Manager.GetMatchById(1);
		assert(Sim1 != nullptr && Sim1->GetMatchPhase() == EMatchPhase::Lobby);

		// 2) Group 2 (3 players, even reusing names "Alpha"/"Bravo"/"Charlie") joins WHILE Match #1 is in Lobby -> gets Match #2!
		FTestClient G2[3]{};
		assert(ConnectTestClient(G2[0], 17785, 17786, "Alpha"));
		assert(ConnectTestClient(G2[1], 17785, 17786, "Delta"));
		assert(ConnectTestClient(G2[2], 17785, 17786, "Echo"));
		StepManager(MultiNet, Manager, MT, 15, G1, 3);
		for (int i = 0; i < 3; ++i)
		{
			DrainClientTcp(G2[i]);
			DrainClientUdp(G2[i]);
			assert(!G2[i].bSawConnectReject);
			assert(G2[i].bSawLastLobbyState);
			assert(G2[i].LastLobbyState.MatchId == 2);
			assert(G2[i].LastLobbyState.PlayerCount == 3);
		}
		assert(Manager.GetActiveMatchCount() == 2);

		// Lock characters in Match #1 (PolarBear, GrizzlyBear, ArcticWolf) and start Match #1
		uint8_t L1[2] = { static_cast<uint8_t>(EAnimalType::PolarBear), 1 };
		uint8_t L2[2] = { static_cast<uint8_t>(EAnimalType::GrizzlyBear), 1 };
		uint8_t L3[2] = { static_cast<uint8_t>(EAnimalType::ArcticWolf), 1 };
		SendTcpMsg(G1[0], EMessageType::TcpSelectCharacterReq, L1, 2);
		SendTcpMsg(G1[1], EMessageType::TcpSelectCharacterReq, L2, 2);
		SendTcpMsg(G1[2], EMessageType::TcpSelectCharacterReq, L3, 2);
		for (int t = 0; t < 15; ++t)
		{
			StepManager(MultiNet, Manager, MT, 1, G1, 3);
			for (int i = 0; i < 3; ++i) { DrainClientTcp(G2[i]); DrainClientUdp(G2[i]); }
		}
		SendTcpMsg(G1[0], EMessageType::TcpForceStart);
		StepManager(MultiNet, Manager, MT, 10, G1, 3);
		assert(Sim1->GetMatchPhase() == EMatchPhase::Playing);

		// Advance Group 2 into Lobby #2, lock PolarBear AGAIN (independent per match!), and start Match #2
		for (int t = 0; t < 61 * 60; ++t)
		{
			StepManager(MultiNet, Manager, MT, 1, G1, 3);
			for (int i = 0; i < 3; ++i) { DrainClientTcp(G2[i]); DrainClientUdp(G2[i]); }
		}
		const FGameSimulation* Sim2 = Manager.GetMatchById(2);
		assert(Sim2 != nullptr && Sim2->GetMatchPhase() == EMatchPhase::Lobby);
		SendTcpMsg(G2[0], EMessageType::TcpSelectCharacterReq, L1, 2); // PolarBear again in Match #2!
		SendTcpMsg(G2[1], EMessageType::TcpSelectCharacterReq, L2, 2);
		SendTcpMsg(G2[2], EMessageType::TcpSelectCharacterReq, L3, 2);
		for (int t = 0; t < 15; ++t)
		{
			StepManager(MultiNet, Manager, MT, 1, G1, 3);
			for (int i = 0; i < 3; ++i) { DrainClientTcp(G2[i]); DrainClientUdp(G2[i]); }
		}
		assert(G2[0].bSawSelectAck && G2[0].LastAckAccepted == 1);
		SendTcpMsg(G2[0], EMessageType::TcpForceStart);
		for (int t = 0; t < 10; ++t)
		{
			StepManager(MultiNet, Manager, MT, 1, G1, 3);
			for (int i = 0; i < 3; ++i) { DrainClientTcp(G2[i]); DrainClientUdp(G2[i]); }
		}
		assert(Sim2->GetMatchPhase() == EMatchPhase::Playing);

		// Verify UDP & combat isolation: eliminate G1[1] and G1[2] in Match #1 while G2[0..2] stand idle in Match #2
		FServerPlayer* M1_A = MultiNet.FindPlayer(G1[0].PlayerId);
		FServerPlayer* M1_B = MultiNet.FindPlayer(G1[1].PlayerId);
		FServerPlayer* M1_C = MultiNet.FindPlayer(G1[2].PlayerId);
		FServerPlayer* M2_A = MultiNet.FindPlayer(G2[0].PlayerId);
		FServerPlayer* M2_B = MultiNet.FindPlayer(G2[1].PlayerId);
		FServerPlayer* M2_C = MultiNet.FindPlayer(G2[2].PlayerId);
		assert(M1_A && M1_B && M1_C && M2_A && M2_B && M2_C);
		assert(M1_A->MatchId == 1 && M2_A->MatchId == 2);

		// Position M1_A and M2_A at identical coordinates; M1_A punches shouldn't touch M2_A, and M1_B/C run off edge
		M1_A->PosX = 0.0f; M1_A->PosY = 0.0f; M1_A->PosZ = 92.0f; M1_A->YawDeg = 0.0f;
		M2_A->PosX = 80.0f; M2_A->PosY = 0.0f; M2_A->PosZ = 92.0f;
		M1_B->PosX = 1260.0f; M1_B->PosY = 0.0f; M1_B->PosZ = 92.0f;
		M1_C->PosX = -1260.0f; M1_C->PosY = 0.0f; M1_C->PosZ = 92.0f;

		for (int t = 0; t < 180 && Sim1->GetMatchPhase() == EMatchPhase::Playing; ++t)
		{
			FClientInputPayload PunchIn{};
			PunchIn.Buttons = BTN_Punch;
			SendUdpInput(G1[0], PunchIn, MT);

			FClientInputPayload East{}; East.MoveForward = 1.0f; East.ControlYawDeg = 0.0f; East.Buttons = BTN_Sprint;
			SendUdpInput(G1[1], East, MT);
			FClientInputPayload West{}; West.MoveForward = 1.0f; West.ControlYawDeg = 180.0f; West.Buttons = BTN_Sprint;
			SendUdpInput(G1[2], West, MT);

			FClientInputPayload IdleIn{};
			SendUdpInput(G2[0], IdleIn, MT);
			SendUdpInput(G2[1], IdleIn, MT);
			SendUdpInput(G2[2], IdleIn, MT);

			StepManager(MultiNet, Manager, MT, 1, G1, 3);
			for (int i = 0; i < 3; ++i) { DrainClientTcp(G2[i]); DrainClientUdp(G2[i]); }
		}
		// Match #1 transitioned to RoundResults while Match #2 remains untouched in Playing at 100 HP!
		assert(Sim1->GetMatchPhase() == EMatchPhase::RoundResults);
		assert(Sim2->GetMatchPhase() == EMatchPhase::Playing);
		assert(M2_A->Health == 100 && M2_B->Health == 100 && M2_C->Health == 100);
		assert(!M2_A->IsEliminated && !M2_B->IsEliminated && !M2_C->IsEliminated);
		for (int i = 0; i < 3; ++i)
		{
			assert(!G1[i].bSawWrongMatchUdp && G1[i].LastUdpMatchId == 1 && G1[i].LastUdpSnap.PlayerCount == 3);
			assert(!G2[i].bSawWrongMatchUdp && G2[i].LastUdpMatchId == 2 && G2[i].LastUdpSnap.PlayerCount == 3);
			// Verify QuickSort kept snapshot Players[] strictly ascending by PlayerId for O(log n) client Binary Search
			for (uint8_t k = 1; k < G1[i].LastUdpSnap.PlayerCount; ++k)
			{
				assert(G1[i].LastUdpSnap.Players[k - 1].PlayerId < G1[i].LastUdpSnap.Players[k].PlayerId);
			}
			for (uint8_t k = 1; k < G2[i].LastUdpSnap.PlayerCount; ++k)
			{
				assert(G2[i].LastUdpSnap.Players[k - 1].PlayerId < G2[i].LastUdpSnap.Players[k].PlayerId);
			}
		}

		// 3) Fill remaining 3 match slots (Matches #3, #4, #5) -> 5/5 concurrent matches active
		FTestClient G3[3]{}, G4[3]{}, G5[3]{};
		auto StartGroupMatch = [&](FTestClient G[3], uint32_t ExpectedMatchId)
		{
			assert(ConnectTestClient(G[0], 17785, 17786, "P1"));
			assert(ConnectTestClient(G[1], 17785, 17786, "P2"));
			assert(ConnectTestClient(G[2], 17785, 17786, "P3"));
			for (int t = 0; t < 15; ++t)
			{
				StepManager(MultiNet, Manager, MT, 1, G, 3);
			}
			for (int i = 0; i < 3; ++i)
			{
				assert(!G[i].bSawConnectReject);
				assert(G[i].LastLobbyState.MatchId == ExpectedMatchId);
			}
			StepManager(MultiNet, Manager, MT, 61 * 60, G, 3);
			const FGameSimulation* Sim = Manager.GetMatchById(ExpectedMatchId);
			assert(Sim != nullptr && Sim->GetMatchPhase() == EMatchPhase::Lobby);
		};
		StartGroupMatch(G3, 3);
		StartGroupMatch(G4, 4);
		StartGroupMatch(G5, 5);
		assert(Manager.GetActiveMatchCount() == 5);

		// 4) 6th concurrent match attempt MUST receive explicit server capacity rejection without disrupting existing matches
		{
			FTestClient OverflowClient{};
			assert(ConnectTestClient(OverflowClient, 17785, 17786, "OverflowUser"));
			StepManager(MultiNet, Manager, MT, 10, &OverflowClient, 1);
			assert(OverflowClient.bSawConnectReject);
			assert(std::strstr(OverflowClient.RejectReason, "maximum capacity") != nullptr);
			CloseTestClient(OverflowClient);
			assert(Manager.GetActiveMatchCount() == 5);
			assert(Sim2->GetMatchPhase() == EMatchPhase::Playing);
		}

		// 5) Disconnect all players in Match #1 -> slot reclaimed -> new Match #6 accepted cleanly!
		for (int i = 0; i < 3; ++i) CloseTestClient(G1[i]);
		StepManager(MultiNet, Manager, MT, 5);
		assert(Manager.GetActiveMatchCount() == 4);

		FTestClient Match6Player{};
		assert(ConnectTestClient(Match6Player, 17785, 17786, "FreshJoiner"));
		StepManager(MultiNet, Manager, MT, 15, &Match6Player, 1);
		assert(!Match6Player.bSawConnectReject);
		assert(Match6Player.bSawLastLobbyState && Match6Player.LastLobbyState.MatchId == 6);
		assert(Manager.GetActiveMatchCount() == 5);

		CloseTestClient(Match6Player);
		for (int i = 0; i < 3; ++i)
		{
			CloseTestClient(G2[i]);
			CloseTestClient(G3[i]);
			CloseTestClient(G4[i]);
			CloseTestClient(G5[i]);
		}
		StepManager(MultiNet, Manager, MT, 5);
		assert(Manager.GetActiveMatchCount() == 0);
		MultiNet.Stop();
	}

	// =========================================================================
	// TEST 6: Graceful Single-Client TcpDisconnect Leaves Match & Other Matches Running
	// =========================================================================
	{
		FServerNetwork Net6;
		assert(Net6.Start(17787, 17788));
		FMatchManager Mgr6(Net6);
		double T6 = 0.0;

		// Match #1: 4 players
		FTestClient M1[4]{};
		assert(ConnectTestClient(M1[0], 17787, 17788, "One"));
		assert(ConnectTestClient(M1[1], 17787, 17788, "Two"));
		assert(ConnectTestClient(M1[2], 17787, 17788, "Three"));
		assert(ConnectTestClient(M1[3], 17787, 17788, "Four"));
		StepManager(Net6, Mgr6, T6, 15, M1, 4);
		StepManager(Net6, Mgr6, T6, 61 * 60, M1, 4);

		// Lock & start Match #1
		uint8_t Animals1[4] = {
			static_cast<uint8_t>(EAnimalType::PolarBear),
			static_cast<uint8_t>(EAnimalType::GrizzlyBear),
			static_cast<uint8_t>(EAnimalType::ArcticWolf),
			static_cast<uint8_t>(EAnimalType::ArcticFox)
		};
		for (int i = 0; i < 4; ++i)
		{
			uint8_t Req[2] = { Animals1[i], 1 };
			SendTcpMsg(M1[i], EMessageType::TcpSelectCharacterReq, Req, 2);
		}
		StepManager(Net6, Mgr6, T6, 15, M1, 4);
		SendTcpMsg(M1[0], EMessageType::TcpForceStart);
		StepManager(Net6, Mgr6, T6, 10, M1, 4);
		assert(Mgr6.GetMatchById(1) != nullptr && Mgr6.GetMatchById(1)->GetMatchPhase() == EMatchPhase::Playing);

		// Match #2: 3 players
		FTestClient M2[3]{};
		assert(ConnectTestClient(M2[0], 17787, 17788, "A1"));
		assert(ConnectTestClient(M2[1], 17787, 17788, "A2"));
		assert(ConnectTestClient(M2[2], 17787, 17788, "A3"));
		StepManager(Net6, Mgr6, T6, 15, M2, 3);
		StepManager(Net6, Mgr6, T6, 61 * 60, M2, 3);
		for (int i = 0; i < 3; ++i)
		{
			uint8_t Req[2] = { static_cast<uint8_t>(i + 1), 1 };
			SendTcpMsg(M2[i], EMessageType::TcpSelectCharacterReq, Req, 2);
		}
		StepManager(Net6, Mgr6, T6, 15, M2, 3);
		SendTcpMsg(M2[0], EMessageType::TcpForceStart);
		StepManager(Net6, Mgr6, T6, 10, M2, 3);
		assert(Mgr6.GetMatchById(2) != nullptr && Mgr6.GetMatchById(2)->GetMatchPhase() == EMatchPhase::Playing);

		// Register UDP addresses on Match #1 & Match #2 just like real UE clients sending 60Hz input
		{
			FClientInputPayload Idle{};
			for (int i = 0; i < 4; ++i) SendUdpInput(M1[i], Idle, T6);
			for (int i = 0; i < 3; ++i) SendUdpInput(M2[i], Idle, T6);
			StepManager(Net6, Mgr6, T6, 5, M1, 4);
			for (int i = 0; i < 3; ++i) { DrainClientTcp(M2[i]); DrainClientUdp(M2[i]); }
		}

		// One player in Match #1 sends explicit TcpDisconnect & exits
		const uint32_t ExitedId = M1[3].PlayerId;
		SendTcpMsg(M1[3], EMessageType::TcpDisconnect);
		CloseTestClient(M1[3]);
		StepManager(Net6, Mgr6, T6, 15, M1, 3);
		for (int i = 0; i < 3; ++i) { DrainClientTcp(M2[i]); DrainClientUdp(M2[i]); }

		assert(Net6.IsRunning());
		assert(Net6.FindPlayer(ExitedId) == nullptr);
		assert(Net6.GetPlayerList().Size() == 6);
		assert(Mgr6.GetActiveMatchCount() == 2);
		assert(Mgr6.GetMatchById(1)->GetMatchPhase() == EMatchPhase::Playing);
		assert(Mgr6.GetMatchById(1)->GetPlayerCount() == 3);
		assert(Mgr6.GetMatchById(2)->GetMatchPhase() == EMatchPhase::Playing);
		assert(Mgr6.GetMatchById(2)->GetPlayerCount() == 3);
		for (int i = 0; i < 3; ++i)
		{
			assert(M1[i].LastUdpSnap.PlayerCount == 3);
			assert(M2[i].LastUdpSnap.PlayerCount == 3);
		}

		for (int i = 0; i < 3; ++i)
		{
			CloseTestClient(M1[i]);
			CloseTestClient(M2[i]);
		}
		Net6.Stop();
	}

	std::printf("All 3+ Player Matchmaking, Open-Iceberg Physics, 3-Round Victory, Solo & Multi-Match tests PASSED!\n");
	return 0;
}
