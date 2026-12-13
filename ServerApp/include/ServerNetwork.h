#pragma once

#include "ServerPlayer.h"
#include "../../Source/DSA/DataStructures/HashTable/HashMap.h"
#include "../../Source/DSA/DataStructures/LinkedList/DoublyLinkedList.h"
#include "../../Source/DSA/DataStructures/Queue/Queue.h"
#include "../../Source/CN/Serialization/PacketSerializer.h"
#include "../../Source/CN/Monitoring/NetworkMonitor.h"

namespace IceBrawlerServer
{
	struct FIncomingNetEvent
	{
		bool IsTcp = true;
		uint32_t PlayerId = 0;
		IceBrawlerNet::FPacketHeader Header{};
		IceBrawlerDSA::DynamicArray<uint8_t> RawPayload;
		sockaddr_in SenderUdpAddr{};
	};

	class FServerNetwork
	{
	public:
		FServerNetwork();
		~FServerNetwork();

		bool Start(uint16_t TcpPort, uint16_t UdpPort);
		void Stop();
		void PollNetwork(double CurrentTimeSec);

		bool PopEvent(FIncomingNetEvent& OutEvent);
		bool PopDisconnectedMatch(uint32_t& OutMatchId);

		bool SendTcpToPlayer(uint32_t PlayerId, IceBrawlerNet::EMessageType Type, const void* Payload, uint16_t Length);
		void BroadcastTcp(IceBrawlerNet::EMessageType Type, const void* Payload, uint16_t Length);
		void BroadcastUdpSnapshot(const IceBrawlerNet::FWorldSnapshotPayload& Snapshot);
		void BroadcastTcpToMatch(uint32_t MatchId, IceBrawlerNet::EMessageType Type, const void* Payload, uint16_t Length);
		void BroadcastUdpSnapshotToMatch(uint32_t MatchId, const IceBrawlerNet::FWorldSnapshotPayload& Snapshot);

		void DisconnectPlayer(uint32_t PlayerId);

		template <typename Func>
		void ForEachPlayerInMatch(uint32_t MatchId, Func&& Callback) const
		{
			ActivePlayers.ForEach([&](FServerPlayer* Player)
			{
				if (Player != nullptr && Player->MatchId == MatchId)
				{
					Callback(Player);
				}
			});
		}

		int GetPlayerCountInMatch(uint32_t MatchId) const;
		int GetValidatedPlayerCountInMatch(uint32_t MatchId) const;

		IceBrawlerDSA::DoublyLinkedList<FServerPlayer*>& GetPlayerList() { return ActivePlayers; }
		const IceBrawlerDSA::DoublyLinkedList<FServerPlayer*>& GetPlayerList() const { return ActivePlayers; }
		FServerPlayer* FindPlayer(uint32_t PlayerId);
		const IceBrawlerNet::FNetworkStats& GetStats() const { return Monitor.GetStats(); }
		const char* GetLocalIpString() const { return LocalIp; }
		uint16_t GetTcpPort() const { return BoundTcpPort; }
		uint16_t GetUdpPort() const { return BoundUdpPort; }
		bool IsRunning() const { return Running; }
		void SetAllowLanDiscovery(bool bAllow) { bAllowLanDiscovery = bAllow; }

	private:
		void AcceptNewTcpClients(double CurrentTimeSec);
		void ReadTcpClients(double CurrentTimeSec);
		void ReadUdpSocket(double CurrentTimeSec);
		void ResolveLocalIp();
		bool SendRawTcp(SOCKET Sock, const uint8_t* Data, size_t Len);

		SOCKET TcpListenSocket = INVALID_SOCKET;
		SOCKET UdpSocket = INVALID_SOCKET;
		bool Running = false;
		bool WsaInitialized = false;
		bool bAllowLanDiscovery = true;
		uint16_t BoundTcpPort = 0;
		uint16_t BoundUdpPort = 0;
		uint32_t NextPlayerId = 1;
		uint32_t ServerSeqCounter = 1;
		char LocalIp[64] = "127.0.0.1";

		// Custom DSA containers (no STL)
		IceBrawlerDSA::HashMap<uint32_t, FServerPlayer*> PlayerMap;
		IceBrawlerDSA::DoublyLinkedList<FServerPlayer*> ActivePlayers;
		IceBrawlerDSA::Queue<FIncomingNetEvent> EventQueue;
		IceBrawlerDSA::Queue<uint32_t> DisconnectedMatchQueue;
		IceBrawlerDSA::DynamicArray<uint8_t> ReusableTcpSendBuf;
		IceBrawlerDSA::DynamicArray<uint8_t> ReusableUdpSendBuf;

		IceBrawlerNet::FNetworkMonitor Monitor;
	};
}
