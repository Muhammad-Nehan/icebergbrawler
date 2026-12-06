# Data Structures & Algorithms (DSA) Module — Iceberg Brawler

This directory contains custom, non-STL C++17 implementations (`namespace IceBrawlerDSA`) built from scratch and integrated directly into both the dedicated authoritative server (`ServerApp`) and Unreal Engine 5.3 client (`Source/Dsa_sample_ag`).

No STL containers (`std::vector`, `std::unordered_map`, `std::queue`, `std::priority_queue`, `std::list`, `std::sort`) are used anywhere in the custom server simulation, networking core, or match router.

---

## Implemented Data Structures & Algorithms

| Component | File | Key Technique | Time Complexity | Space Complexity | Real Game Usage |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Dynamic Array** | `DataStructures/DynamicArray/CustomDynamicArray.h` | Contiguous raw buffer with placement-new, 2x geometric growth, and single-pass `RemovePrefix()` | `PushBack` amortized $O(1)$; `[]` $O(1)$; `RemovePrefix` / `RemoveAt` $O(n)$ | $O(n)$ | TCP byte-stream framing buffer (`FTcpStreamFramer`), packet serialization buffers (`FPacketSerializer`), physics collision & ranking scratch arrays |
| **Hash Table / Hash Map** | `DataStructures/HashTable/CustomHashMap.h` | Open addressing with SplitMix64 integer hashing, linear probing, tombstone deletion, and rehashing at 70% load | Average $O(1)$ Insert / Find / Remove; Worst $O(n)$ | $O(n)$ | `PlayerMap` (`ServerNetwork.h`), `TMatchRouter` (`MatchRouter.h`), `SpawnedCharacters` (`IceBrawlerGameMode.h`), `PlayerIdToCacheIndex` (`CustomNetSubsystem.h`) |
| **Singly Linked List** | `DataStructures/LinkedList/CustomSinglyLinkedList.h` | Forward-linked nodes with `Head` and `Tail` pointers (`PushFront`, `PushBack`, `PopFront`, `RemoveIf`) | `PushFront` / `PushBack` / `PopFront` $O(1)$; `RemoveIf` $O(n)$ | $O(n)$ (1 pointer/node) | Underlying storage of `TCustomQueue`, `ToDisconnect` batch cleanup (`ServerNetwork.cpp`), stale unassigned socket reaper (`MatchManager.cpp`) |
| **Doubly Linked List** | `DataStructures/LinkedList/CustomDoublyLinkedList.h` | Bidirectional nodes with `Prev`/`Next` pointers enabling $O(1)$ arbitrary node unlinking | `PushBack` / `PushFront` / `RemoveNode` $O(1)$; `FindIf` / traversal $O(n)$ | $O(n)$ (2 pointers/node) | `ActivePlayers` session registry across all concurrent matches (`ServerNetwork.h`) |
| **FIFO Queue** | `DataStructures/Queue/CustomQueue.h` | Composed on top of `TCustomSinglyLinkedList` for strict FIFO dispatch | `Enqueue` / `Dequeue` / `Front` $O(1)$ | $O(n)$ | `EventQueue` buffering decoded incoming TCP and UDP packets between network polling and 60 Hz match simulation (`ServerNetwork.h`) |
| **Circular Queue (Ring Buffer)** | `DataStructures/CircularQueue/CustomCircularQueue.h` | Fixed inline array with modulo `HeadIndex`/`TailIndex` wrap and `OverwriteEnqueue` | `Enqueue` / `Dequeue` / `At` $O(1)$ | $O(K)$ fixed | 16-entry `SnapshotHistory` buffer for client entity interpolation (`CustomNetSubsystem.h`) and 16-sample sliding RTT window in `FLatencyTracker` (`NetworkMonitor.h`) |
| **Binary Heap Priority Queue** | `DataStructures/PriorityQueue/CustomPriorityQueue.h` | Min-heap over `TCustomDynamicArray` with `SiftUp` and `SiftDown` | `Push` / `Pop` $O(\log n)$; `Top` $O(1)$ | $O(n)$ | `ScheduledEvents` min-heap in `FGameSimulation` firing knockdown recoveries and zero-HP elimination timers in exact chronological order |
| **Sorting Algorithms** | `Algorithms/Sorting/CustomSort.h` | Stable **Merge Sort**, **Quick Sort** (median-of-three pivot + tail-call optimization), and **Insertion Sort** | Merge Sort $O(n \log n)$ worst; Quick Sort $O(n \log n)$ avg | Merge $O(n)$; Quick $O(\log n)$ | `MergeSort`: multi-key round & podium leaderboard ranking in `FGameSimulation::EndRound`. `QuickSort`: in-place ascending sort of `Snap.Players` by `PlayerId` in `BroadcastWorldSnapshot` |
| **Searching Algorithms** | `Algorithms/Searching/CustomSearch.h` | Iterative **Binary Search**, indexed **Lower-Bound Binary Search**, and Linear Search fallback | Binary / LowerBound $O(\log n)$; Linear $O(n)$ | $O(1)$ | `UCustomNetSubsystem::FindPlayerInSnap` ($O(\log n)$ `PlayerId` lookup in QuickSort-ordered snapshots) and `GetInterpolatedSnapshot` (`LowerBoundIndexed` timestamp bracketing on `SnapshotHistory`) |

---

## Verification
Unit tests covering all structures and edge cases live in [`Shared/Tests/TestDSA.cpp`](../../Shared/Tests/TestDSA.cpp) and run standalone via MSVC (`TestDSA_run.exe`).
