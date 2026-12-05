#include "../include/ServerNetwork.h"
#include <ws2tcpip.h>
#include <cstdio>
#include <cstring>

namespace IceBrawlerServer
{
	static uint32_t TimeSecToMs(double TimeSec)
	{
		return static_cast<uint32_t>(TimeSec * 1000.0);
	}

	FServerNetwork::FServerNetwork() = default;

	FServerNetwork::~FServerNetwork()
	{
		Stop();
	}

	bool FServerNetwork::Start(uint16_t TcpPort, uint16_t UdpPort)
	{
		WSADATA WsaData{};
		if (WSAStartup(MAKEWORD(2, 2), &WsaData) != 0)
		{
			return false;
		}
		WsaInitialized = true;

		// TCP Listen Socket
		TcpListenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (TcpListenSocket == INVALID_SOCKET)
		{
			Stop();
			return false;
		}

		u_long NonBlocking = 1;
		ioctlsocket(TcpListenSocket, FIONBIO, &NonBlocking);

		int ReuseAddr = 1;
		setsockopt(TcpListenSocket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&ReuseAddr), sizeof(ReuseAddr));

		sockaddr_in TcpAddr{};
		TcpAddr.sin_family = AF_INET;
		TcpAddr.sin_addr.s_addr = INADDR_ANY;
		TcpAddr.sin_port = htons(TcpPort);

		if (bind(TcpListenSocket, reinterpret_cast<sockaddr*>(&TcpAddr), sizeof(TcpAddr)) == SOCKET_ERROR)
		{
			Stop();
			return false;
		}
		if (listen(TcpListenSocket, SOMAXCONN) == SOCKET_ERROR)
		{
			Stop();
			return false;
		}

		// UDP Socket
		UdpSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		if (UdpSocket == INVALID_SOCKET)
		{
			Stop();
			return false;
		}
		ioctlsocket(UdpSocket, FIONBIO, &NonBlocking);

		sockaddr_in UdpBindAddr{};
		UdpBindAddr.sin_family = AF_INET;
		UdpBindAddr.sin_addr.s_addr = INADDR_ANY;
		UdpBindAddr.sin_port = htons(UdpPort);

		if (bind(UdpSocket, reinterpret_cast<sockaddr*>(&UdpBindAddr), sizeof(UdpBindAddr)) == SOCKET_ERROR)
		{
			Stop();
			return false;
		}

		BoundTcpPort = TcpPort;
		BoundUdpPort = UdpPort;
		ResolveLocalIp();
		Running = true;
		return true;
	}

	void FServerNetwork::Stop()
	{
		Running = false;

		ActivePlayers.ForEach([](FServerPlayer* Player)
		{
			if (Player != nullptr)
			{
				if (Player->TcpSocket != INVALID_SOCKET)
				{
					closesocket(Player->TcpSocket);
				}
				delete Player;
			}
		});
		ActivePlayers.Clear();
		PlayerMap.Clear();
		EventQueue.Clear();

		if (TcpListenSocket != INVALID_SOCKET)
		{
			closesocket(TcpListenSocket);
			TcpListenSocket = INVALID_SOCKET;
		}
		if (UdpSocket != INVALID_SOCKET)
		{
			closesocket(UdpSocket);
			UdpSocket = INVALID_SOCKET;
		}
		if (WsaInitialized)
		{
			WSACleanup();
			WsaInitialized = false;
		}
	}

	void FServerNetwork::ResolveLocalIp()
	{
		char HostName[128]{};
		if (gethostname(HostName, sizeof(HostName)) == 0)
		{
			addrinfo Hints{};
			Hints.ai_family = AF_INET;
			Hints.ai_socktype = SOCK_STREAM;
			addrinfo* Result = nullptr;
			if (getaddrinfo(HostName, nullptr, &Hints, &Result) == 0 && Result != nullptr)
			{
				for (addrinfo* Ptr = Result; Ptr != nullptr; Ptr = Ptr->ai_next)
				{
					sockaddr_in* Addr = reinterpret_cast<sockaddr_in*>(Ptr->ai_addr);
					char IpBuf[64]{};
					if (inet_ntop(AF_INET, &Addr->sin_addr, IpBuf, sizeof(IpBuf)) != nullptr)
					{
						if (std::strcmp(IpBuf, "127.0.0.1") != 0)
						{
							std::snprintf(LocalIp, sizeof(LocalIp), "%s", IpBuf);
							break;
						}
					}
				}
				freeaddrinfo(Result);
			}
		}
	}

	void FServerNetwork::PollNetwork(double CurrentTimeSec)
	{
		if (!Running)
		{
			return;
		}
		AcceptNewTcpClients(CurrentTimeSec);
		ReadTcpClients(CurrentTimeSec);
		ReadUdpSocket(CurrentTimeSec);
	}

	void FServerNetwork::AcceptNewTcpClients(double CurrentTimeSec)
	{
		while (true)
		{
			sockaddr_in ClientAddr{};
			int AddrLen = sizeof(ClientAddr);
			SOCKET ClientSock = accept(TcpListenSocket, reinterpret_cast<sockaddr*>(&ClientAddr), &AddrLen);
			if (ClientSock == INVALID_SOCKET)
			{
				break;
			}

			if (ActivePlayers.Size() >= static_cast<size_t>(IceBrawlerNet::MAX_PLAYERS))
			{
				closesocket(ClientSock);
				continue;
			}

			u_long NonBlocking = 1;
			ioctlsocket(ClientSock, FIONBIO, &NonBlocking);

			FServerPlayer* NewPlayer = new FServerPlayer();
			NewPlayer->PlayerId = NextPlayerId++;
			NewPlayer->TcpSocket = ClientSock;
			NewPlayer->LastHeartbeatTime = CurrentTimeSec;
			std::snprintf(NewPlayer->PlayerName, sizeof(NewPlayer->PlayerName), "Player_%u", NewPlayer->PlayerId);

			PlayerMap.Insert(NewPlayer->PlayerId, NewPlayer);
			ActivePlayers.PushBack(NewPlayer);

			// Immediately send ConnectAck with assigned PlayerId
			uint32_t AssignedId = NewPlayer->PlayerId;
			SendTcpToPlayer(AssignedId, IceBrawlerNet::EMessageType::TcpConnectAck, &AssignedId, sizeof(AssignedId));
		}
	}

	void FServerNetwork::ReadTcpClients(double CurrentTimeSec)
	{
		IceBrawlerDSA::TCustomDynamicArray<uint32_t> ToDisconnect;

		ActivePlayers.ForEach([&](FServerPlayer* Player)
		{
			if (Player == nullptr || Player->TcpSocket == INVALID_SOCKET)
			{
				return;
			}

			uint8_t TempBuf[2048];
			while (true)
			{
				const int BytesRead = recv(Player->TcpSocket, reinterpret_cast<char*>(TempBuf), sizeof(TempBuf), 0);
				if (BytesRead > 0)
				{
					Stats.BytesReceived += static_cast<uint64_t>(BytesRead);
					Player->LastHeartbeatTime = CurrentTimeSec;
					for (int i = 0; i < BytesRead; ++i)
					{
						Player->TcpRecvBuffer.PushBack(TempBuf[i]);
					}
				}
				else if (BytesRead == 0)
				{
					ToDisconnect.PushBack(Player->PlayerId);
					break;
				}
				else
				{
					const int Err = WSAGetLastError();
					if (Err != WSAEWOULDBLOCK)
					{
						ToDisconnect.PushBack(Player->PlayerId);
					}
					break;
				}
			}

			// Extract complete framed packets from TcpRecvBuffer
			while (Player->TcpRecvBuffer.Size() >= sizeof(IceBrawlerNet::FPacketHeader))
			{
				IceBrawlerNet::FPacketHeader Header{};
				std::memcpy(&Header, Player->TcpRecvBuffer.RawData(), sizeof(IceBrawlerNet::FPacketHeader));

				if (Header.Magic != IceBrawlerNet::PACKET_MAGIC || Header.PayloadLength > 4096)
				{
					Stats.InvalidPackets++;
					Player->TcpRecvBuffer.Clear();
					break;
				}

				const size_t TotalPacketSize = sizeof(IceBrawlerNet::FPacketHeader) + Header.PayloadLength;
				if (Player->TcpRecvBuffer.Size() < TotalPacketSize)
				{
					break;
				}

				Stats.PacketsReceived++;
				FIncomingNetEvent Ev{};
				Ev.IsTcp = true;
				Ev.PlayerId = Player->PlayerId;
				Ev.Header = Header;
				for (size_t i = 0; i < Header.PayloadLength; ++i)
				{
					Ev.RawPayload.PushBack(Player->TcpRecvBuffer[sizeof(IceBrawlerNet::FPacketHeader) + i]);
				}
				EventQueue.Enqueue(std::move(Ev));

				// Remove consumed bytes
				for (size_t i = 0; i < TotalPacketSize; ++i)
				{
					Player->TcpRecvBuffer.RemoveAt(0);
				}
			}
		});

		for (size_t i = 0; i < ToDisconnect.Size(); ++i)
		{
			DisconnectPlayer(ToDisconnect[i]);
		}
	}

	void FServerNetwork::ReadUdpSocket(double CurrentTimeSec)
	{
		uint8_t RecvBuf[2048];
		while (true)
		{
			sockaddr_in SenderAddr{};
			int AddrLen = sizeof(SenderAddr);
			const int BytesRead = recvfrom(
				UdpSocket,
				reinterpret_cast<char*>(RecvBuf),
				sizeof(RecvBuf),
				0,
				reinterpret_cast<sockaddr*>(&SenderAddr),
				&AddrLen);

			if (BytesRead <= 0)
			{
				break;
			}

			Stats.BytesReceived += static_cast<uint64_t>(BytesRead);

			IceBrawlerNet::FPacketHeader Header{};
			if (!IceBrawlerNet::FPacketDeserializer::ValidateHeader(RecvBuf, static_cast<size_t>(BytesRead), Header))
			{
				Stats.InvalidPackets++;
				continue;
			}

			if (bAllowLanDiscovery &&
				static_cast<IceBrawlerNet::EMessageType>(Header.MessageType) == IceBrawlerNet::EMessageType::UdpLanDiscoverReq)
			{
				IceBrawlerDSA::TCustomDynamicArray<uint8_t> AckBuf;
				if (IceBrawlerNet::FPacketSerializer::Serialize(
						IceBrawlerNet::EMessageType::UdpLanDiscoverAck,
						0,
						ServerSeqCounter++,
						0,
						nullptr,
						0,
						AckBuf))
				{
					const int Sent = sendto(
						UdpSocket,
						reinterpret_cast<const char*>(AckBuf.RawData()),
						static_cast<int>(AckBuf.Size()),
						0,
						reinterpret_cast<const sockaddr*>(&SenderAddr),
						sizeof(SenderAddr));
					if (Sent > 0)
					{
						Stats.PacketsSent++;
						Stats.BytesSent += static_cast<uint64_t>(Sent);
					}
				}
				continue;
			}

			FServerPlayer* Player = FindPlayer(Header.PlayerId);
			if (Player == nullptr)
			{
				continue;
			}

			Player->UdpAddr = SenderAddr;
			Player->HasUdpAddr = true;
			Player->LastHeartbeatTime = CurrentTimeSec;

			// Reject duplicate / out-of-order UDP input packets
			if (Header.SequenceNumber <= Player->LastUdpInputSeq)
			{
				Stats.OutOfOrderPackets++;
				continue;
			}
			if (Player->LastUdpInputSeq > 0 && Header.SequenceNumber > Player->LastUdpInputSeq + 1)
			{
				Stats.DroppedPackets += static_cast<uint64_t>(Header.SequenceNumber - Player->LastUdpInputSeq - 1);
			}
			Player->LastUdpInputSeq = Header.SequenceNumber;
			Stats.PacketsReceived++;

			FIncomingNetEvent Ev{};
			Ev.IsTcp = false;
			Ev.PlayerId = Header.PlayerId;
			Ev.Header = Header;
			Ev.SenderUdpAddr = SenderAddr;
			for (size_t i = 0; i < Header.PayloadLength; ++i)
			{
				Ev.RawPayload.PushBack(RecvBuf[sizeof(IceBrawlerNet::FPacketHeader) + i]);
			}
			EventQueue.Enqueue(std::move(Ev));
		}
	}

	bool FServerNetwork::PopEvent(FIncomingNetEvent& OutEvent)
	{
		return EventQueue.Dequeue(OutEvent);
	}

	FServerPlayer* FServerNetwork::FindPlayer(uint32_t PlayerId)
	{
		FServerPlayer** Found = PlayerMap.Find(PlayerId);
		return (Found != nullptr) ? *Found : nullptr;
	}

	bool FServerNetwork::SendRawTcp(SOCKET Sock, const uint8_t* Data, size_t Len)
	{
		if (Sock == INVALID_SOCKET || Data == nullptr || Len == 0)
		{
			return false;
		}
		size_t TotalSent = 0;
		while (TotalSent < Len)
		{
			const int Sent = send(Sock, reinterpret_cast<const char*>(Data + TotalSent), static_cast<int>(Len - TotalSent), 0);
			if (Sent == SOCKET_ERROR)
			{
				const int Err = WSAGetLastError();
				if (Err == WSAEWOULDBLOCK)
				{
					continue;
				}
				return false;
			}
			TotalSent += static_cast<size_t>(Sent);
		}
		Stats.PacketsSent++;
		Stats.BytesSent += static_cast<uint64_t>(TotalSent);
		return true;
	}

	bool FServerNetwork::SendTcpToPlayer(uint32_t PlayerId, IceBrawlerNet::EMessageType Type, const void* Payload, uint16_t Length)
	{
		FServerPlayer* Player = FindPlayer(PlayerId);
		if (Player == nullptr || Player->TcpSocket == INVALID_SOCKET)
		{
			return false;
		}
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> Buffer;
		if (!IceBrawlerNet::FPacketSerializer::Serialize(Type, PlayerId, ServerSeqCounter++, 0, Payload, Length, Buffer))
		{
			return false;
		}
		return SendRawTcp(Player->TcpSocket, Buffer.RawData(), Buffer.Size());
	}

	void FServerNetwork::BroadcastTcp(IceBrawlerNet::EMessageType Type, const void* Payload, uint16_t Length)
	{
		ActivePlayers.ForEach([&](FServerPlayer* Player)
		{
			if (Player != nullptr && Player->IsConnected)
			{
				SendTcpToPlayer(Player->PlayerId, Type, Payload, Length);
			}
		});
	}

	void FServerNetwork::BroadcastUdpSnapshot(const IceBrawlerNet::FWorldSnapshotPayload& Snapshot)
	{
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> Buffer;
		const uint32_t NowMs = TimeSecToMs(Snapshot.RemainingTimeSec);
		if (!IceBrawlerNet::FPacketSerializer::SerializeStruct(
				IceBrawlerNet::EMessageType::UdpWorldSnapshot,
				0,
				ServerSeqCounter++,
				NowMs,
				Snapshot,
				Buffer))
		{
			return;
		}

		ActivePlayers.ForEach([&](FServerPlayer* Player)
		{
			if (Player != nullptr && Player->IsConnected && Player->HasUdpAddr)
			{
				const int Sent = sendto(
					UdpSocket,
					reinterpret_cast<const char*>(Buffer.RawData()),
					static_cast<int>(Buffer.Size()),
					0,
					reinterpret_cast<const sockaddr*>(&Player->UdpAddr),
					sizeof(Player->UdpAddr));
				if (Sent > 0)
				{
					Stats.PacketsSent++;
					Stats.BytesSent += static_cast<uint64_t>(Sent);
				}
			}
		});
	}

	void FServerNetwork::DisconnectPlayer(uint32_t PlayerId)
	{
		FServerPlayer* Player = FindPlayer(PlayerId);
		if (Player == nullptr)
		{
			return;
		}

		if (Player->TcpSocket != INVALID_SOCKET)
		{
			closesocket(Player->TcpSocket);
			Player->TcpSocket = INVALID_SOCKET;
		}
		PlayerMap.Remove(PlayerId);
		ActivePlayers.RemoveIf([PlayerId](FServerPlayer* P) { return P != nullptr && P->PlayerId == PlayerId; });
		delete Player;
	}
}
