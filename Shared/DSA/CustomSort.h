#pragma once

#include "CustomDynamicArray.h"
#include <cstddef>

namespace IceBrawlerDSA
{
	/**
	 * Custom Sorting Algorithms (Merge Sort + Insertion Sort).
	 *
	 * Merge Sort Complexity:
	 * - Time: O(n log n) best, average, and worst case.
	 * - Space: O(n) auxiliary buffer.
	 * - Stability: Stable (preserves relative order of equal keys, ideal for multi-key tie-breaking).
	 *
	 * Used for calculating round placements and final cumulative leaderboards.
	 */
	class FCustomSort
	{
	public:
		template <typename T, typename Comparator>
		static void InsertionSort(T* Data, size_t Count, Comparator&& Comp)
		{
			for (size_t i = 1; i < Count; ++i)
			{
				T Key = Data[i];
				size_t j = i;
				while (j > 0 && Comp(Key, Data[j - 1]))
				{
					Data[j] = Data[j - 1];
					--j;
				}
				Data[j] = Key;
			}
		}

		template <typename T, typename Comparator>
		static void MergeSort(T* Data, size_t Count, Comparator&& Comp)
		{
			if (Count <= 1)
			{
				return;
			}
			TCustomDynamicArray<T> Scratch(Count);
			for (size_t i = 0; i < Count; ++i)
			{
				Scratch.PushBack(Data[i]);
			}
			MergeSortRange(Data, Scratch.RawData(), 0, Count - 1, Comp);
		}

		template <typename T, typename Comparator>
		static void MergeSort(TCustomDynamicArray<T>& Array, Comparator&& Comp)
		{
			if (Array.Size() > 1)
			{
				MergeSort(Array.RawData(), Array.Size(), Comp);
			}
		}

	private:
		template <typename T, typename Comparator>
		static void MergeSortRange(T* Data, T* Scratch, size_t Left, size_t Right, Comparator& Comp)
		{
			if (Left >= Right)
			{
				return;
			}
			const size_t Mid = Left + (Right - Left) / 2;
			MergeSortRange(Data, Scratch, Left, Mid, Comp);
			MergeSortRange(Data, Scratch, Mid + 1, Right, Comp);
			Merge(Data, Scratch, Left, Mid, Right, Comp);
		}

		template <typename T, typename Comparator>
		static void Merge(T* Data, T* Scratch, size_t Left, size_t Mid, size_t Right, Comparator& Comp)
		{
			for (size_t i = Left; i <= Right; ++i)
			{
				Scratch[i] = Data[i];
			}

			size_t i = Left;
			size_t j = Mid + 1;
			size_t k = Left;

			while (i <= Mid && j <= Right)
			{
				// <= equivalent via !Comp(Scratch[j], Scratch[i]) keeps MergeSort stable
				if (!Comp(Scratch[j], Scratch[i]))
				{
					Data[k++] = Scratch[i++];
				}
				else
				{
					Data[k++] = Scratch[j++];
				}
			}

			while (i <= Mid)
			{
				Data[k++] = Scratch[i++];
			}
			while (j <= Right)
			{
				Data[k++] = Scratch[j++];
			}
		}
	};
}
