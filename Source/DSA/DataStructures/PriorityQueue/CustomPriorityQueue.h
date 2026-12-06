#pragma once

#include "../DynamicArray/CustomDynamicArray.h"
#include <cstddef>

namespace IceBrawlerDSA
{
	template <typename T>
	struct TMinHeapComparator
	{
		bool operator()(const T& A, const T& B) const noexcept
		{
			return A < B;
		}
	};

	/**
	 * Custom Binary Heap Priority Queue backed by TCustomDynamicArray (zero STL dependency).
	 * Used for time-ordered scheduled server events (knockdown recovery, zero-HP expiration).
	 *
	 * Complexity:
	 * - Push (SiftUp): O(log n).
	 * - Pop (SiftDown): O(log n).
	 * - Top: O(1).
	 * - Space: O(n).
	 */
	template <typename T, typename Comparator = TMinHeapComparator<T>>
	class TCustomPriorityQueue
	{
	public:
		TCustomPriorityQueue() = default;

		void Push(const T& Value)
		{
			Heap.PushBack(Value);
			SiftUp(Heap.Size() - 1);
		}

		bool Pop(T& OutTop)
		{
			if (Heap.IsEmpty())
			{
				return false;
			}
			OutTop = Heap[0];
			const size_t LastIndex = Heap.Size() - 1;
			if (LastIndex > 0)
			{
				Heap[0] = Heap[LastIndex];
			}
			Heap.PopBack();
			if (!Heap.IsEmpty())
			{
				SiftDown(0);
			}
			return true;
		}

		const T* Top() const noexcept
		{
			return Heap.IsEmpty() ? nullptr : &Heap[0];
		}

		void Clear() noexcept
		{
			Heap.Clear();
		}

		bool IsEmpty() const noexcept { return Heap.IsEmpty(); }
		size_t Size() const noexcept { return Heap.Size(); }

	private:
		void SiftUp(size_t Index)
		{
			while (Index > 0)
			{
				const size_t Parent = (Index - 1) / 2;
				if (Compare(Heap[Index], Heap[Parent]))
				{
					T Temp = Heap[Index];
					Heap[Index] = Heap[Parent];
					Heap[Parent] = Temp;
					Index = Parent;
				}
				else
				{
					break;
				}
			}
		}

		void SiftDown(size_t Index)
		{
			const size_t Count = Heap.Size();
			while (true)
			{
				const size_t Left = 2 * Index + 1;
				const size_t Right = 2 * Index + 2;
				size_t Best = Index;

				if (Left < Count && Compare(Heap[Left], Heap[Best]))
				{
					Best = Left;
				}
				if (Right < Count && Compare(Heap[Right], Heap[Best]))
				{
					Best = Right;
				}
				if (Best == Index)
				{
					break;
				}
				T Temp = Heap[Index];
				Heap[Index] = Heap[Best];
				Heap[Best] = Temp;
				Index = Best;
			}
		}

		TCustomDynamicArray<T> Heap;
		Comparator Compare;
	};
}
