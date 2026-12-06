#pragma once

#include "../../DataStructures/DynamicArray/CustomDynamicArray.h"
#include <cstddef>
#include <utility>

namespace IceBrawlerDSA
{
	/**
	 * Custom Sorting Algorithms (Insertion Sort, Merge Sort, and Quick Sort).
	 *
	 * Complexity:
	 * - Merge Sort: O(n log n) best/average/worst time, O(n) auxiliary space, Stable.
	 *   Used for round placements and cumulative leaderboard multi-key tie-breaking.
	 * - Quick Sort: O(n log n) average / O(n^2) worst time, O(log n) stack space, In-place.
	 *   Uses median-of-three pivot selection and tail-call optimization across all n >= 3 ranges.
	 *   Used to sort outgoing UDP world snapshot player entries by PlayerId for O(log n) Binary Search.
	 * - Insertion Sort: O(n^2) worst / O(n) nearly-sorted time, O(1) space, Stable.
	 */
	class FCustomSort
	{
	public:
		template <typename T, typename Comparator>
		static void InsertionSort(T* Data, size_t Count, Comparator&& Comp)
		{
			for (size_t i = 1; i < Count; ++i)
			{
				T Key = static_cast<T&&>(Data[i]);
				size_t j = i;
				while (j > 0 && Comp(Key, Data[j - 1]))
				{
					Data[j] = static_cast<T&&>(Data[j - 1]);
					--j;
				}
				Data[j] = static_cast<T&&>(Key);
			}
		}

		template <typename T, typename Comparator>
		static void MergeSort(T* Data, size_t Count, Comparator&& Comp)
		{
			if (Data == nullptr || Count <= 1)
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

		template <typename T, typename Comparator>
		static void QuickSort(T* Data, size_t Count, Comparator&& Comp)
		{
			if (Data == nullptr || Count <= 1)
			{
				return;
			}
			QuickSortRange(Data, 0, static_cast<int64_t>(Count - 1), Comp);
		}

		template <typename T, typename Comparator>
		static void QuickSort(TCustomDynamicArray<T>& Array, Comparator&& Comp)
		{
			if (Array.Size() > 1)
			{
				QuickSort(Array.RawData(), Array.Size(), Comp);
			}
		}

	private:
		template <typename T>
		static void SwapElements(T& A, T& B) noexcept
		{
			T Temp = static_cast<T&&>(A);
			A = static_cast<T&&>(B);
			B = static_cast<T&&>(Temp);
		}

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

		template <typename T, typename Comparator>
		static void QuickSortRange(T* Data, int64_t Left, int64_t Right, Comparator& Comp)
		{
			while (Left < Right)
			{
				if (Left + 1 == Right)
				{
					if (Comp(Data[Right], Data[Left]))
					{
						SwapElements(Data[Left], Data[Right]);
					}
					return;
				}

				const int64_t Mid = Left + (Right - Left) / 2;
				if (Comp(Data[Mid], Data[Left]))
				{
					SwapElements(Data[Left], Data[Mid]);
				}
				if (Comp(Data[Right], Data[Left]))
				{
					SwapElements(Data[Left], Data[Right]);
				}
				if (Comp(Data[Right], Data[Mid]))
				{
					SwapElements(Data[Mid], Data[Right]);
				}

				// Move true median-of-three pivot from Mid to Right for Lomuto partition
				SwapElements(Data[Mid], Data[Right]);
				const T Pivot = Data[Right];
				int64_t Store = Left;
				for (int64_t i = Left; i < Right; ++i)
				{
					if (Comp(Data[i], Pivot))
					{
						SwapElements(Data[i], Data[Store]);
						++Store;
					}
				}
				SwapElements(Data[Store], Data[Right]);

				// Tail-call optimize the larger partition so recursion stack stays O(log n)
				if ((Store - Left) < (Right - Store))
				{
					QuickSortRange(Data, Left, Store - 1, Comp);
					Left = Store + 1;
				}
				else
				{
					QuickSortRange(Data, Store + 1, Right, Comp);
					Right = Store - 1;
				}
			}
		}
	};
}
