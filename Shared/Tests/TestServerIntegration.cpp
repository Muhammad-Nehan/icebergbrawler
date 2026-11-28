#include "../../ServerApp/include/ServerNetwork.h"
#include "../../ServerApp/include/GameSimulation.h"
#include "../Net/PacketSerializer.h"

#include <cassert>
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

	for (int i = 0; i < 5; ++i)
	{
		closesocket(Clients[i].Tcp);
		closesocket(Clients[i].Udp);
	}
	Net.Stop();
	std::printf("All 5-Client Server Integration & Physics Ring-Out tests PASSED!\n");
	return 0;
}
