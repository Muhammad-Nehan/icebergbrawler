#pragma once

#include <cstddef>
#include <utility>

namespace IceBrawlerDSA
{
	/**
	 * Custom linked FIFO Queue (no STL containers).
	 * O(1) Enqueue, O(1) Dequeue, O(1) Front.
	 */
	template <typename T>
	class TCustomQueue
	{
	private:
		struct FNode
		{
			T Data;
			FNode* Next;

			explicit FNode(const T& InData) : Data(InData), Next(nullptr) {}
			explicit FNode(T&& InData) : Data(static_cast<T&&>(InData)), Next(nullptr) {}
		};

	public:
		TCustomQueue() noexcept
			: Head(nullptr), Tail(nullptr), Count(0)
		{
		}

		~TCustomQueue()
		{
			Clear();
		}

		TCustomQueue(const TCustomQueue&) = delete;
		TCustomQueue& operator=(const TCustomQueue&) = delete;

		void Enqueue(const T& Value)
		{
			FNode* Node = new FNode(Value);
			if (Tail == nullptr)
			{
				Head = Tail = Node;
			}
			else
			{
				Tail->Next = Node;
				Tail = Node;
			}
			++Count;
		}

		void Enqueue(T&& Value)
		{
			FNode* Node = new FNode(static_cast<T&&>(Value));
			if (Tail == nullptr)
			{
				Head = Tail = Node;
			}
			else
			{
				Tail->Next = Node;
				Tail = Node;
			}
			++Count;
		}

		bool Dequeue(T& OutValue)
		{
			if (Head == nullptr)
			{
				return false;
			}
			FNode* OldHead = Head;
			OutValue = static_cast<T&&>(OldHead->Data);
			Head = Head->Next;
			if (Head == nullptr)
			{
				Tail = nullptr;
			}
			delete OldHead;
			--Count;
			return true;
		}

		T* Front() noexcept
		{
			return (Head != nullptr) ? &Head->Data : nullptr;
		}

		const T* Front() const noexcept
		{
			return (Head != nullptr) ? &Head->Data : nullptr;
		}

		void Clear() noexcept
		{
			while (Head != nullptr)
			{
				FNode* NextNode = Head->Next;
				delete Head;
				Head = NextNode;
			}
			Tail = nullptr;
			Count = 0;
		}

		bool IsEmpty() const noexcept { return Count == 0; }
		size_t Size() const noexcept { return Count; }

	private:
		FNode* Head;
		FNode* Tail;
		size_t Count;
	};
}
