#pragma once

#include <cstddef>
#include <utility>

namespace IceBrawlerDSA
{
	/**
	 * Custom Singly Linked List maintaining both Head and Tail pointers (zero STL dependency).
	 * Lower per-node memory overhead than a doubly linked list for forward-only queues and batch lists.
	 *
	 * Complexity:
	 * - PushFront / PushBack / PopFront / Front: O(1).
	 * - RemoveIf / ForEach / Clear: O(n).
	 * - Space: O(n) with 1 pointer per node.
	 */
	template <typename T>
	class TCustomSinglyLinkedList
	{
	public:
		struct FNode
		{
			T Data;
			FNode* Next;

			explicit FNode(const T& InData) : Data(InData), Next(nullptr) {}
			explicit FNode(T&& InData) : Data(static_cast<T&&>(InData)), Next(nullptr) {}
		};

		TCustomSinglyLinkedList() noexcept
			: Head(nullptr), Tail(nullptr), Count(0)
		{
		}

		~TCustomSinglyLinkedList()
		{
			Clear();
		}

		TCustomSinglyLinkedList(const TCustomSinglyLinkedList&) = delete;
		TCustomSinglyLinkedList& operator=(const TCustomSinglyLinkedList&) = delete;

		void PushFront(const T& Value)
		{
			FNode* Node = new FNode(Value);
			LinkFront(Node);
		}

		void PushFront(T&& Value)
		{
			FNode* Node = new FNode(static_cast<T&&>(Value));
			LinkFront(Node);
		}

		void PushBack(const T& Value)
		{
			FNode* Node = new FNode(Value);
			LinkBack(Node);
		}

		void PushBack(T&& Value)
		{
			FNode* Node = new FNode(static_cast<T&&>(Value));
			LinkBack(Node);
		}

		bool PopFront(T& OutValue)
		{
			if (Head == nullptr)
			{
				return false;
			}
			FNode* OldHead = Head;
			OutValue = static_cast<T&&>(OldHead->Data);
			Head = OldHead->Next;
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

		template <typename Predicate>
		bool RemoveIf(Predicate&& Pred)
		{
			bool Removed = false;
			FNode* Prev = nullptr;
			FNode* Curr = Head;
			while (Curr != nullptr)
			{
				FNode* NextNode = Curr->Next;
				if (Pred(Curr->Data))
				{
					if (Prev != nullptr)
					{
						Prev->Next = NextNode;
					}
					else
					{
						Head = NextNode;
					}
					if (Curr == Tail)
					{
						Tail = Prev;
					}
					delete Curr;
					--Count;
					Removed = true;
				}
				else
				{
					Prev = Curr;
				}
				Curr = NextNode;
			}
			return Removed;
		}

		template <typename Func>
		void ForEach(Func&& Callback)
		{
			FNode* Curr = Head;
			while (Curr != nullptr)
			{
				FNode* NextNode = Curr->Next;
				Callback(Curr->Data);
				Curr = NextNode;
			}
		}

		template <typename Func>
		void ForEach(Func&& Callback) const
		{
			const FNode* Curr = Head;
			while (Curr != nullptr)
			{
				const FNode* NextNode = Curr->Next;
				Callback(Curr->Data);
				Curr = NextNode;
			}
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
		FNode* GetHead() const noexcept { return Head; }
		FNode* GetTail() const noexcept { return Tail; }

	private:
		void LinkFront(FNode* Node) noexcept
		{
			Node->Next = Head;
			Head = Node;
			if (Tail == nullptr)
			{
				Tail = Node;
			}
			++Count;
		}

		void LinkBack(FNode* Node) noexcept
		{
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

		FNode* Head;
		FNode* Tail;
		size_t Count;
	};
}
