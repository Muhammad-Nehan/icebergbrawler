#include "../DSA/CustomDynamicArray.h"
#include "../DSA/CustomHashMap.h"
#include "../DSA/CustomQueue.h"
#include "../DSA/CustomCircularQueue.h"
#include "../DSA/CustomDoublyLinkedList.h"
#include "../DSA/CustomPriorityQueue.h"
#include "../DSA/CustomSort.h"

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

	assert(Arr.PopBack());
	assert(Arr.Size() == 19);
	Arr.Clear();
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

int main()
{
	TestDynamicArray();
	TestHashMap();
	TestQueueAndCircularQueue();
	TestDoublyLinkedList();
	TestPriorityQueue();
	TestMergeSortLeaderboard();
	std::printf("All Custom DSA unit tests PASSED!\n");
	return 0;
}
