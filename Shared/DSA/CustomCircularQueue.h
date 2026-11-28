#pragma once

#include <cstddef>

namespace IceBrawlerDSA
{
	/**
	 * Custom fixed-capacity Circular Queue (Ring Buffer).
	 * O(1) Enqueue, O(1) OverwriteEnqueue, O(1) Dequeue, O(1) indexed lookback.
	 * Used for UDP snapshot history, network latency ring buffers, and recurring events.
	 */
	template <typename T, size_t MaxCapacity>
	class TCustomCircularQueue
	{
	public:
		TCustomCircularQueue() noexcept
			: HeadIndex(0), TailIndex(0), Count(0)
		{
		}

		bool Enqueue(const T& Value)
		{
			if (IsFull())
			{
				return false;
			}
			Buffer[TailIndex] = Value;
			TailIndex = (TailIndex + 1) % MaxCapacity;
			++Count;
			return true;
		}

		void OverwriteEnqueue(const T& Value)
		{
			if (IsFull())
			{
				HeadIndex = (HeadIndex + 1) % MaxCapacity;
				--Count;
			}
			Buffer[TailIndex] = Value;
			TailIndex = (TailIndex + 1) % MaxCapacity;
			++Count;
		}

		bool Dequeue(T& OutValue)
		{
			if (IsEmpty())
			{
				return false;
			}
			OutValue = Buffer[HeadIndex];
			HeadIndex = (HeadIndex + 1) % MaxCapacity;
			--Count;
			return true;
		}

		const T* Peek() const noexcept
		{
			return IsEmpty() ? nullptr : &Buffer[HeadIndex];
		}

		const T* At(size_t LogicalIndex) const noexcept
		{
			if (LogicalIndex >= Count)
			{
				return nullptr;
			}
			const size_t PhysicalIndex = (HeadIndex + LogicalIndex) % MaxCapacity;
			return &Buffer[PhysicalIndex];
		}

		void Clear() noexcept
		{
			HeadIndex = 0;
			TailIndex = 0;
			Count = 0;
		}

		bool IsEmpty() const noexcept { return Count == 0; }
		bool IsFull() const noexcept { return Count == MaxCapacity; }
		size_t Size() const noexcept { return Count; }
		constexpr size_t Capacity() const noexcept { return MaxCapacity; }

	private:
		T Buffer[MaxCapacity]{};
		size_t HeadIndex;
		size_t TailIndex;
		size_t Count;
	};
}
