#include "../include/ServerNetwork.h"
#include "../../Source/CN/TCP/TcpSocketUtils.h"
#include "../../Source/CN/UDP/UdpSocketUtils.h"
#include "../../Source/DSA/DataStructures/LinkedList/SinglyLinkedList.h"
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

		// TCP Listen Socket (non-blocking, SO_REUSEADDR)
		TcpListenSocket = IceBrawlerNet::TcpUtils::CreateListenSocket(TcpPort);
		if (TcpListenSocket == INVALID_SOCKET)
		{
			Stop();
			return false;
		}

		// UDP Socket (non-blocking bound to UdpPort)
		UdpSocket = IceBrawlerNet::UdpUtils::CreateBoundNonBlockingSocket(UdpPort);
		if (UdpSocket == INVALID_SOCKET)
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
				IceBrawlerNet::TcpUtils::CloseSocketSafe(Player->TcpSocket);
				delete Player;
			}
		});
		ActivePlayers.Clear();
		PlayerMap.Clear();
		EventQueue.Clear();
		DisconnectedMatchQueue.Clear();
		Monitor.Reset();

		IceBrawlerNet::TcpUtils::CloseSocketSafe(TcpListenSocket);
		IceBrawlerNet::UdpUtils::CloseSocketSafe(UdpSocket);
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

			// Allow extra socket headroom beyond MAX_SERVER_PLAYERS so applicants over capacity
			// can complete TCP handshake and receive an explicit TcpConnectReject reason.
			if (ActivePlayers.Size() >= static_cast<size_t>(IceBrawlerNet::MAX_SERVER_PLAYERS + 16))
			{
				closesocket(ClientSock);
				continue;
			}

			IceBrawlerNet::TcpUtils::SetNonBlocking(ClientSock);

			FServerPlayer* NewPlayer = new FServerPlayer();
			NewPlayer->PlayerId = NextPlayerId++;
			NewPlayer->TcpSocket = ClientSock;
			NewPlayer->ConnectedTimeSec = CurrentTimeSec;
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
		IceBrawlerDSA::SinglyLinkedList<uint32_t> ToDisconnect;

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
					Monitor.RecordReceivedBytes(static_cast<size_t>(BytesRead));
					Player->LastHeartbeatTime = CurrentTimeSec;
					Player->TcpFramer.AppendBytes(TempBuf, static_cast<size_t>(BytesRead));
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

			// Extract complete framed packets from TcpFramer
			while (true)
			{
				FIncomingNetEvent Ev{};
				const auto Res = Player->TcpFramer.TryPopPacket(Ev.Header, Ev.RawPayload);
				if (Res == IceBrawlerNet::FTcpStreamFramer::EFramePopResult::InvalidStream)
				{
					Monitor.RecordInvalidPacket();
					break;
				}
				if (Res == IceBrawlerNet::FTcpStreamFramer::EFramePopResult::NeedMoreData)
				{
					break;
				}

				Monitor.RecordReceivedPacket();
				Ev.IsTcp = true;
				Ev.PlayerId = Player->PlayerId;
				EventQueue.Enqueue(std::move(Ev));
			}
		});

		uint32_t DiscId = 0;
		while (ToDisconnect.PopFront(DiscId))
		{
			FServerPlayer* Dropped = FindPlayer(DiscId);
			const uint32_t DroppedMatchId = (Dropped != nullptr) ? Dropped->MatchId : 0;
			DisconnectPlayer(DiscId);
			if (DroppedMatchId != 0)
			{
				DisconnectedMatchQueue.Enqueue(DroppedMatchId);
			}
		}
	}

	void FServerNetwork::ReadUdpSocket(double CurrentTimeSec)
	{
		uint8_t RecvBuf[2048];
		while (true)
		{
			sockaddr_in SenderAddr{};
			const int BytesRead = IceBrawlerNet::UdpUtils::ReceiveDatagram(UdpSocket, RecvBuf, sizeof(RecvBuf), SenderAddr);

			if (BytesRead <= 0)
			{
				break;
			}

			Monitor.RecordReceivedBytes(static_cast<size_t>(BytesRead));

			IceBrawlerNet::FPacketHeader Header{};
			if (!IceBrawlerNet::FPacketDeserializer::ValidateHeader(RecvBuf, static_cast<size_t>(BytesRead), Header))
			{
				Monitor.RecordInvalidPacket();
				continue;
			}

			if (bAllowLanDiscovery &&
				static_cast<IceBrawlerNet::EMessageType>(Header.MessageType) == IceBrawlerNet::EMessageType::UdpLanDiscoverReq)
			{
				IceBrawlerDSA::DynamicArray<uint8_t> AckBuf;
				if (IceBrawlerNet::FPacketSerializer::Serialize(
						IceBrawlerNet::EMessageType::UdpLanDiscoverAck,
						0,
						ServerSeqCounter++,
						0,
						nullptr,
						0,
						AckBuf))
				{
					const int Sent = IceBrawlerNet::UdpUtils::SendDatagram(
						UdpSocket,
						AckBuf.RawData(),
						AckBuf.Size(),
						SenderAddr);
					if (Sent > 0)
					{
						Monitor.RecordSent(static_cast<size_t>(Sent));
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

			// Reject duplicate / out-of-order UDP input packets and count sequence gaps
			uint32_t DroppedCount = 0;
			if (Player->UdpInputTracker.Evaluate(Header.SequenceNumber, DroppedCount) ==
				IceBrawlerNet::FUdpSequenceTracker::ESequenceStatus::DuplicateOrOutOfOrder)
			{
				Monitor.RecordOutOfOrder();
				continue;
			}
			if (DroppedCount > 0)
			{
				Monitor.RecordDropped(DroppedCount);
			}
			Monitor.RecordReceivedPacket();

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

	bool FServerNetwork::PopDisconnectedMatch(uint32_t& OutMatchId)
	{
		return DisconnectedMatchQueue.Dequeue(OutMatchId);
	}

	FServerPlayer* FServerNetwork::FindPlayer(uint32_t PlayerId)
	{
		FServerPlayer** Found = PlayerMap.Find(PlayerId);
		return (Found != nullptr) ? *Found : nullptr;
	}

	bool FServerNetwork::SendRawTcp(SOCKET Sock, const uint8_t* Data, size_t Len)
	{
		if (!IceBrawlerNet::TcpUtils::SendAll(Sock, Data, Len))
		{
			return false;
		}
		Monitor.RecordSent(Len);
		return true;
	}

	bool FServerNetwork::SendTcpToPlayer(uint32_t PlayerId, IceBrawlerNet::EMessageType Type, const void* Payload, uint16_t Length)
	{
		FServerPlayer* Player = FindPlayer(PlayerId);
		if (Player == nullptr || Player->TcpSocket == INVALID_SOCKET)
		{
			return false;
		}
		if (!IceBrawlerNet::FPacketSerializer::Serialize(Type, PlayerId, ServerSeqCounter++, 0, Payload, Length, ReusableTcpSendBuf))
		{
			return false;
		}
		return SendRawTcp(Player->TcpSocket, ReusableTcpSendBuf.RawData(), ReusableTcpSendBuf.Size());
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
		const uint32_t NowMs = TimeSecToMs(Snapshot.RemainingTimeSec);
		if (!IceBrawlerNet::FPacketSerializer::SerializeStruct(
				IceBrawlerNet::EMessageType::UdpWorldSnapshot,
				0,
				ServerSeqCounter++,
				NowMs,
				Snapshot,
				ReusableUdpSendBuf))
		{
			return;
		}

		ActivePlayers.ForEach([&](FServerPlayer* Player)
		{
			if (Player != nullptr && Player->IsConnected && Player->HasUdpAddr)
			{
				const int Sent = IceBrawlerNet::UdpUtils::SendDatagram(
					UdpSocket,
					ReusableUdpSendBuf.RawData(),
					ReusableUdpSendBuf.Size(),
					Player->UdpAddr);
				if (Sent > 0)
				{
					Monitor.RecordSent(static_cast<size_t>(Sent));
				}
			}
		});
	}

	void FServerNetwork::BroadcastTcpToMatch(uint32_t MatchId, IceBrawlerNet::EMessageType Type, const void* Payload, uint16_t Length)
	{
		if (MatchId == 0)
		{
			return;
		}
		ActivePlayers.ForEach([&](FServerPlayer* Player)
		{
			if (Player != nullptr && Player->IsConnected && Player->MatchId == MatchId)
			{
				SendTcpToPlayer(Player->PlayerId, Type, Payload, Length);
			}
		});
	}

	void FServerNetwork::BroadcastUdpSnapshotToMatch(uint32_t MatchId, const IceBrawlerNet::FWorldSnapshotPayload& Snapshot)
	{
		if (MatchId == 0)
		{
			return;
		}
		const uint32_t NowMs = TimeSecToMs(Snapshot.RemainingTimeSec);
		if (!IceBrawlerNet::FPacketSerializer::SerializeStruct(
				IceBrawlerNet::EMessageType::UdpWorldSnapshot,
				0,
				ServerSeqCounter++,
				NowMs,
				Snapshot,
				ReusableUdpSendBuf))
		{
			return;
		}

		ActivePlayers.ForEach([&](FServerPlayer* Player)
		{
			if (Player != nullptr && Player->IsConnected && Player->HasUdpAddr && Player->MatchId == MatchId)
			{
				const int Sent = IceBrawlerNet::UdpUtils::SendDatagram(
					UdpSocket,
					ReusableUdpSendBuf.RawData(),
					ReusableUdpSendBuf.Size(),
					Player->UdpAddr);
				if (Sent > 0)
				{
					Monitor.RecordSent(static_cast<size_t>(Sent));
				}
			}
		});
	}

	int FServerNetwork::GetPlayerCountInMatch(uint32_t MatchId) const
	{
		if (MatchId == 0)
		{
			return 0;
		}
		int Count = 0;
		ActivePlayers.ForEach([&](FServerPlayer* Player)
		{
			if (Player != nullptr && Player->MatchId == MatchId)
			{
				++Count;
			}
		});
		return Count;
	}

	int FServerNetwork::GetValidatedPlayerCountInMatch(uint32_t MatchId) const
	{
		if (MatchId == 0)
		{
			return 0;
		}
		int Count = 0;
		ActivePlayers.ForEach([&](FServerPlayer* Player)
		{
			if (Player != nullptr && Player->MatchId == MatchId && Player->NameValidated)
			{
				++Count;
			}
		});
		return Count;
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
