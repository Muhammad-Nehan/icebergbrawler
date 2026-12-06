#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformProcess.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "CN/Packets/NetTypes.h"
#include "CN/TCP/TcpStreamFramer.h"
#include "CN/UDP/UdpSequenceTracker.h"
#include "CN/Monitoring/NetworkMonitor.h"
#include "DSA/DataStructures/CircularQueue/CustomCircularQueue.h"
#include "DSA/DataStructures/HashTable/CustomHashMap.h"
#include "DSA/DataStructures/DynamicArray/CustomDynamicArray.h"
#include "CustomNetSubsystem.generated.h"

UENUM(BlueprintType)
enum class EAnimalChoice : uint8
{
	None = 0        UMETA(DisplayName = "None"),
	PolarBear = 1   UMETA(DisplayName = "Polar Bear"),
	GrizzlyBear = 2 UMETA(DisplayName = "Grizzly Bear"),
	ArcticWolf = 3  UMETA(DisplayName = "Arctic Wolf"),
	ArcticFox = 4   UMETA(DisplayName = "Arctic Fox"),
	SnowLeopard = 5 UMETA(DisplayName = "Snow Leopard")
};

UENUM(BlueprintType)
enum class EGameMatchPhase : uint8
{
	Matchmaking = 0,
	Lobby = 1,
	Playing = 2,
	RoundResults = 3,
	FinalResults = 4,
	MatchFailed = 5
};

USTRUCT(BlueprintType)
struct FClientPlayerView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	int32 PlayerId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	FString PlayerName;

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	EAnimalChoice Animal = EAnimalChoice::None;

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	bool bIsReady = false;

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	bool bIsEliminated = false;

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	int32 Health = 100;

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	int32 Stamina = 100;

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	bool bIsExhausted = false;

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	int32 TotalScore = 0;

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	int32 Placement = 0;

	UPROPERTY(BlueprintReadOnly, Category = "IceBrawler|Network")
	int32 PointsAwarded = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnConnectionStatusChanged, bool, bConnected, int32, AssignedPlayerId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnLobbyUpdated, EGameMatchPhase, Phase, float, CountdownSec, const TArray<FClientPlayerView>&, Players);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRoundStarted, int32, RoundNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnCombatEventReceived, int32, AttackerId, int32, VictimId, uint8, EventKind, int32, Damage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerEliminatedNet, int32, PlayerId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnRoundOrMatchEnded, bool, bIsFinalMatch, int32, WinnerPlayerId, const TArray<FClientPlayerView>&, RankedEntries);

/**
 * Custom Winsock2 TCP + UDP Client Subsystem (replaces UE built-in replication).
 */
UCLASS()
class DSA_SAMPLE_AG_API UCustomNetSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return !IsTemplate(); }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	bool ConnectToServer(const FString& ServerIp, const FString& PlayerName, int32 TcpPort = 7777, int32 UdpPort = 7778);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	bool ConnectToLanMatch(const FString& PlayerName);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	bool StartLocalServerAndPlay(const FString& PlayerName);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	FString GetLastErrorMessage() const { return LastErrorMessage; }

	void SetLastErrorMessage(const FString& InMessage) { LastErrorMessage = InMessage; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	void DisconnectFromServer();

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	void SendSelectCharacter(EAnimalChoice Animal);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	void SendPreviewCharacter(EAnimalChoice Animal);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	void SendLockCharacter(EAnimalChoice Animal);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	void SendForceStartMatch();

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	void SendStartSoloPractice();

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	bool IsConnected() const { return bConnected && bSessionAccepted; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	bool IsSoloPractice() const { return bIsSoloPractice; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	bool IsCharacterLocked(EAnimalChoice Animal) const;

	uint8 GetLockedCharactersMask() const { return LockedCharactersMask; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	int32 GetLocalPlayerId() const { return static_cast<int32>(LocalPlayerId); }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	int32 GetCurrentMatchId() const { return static_cast<int32>(CurrentMatchId); }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	EGameMatchPhase GetCurrentPhase() const { return CurrentPhase; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	int32 GetCurrentRound() const { return CurrentRound; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	float GetRemainingTimeSec() const { return RemainingTimeSec; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	int32 GetActivePlayerCount() const { return ActivePlayerCount; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Network")
	const TArray<FClientPlayerView>& GetCachedPlayers() const { return CachedPlayers; }

	void SendGameplayInput(float MoveForward, float MoveRight, float ControlYawDeg, uint8 ButtonsMask);
	bool GetInterpolatedSnapshot(uint32 PlayerId, IceBrawlerNet::FPlayerSnapshot& OutState) const;
	const IceBrawlerNet::FNetworkStats& GetNetStats() const { return NetMonitor.GetStats(); }

	UPROPERTY(BlueprintAssignable, Category = "IceBrawler|Network")
	FOnConnectionStatusChanged OnConnectionStatusChanged;

	UPROPERTY(BlueprintAssignable, Category = "IceBrawler|Network")
	FOnLobbyUpdated OnLobbyUpdated;

	UPROPERTY(BlueprintAssignable, Category = "IceBrawler|Network")
	FOnRoundStarted OnRoundStarted;

	UPROPERTY(BlueprintAssignable, Category = "IceBrawler|Network")
	FOnCombatEventReceived OnCombatEventReceived;

	UPROPERTY(BlueprintAssignable, Category = "IceBrawler|Network")
	FOnPlayerEliminatedNet OnPlayerEliminatedNet;

	UPROPERTY(BlueprintAssignable, Category = "IceBrawler|Network")
	FOnRoundOrMatchEnded OnRoundOrMatchEnded;

private:
	struct FTimestampedSnapshot
	{
		double RecvTimeSec = 0.0;
		IceBrawlerNet::FWorldSnapshotPayload Payload{};
	};

	struct FPimplSockets;
	FPimplSockets* Sockets = nullptr;

	bool bConnected = false;
	bool bSessionAccepted = false;
	bool bAutoStartSoloOnAck = false;
	bool bIsSoloPractice = false;
	uint8 LockedCharactersMask = 0;
	FString LastErrorMessage;
	uint32 LocalPlayerId = 0;
	uint32 CurrentMatchId = 0;
	uint32 OutTcpSeq = 1;
	uint32 OutUdpSeq = 1;
	uint32 LastSnapshotServerTick = 0;
	double StartTimeSec = 0.0;
	double LastPingSentSec = 0.0;
	double LatestSnapshotRecvTimeSec = 0.0;

	EGameMatchPhase CurrentPhase = EGameMatchPhase::Matchmaking;
	int32 CurrentRound = 1;
	float RemainingTimeSec = 60.0f;
	int32 ActivePlayerCount = 0;

	FProcHandle SoloServerProc;

	TArray<FClientPlayerView> CachedPlayers;
	IceBrawlerDSA::TCustomHashMap<uint32, int32> PlayerIdToCacheIndex;
	IceBrawlerNet::FNetworkMonitor NetMonitor;
	IceBrawlerNet::FTcpStreamFramer TcpFramer;
	IceBrawlerNet::FUdpSequenceTracker UdpSnapshotTracker;
	IceBrawlerNet::FWorldSnapshotPayload LatestWorldSnapshot{};
	IceBrawlerDSA::TCustomCircularQueue<FTimestampedSnapshot, 16> SnapshotHistory;
	IceBrawlerDSA::TCustomDynamicArray<uint8> ReusableTcpPayloadBuf;
	IceBrawlerDSA::TCustomDynamicArray<uint8> ReusableTcpSendBuf;
	IceBrawlerDSA::TCustomDynamicArray<uint8> ReusableUdpSendBuf;

	void PollTcp();
	void PollUdp();
	void StopSoloServerProcess();
	bool FindFreeLocalPortPair(int32& OutTcpPort, int32& OutUdpPort) const;
	FString DiscoverLanServerIp(int32 UdpPort = IceBrawlerNet::DEFAULT_UDP_PORT, int32 TimeoutMs = 350);
	void HandleTcpPacket(const IceBrawlerNet::FPacketHeader& Header, const uint8* Payload, uint16 PayloadLen);
	bool SendTcpPacket(IceBrawlerNet::EMessageType Type, const void* Payload, uint16 Length);
	uint32 GetNowMs() const;
};
