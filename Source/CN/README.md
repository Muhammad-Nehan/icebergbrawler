# Computer Networks (CN) Module — Iceberg Brawler

This directory contains the modular C++17 networking layer (`namespace IceBrawlerNet`) shared directly between the **authoritative dedicated server** (`ServerApp/IcebergServer.exe`) and the **Unreal Engine 5.3 client** (`Source/Dsa_sample_ag/Networking/CustomNetSubsystem.cpp`), built directly on **WinSock2** (`ws2_32.lib`) without Unreal's built-in replication.

---

## Transport Architecture

```text
+------------------------------+                 TCP :7777 (Reliable Control Plane)                 +----------------------------------------+
|  Unreal Engine 5.3 Client    | <==================================================================> |  IcebergServer.exe (Single Process)    |
|  UCustomNetSubsystem         |   ConnectReq/Ack/Reject, Character Locks, Round/Match Podiums, Ping  |  FServerNetwork + FMatchManager (<= 5    |
|                              |                                                                      |  Concurrent Isolated FGameSimulation)    |
|  - FTcpStreamFramer          |                 UDP :7778 (60 Hz State Plane + Discovery)           |  - TMatchRouter<FGameSimulation> (O(1))  |
|  - FUdpSequenceTracker       | <------------------------------------------------------------------> |  - FTcpStreamFramer per client           |
|  - FNetworkMonitor (RTT/Pkts)|   UdpLanDiscoverReq/Ack, UdpClientInput -> UdpWorldSnapshot[MatchId] |  - FUdpSequenceTracker per client        |
+------------------------------+                                                                      +----------------------------------------+
```

---

## Directory & File Breakdown

| Subfolder | File | Responsibility & Networking Concepts |
| :--- | :--- | :--- |
| **`Packets/`** | `NetTypes.h` | Tightly packed (`#pragma pack(push, 1)`) wire protocol structures (`FPacketHeader` 20 bytes with `PACKET_MAGIC = 0x49425731`), `EMessageType` control/gameplay opcodes, `FClientInputPayload`, `FWorldSnapshotPayload` (with `MatchId`), `FLobbyStatePayload`, `FRoundEndPayload`, and `FNetworkStats`. |
| **`Serialization/`** | `PacketSerializer.h` | `FPacketSerializer` & `FPacketDeserializer`: converts fixed-width C++ payloads into contiguous `[Header][Payload]` byte frames and validates magic numbers and struct byte lengths on receipt. |
| **`TCP/`** | `TcpStreamFramer.h` | `FTcpStreamFramer`: handles TCP byte-stream fragmentation and packet coalescing across non-blocking `recv()` calls; validates `PACKET_MAGIC` and max payload bounds (`4096 B`) before extracting complete frames via $O(n)$ `RemovePrefix()`. |
| **`TCP/`** | `TcpSocketUtils.h` | WinSock2 non-blocking TCP socket helpers (`CreateListenSocket` with `SO_REUSEADDR`/`FIONBIO`, bounded `select()` `ConnectClientNonBlocking`, partial-write loop `SendAll`, `CloseSocketSafe`). |
| **`UDP/`** | `UdpSequenceTracker.h` | `FUdpSequenceTracker`: rejects stale/duplicate/out-of-order UDP datagrams (`Seq <= LastAcceptedSeq`) and computes packet drop gaps (`Seq - LastAcceptedSeq - 1`). |
| **`UDP/`** | `UdpSocketUtils.h` | WinSock2 UDP helpers (`CreateBoundNonBlockingSocket`, `SendDatagram`, `ReceiveDatagram`, and `DiscoverLanServer` using loopback + `INADDR_BROADCAST` `UdpLanDiscoverReq`/`Ack`). |
| **`ClientServer/`** | `ProtocolContract.h` | Shared protocol timing and authority contract (`60 Hz` fixed tick, `35 ms` interpolation delay, `5.0 s` unassigned TCP handshake timeout, `1.0 s` ping interval, server-authoritative combat & elimination rules). |
| **`MatchManagement/`** | `MatchRouter.h` | `TMatchRouter` (using `IceBrawlerDSA::TCustomHashMap`) and `FMatchSlotSummary`: routes incoming TCP/UDP packets to the player's assigned `MatchId` in $O(1)$ average time, enforcing up to **5 concurrent isolated LAN matches** per server. |
| **`Monitoring/`** | `NetworkMonitor.h` | `FLatencyTracker` (16-sample circular queue sliding RTT window) and `FNetworkMonitor` (sent/received packets & bytes, dropped packets, out-of-order, and invalid stream counters). |

---

## Match Isolation & Multi-Match Flow
1. **LAN Discovery:** Client broadcasts `UdpLanDiscoverReq` on UDP `7778` (`UdpUtils::DiscoverLanServer`); non-solo servers reply with `UdpLanDiscoverAck`.
2. **TCP Handshake & Capacity Control:** Server accepts sockets up to `MAX_SERVER_PLAYERS + 16` (`41`), assigns `PlayerId` (`TcpConnectAck`), and awaits `TcpConnectReq(PlayerName)`.
   - `FMatchManager` places the player into an open `Matchmaking` slot (`< 5` players), or allocates a fresh slot up to `5` concurrent matches (`MatchId = 1..5+`).
   - Duplicate names inside the same match receive `TcpConnectReject`; if all `5/5` match slots are busy, applicants receive an explicit capacity `TcpConnectReject` without disturbing active matches.
3. **Isolated Gameplay & Dynamic Reclamation:** TCP broadcasts (`BroadcastTcpToMatch`) and UDP 60 Hz snapshots (`BroadcastUdpSnapshotToMatch`) carry and filter by `MatchId`. Empty match slots are automatically unregistered from `TMatchRouter` and reclaimed.

---

## Verification
- Serialization, TCP framing (fragmentation/coalescing/corrupt stream), UDP sequence validation, Match ID routing, and Latency monitor unit tests: [`Shared/Tests/TestNet.cpp`](../../Shared/Tests/TestNet.cpp) (`TestNet_run.exe`).
- Full 3-round gameplay + 5-match concurrency/isolation/reclamation integration suite: [`Shared/Tests/TestServerIntegration.cpp`](../../Shared/Tests/TestServerIntegration.cpp) (`TestServerIntegration_final3.exe`).
