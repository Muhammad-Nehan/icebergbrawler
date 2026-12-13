#include "CustomNetSubsystem.h"
#include "CN/Serialization/PacketSerializer.h"
#include "CN/TCP/TcpSocketUtils.h"
#include "CN/UDP/UdpSocketUtils.h"
#include "CN/ClientServer/ProtocolContract.h"
#include "DSA/Algorithms/Searching/Search.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#pragma comment(lib, "ws2_32.lib")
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
	sockaddr_in ProbeAddr{};
	FTCHARToUTF8 IpUtf8(*ServerIp);
	if (inet_pton(AF_INET, IpUtf8.Get(), &ProbeAddr.sin_addr) != 1)
	{
		LastErrorMessage = FString::Printf(TEXT("Invalid IP address: %s"), *ServerIp);
		return false;
	}

	sockaddr_in ServerTcpAddr{};
	Sockets->TcpSock = IceBrawlerNet::TcpUtils::ConnectClientNonBlocking(
		IpUtf8.Get(),
		static_cast<uint16>(TcpPort),
		400,
		ServerTcpAddr);
	if (Sockets->TcpSock == INVALID_SOCKET)
	{
		LastErrorMessage = FString::Printf(TEXT("No server responding at %s:%d. Start IcebergServer.exe or choose SOLO."), *ServerIp, TcpPort);
		DisconnectFromServer();
		return false;
	}

	Sockets->UdpSock = IceBrawlerNet::UdpUtils::CreateNonBlockingSocket();
	if (Sockets->UdpSock == INVALID_SOCKET)
	{
		LastErrorMessage = TEXT("Failed to create UDP socket.");
		DisconnectFromServer();
		return false;
	}

	Sockets->ServerUdpAddr = {};
	Sockets->ServerUdpAddr.sin_family = AF_INET;
	Sockets->ServerUdpAddr.sin_port = htons(static_cast<uint16>(UdpPort));
	Sockets->ServerUdpAddr.sin_addr = ServerTcpAddr.sin_addr;

	bConnected = true;
	bSessionAccepted = false;
	CurrentMatchId = 0;
	LastSnapshotServerTick = 0;
	LatestSnapshotRecvTimeSec = FPlatformTime::Seconds();
	SnapshotHistory.Clear();
	TcpFramer.Clear();
	UdpSnapshotTracker.Reset();
	PlayerIdToCacheIndex.Clear();

	FTCHARToUTF8 NameUtf8(*PlayerName);
	const uint16 NameLen = static_cast<uint16>(FMath::Min<int32>(NameUtf8.Length(), 23));
	SendTcpPacket(IceBrawlerNet::EMessageType::TcpConnectReq, NameUtf8.Get(), NameLen);
	return true;
#else
	return false;
#endif
}

FString UCustomNetSubsystem::DiscoverLanServerIp(int32 UdpPort, int32 TimeoutMs)
{
#if PLATFORM_WINDOWS
	if (Sockets == nullptr || !Sockets->bWsaStarted)
	{
		return TEXT("127.0.0.1");
	}

	char FoundIpBuf[64] = "127.0.0.1";
	IceBrawlerNet::UdpUtils::DiscoverLanServer(
		static_cast<uint16>(UdpPort),
		TimeoutMs,
		GetNowMs(),
		FoundIpBuf,
		sizeof(FoundIpBuf));
	return UTF8_TO_TCHAR(FoundIpBuf);
#else
	return TEXT("127.0.0.1");
#endif
}

bool UCustomNetSubsystem::ConnectToLanMatch(const FString& PlayerName)
{
	const FString Trimmed = PlayerName.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		LastErrorMessage = TEXT("Please enter your name before joining.");
		return false;
	}

	const FString ServerIp = DiscoverLanServerIp(IceBrawlerNet::DEFAULT_UDP_PORT, 650);
	if (!ConnectToServer(ServerIp, Trimmed, IceBrawlerNet::DEFAULT_TCP_PORT, IceBrawlerNet::DEFAULT_UDP_PORT))
	{
		LastErrorMessage = TEXT("No LAN server found. Make sure IcebergServer.exe is running on your LAN, or choose SOLO.");
		return false;
	}
	return true;
}

void UCustomNetSubsystem::StopSoloServerProcess()
{
	if (SoloServerProc.IsValid())
	{
		if (FPlatformProcess::IsProcRunning(SoloServerProc))
		{
			FPlatformProcess::TerminateProc(SoloServerProc, true);
		}
		FPlatformProcess::CloseProc(SoloServerProc);
		SoloServerProc.Reset();
	}
}

bool UCustomNetSubsystem::FindFreeLocalPortPair(int32& OutTcpPort, int32& OutUdpPort) const
{
#if PLATFORM_WINDOWS
	for (int32 Port = 17800; Port <= 17990; Port += 2)
	{
		SOCKET T = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		SOCKET U = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		if (T == INVALID_SOCKET || U == INVALID_SOCKET)
		{
			if (T != INVALID_SOCKET) closesocket(T);
			if (U != INVALID_SOCKET) closesocket(U);
			continue;
		}

		sockaddr_in TcpAddr{};
		TcpAddr.sin_family = AF_INET;
		TcpAddr.sin_addr.s_addr = INADDR_ANY;
		TcpAddr.sin_port = htons(static_cast<uint16>(Port));

		sockaddr_in UdpAddr{};
		UdpAddr.sin_family = AF_INET;
		UdpAddr.sin_addr.s_addr = INADDR_ANY;
		UdpAddr.sin_port = htons(static_cast<uint16>(Port + 1));

		const bool bTcpOk = (bind(T, reinterpret_cast<sockaddr*>(&TcpAddr), sizeof(TcpAddr)) == 0);
		const bool bUdpOk = (bind(U, reinterpret_cast<sockaddr*>(&UdpAddr), sizeof(UdpAddr)) == 0);
		closesocket(T);
		closesocket(U);
		if (bTcpOk && bUdpOk)
		{
			OutTcpPort = Port;
			OutUdpPort = Port + 1;
			return true;
		}
	}
#endif
	OutTcpPort = IceBrawlerNet::DEFAULT_TCP_PORT;
	OutUdpPort = IceBrawlerNet::DEFAULT_UDP_PORT;
	return false;
}

bool UCustomNetSubsystem::StartLocalServerAndPlay(const FString& PlayerName)
{
	const FString CleanName = PlayerName.TrimStartAndEnd().IsEmpty() ? TEXT("Player") : PlayerName.TrimStartAndEnd();
	DisconnectFromServer();

	const FString ServerExe = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("ServerApp/IcebergServer.exe"));
	if (!FPaths::FileExists(ServerExe))
	{
		bAutoStartSoloOnAck = false;
		bIsSoloPractice = false;
		LastErrorMessage = FString::Printf(TEXT("Missing server executable at: %s"), *ServerExe);
		return false;
	}

	int32 SoloTcpPort = 17800;
	int32 SoloUdpPort = 17801;
	FindFreeLocalPortPair(SoloTcpPort, SoloUdpPort);

	const FString Args = FString::Printf(TEXT("--tcp %d --udp %d --solo"), SoloTcpPort, SoloUdpPort);
	FProcHandle LaunchedProc = FPlatformProcess::CreateProc(
		*ServerExe,
		*Args,
		false,
		true,
		true,
		nullptr,
		0,
		*FPaths::GetPath(ServerExe),
		nullptr);
	if (!LaunchedProc.IsValid())
	{
		LastErrorMessage = TEXT("Failed to launch local Solo practice server.");
		return false;
	}

	for (int32 Attempt = 0; Attempt < 40; ++Attempt)
	{
		FPlatformProcess::Sleep(0.03f);
		if (ConnectToServer(TEXT("127.0.0.1"), CleanName, SoloTcpPort, SoloUdpPort))
		{
			SoloServerProc = LaunchedProc;
			bAutoStartSoloOnAck = true;
			bIsSoloPractice = true;
			return true;
		}
	}

	if (FPlatformProcess::IsProcRunning(LaunchedProc))
	{
		FPlatformProcess::TerminateProc(LaunchedProc, true);
	}
	FPlatformProcess::CloseProc(LaunchedProc);
	bAutoStartSoloOnAck = false;
	bIsSoloPractice = false;
	return false;
}

void UCustomNetSubsystem::DisconnectFromServer()
{
#if PLATFORM_WINDOWS
	if (bConnected && bSessionAccepted && Sockets != nullptr && Sockets->TcpSock != INVALID_SOCKET)
	{
		SendTcpPacket(IceBrawlerNet::EMessageType::TcpDisconnect, nullptr, 0);
	}
	if (Sockets != nullptr)
	{
		IceBrawlerNet::TcpUtils::CloseSocketSafe(Sockets->TcpSock);
		IceBrawlerNet::UdpUtils::CloseSocketSafe(Sockets->UdpSock);
	}
#endif
	StopSoloServerProcess();
	const bool WasAccepted = bSessionAccepted;
	bConnected = false;
	bSessionAccepted = false;
	bAutoStartSoloOnAck = false;
	bIsSoloPractice = false;
	LockedCharactersMask = 0;
	LocalPlayerId = 0;
	CurrentMatchId = 0;
	CurrentRound = 1;
	RemainingTimeSec = 0.0f;
	ActivePlayerCount = 0;
	CurrentPhase = EGameMatchPhase::Matchmaking;
	CachedPlayers.Reset();
	LatestWorldSnapshot = {};
	SnapshotHistory.Clear();
	LastSnapshotServerTick = 0;
	TcpFramer.Clear();
	UdpSnapshotTracker.Reset();
	PlayerIdToCacheIndex.Clear();
	if (WasAccepted)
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
	if (NowSec - LastPingSentSec >= IceBrawlerNet::PING_INTERVAL_SEC && LocalPlayerId > 0)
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

	bool bRemoteClosed = false;
	bool bSocketError = false;
	uint8 TempBuf[2048];
	while (true)
	{
		const int BytesRead = recv(Sockets->TcpSock, reinterpret_cast<char*>(TempBuf), sizeof(TempBuf), 0);
		if (BytesRead > 0)
		{
			NetMonitor.RecordReceivedBytes(static_cast<size_t>(BytesRead));
			TcpFramer.AppendBytes(TempBuf, static_cast<size_t>(BytesRead));
		}
		else if (BytesRead == 0)
		{
			bRemoteClosed = true;
			break;
		}
		else
		{
			const int Err = WSAGetLastError();
			if (Err != WSAEWOULDBLOCK)
			{
				bSocketError = true;
			}
			break;
		}
	}

	while (bConnected)
	{
		IceBrawlerNet::FPacketHeader Header{};
		const auto Res = TcpFramer.TryPopPacket(Header, ReusableTcpPayloadBuf);
		if (Res == IceBrawlerNet::FTcpStreamFramer::EFramePopResult::InvalidStream)
		{
			NetMonitor.RecordInvalidPacket();
			break;
		}
		if (Res == IceBrawlerNet::FTcpStreamFramer::EFramePopResult::NeedMoreData)
		{
			break;
		}

		NetMonitor.RecordReceivedPacket();
		const uint8* PayloadPtr = (ReusableTcpPayloadBuf.Size() > 0) ? ReusableTcpPayloadBuf.RawData() : nullptr;
		HandleTcpPacket(Header, PayloadPtr, Header.PayloadLength);
	}

	if (bConnected && (bRemoteClosed || bSocketError))
	{
		if (!bSessionAccepted && LastErrorMessage.IsEmpty())
		{
			LastErrorMessage = TEXT("Unable to join the match (server full or unavailable).");
		}
		DisconnectFromServer();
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
		const int BytesRead = IceBrawlerNet::UdpUtils::ReceiveDatagram(Sockets->UdpSock, RecvBuf, sizeof(RecvBuf), FromAddr);
		if (BytesRead <= 0)
		{
			break;
		}
		NetMonitor.RecordReceivedBytes(static_cast<size_t>(BytesRead));

		IceBrawlerNet::FPacketHeader Header{};
		IceBrawlerNet::FWorldSnapshotPayload Snap{};
		if (IceBrawlerNet::FPacketDeserializer::ExtractPayload(RecvBuf, static_cast<size_t>(BytesRead), Header, Snap))
		{
			if (static_cast<IceBrawlerNet::EMessageType>(Header.MessageType) == IceBrawlerNet::EMessageType::UdpWorldSnapshot)
			{
				if (CurrentMatchId != 0 && Snap.MatchId != 0 && Snap.MatchId != CurrentMatchId)
				{
					continue;
				}
				uint32 UnusedSeqGap = 0;
				if (UdpSnapshotTracker.Evaluate(Header.SequenceNumber, UnusedSeqGap) ==
					IceBrawlerNet::FUdpSequenceTracker::ESequenceStatus::DuplicateOrOutOfOrder)
				{
					NetMonitor.RecordOutOfOrder();
					continue;
				}
				if (Snap.ServerTick > LastSnapshotServerTick)
				{
					if (LastSnapshotServerTick > 0 && Snap.ServerTick > LastSnapshotServerTick + 1)
					{
						NetMonitor.RecordDropped(static_cast<uint64_t>(Snap.ServerTick - LastSnapshotServerTick - 1));
					}
					const double NowSec = FPlatformTime::Seconds();
					LastSnapshotServerTick = Snap.ServerTick;
					LatestSnapshotRecvTimeSec = NowSec;
					LatestWorldSnapshot = Snap;
					SnapshotHistory.OverwriteEnqueue({NowSec, Snap});

					const EGameMatchPhase UdpPhase = static_cast<EGameMatchPhase>(Snap.MatchPhase);
					// Never let an in-flight UDP 'Playing' packet overwrite a reliable TCP RoundResults/FinalResults/MatchFailed transition
					const bool bTcpResultsLocked = (CurrentPhase == EGameMatchPhase::RoundResults ||
						CurrentPhase == EGameMatchPhase::FinalResults ||
						CurrentPhase == EGameMatchPhase::MatchFailed);
					if (!bTcpResultsLocked || UdpPhase == CurrentPhase || static_cast<int32>(Snap.CurrentRound) > CurrentRound)
					{
						CurrentPhase = UdpPhase;
					}
					if (CurrentPhase != EGameMatchPhase::FinalResults)
					{
						CurrentRound = Snap.CurrentRound;
						RemainingTimeSec = Snap.RemainingTimeSec;
					}
					ActivePlayerCount = Snap.ActivePlayers;
					NetMonitor.RecordReceivedPacket();

					// Sync health & score into CachedPlayers via O(1) PlayerId hash lookup
					for (uint8 i = 0; i < Snap.PlayerCount && i < IceBrawlerNet::MAX_PLAYERS; ++i)
					{
						if (const int32* CacheIdx = PlayerIdToCacheIndex.Find(Snap.Players[i].PlayerId))
						{
							if (*CacheIdx >= 0 && *CacheIdx < CachedPlayers.Num())
							{
								FClientPlayerView& View = CachedPlayers[*CacheIdx];
								View.Health = Snap.Players[i].Health;
								View.Stamina = Snap.Players[i].Stamina;
								View.bIsExhausted = (Snap.Players[i].IsExhausted != 0);
								View.TotalScore = Snap.Players[i].TotalScore;
								View.bIsEliminated = (Snap.Players[i].IsEliminated != 0);
							}
						}
					}
				}
				else
				{
					NetMonitor.RecordOutOfOrder();
				}
			}
		}
		else
		{
			NetMonitor.RecordInvalidPacket();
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
		if (bAutoStartSoloOnAck)
		{
			bAutoStartSoloOnAck = false;
			SendStartSoloPractice();
		}
	}
	else if (Type == IceBrawlerNet::EMessageType::TcpConnectReject)
	{
		FString RejectMsg = TEXT("That name is already taken. Please enter a different name.");
		if (Payload != nullptr && PayloadLen > 0)
		{
			TArray<char> Buf;
			Buf.SetNumZeroed(PayloadLen + 1);
			std::memcpy(Buf.GetData(), Payload, PayloadLen);
			const FString Parsed = FString(UTF8_TO_TCHAR(Buf.GetData())).TrimStartAndEnd();
			if (!Parsed.IsEmpty())
			{
				RejectMsg = Parsed;
			}
		}
		LastErrorMessage = RejectMsg;
		DisconnectFromServer();
		return;
	}
	else if ((Type == IceBrawlerNet::EMessageType::TcpMatchmakingState || Type == IceBrawlerNet::EMessageType::TcpLobbyState) &&
			 PayloadLen == sizeof(IceBrawlerNet::FLobbyStatePayload))
	{
		IceBrawlerNet::FLobbyStatePayload Lobby{};
		std::memcpy(&Lobby, Payload, sizeof(Lobby));
		bSessionAccepted = true;
		CurrentMatchId = Lobby.MatchId;
		CurrentPhase = static_cast<EGameMatchPhase>(Lobby.MatchPhase);
		RemainingTimeSec = Lobby.CountdownSec;
		LockedCharactersMask = Lobby.LockedCharactersMask;
		bIsSoloPractice = (Lobby.IsSoloPractice != 0);

		if (CurrentPhase == EGameMatchPhase::MatchFailed)
		{
			LastErrorMessage = TEXT("Matchmaking failed: minimum 3 players are required to start a match.");
		}

		TMap<int32, FClientPlayerView> PreviousViews;
		if (CurrentPhase == EGameMatchPhase::Playing || CurrentPhase == EGameMatchPhase::RoundResults)
		{
			for (const FClientPlayerView& Existing : CachedPlayers)
			{
				PreviousViews.Add(Existing.PlayerId, Existing);
			}
		}

		CachedPlayers.Reset();
		PlayerIdToCacheIndex.Clear();
		for (uint8 i = 0; i < Lobby.PlayerCount && i < IceBrawlerNet::MAX_PLAYERS; ++i)
		{
			FClientPlayerView View;
			View.PlayerId = static_cast<int32>(Lobby.Players[i].PlayerId);
			View.PlayerName = UTF8_TO_TCHAR(Lobby.Players[i].PlayerName);
			View.Animal = static_cast<EAnimalChoice>(Lobby.Players[i].AnimalType);
			View.bIsReady = (Lobby.Players[i].IsReady != 0);
			if (const FClientPlayerView* Prev = PreviousViews.Find(View.PlayerId))
			{
				View.Health = Prev->Health;
				View.Stamina = Prev->Stamina;
				View.bIsExhausted = Prev->bIsExhausted;
				View.TotalScore = Prev->TotalScore;
				View.bIsEliminated = Prev->bIsEliminated;
				View.Placement = Prev->Placement;
				View.PointsAwarded = Prev->PointsAwarded;
			}
			const int32 AddedIdx = CachedPlayers.Add(View);
			PlayerIdToCacheIndex.Insert(Lobby.Players[i].PlayerId, AddedIdx);
		}
		OnLobbyUpdated.Broadcast(CurrentPhase, RemainingTimeSec, CachedPlayers);
	}
	else if (Type == IceBrawlerNet::EMessageType::TcpRoundStart && PayloadLen >= 1)
	{
		CurrentPhase = EGameMatchPhase::Playing;
		CurrentRound = Payload[0];
		RemainingTimeSec = IceBrawlerNet::ROUND_DURATION_SEC;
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
		RemainingTimeSec = bFinal ? 0.0f : IceBrawlerNet::ROUND_RESULTS_DURATION_SEC;

		TArray<FClientPlayerView> Ranked;
		for (uint8 i = 0; i < EndData.PlayerCount && i < IceBrawlerNet::MAX_PLAYERS; ++i)
		{
			FClientPlayerView V;
			V.PlayerId = static_cast<int32>(EndData.Entries[i].PlayerId);
			V.PlayerName = UTF8_TO_TCHAR(EndData.Entries[i].PlayerName);
			V.Animal = static_cast<EAnimalChoice>(EndData.Entries[i].AnimalType);
			V.Placement = EndData.Entries[i].Placement;
			V.Health = EndData.Entries[i].RemainingHealth;
			V.bIsEliminated = (EndData.Entries[i].WasEliminated != 0);
			V.PointsAwarded = EndData.Entries[i].PointsAwarded;
			V.TotalScore = EndData.Entries[i].TotalScore;
			Ranked.Add(V);

			if (const int32* CacheIdx = PlayerIdToCacheIndex.Find(EndData.Entries[i].PlayerId))
			{
				if (*CacheIdx >= 0 && *CacheIdx < CachedPlayers.Num())
				{
					FClientPlayerView& Cached = CachedPlayers[*CacheIdx];
					Cached.Health = V.Health;
					Cached.bIsEliminated = V.bIsEliminated;
					Cached.TotalScore = V.TotalScore;
					Cached.Placement = V.Placement;
					Cached.PointsAwarded = V.PointsAwarded;
				}
			}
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
			NetMonitor.RecordRttSample(static_cast<float>(NowMs - SentTs));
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
	if (!IceBrawlerNet::FPacketSerializer::Serialize(Type, LocalPlayerId, OutTcpSeq++, GetNowMs(), Payload, Length, ReusableTcpSendBuf))
	{
		return false;
	}
	if (IceBrawlerNet::TcpUtils::SendAll(Sockets->TcpSock, ReusableTcpSendBuf.RawData(), ReusableTcpSendBuf.Size()))
	{
		NetMonitor.RecordSent(ReusableTcpSendBuf.Size());
		return true;
	}
#endif
	return false;
}

void UCustomNetSubsystem::SendSelectCharacter(EAnimalChoice Animal)
{
	SendLockCharacter(Animal);
}

void UCustomNetSubsystem::SendPreviewCharacter(EAnimalChoice Animal)
{
	const uint8 Payload[2] = { static_cast<uint8>(Animal), 0 };
	SendTcpPacket(IceBrawlerNet::EMessageType::TcpSelectCharacterReq, Payload, 2);
}

void UCustomNetSubsystem::SendLockCharacter(EAnimalChoice Animal)
{
	const uint8 Payload[2] = { static_cast<uint8>(Animal), 1 };
	SendTcpPacket(IceBrawlerNet::EMessageType::TcpSelectCharacterReq, Payload, 2);
}

bool UCustomNetSubsystem::IsCharacterLocked(EAnimalChoice Animal) const
{
	const uint8 Val = static_cast<uint8>(Animal);
	if (Val < 1 || Val > 5)
	{
		return false;
	}
	return (LockedCharactersMask & static_cast<uint8>(1 << Val)) != 0;
}

void UCustomNetSubsystem::SendForceStartMatch()
{
	SendTcpPacket(IceBrawlerNet::EMessageType::TcpForceStart, nullptr, 0);
}

void UCustomNetSubsystem::SendStartSoloPractice()
{
	SendTcpPacket(IceBrawlerNet::EMessageType::TcpStartSoloPractice, nullptr, 0);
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

	if (IceBrawlerNet::FPacketSerializer::SerializeStruct(
			IceBrawlerNet::EMessageType::UdpClientInput,
			LocalPlayerId,
			OutUdpSeq++,
			GetNowMs(),
			In,
			ReusableUdpSendBuf))
	{
		const int Sent = IceBrawlerNet::UdpUtils::SendDatagram(
			Sockets->UdpSock,
			ReusableUdpSendBuf.RawData(),
			ReusableUdpSendBuf.Size(),
			Sockets->ServerUdpAddr);
		if (Sent > 0)
		{
			NetMonitor.RecordSent(static_cast<size_t>(Sent));
		}
	}
#endif
}

static const IceBrawlerNet::FPlayerSnapshot* FindPlayerInSnap(const IceBrawlerNet::FWorldSnapshotPayload& Snap, uint32 PlayerId)
{
	const size_t Count = static_cast<size_t>(
		FMath::Min<uint8>(Snap.PlayerCount, static_cast<uint8>(IceBrawlerNet::MAX_PLAYERS)));
	// Fast O(log n) Binary Search over PlayerId-sorted snapshot array
	const int64_t FoundIdx = IceBrawlerDSA::Search::BinarySearch(
		Snap.Players,
		Count,
		PlayerId,
		[](const IceBrawlerNet::FPlayerSnapshot& Item) noexcept { return Item.PlayerId; });
	if (FoundIdx >= 0)
	{
		return &Snap.Players[FoundIdx];
	}
	// Defensive linear fallback in case of an unsorted legacy packet
	const int64_t LinearIdx = IceBrawlerDSA::Search::LinearSearch(
		Snap.Players,
		Count,
		[PlayerId](const IceBrawlerNet::FPlayerSnapshot& Item) noexcept { return Item.PlayerId == PlayerId; });
	return (LinearIdx >= 0) ? &Snap.Players[LinearIdx] : nullptr;
}

bool UCustomNetSubsystem::GetInterpolatedSnapshot(uint32 PlayerId, IceBrawlerNet::FPlayerSnapshot& OutState) const
{
	const IceBrawlerNet::FPlayerSnapshot* LatestP = FindPlayerInSnap(LatestWorldSnapshot, PlayerId);
	if (LatestP == nullptr)
	{
		return false;
	}

	const double NowSec = FPlatformTime::Seconds();

	// Local player: minimal-latency bounded velocity dead-reckoning (disabled during knockback/elimination to avoid snap/jitter)
	if (PlayerId == LocalPlayerId)
	{
		OutState = *LatestP;
		const bool bDisableExtrap = (OutState.IsEliminated != 0) ||
			(OutState.ActionState == static_cast<uint8>(IceBrawlerNet::EActionState::Knockdown)) ||
			(FMath::Abs(OutState.VelX) + FMath::Abs(OutState.VelY) > 900.0f);
		const float ExtraDt = bDisableExtrap
			? 0.0f
			: static_cast<float>(FMath::Clamp(NowSec - LatestSnapshotRecvTimeSec, 0.0, 0.015));
		OutState.PosX += OutState.VelX * ExtraDt;
		OutState.PosY += OutState.VelY * ExtraDt;
		if (FMath::Abs(OutState.VelZ) > 5.0f)
		{
			OutState.PosZ += OutState.VelZ * ExtraDt;
		}
		return true;
	}

	// Remote players: 35ms buffered Hermite spline interpolation using SnapshotHistory ring buffer + O(log n) LowerBound lookup
	const size_t HistCount = SnapshotHistory.Size();
	if (HistCount >= 2)
	{
		const double RenderTime = NowSec - IceBrawlerNet::CLIENT_INTERP_BUFFER_SEC;
		const FTimestampedSnapshot* Older = nullptr;
		const FTimestampedSnapshot* Newer = nullptr;

		size_t UpperIdx = IceBrawlerDSA::Search::LowerBoundIndexed(
			HistCount,
			[this](size_t Idx) noexcept -> double
			{
				const FTimestampedSnapshot* Entry = SnapshotHistory.At(Idx);
				return (Entry != nullptr) ? Entry->RecvTimeSec : 0.0;
			},
			RenderTime);
		if (UpperIdx == 0)
		{
			const FTimestampedSnapshot* First = SnapshotHistory.At(0);
			if (First != nullptr && RenderTime >= First->RecvTimeSec)
			{
				UpperIdx = 1;
			}
		}
		if (UpperIdx > 0 && UpperIdx < HistCount)
		{
			Older = SnapshotHistory.At(UpperIdx - 1);
			Newer = SnapshotHistory.At(UpperIdx);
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
