#include "CustomNetSubsystem.h"
#include "Net/PacketSerializer.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#include "Windows/HideWindowsPlatformTypes.h"
#endif

#include <cstring>

struct UCustomNetSubsystem::FPimplSockets
{
#if PLATFORM_WINDOWS
	SOCKET TcpSock = INVALID_SOCKET;
	SOCKET UdpSock = INVALID_SOCKET;
	sockaddr_in ServerUdpAddr{};
	bool bWsaStarted = false;
#endif
};

void UCustomNetSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Sockets = new FPimplSockets();
	StartTimeSec = FPlatformTime::Seconds();

#if PLATFORM_WINDOWS
	WSADATA WsaData{};
	if (WSAStartup(MAKEWORD(2, 2), &WsaData) == 0)
	{
		Sockets->bWsaStarted = true;
	}
#endif
}

void UCustomNetSubsystem::Deinitialize()
{
	DisconnectFromServer();
#if PLATFORM_WINDOWS
	if (Sockets != nullptr && Sockets->bWsaStarted)
	{
		WSACleanup();
		Sockets->bWsaStarted = false;
	}
#endif
	delete Sockets;
	Sockets = nullptr;
	Super::Deinitialize();
}

TStatId UCustomNetSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCustomNetSubsystem, STATGROUP_Tickables);
}

uint32 UCustomNetSubsystem::GetNowMs() const
{
	return static_cast<uint32>((FPlatformTime::Seconds() - StartTimeSec) * 1000.0);
}

bool UCustomNetSubsystem::ConnectToServer(const FString& ServerIp, const FString& PlayerName, int32 TcpPort, int32 UdpPort)
{
	DisconnectFromServer();
	LastErrorMessage.Empty();
	if (Sockets == nullptr)
	{
		LastErrorMessage = TEXT("Networking sockets not initialized.");
		return false;
	}

#if PLATFORM_WINDOWS
	Sockets->TcpSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (Sockets->TcpSock == INVALID_SOCKET)
	{
		LastErrorMessage = TEXT("Failed to create TCP socket.");
		return false;
	}

	sockaddr_in ServerTcpAddr{};
	ServerTcpAddr.sin_family = AF_INET;
	ServerTcpAddr.sin_port = htons(static_cast<uint16>(TcpPort));
	FTCHARToUTF8 IpUtf8(*ServerIp);
	if (inet_pton(AF_INET, IpUtf8.Get(), &ServerTcpAddr.sin_addr) != 1)
	{
		LastErrorMessage = FString::Printf(TEXT("Invalid IP address: %s"), *ServerIp);
		DisconnectFromServer();
		return false;
	}

	// Non-blocking connect with short 400ms timeout so UI never freezes
	u_long NonBlocking = 1;
	ioctlsocket(Sockets->TcpSock, FIONBIO, &NonBlocking);

	const int ConnRes = connect(Sockets->TcpSock, reinterpret_cast<sockaddr*>(&ServerTcpAddr), sizeof(ServerTcpAddr));
	if (ConnRes == SOCKET_ERROR)
	{
		const int Err = WSAGetLastError();
		if (Err != WSAEWOULDBLOCK)
		{
			LastErrorMessage = FString::Printf(TEXT("Cannot reach server at %s:%d (is IcebergServer.exe running?)"), *ServerIp, TcpPort);
			DisconnectFromServer();
			return false;
		}
		fd_set WriteSet{};
		FD_ZERO(&WriteSet);
		FD_SET(Sockets->TcpSock, &WriteSet);
		timeval Tv{};
		Tv.tv_sec = 0;
		Tv.tv_usec = 400000; // 400ms
		const int Sel = select(0, nullptr, &WriteSet, nullptr, &Tv);
		int SoErr = 0;
		int SoLen = sizeof(SoErr);
		getsockopt(Sockets->TcpSock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&SoErr), &SoLen);
		if (Sel <= 0 || SoErr != 0)
		{
			LastErrorMessage = FString::Printf(TEXT("No server responding at %s:%d. Start IcebergServer.exe or click SOLO TEST."), *ServerIp, TcpPort);
			DisconnectFromServer();
			return false;
		}
	}

	Sockets->UdpSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (Sockets->UdpSock == INVALID_SOCKET)
	{
		LastErrorMessage = TEXT("Failed to create UDP socket.");
		DisconnectFromServer();
		return false;
	}
	ioctlsocket(Sockets->UdpSock, FIONBIO, &NonBlocking);

	Sockets->ServerUdpAddr = {};
	Sockets->ServerUdpAddr.sin_family = AF_INET;
	Sockets->ServerUdpAddr.sin_port = htons(static_cast<uint16>(UdpPort));
	Sockets->ServerUdpAddr.sin_addr = ServerTcpAddr.sin_addr;

	bConnected = true;
	LastSnapshotServerTick = 0;
	LatestSnapshotRecvTimeSec = FPlatformTime::Seconds();
	SnapshotHistory.Clear();
	TcpRecvBuffer.Clear();

	FTCHARToUTF8 NameUtf8(*PlayerName);
	const uint16 NameLen = static_cast<uint16>(FMath::Min<int32>(NameUtf8.Length(), 23));
	SendTcpPacket(IceBrawlerNet::EMessageType::TcpConnectReq, NameUtf8.Get(), NameLen);
	return true;
#else
	return false;
#endif
}

bool UCustomNetSubsystem::StartLocalServerAndPlay(const FString& PlayerName)
{
	bAutoForceStartOnAck = true;
	if (ConnectToServer(TEXT("127.0.0.1"), PlayerName))
	{
		return true;
	}

	const FString ServerExe = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("ServerApp/IcebergServer.exe"));
	if (!FPaths::FileExists(ServerExe))
	{
		bAutoForceStartOnAck = false;
		LastErrorMessage = FString::Printf(TEXT("Missing server executable at: %s"), *ServerExe);
		return false;
	}

	FPlatformProcess::CreateProc(*ServerExe, nullptr, true, false, false, nullptr, 0, *FPaths::GetPath(ServerExe), nullptr);

	for (int32 Attempt = 0; Attempt < 8; ++Attempt)
	{
		FPlatformProcess::Sleep(0.15f);
		if (ConnectToServer(TEXT("127.0.0.1"), PlayerName))
		{
			return true;
		}
	}
	bAutoForceStartOnAck = false;
	return false;
}

void UCustomNetSubsystem::DisconnectFromServer()
{
#if PLATFORM_WINDOWS
	if (Sockets != nullptr)
	{
		if (Sockets->TcpSock != INVALID_SOCKET)
		{
			closesocket(Sockets->TcpSock);
			Sockets->TcpSock = INVALID_SOCKET;
		}
		if (Sockets->UdpSock != INVALID_SOCKET)
		{
			closesocket(Sockets->UdpSock);
			Sockets->UdpSock = INVALID_SOCKET;
		}
	}
#endif
	const bool WasConnected = bConnected;
	bConnected = false;
	LocalPlayerId = 0;
	if (WasConnected)
	{
		OnConnectionStatusChanged.Broadcast(false, 0);
	}
}

void UCustomNetSubsystem::Tick(float /*DeltaTime*/)
{
	if (!bConnected)
	{
		return;
	}
	PollTcp();
	PollUdp();

	const double NowSec = FPlatformTime::Seconds();
	if (NowSec - LastPingSentSec >= 1.0 && LocalPlayerId > 0)
	{
		LastPingSentSec = NowSec;
		SendTcpPacket(IceBrawlerNet::EMessageType::TcpPing, nullptr, 0);
	}
}

void UCustomNetSubsystem::PollTcp()
{
#if PLATFORM_WINDOWS
	if (Sockets == nullptr || Sockets->TcpSock == INVALID_SOCKET)
	{
		return;
	}

	uint8 TempBuf[2048];
	while (true)
	{
		const int BytesRead = recv(Sockets->TcpSock, reinterpret_cast<char*>(TempBuf), sizeof(TempBuf), 0);
		if (BytesRead > 0)
		{
			NetStats.BytesReceived += static_cast<uint64_t>(BytesRead);
			for (int i = 0; i < BytesRead; ++i)
			{
				TcpRecvBuffer.PushBack(TempBuf[i]);
			}
		}
		else if (BytesRead == 0)
		{
			DisconnectFromServer();
			return;
		}
		else
		{
			const int Err = WSAGetLastError();
			if (Err != WSAEWOULDBLOCK)
			{
				DisconnectFromServer();
			}
			break;
		}
	}

	while (TcpRecvBuffer.Size() >= sizeof(IceBrawlerNet::FPacketHeader))
	{
		IceBrawlerNet::FPacketHeader Header{};
		std::memcpy(&Header, TcpRecvBuffer.RawData(), sizeof(IceBrawlerNet::FPacketHeader));
		if (Header.Magic != IceBrawlerNet::PACKET_MAGIC || Header.PayloadLength > 4096)
		{
			NetStats.InvalidPackets++;
			TcpRecvBuffer.Clear();
			break;
		}
		const size_t TotalSize = sizeof(IceBrawlerNet::FPacketHeader) + Header.PayloadLength;
		if (TcpRecvBuffer.Size() < TotalSize)
		{
			break;
		}

		NetStats.PacketsReceived++;
		const uint8* PayloadPtr = (Header.PayloadLength > 0) ? (TcpRecvBuffer.RawData() + sizeof(IceBrawlerNet::FPacketHeader)) : nullptr;
		HandleTcpPacket(Header, PayloadPtr, Header.PayloadLength);

		for (size_t i = 0; i < TotalSize; ++i)
		{
			TcpRecvBuffer.RemoveAt(0);
		}
	}
#endif
}

void UCustomNetSubsystem::PollUdp()
{
#if PLATFORM_WINDOWS
	if (Sockets == nullptr || Sockets->UdpSock == INVALID_SOCKET)
	{
		return;
	}

	uint8 RecvBuf[2048];
	while (true)
	{
		sockaddr_in FromAddr{};
		int FromLen = sizeof(FromAddr);
		const int BytesRead = recvfrom(
			Sockets->UdpSock,
			reinterpret_cast<char*>(RecvBuf),
			sizeof(RecvBuf),
			0,
			reinterpret_cast<sockaddr*>(&FromAddr),
			&FromLen);
		if (BytesRead <= 0)
		{
			break;
		}
		NetStats.BytesReceived += static_cast<uint64_t>(BytesRead);

		IceBrawlerNet::FPacketHeader Header{};
		IceBrawlerNet::FWorldSnapshotPayload Snap{};
		if (IceBrawlerNet::FPacketDeserializer::ExtractPayload(RecvBuf, static_cast<size_t>(BytesRead), Header, Snap))
		{
			if (static_cast<IceBrawlerNet::EMessageType>(Header.MessageType) == IceBrawlerNet::EMessageType::UdpWorldSnapshot)
			{
				if (Snap.ServerTick > LastSnapshotServerTick)
				{
					const double NowSec = FPlatformTime::Seconds();
					LastSnapshotServerTick = Snap.ServerTick;
					LatestSnapshotRecvTimeSec = NowSec;
					LatestWorldSnapshot = Snap;
					SnapshotHistory.OverwriteEnqueue({NowSec, Snap});

					CurrentPhase = static_cast<EGameMatchPhase>(Snap.MatchPhase);
					CurrentRound = Snap.CurrentRound;
					RemainingTimeSec = Snap.RemainingTimeSec;
					ActivePlayerCount = Snap.ActivePlayers;
					NetStats.PacketsReceived++;

					// Sync health & score into CachedPlayers
					for (uint8 i = 0; i < Snap.PlayerCount && i < IceBrawlerNet::MAX_PLAYERS; ++i)
					{
						for (FClientPlayerView& View : CachedPlayers)
						{
							if (View.PlayerId == static_cast<int32>(Snap.Players[i].PlayerId))
							{
								View.Health = Snap.Players[i].Health;
								View.TotalScore = Snap.Players[i].TotalScore;
								View.bIsEliminated = (Snap.Players[i].IsEliminated != 0);
								break;
							}
						}
					}
				}
				else
				{
					NetStats.OutOfOrderPackets++;
				}
			}
		}
		else
		{
			NetStats.InvalidPackets++;
		}
	}
#endif
}

void UCustomNetSubsystem::HandleTcpPacket(const IceBrawlerNet::FPacketHeader& Header, const uint8* Payload, uint16 PayloadLen)
{
	const auto Type = static_cast<IceBrawlerNet::EMessageType>(Header.MessageType);
	if (Type == IceBrawlerNet::EMessageType::TcpConnectAck && PayloadLen >= sizeof(uint32))
	{
		std::memcpy(&LocalPlayerId, Payload, sizeof(uint32));
		OnConnectionStatusChanged.Broadcast(true, static_cast<int32>(LocalPlayerId));
		if (bAutoForceStartOnAck)
		{
			bAutoForceStartOnAck = false;
			SendForceStartMatch();
		}
	}
	else if ((Type == IceBrawlerNet::EMessageType::TcpMatchmakingState || Type == IceBrawlerNet::EMessageType::TcpLobbyState) &&
			 PayloadLen == sizeof(IceBrawlerNet::FLobbyStatePayload))
	{
		IceBrawlerNet::FLobbyStatePayload Lobby{};
		std::memcpy(&Lobby, Payload, sizeof(Lobby));
		CurrentPhase = static_cast<EGameMatchPhase>(Lobby.MatchPhase);
		RemainingTimeSec = Lobby.CountdownSec;

		CachedPlayers.Reset();
		for (uint8 i = 0; i < Lobby.PlayerCount && i < IceBrawlerNet::MAX_PLAYERS; ++i)
		{
			FClientPlayerView View;
			View.PlayerId = static_cast<int32>(Lobby.Players[i].PlayerId);
			View.PlayerName = UTF8_TO_TCHAR(Lobby.Players[i].PlayerName);
			View.Animal = static_cast<EAnimalChoice>(Lobby.Players[i].AnimalType);
			View.bIsReady = (Lobby.Players[i].IsReady != 0);
			CachedPlayers.Add(View);
		}
		OnLobbyUpdated.Broadcast(CurrentPhase, RemainingTimeSec, CachedPlayers);
	}
	else if (Type == IceBrawlerNet::EMessageType::TcpRoundStart && PayloadLen >= 1)
	{
		CurrentPhase = EGameMatchPhase::Playing;
		CurrentRound = Payload[0];
		OnRoundStarted.Broadcast(CurrentRound);
	}
	else if (Type == IceBrawlerNet::EMessageType::TcpCombatEvent && PayloadLen == sizeof(IceBrawlerNet::FCombatEventPayload))
	{
		IceBrawlerNet::FCombatEventPayload Ev{};
		std::memcpy(&Ev, Payload, sizeof(Ev));
		OnCombatEventReceived.Broadcast(static_cast<int32>(Ev.AttackerId), static_cast<int32>(Ev.VictimId), Ev.EventKind, Ev.DamageDealt);
	}
	else if (Type == IceBrawlerNet::EMessageType::TcpPlayerEliminated && PayloadLen >= sizeof(uint32))
	{
		uint32 ElimId = 0;
		std::memcpy(&ElimId, Payload, sizeof(uint32));
		OnPlayerEliminatedNet.Broadcast(static_cast<int32>(ElimId));
	}
	else if ((Type == IceBrawlerNet::EMessageType::TcpRoundEnd || Type == IceBrawlerNet::EMessageType::TcpMatchEnd) &&
			 PayloadLen == sizeof(IceBrawlerNet::FRoundEndPayload))
	{
		IceBrawlerNet::FRoundEndPayload EndData{};
		std::memcpy(&EndData, Payload, sizeof(EndData));
		const bool bFinal = (Type == IceBrawlerNet::EMessageType::TcpMatchEnd);
		CurrentPhase = bFinal ? EGameMatchPhase::FinalResults : EGameMatchPhase::RoundResults;

		TArray<FClientPlayerView> Ranked;
		for (uint8 i = 0; i < EndData.PlayerCount && i < IceBrawlerNet::MAX_PLAYERS; ++i)
		{
			FClientPlayerView V;
			V.PlayerId = static_cast<int32>(EndData.Entries[i].PlayerId);
			V.PlayerName = UTF8_TO_TCHAR(EndData.Entries[i].PlayerName);
			V.Animal = static_cast<EAnimalChoice>(EndData.Entries[i].AnimalType);
			V.Placement = EndData.Entries[i].Placement;
			V.Health = EndData.Entries[i].RemainingHealth;
			V.PointsAwarded = EndData.Entries[i].PointsAwarded;
			V.TotalScore = EndData.Entries[i].TotalScore;
			Ranked.Add(V);
		}
		OnRoundOrMatchEnded.Broadcast(bFinal, static_cast<int32>(EndData.WinnerPlayerId), Ranked);
	}
	else if (Type == IceBrawlerNet::EMessageType::TcpPong && PayloadLen >= sizeof(uint32))
	{
		uint32 SentTs = 0;
		std::memcpy(&SentTs, Payload, sizeof(uint32));
		const uint32 NowMs = GetNowMs();
		if (NowMs >= SentTs)
		{
			NetStats.AverageLatencyMs = static_cast<float>(NowMs - SentTs);
		}
	}
}

bool UCustomNetSubsystem::SendTcpPacket(IceBrawlerNet::EMessageType Type, const void* Payload, uint16 Length)
{
#if PLATFORM_WINDOWS
	if (!bConnected || Sockets == nullptr || Sockets->TcpSock == INVALID_SOCKET)
	{
		return false;
	}
	IceBrawlerDSA::TCustomDynamicArray<uint8> Buffer;
	if (!IceBrawlerNet::FPacketSerializer::Serialize(Type, LocalPlayerId, OutTcpSeq++, GetNowMs(), Payload, Length, Buffer))
	{
		return false;
	}
	const int Sent = send(Sockets->TcpSock, reinterpret_cast<const char*>(Buffer.RawData()), static_cast<int>(Buffer.Size()), 0);
	if (Sent > 0)
	{
		NetStats.PacketsSent++;
		NetStats.BytesSent += static_cast<uint64_t>(Sent);
		return true;
	}
#endif
	return false;
}

void UCustomNetSubsystem::SendSelectCharacter(EAnimalChoice Animal)
{
	const uint8 Val = static_cast<uint8>(Animal);
	SendTcpPacket(IceBrawlerNet::EMessageType::TcpSelectCharacterReq, &Val, 1);
}

void UCustomNetSubsystem::SendForceStartMatch()
{
	SendTcpPacket(IceBrawlerNet::EMessageType::TcpForceStart, nullptr, 0);
}

void UCustomNetSubsystem::SendGameplayInput(float MoveForward, float MoveRight, float ControlYawDeg, uint8 ButtonsMask)
{
#if PLATFORM_WINDOWS
	if (!bConnected || LocalPlayerId == 0 || Sockets == nullptr || Sockets->UdpSock == INVALID_SOCKET)
	{
		return;
	}

	IceBrawlerNet::FClientInputPayload In{};
	In.MoveForward = MoveForward;
	In.MoveRight = MoveRight;
	In.ControlYawDeg = ControlYawDeg;
	In.Buttons = ButtonsMask;

	IceBrawlerDSA::TCustomDynamicArray<uint8> Buffer;
	if (IceBrawlerNet::FPacketSerializer::SerializeStruct(
			IceBrawlerNet::EMessageType::UdpClientInput,
			LocalPlayerId,
			OutUdpSeq++,
			GetNowMs(),
			In,
			Buffer))
	{
		const int Sent = sendto(
			Sockets->UdpSock,
			reinterpret_cast<const char*>(Buffer.RawData()),
			static_cast<int>(Buffer.Size()),
			0,
			reinterpret_cast<const sockaddr*>(&Sockets->ServerUdpAddr),
			sizeof(Sockets->ServerUdpAddr));
		if (Sent > 0)
		{
			NetStats.PacketsSent++;
			NetStats.BytesSent += static_cast<uint64_t>(Sent);
		}
	}
#endif
}

static const IceBrawlerNet::FPlayerSnapshot* FindPlayerInSnap(const IceBrawlerNet::FWorldSnapshotPayload& Snap, uint32 PlayerId)
{
	for (uint8 i = 0; i < Snap.PlayerCount && i < IceBrawlerNet::MAX_PLAYERS; ++i)
	{
		if (Snap.Players[i].PlayerId == PlayerId)
		{
			return &Snap.Players[i];
		}
	}
	return nullptr;
}

bool UCustomNetSubsystem::GetInterpolatedSnapshot(uint32 PlayerId, IceBrawlerNet::FPlayerSnapshot& OutState) const
{
	const IceBrawlerNet::FPlayerSnapshot* LatestP = FindPlayerInSnap(LatestWorldSnapshot, PlayerId);
	if (LatestP == nullptr)
	{
		return false;
	}

	const double NowSec = FPlatformTime::Seconds();

	// Local player: minimal-latency bounded velocity dead-reckoning for snappy movement response
	if (PlayerId == LocalPlayerId)
	{
		OutState = *LatestP;
		const float ExtraDt = static_cast<float>(FMath::Clamp(NowSec - LatestSnapshotRecvTimeSec, 0.0, 0.025));
		OutState.PosX += OutState.VelX * ExtraDt;
		OutState.PosY += OutState.VelY * ExtraDt;
		if (FMath::Abs(OutState.VelZ) > 5.0f)
		{
			OutState.PosZ += OutState.VelZ * ExtraDt;
		}
		return true;
	}

	// Remote players: 35ms buffered Hermite spline interpolation using SnapshotHistory ring buffer
	const size_t HistCount = SnapshotHistory.Size();
	if (HistCount >= 2)
	{
		const double RenderTime = NowSec - 0.035;
		const FTimestampedSnapshot* Older = nullptr;
		const FTimestampedSnapshot* Newer = nullptr;

		for (size_t i = 0; i + 1 < HistCount; ++i)
		{
			const FTimestampedSnapshot* S0 = SnapshotHistory.At(i);
			const FTimestampedSnapshot* S1 = SnapshotHistory.At(i + 1);
			if (S0 != nullptr && S1 != nullptr && RenderTime >= S0->RecvTimeSec && RenderTime <= S1->RecvTimeSec)
			{
				Older = S0;
				Newer = S1;
				break;
			}
		}

		if (Older != nullptr && Newer != nullptr)
		{
			const IceBrawlerNet::FPlayerSnapshot* P0 = FindPlayerInSnap(Older->Payload, PlayerId);
			const IceBrawlerNet::FPlayerSnapshot* P1 = FindPlayerInSnap(Newer->Payload, PlayerId);
			if (P0 != nullptr && P1 != nullptr)
			{
				const double Span = FMath::Max(0.001, Newer->RecvTimeSec - Older->RecvTimeSec);
				const float Alpha = static_cast<float>(FMath::Clamp((RenderTime - Older->RecvTimeSec) / Span, 0.0, 1.0));
				const float DtSpan = static_cast<float>(Span);

				// Cubic Hermite interpolation for curved jump & knockback arcs
				const float T2 = Alpha * Alpha;
				const float T3 = T2 * Alpha;
				const float H00 = 2.0f * T3 - 3.0f * T2 + 1.0f;
				const float H10 = T3 - 2.0f * T2 + Alpha;
				const float H01 = -2.0f * T3 + 3.0f * T2;
				const float H11 = T3 - T2;

				OutState = *P1;
				OutState.PosX = H00 * P0->PosX + H10 * (P0->VelX * DtSpan) + H01 * P1->PosX + H11 * (P1->VelX * DtSpan);
				OutState.PosY = H00 * P0->PosY + H10 * (P0->VelY * DtSpan) + H01 * P1->PosY + H11 * (P1->VelY * DtSpan);
				OutState.PosZ = H00 * P0->PosZ + H10 * (P0->VelZ * DtSpan) + H01 * P1->PosZ + H11 * (P1->VelZ * DtSpan);
				OutState.VelX = FMath::Lerp(P0->VelX, P1->VelX, Alpha);
				OutState.VelY = FMath::Lerp(P0->VelY, P1->VelY, Alpha);
				OutState.VelZ = FMath::Lerp(P0->VelZ, P1->VelZ, Alpha);

				const float YawDelta = FMath::UnwindDegrees(P1->YawDeg - P0->YawDeg);
				OutState.YawDeg = FMath::UnwindDegrees(P0->YawDeg + YawDelta * Alpha);
				return true;
			}
		}
	}

	OutState = *LatestP;
	const float ExtraDt = static_cast<float>(FMath::Clamp(NowSec - LatestSnapshotRecvTimeSec, 0.0, 0.028));
	OutState.PosX += OutState.VelX * ExtraDt;
	OutState.PosY += OutState.VelY * ExtraDt;
	if (FMath::Abs(OutState.VelZ) > 5.0f)
	{
		OutState.PosZ += OutState.VelZ * ExtraDt;
	}
	return true;
}
