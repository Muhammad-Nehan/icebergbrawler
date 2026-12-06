#include "../../Source/DSA/DataStructures/DynamicArray/CustomDynamicArray.h"
#include "../../Source/DSA/DataStructures/HashTable/CustomHashMap.h"
#include "../../Source/DSA/DataStructures/Queue/CustomQueue.h"
#include "../../Source/DSA/DataStructures/CircularQueue/CustomCircularQueue.h"
#include "../../Source/DSA/DataStructures/LinkedList/CustomSinglyLinkedList.h"
#include "../../Source/DSA/DataStructures/LinkedList/CustomDoublyLinkedList.h"
#include "../../Source/DSA/DataStructures/PriorityQueue/CustomPriorityQueue.h"
#include "../../Source/DSA/Algorithms/Sorting/CustomSort.h"
#include "../../Source/DSA/Algorithms/Searching/CustomSearch.h"

#include <cassert>
#include <cstdio>

using namespace IceBrawlerDSA;

static void TestDynamicArray()
{
	TCustomDynamicArray<int> Arr(2);
	assert(Arr.IsEmpty());
	for (int i = 0; i < 20; ++i)
	{
		Arr.PushBack(i * 10);
	}
	assert(Arr.Size() == 20);
	assert(Arr[5] == 50);
	assert(Arr.Find(130) == 13);
	assert(Arr.Find(999) == -1);

	assert(Arr.InsertAt(2, 777));
	assert(Arr[2] == 777);
	assert(Arr[3] == 20);

	assert(Arr.RemoveAt(2));
	assert(Arr[2] == 20);

	Arr.RemovePrefix(3); // Removes indices 0,1,2 (0,10,20)
	assert(Arr[0] == 30);
	assert(Arr.Size() == 17);

	assert(Arr.PopBack());
	assert(Arr.Size() == 16);
	Arr.RemovePrefix(999);
	assert(Arr.IsEmpty());
}

static void TestHashMap()
{
	TCustomHashMap<uint32_t, int> Map(4);
	for (uint32_t i = 1; i <= 50; ++i)
	{
		assert(Map.Insert(i, static_cast<int>(i * 100)));
	}
	assert(Map.Size() == 50);
	for (uint32_t i = 1; i <= 50; ++i)
	{
		int* Val = Map.Find(i);
		assert(Val != nullptr && *Val == static_cast<int>(i * 100));
	}
	// Update existing
	assert(!Map.Insert(10, 9999));
	assert(*Map.Find(10) == 9999);

	// Remove & re-insert (tombstone reuse)
	assert(Map.Remove(10));
	assert(!Map.Contains(10));
	assert(Map.Size() == 49);
	assert(Map.Insert(10, 1234));
	assert(*Map.Find(10) == 1234);
	assert(Map.Size() == 50);
}

static void TestQueueAndCircularQueue()
{
	TCustomQueue<int> Q;
	assert(Q.IsEmpty());
	Q.Enqueue(1);
	Q.Enqueue(2);
	Q.Enqueue(3);
	assert(Q.Size() == 3);
	int Out = 0;
	assert(Q.Dequeue(Out) && Out == 1);
	assert(Q.Dequeue(Out) && Out == 2);
	assert(*Q.Front() == 3);
	assert(Q.Dequeue(Out) && Out == 3);
	assert(!Q.Dequeue(Out));

	TCustomCircularQueue<int, 4> CQ;
	assert(CQ.Enqueue(10));
	assert(CQ.Enqueue(20));
	assert(CQ.Enqueue(30));
	assert(CQ.Enqueue(40));
	assert(!CQ.Enqueue(50)); // full
	CQ.OverwriteEnqueue(50); // overwrites 10
	assert(CQ.Size() == 4);
	assert(*CQ.At(0) == 20);
	assert(*CQ.At(3) == 50);
	assert(CQ.Dequeue(Out) && Out == 20);
	assert(CQ.Size() == 3);
}

static void TestDoublyLinkedList()
{
	TCustomDoublyLinkedList<int> List;
	List.PushBack(2);
	List.PushBack(3);
	List.PushFront(1);
	assert(List.Size() == 3);

	int Sum = 0;
	List.ForEach([&Sum](const int& V) { Sum += V; });
	assert(Sum == 6);

	assert(List.RemoveIf([](const int& V) { return V == 2; }));
	assert(List.Size() == 2);
	assert(List.GetHead()->Data == 1);
	assert(List.GetTail()->Data == 3);
}

static void TestPriorityQueue()
{
	struct FEvent
	{
		double TriggerTime;
		int Id;
		bool operator<(const FEvent& Other) const { return TriggerTime < Other.TriggerTime; }
	};

	TCustomPriorityQueue<FEvent> PQ;
	PQ.Push({5.0, 1});
	PQ.Push({1.5, 2});
	PQ.Push({3.0, 3});
	PQ.Push({0.5, 4});

	FEvent Ev{};
	assert(PQ.Pop(Ev) && Ev.Id == 4);
	assert(PQ.Pop(Ev) && Ev.Id == 2);
	assert(PQ.Pop(Ev) && Ev.Id == 3);
	assert(PQ.Pop(Ev) && Ev.Id == 1);
	assert(PQ.IsEmpty());
}

static void TestMergeSortLeaderboard()
{
	struct FScoreEntry
	{
		uint32_t PlayerId;
		int TotalPoints;
		int FirstPlaces;
	};

	TCustomDynamicArray<FScoreEntry> Entries;
	Entries.PushBack({1, 200, 1});
	Entries.PushBack({2, 260, 2});
	Entries.PushBack({3, 200, 2});
	Entries.PushBack({4, 140, 0});
	Entries.PushBack({5, 260, 1});

	FCustomSort::MergeSort(Entries, [](const FScoreEntry& A, const FScoreEntry& B)
	{
		if (A.TotalPoints != B.TotalPoints)
		{
			return A.TotalPoints > B.TotalPoints;
		}
		if (A.FirstPlaces != B.FirstPlaces)
		{
			return A.FirstPlaces > B.FirstPlaces;
		}
		return A.PlayerId < B.PlayerId;
	});

	assert(Entries[0].PlayerId == 2); // 260, 2 firsts
	assert(Entries[1].PlayerId == 5); // 260, 1 first
	assert(Entries[2].PlayerId == 3); // 200, 2 firsts
	assert(Entries[3].PlayerId == 1); // 200, 1 first
	assert(Entries[4].PlayerId == 4); // 140
}

static void TestSinglyLinkedList()
{
	TCustomSinglyLinkedList<int> List;
	assert(List.IsEmpty());
	List.PushBack(20);
	List.PushBack(30);
	List.PushFront(10);
	assert(List.Size() == 3);
	assert(*List.Front() == 10);

	int Popped = 0;
	assert(List.PopFront(Popped) && Popped == 10);
	assert(List.Size() == 2);
	List.PushBack(40);
	assert(List.RemoveIf([](const int& V) { return V == 30; }));
	assert(List.Size() == 2);
	assert(List.PopFront(Popped) && Popped == 20);
	assert(List.PopFront(Popped) && Popped == 40);
	assert(!List.PopFront(Popped));
}

static void TestQuickSortAndBinarySearch()
{
	TCustomDynamicArray<int> EmptyArr;
	FCustomSort::QuickSort(EmptyArr, [](int A, int B) { return A < B; });
	assert(FCustomSearch::BinarySearch(EmptyArr.RawData(), EmptyArr.Size(), 5) == -1);

	int Single = 42;
	FCustomSort::QuickSort(&Single, 1, [](int A, int B) { return A < B; });
	assert(FCustomSearch::BinarySearch(&Single, 1, 42) == 0);
	assert(FCustomSearch::BinarySearch(&Single, 1, 99) == -1);

	int Pair[2] = { 9, 3 };
	FCustomSort::QuickSort(Pair, 2, [](int A, int B) { return A < B; });
	assert(Pair[0] == 3 && Pair[1] == 9);

	int Trio[3] = { 30, 10, 20 };
	FCustomSort::QuickSort(Trio, 3, [](int A, int B) { return A < B; });
	assert(Trio[0] == 10 && Trio[1] == 20 && Trio[2] == 30);

	int Five[5] = { 5, 2, 4, 1, 3 };
	FCustomSort::QuickSort(Five, 5, [](int A, int B) { return A < B; });
	for (int i = 0; i < 5; ++i) assert(Five[i] == i + 1);

	// Reverse-sorted + duplicates
	int Arr[16] = { 90, 40, 70, 10, 40, 20, 80, 50, 30, 60, 10, 90, 5, 15, 25, 35 };
	FCustomSort::QuickSort(Arr, 16, [](int A, int B) { return A < B; });
	for (int i = 1; i < 16; ++i)
	{
		assert(Arr[i - 1] <= Arr[i]);
	}

	assert(FCustomSearch::BinarySearch(Arr, 16, 5) == 0);
	assert(FCustomSearch::BinarySearch(Arr, 16, 90) >= 14);
	assert(FCustomSearch::BinarySearch(Arr, 16, 50) != -1);
	assert(FCustomSearch::BinarySearch(Arr, 16, 55) == -1);

	// LowerBoundIndexed over monotonically increasing circular queue
	TCustomCircularQueue<double, 8> Timestamps;
	Timestamps.OverwriteEnqueue(1.0);
	Timestamps.OverwriteEnqueue(2.5);
	Timestamps.OverwriteEnqueue(4.0);
	Timestamps.OverwriteEnqueue(7.5);
	const size_t LB = FCustomSearch::LowerBoundIndexed(
		Timestamps.Size(),
		[&](size_t Idx) { return *Timestamps.At(Idx); },
		3.0);
	assert(LB == 2); // 4.0 >= 3.0 while 2.5 < 3.0
}

int main()
{
	TestDynamicArray();
	TestHashMap();
	TestQueueAndCircularQueue();
	TestSinglyLinkedList();
	TestDoublyLinkedList();
	TestPriorityQueue();
	TestMergeSortLeaderboard();
	TestQuickSortAndBinarySearch();
	std::printf("All Custom DSA unit tests PASSED!\n");
	return 0;
}
