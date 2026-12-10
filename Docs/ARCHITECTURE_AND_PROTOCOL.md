# Iceberg Brawler — Architecture, DSA & Computer Networks Documentation

## 1. Custom Data Structures & Algorithms (`Source/DSA/`)
All data structures are implemented from scratch in pure C++17 (`namespace IceBrawlerDSA`) without STL containers (`<vector>`, `<unordered_map>`, `<queue>`, `<list>`, `<algorithm>` are not used).

| Class | File | Application | Time Complexity | Space Complexity |
|---|---|---|---|---|
| `DynamicArray<T>` | `Source/DSA/DataStructures/DynamicArray/DynamicArray.h` | Packet byte buffers, TCP framing buffer, collision & ranked player arrays, heap backing store | `PushBack`: $O(1)$ amortized; `RemovePrefix`/`RemoveAt`/`Find`: $O(n)$; `[]`: $O(1)$ | $O(n)$ |
| `HashMap<K, V>` | `Source/DSA/DataStructures/HashTable/HashMap.h` | `PlayerId -> FServerPlayer*`, `MatchId -> FGameSimulation*`, `PlayerId -> AAnimalBrawlerCharacter*`, `PlayerId -> CacheIndex` | `Insert`/`Find`/`Remove`: $O(1)$ avg, $O(n)$ worst | $O(n)$ (rehashes at $>0.7$ load) |
| `SinglyLinkedList<T>` | `Source/DSA/DataStructures/LinkedList/SinglyLinkedList.h` | Backing list of `Queue<T>`, `ToDisconnect` batch cleanup, stale socket reaper | `PushFront`/`PushBack`/`PopFront`: $O(1)$; `RemoveIf`: $O(n)$ | $O(n)$ |
| `DoublyLinkedList<T>` | `Source/DSA/DataStructures/LinkedList/DoublyLinkedList.h` | Active connected player session list (`ActivePlayers`) | `PushBack`/`PushFront`/`RemoveNode`: $O(1)$; `FindIf`: $O(n)$ | $O(n)$ |
| `Queue<T>` | `Source/DSA/DataStructures/Queue/Queue.h` | Ordered incoming TCP/UDP network event processing (`EventQueue`) | `Enqueue`/`Dequeue`/`Front`: $O(1)$ | $O(n)$ |
| `CircularQueue<T, N>` | `Source/DSA/DataStructures/CircularQueue/CircularQueue.h` | Fixed-capacity rolling RTT latency buffer (`N=16`) & UDP snapshot history (`N=16`) | `Enqueue`/`OverwriteEnqueue`/`Dequeue`/`At`: $O(1)$ | $O(N)$ fixed |
| `BinaryHeap<T>` | `Source/DSA/DataStructures/BinaryHeap/BinaryHeap.h` | Binary min-heap for time-ordered knockdown recovery & 0-HP expiration events | `Push`/`Pop`: $O(\log n)$; `Top`: $O(1)$ | $O(n)$ |
| `Sort::MergeSort` / `QuickSort` | `Source/DSA/Algorithms/Sorting/Sort.h` | Round/podium placement ranking (`MergeSort`) & 60 Hz snapshot `PlayerId` sorting (`QuickSort`) | $O(n \log n)$ (`MergeSort` worst / `QuickSort` avg) | $O(n)$ / $O(\log n)$ |
| `Search::BinarySearch` / `LowerBoundIndexed` | `Source/DSA/Algorithms/Searching/Search.h` | Snapshot player lookup & 35 ms interpolation timestamp bracketing | $O(\log n)$ | $O(1)$ |

## 2. Custom Winsock2 TCP + UDP Protocol (`Source/CN/`)
- **TCP Port `7777` (Reliable)**: Connection handshake (`TcpConnectReq`/`TcpConnectAck`/`TcpConnectReject`), Matchmaking state, Pre-Match Lobby state, Unique Character Selection (`TcpSelectCharacterReq`/`Ack`), Round Start/End, Combat Events, Eliminations, Match End, Ping/Pong, Disconnect.
- **UDP Port `7778` (Real-Time 60Hz)**: LAN Broadcast Discovery (`UdpLanDiscoverReq`/`Ack`), Client Inputs (`UdpClientInput`: MoveForward, MoveRight, ControlYawDeg, Buttons bitmask), and Server Authoritative Match-Scoped Snapshots (`UdpWorldSnapshot`: ServerTick, MatchId, Phase, Round, RemainingTime, up to 5 player transforms/velocities/states/HP/scores).
- **Reliability**: Sequence numbers reject stale/out-of-order/duplicate UDP packets; `FPacketHeader` (`Magic = 0x49425731`) validates framing and payload length.

## 3. Build & Run Instructions
1. **Dedicated Server**:
   - Run `ServerApp\IcebergServer.exe` (opens the Win32 Server Dashboard showing LAN IP, TCP/UDP ports, up to 5 match slots, player table, and live packet stats).
2. **Unreal Engine 5.3 Client**:
   - Close Unreal Editor if Live Coding is active, then build `Semester_ProjectEditor Win64 Development` via `D:\UE_5.3\Engine\Build\BatchFiles\Build.bat` (or open `Semester_Project.sln` in Visual Studio).
   - Launch the game (`/Game/Maps/IcebergArena` with `IceBrawlerGameMode`), choose **LAN Match** or **Solo**, pick your animal contender, and brawl.
