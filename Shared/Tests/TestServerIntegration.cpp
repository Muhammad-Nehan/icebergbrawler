#include "../../ServerApp/include/ServerNetwork.h"
#include "../../ServerApp/include/GameSimulation.h"
#include "../Net/PacketSerializer.h"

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
			C.LastUdpPhase = Snap.MatchPhase;
			if (Snap.MatchPhase == static_cast<uint8_t>(EMatchPhase::FinalResults))
			{
				C.bSawFinalUdp = true;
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

	std::printf("All 3+ Player Matchmaking, Open-Iceberg Physics, 3-Round Victory & Solo tests PASSED!\n");
	return 0;
}
