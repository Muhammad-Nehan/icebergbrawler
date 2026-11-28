# Iceberg Brawler — Architecture, DSA & Computer Networks Documentation

## 1. Custom Data Structures & Algorithms (`Shared/DSA/`)
All data structures are implemented from scratch in pure C++ without STL containers (`<vector>`, `<unordered_map>`, `<queue>`, `<list>`, `<algorithm>` are not used).

| Class | File | Application | Time Complexity | Space Complexity |
|---|---|---|---|---|
| `TCustomDynamicArray<T>` | `Shared/DSA/CustomDynamicArray.h` | Packet byte buffers, ranked player arrays, heap backing store | `PushBack`: $O(1)$ amortized; `RemoveAt`/`Find`: $O(n)$; `[]`: $O(1)$ | $O(n)$ |
| `TCustomHashMap<K, V>` | `Shared/DSA/CustomHashMap.h` | `PlayerId -> FServerPlayer*` lookup on server; `PlayerId -> AAnimalBrawlerCharacter*` on client | `Insert`/`Find`/`Remove`: $O(1)$ avg, $O(n)$ worst | $O(n)$ (rehashes at $>0.7$ load) |
| `TCustomQueue<T>` | `Shared/DSA/CustomQueue.h` | Ordered incoming TCP/UDP network event processing (`EventQueue`) | `Enqueue`/`Dequeue`/`Front`: $O(1)$ | $O(n)$ |
| `TCustomCircularQueue<T, N>` | `Shared/DSA/CustomCircularQueue.h` | Fixed-capacity rolling RTT latency buffer (`N=16`) & UDP snapshot history (`N=16`) | `Enqueue`/`OverwriteEnqueue`/`Dequeue`/`At`: $O(1)$ | $O(N)$ fixed |
| `TCustomDoublyLinkedList<T>` | `Shared/DSA/CustomDoublyLinkedList.h` | Active connected player session list (`ActivePlayers`) | `PushBack`/`PushFront`/`RemoveNode`: $O(1)$; `FindIf`: $O(n)$ | $O(n)$ |
| `TCustomPriorityQueue<T>` | `Shared/DSA/CustomPriorityQueue.h` | Binary min-heap for time-ordered knockdown recovery & 0-HP expiration events | `Push`/`Pop`: $O(\log n)$; `Top`: $O(1)$ | $O(n)$ |
| `FCustomSort::MergeSort` | `Shared/DSA/CustomSort.h` | Round placement ranking & cumulative leaderboard with multi-key tie-breaking | $O(n \log n)$ best/avg/worst; **Stable** | $O(n)$ auxiliary |

## 2. Custom Winsock2 TCP + UDP Protocol (`Shared/Net/`)
- **TCP Port `7777` (Reliable)**: Connection handshake (`TcpConnectReq`/`TcpConnectAck`), Matchmaking state, Pre-Match Lobby state, Unique Character Selection (`TcpSelectCharacterReq`/`Ack`), Round Start/End, Combat Events, Eliminations, Match End, Ping/Pong.
- **UDP Port `7778` (Real-Time 60Hz)**: Client Inputs (`UdpClientInput`: MoveForward, MoveRight, ControlYawDeg, Buttons bitmask) and Server Authoritative Snapshots (`UdpWorldSnapshot`: ServerTick, Phase, Round, RemainingTime, up to 5 player transforms/velocities/states/HP/scores).
- **Reliability**: Sequence numbers reject stale/out-of-order/duplicate UDP packets; `FPacketHeader` (`Magic = 0x49425731`) validates framing and payload length.

## 3. Build & Run Instructions
1. **Dedicated Server**:
   - Run `ServerApp\IcebergServer.exe` (opens the Win32 Server Dashboard showing LAN IP, TCP/UDP ports, player table, and live packet stats).
2. **Unreal Engine 5.3 Client**:
   - Close Unreal Editor if Live Coding is active, then build `Dsa_sample_agEditor Win64 Development` via `D:\UE_5.3\Engine\Build\BatchFiles\Build.bat` (or open `Dsa_sample_ag.sln` in Visual Studio).
   - Launch the game (`ThirdPersonMap` with `IceBrawlerGameMode`), enter the server's LAN IP in the Main Menu, and click **PLAY / CONNECT**.
