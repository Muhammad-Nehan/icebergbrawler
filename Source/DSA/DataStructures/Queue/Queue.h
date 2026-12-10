#pragma once

#include "../LinkedList/SinglyLinkedList.h"
#include <cstddef>
#include <utility>

namespace IceBrawlerDSA
{
	/**
	 * Custom FIFO Queue backed by SinglyLinkedList (zero STL dependency).
	 * Preserves strict FIFO ordering for network packet event processing.
	 *
	 * Complexity:
	 * - Enqueue: O(1) via Tail insertion.
	 * - Dequeue: O(1) via Head removal.
	 * - Front: O(1).
	 * - Space: O(n).
	 */
	template <typename T>
	class Queue
	{
	public:
		Queue() = default;
		~Queue() = default;

		Queue(const Queue&) = delete;
		Queue& operator=(const Queue&) = delete;

		void Enqueue(const T& Value)
		{
			List.PushBack(Value);
		}

		void Enqueue(T&& Value)
		{
			List.PushBack(static_cast<T&&>(Value));
		}

		bool Dequeue(T& OutValue)
		{
			return List.PopFront(OutValue);
		}

		T* Front() noexcept
		{
			return List.Front();
		}

		const T* Front() const noexcept
		{
			return List.Front();
		}

		void Clear() noexcept
		{
			List.Clear();
		}

		bool IsEmpty() const noexcept { return List.IsEmpty(); }
		size_t Size() const noexcept { return List.Size(); }

	private:
		SinglyLinkedList<T> List;
	};
}
