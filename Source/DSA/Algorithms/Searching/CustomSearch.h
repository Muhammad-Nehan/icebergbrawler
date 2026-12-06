#pragma once

#include <cstddef>
#include <cstdint>

namespace IceBrawlerDSA
{
	/**
	 * Custom Searching Algorithms (Binary Search, Indexed LowerBound, Linear Search).
	 *
	 * Complexity:
	 * - BinarySearch / LowerBoundIndexed: O(log n) time, O(1) space.
	 * - LinearSearch: O(n) time, O(1) space (unsorted fallback).
	 */
	class FCustomSearch
	{
	public:
		/** Iterative Binary Search on a sorted array by extracted key; returns index or -1. */
		template <typename T, typename KeyT, typename KeyExtractor>
		static int64_t BinarySearch(
			const T* SortedData,
			size_t Count,
			const KeyT& TargetKey,
			KeyExtractor&& GetKey) noexcept
		{
			if (SortedData == nullptr || Count == 0)
			{
				return -1;
			}
			size_t Low = 0;
			size_t High = Count;
			while (Low < High)
			{
				const size_t Mid = Low + (High - Low) / 2;
				const KeyT& MidKey = GetKey(SortedData[Mid]);
				if (MidKey < TargetKey)
				{
					Low = Mid + 1;
				}
				else if (TargetKey < MidKey)
				{
					High = Mid;
				}
				else
				{
					return static_cast<int64_t>(Mid);
				}
			}
			return -1;
		}

		/** Iterative Binary Search on a sorted array of values; returns index or -1. */
		template <typename T>
		static int64_t BinarySearch(const T* SortedData, size_t Count, const T& Target) noexcept
		{
			return BinarySearch(SortedData, Count, Target, [](const T& Item) -> const T& { return Item; });
		}

		/**
		 * Binary lower-bound search over any indexed non-decreasing sequence (such as a circular queue).
		 * Returns the smallest index in [0, Count] whose key >= Target (or Count if all elements < Target).
		 */
		template <typename Accessor, typename ValueT>
		static size_t LowerBoundIndexed(size_t Count, Accessor&& GetValueAt, const ValueT& Target) noexcept
		{
			size_t Low = 0;
			size_t High = Count;
			while (Low < High)
			{
				const size_t Mid = Low + (High - Low) / 2;
				if (GetValueAt(Mid) < Target)
				{
					Low = Mid + 1;
				}
				else
				{
					High = Mid;
				}
			}
			return Low;
		}

		/** Linear Search on an unsorted range; returns first matching index or -1. */
		template <typename T, typename Predicate>
		static int64_t LinearSearch(const T* Data, size_t Count, Predicate&& Match) noexcept
		{
			if (Data == nullptr)
			{
				return -1;
			}
			for (size_t i = 0; i < Count; ++i)
			{
				if (Match(Data[i]))
				{
					return static_cast<int64_t>(i);
				}
			}
			return -1;
		}
	};
}
