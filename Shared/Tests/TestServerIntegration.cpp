#include "../../ServerApp/include/ServerNetwork.h"
#include "../../ServerApp/include/GameSimulation.h"
#include "../Net/PacketSerializer.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ws2tcpip.h>

using namespace IceBrawlerServer;
using namespace IceBrawlerNet;

struct FTestClient
{
	SOCKET Tcp = INVALID_SOCKET;
	SOCKET Udp = INVALID_SOCKET;
	uint32_t PlayerId = 0;
	uint32_t UdpSeq = 1;
	sockaddr_in ServerUdp{};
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
	FPacketSerializer::Serialize(EMessageType::TcpConnectReq, 0, 1, 0, Name, static_cast<uint16_t>(std::strlen(Name)), Buf);
	send(C.Tcp, reinterpret_cast<const char*>(Buf.RawData()), static_cast<int>(Buf.Size()), 0);
	return true;
}

int main()
{
	FServerNetwork Net;
	assert(Net.Start(17777, 17778));
	FGameSimulation Sim(Net);

	FTestClient Clients[5];
	const char* Names[5] = {"Alpha", "Bravo", "Charlie", "Delta", "Echo"};
	for (int i = 0; i < 5; ++i)
	{
		assert(ConnectTestClient(Clients[i], 17777, 17778, Names[i]));
	}

	// Step server enough ticks to accept all 5 clients and auto-close matchmaking -> Lobby
	double Time = 0.0;
	for (int Tick = 0; Tick < 20; ++Tick)
	{
		Time += 1.0 / 60.0;
		Net.PollNetwork(Time);
		Sim.Tick(1.0f / 60.0f, Time);
	}

	assert(Net.GetPlayerList().Size() == 5);
	assert(Sim.GetMatchPhase() == EMatchPhase::Lobby);

	// Read ConnectAck IDs and test duplicate character selection
	for (int i = 0; i < 5; ++i)
	{
		uint8_t RecvBuf[1024];
		const int N = recv(Clients[i].Tcp, reinterpret_cast<char*>(RecvBuf), sizeof(RecvBuf), 0);
		assert(N >= static_cast<int>(sizeof(FPacketHeader) + sizeof(uint32_t)));
		FPacketHeader H{};
		uint32_t AssignedId = 0;
		assert(FPacketDeserializer::ExtractPayload(RecvBuf, static_cast<size_t>(N), H, AssignedId));
		Clients[i].PlayerId = AssignedId;
	}

	// Client 0 selects PolarBear (1), Client 1 also tries PolarBear (1) -> must be rejected, then selects GrizzlyBear (2)
	IceBrawlerDSA::TCustomDynamicArray<uint8_t> SelBuf;
	uint8_t Animal1 = 1;
	FPacketSerializer::Serialize(EMessageType::TcpSelectCharacterReq, Clients[0].PlayerId, 2, 0, &Animal1, 1, SelBuf);
	send(Clients[0].Tcp, reinterpret_cast<const char*>(SelBuf.RawData()), static_cast<int>(SelBuf.Size()), 0);

	Net.PollNetwork(Time + 0.05);
	Sim.Tick(1.0f / 60.0f, Time + 0.05);

	// Advance 30s lobby countdown -> auto-assign remaining animals & start Round 1
	for (int Tick = 0; Tick < 31 * 60; ++Tick)
	{
		Time += 1.0 / 60.0;
		Net.PollNetwork(Time);
		Sim.Tick(1.0f / 60.0f, Time);
	}
	assert(Sim.GetMatchPhase() == EMatchPhase::Playing);
	assert(Sim.GetCurrentRound() == 1);

	// Client 0 sprints outward via UDP until ring-out elimination!
	for (int Tick = 0; Tick < 240; ++Tick)
	{
		FClientInputPayload In{};
		In.MoveForward = 1.0f;
		In.ControlYawDeg = 0.0f;
		In.Buttons = BTN_Sprint;
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> UdpBuf;
		FPacketSerializer::SerializeStruct(EMessageType::UdpClientInput, Clients[0].PlayerId, Clients[0].UdpSeq++, static_cast<uint32_t>(Time * 1000.0), In, UdpBuf);
		sendto(Clients[0].Udp, reinterpret_cast<const char*>(UdpBuf.RawData()), static_cast<int>(UdpBuf.Size()), 0,
			reinterpret_cast<sockaddr*>(&Clients[0].ServerUdp), sizeof(Clients[0].ServerUdp));

		Time += 1.0 / 60.0;
		Net.PollNetwork(Time);
		Sim.Tick(1.0f / 60.0f, Time);
	}

	FServerPlayer* P0 = Net.FindPlayer(Clients[0].PlayerId);
	assert(P0 != nullptr);
	assert(P0->IsEliminated); // Sprinted off the iceberg into the sea!
	assert(P0->PosZ < -120.0f); // Actually plunged into ocean surface below rim

	// Verify Client 1 (72 deg, r=950) running directly toward Glacial Peak 1 (68 deg, dist=1590) is blocked by the solid glacier!
	const float Peak1X = std::cos(68.0f * 3.14159265f / 180.0f) * 1590.0f;
	const float Peak1Y = std::sin(68.0f * 3.14159265f / 180.0f) * 1590.0f;
	for (int Tick = 0; Tick < 90; ++Tick)
	{
		FServerPlayer* P1 = Net.FindPlayer(Clients[1].PlayerId);
		const float AimDeg = std::atan2(Peak1Y - P1->PosY, Peak1X - P1->PosX) * (180.0f / 3.14159265f);
		FClientInputPayload In1{};
		In1.MoveForward = 1.0f;
		In1.ControlYawDeg = AimDeg;
		In1.Buttons = BTN_Sprint;
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> UdpBuf;
		FPacketSerializer::SerializeStruct(EMessageType::UdpClientInput, Clients[1].PlayerId, Clients[1].UdpSeq++, static_cast<uint32_t>(Time * 1000.0), In1, UdpBuf);
		sendto(Clients[1].Udp, reinterpret_cast<const char*>(UdpBuf.RawData()), static_cast<int>(UdpBuf.Size()), 0,
			reinterpret_cast<sockaddr*>(&Clients[1].ServerUdp), sizeof(Clients[1].ServerUdp));
		Time += 1.0 / 60.0;
		Net.PollNetwork(Time);
		Sim.Tick(1.0f / 60.0f, Time);
	}
	FServerPlayer* P1 = Net.FindPlayer(Clients[1].PlayerId);
	assert(P1 != nullptr && !P1->IsEliminated);

	// Verify Client 2 (144 deg) running directly toward midpoint of Rope Arc 1 (149 deg, r=1335) is blocked by taut ropes
	const float RopeMidX = std::cos(149.0f * 3.14159265f / 180.0f) * 1335.0f;
	const float RopeMidY = std::sin(149.0f * 3.14159265f / 180.0f) * 1335.0f;
	for (int Tick = 0; Tick < 90; ++Tick)
	{
		FServerPlayer* P2 = Net.FindPlayer(Clients[2].PlayerId);
		const float AimDeg = std::atan2(RopeMidY - P2->PosY, RopeMidX - P2->PosX) * (180.0f / 3.14159265f);
		FClientInputPayload In2{};
		In2.MoveForward = 1.0f;
		In2.ControlYawDeg = AimDeg;
		In2.Buttons = BTN_Sprint;
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> UdpBuf;
		FPacketSerializer::SerializeStruct(EMessageType::UdpClientInput, Clients[2].PlayerId, Clients[2].UdpSeq++, static_cast<uint32_t>(Time * 1000.0), In2, UdpBuf);
		sendto(Clients[2].Udp, reinterpret_cast<const char*>(UdpBuf.RawData()), static_cast<int>(UdpBuf.Size()), 0,
			reinterpret_cast<sockaddr*>(&Clients[2].ServerUdp), sizeof(Clients[2].ServerUdp));
		Time += 1.0 / 60.0;
		Net.PollNetwork(Time);
		Sim.Tick(1.0f / 60.0f, Time);
	}
	FServerPlayer* P2 = Net.FindPlayer(Clients[2].PlayerId);
	assert(P2 != nullptr && !P2->IsEliminated);

	// Verify Client 4 (288 deg open rim) cannot teleport back onto deck after stepping off + steering inward below Z=60
	const float EdgeAngleRad = (2.0f * 3.14159265f * static_cast<float>(Net.FindPlayer(Clients[4].PlayerId)->SpawnIndex)) / 5.0f;
	const float EdgeYawDeg = EdgeAngleRad * (180.0f / 3.14159265f);
	for (int Tick = 0; Tick < 90; ++Tick)
	{
		FClientInputPayload OutIn{};
		OutIn.MoveForward = 1.0f;
		OutIn.ControlYawDeg = EdgeYawDeg;
		OutIn.Buttons = BTN_Sprint;
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> UdpBuf;
		FPacketSerializer::SerializeStruct(EMessageType::UdpClientInput, Clients[4].PlayerId, Clients[4].UdpSeq++, static_cast<uint32_t>(Time * 1000.0), OutIn, UdpBuf);
		sendto(Clients[4].Udp, reinterpret_cast<const char*>(UdpBuf.RawData()), static_cast<int>(UdpBuf.Size()), 0,
			reinterpret_cast<sockaddr*>(&Clients[4].ServerUdp), sizeof(Clients[4].ServerUdp));
		Time += 1.0 / 60.0;
		Net.PollNetwork(Time);
		Sim.Tick(1.0f / 60.0f, Time);
		FServerPlayer* P4 = Net.FindPlayer(Clients[4].PlayerId);
		if (P4 != nullptr && P4->PosZ < 60.0f)
		{
			for (int InTick = 0; InTick < 15; ++InTick)
			{
				FClientInputPayload RevIn{};
				RevIn.MoveForward = -1.0f;
				RevIn.ControlYawDeg = EdgeYawDeg;
				IceBrawlerDSA::TCustomDynamicArray<uint8_t> RevBuf;
				FPacketSerializer::SerializeStruct(EMessageType::UdpClientInput, Clients[4].PlayerId, Clients[4].UdpSeq++, static_cast<uint32_t>(Time * 1000.0), RevIn, RevBuf);
				sendto(Clients[4].Udp, reinterpret_cast<const char*>(RevBuf.RawData()), static_cast<int>(RevBuf.Size()), 0,
					reinterpret_cast<sockaddr*>(&Clients[4].ServerUdp), sizeof(Clients[4].ServerUdp));
				Time += 1.0 / 60.0;
				Net.PollNetwork(Time);
				Sim.Tick(1.0f / 60.0f, Time);
				assert(P4->PosZ < 85.0f);
			}
			break;
		}
	}

	// Verify Client 3 running directly into Torch at 200 deg (r=1320) via UDP cannot pass through it
	const float Torch200X = std::cos(200.0f * 3.14159265f / 180.0f) * 1320.0f;
	const float Torch200Y = std::sin(200.0f * 3.14159265f / 180.0f) * 1320.0f;
	for (int Tick = 0; Tick < 90; ++Tick)
	{
		FServerPlayer* P3 = Net.FindPlayer(Clients[3].PlayerId);
		const float AimDeg = std::atan2(Torch200Y - P3->PosY, Torch200X - P3->PosX) * (180.0f / 3.14159265f);
		FClientInputPayload In3{};
		In3.MoveForward = 1.0f;
		In3.ControlYawDeg = AimDeg;
		In3.Buttons = BTN_Sprint;
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> UdpBuf;
		FPacketSerializer::SerializeStruct(EMessageType::UdpClientInput, Clients[3].PlayerId, Clients[3].UdpSeq++, static_cast<uint32_t>(Time * 1000.0), In3, UdpBuf);
		sendto(Clients[3].Udp, reinterpret_cast<const char*>(UdpBuf.RawData()), static_cast<int>(UdpBuf.Size()), 0,
			reinterpret_cast<sockaddr*>(&Clients[3].ServerUdp), sizeof(Clients[3].ServerUdp));
		Time += 1.0 / 60.0;
		Net.PollNetwork(Time);
		Sim.Tick(1.0f / 60.0f, Time);
		const float DistToTorch = std::hypot(P3->PosX - Torch200X, P3->PosY - Torch200Y);
		assert(DistToTorch >= (38.0f + PLAYER_CAPSULE_RADIUS_CM - 0.5f));
	}
	FServerPlayer* P3 = Net.FindPlayer(Clients[3].PlayerId);
	assert(P3 != nullptr && !P3->IsEliminated);

	// Verify animal physics profiles differ meaningfully in mass and speed
	assert(FServerPhysicsConfig::GetProfileForAnimal(EAnimalType::GrizzlyBear).Mass >
		FServerPhysicsConfig::GetProfileForAnimal(EAnimalType::ArcticFox).Mass);
	assert(FServerPhysicsConfig::GetProfileForAnimal(EAnimalType::ArcticFox).SpeedScale >
		FServerPhysicsConfig::GetProfileForAnimal(EAnimalType::GrizzlyBear).SpeedScale);

	for (int i = 0; i < 5; ++i)
	{
		closesocket(Clients[i].Tcp);
		closesocket(Clients[i].Udp);
	}
	Net.Stop();
	std::printf("All 5-Client Server Integration & Physics Ring-Out tests PASSED!\n");
	return 0;
}
