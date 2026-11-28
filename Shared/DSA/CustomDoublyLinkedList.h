#pragma once

#include <cstddef>

namespace IceBrawlerDSA
{
	/**
	 * Custom Doubly Linked List (no STL containers).
	 * Supports O(1) PushFront/PushBack/Unlink, O(n) Search/Traversal.
	 * Used for active player session management and ordered traversal.
	 */
	template <typename T>
	class TCustomDoublyLinkedList
	{
	public:
		struct FNode
		{
			T Data;
			FNode* Prev = nullptr;
			FNode* Next = nullptr;

			explicit FNode(const T& InData) : Data(InData) {}
		};

		TCustomDoublyLinkedList() noexcept
			: Head(nullptr), Tail(nullptr), Count(0)
		{
		}

		~TCustomDoublyLinkedList()
		{
			Clear();
		}

		TCustomDoublyLinkedList(const TCustomDoublyLinkedList&) = delete;
		TCustomDoublyLinkedList& operator=(const TCustomDoublyLinkedList&) = delete;

		FNode* PushBack(const T& Value)
		{
			FNode* Node = new FNode(Value);
			if (Tail == nullptr)
			{
				Head = Tail = Node;
			}
			else
			{
				Node->Prev = Tail;
				Tail->Next = Node;
				Tail = Node;
			}
			++Count;
			return Node;
		}

		FNode* PushFront(const T& Value)
		{
			FNode* Node = new FNode(Value);
			if (Head == nullptr)
			{
				Head = Tail = Node;
			}
			else
			{
				Node->Next = Head;
				Head->Prev = Node;
				Head = Node;
			}
			++Count;
			return Node;
		}

		bool RemoveNode(FNode* Node) noexcept
		{
			if (Node == nullptr)
			{
				return false;
			}
			if (Node->Prev != nullptr)
			{
				Node->Prev->Next = Node->Next;
			}
			else
			{
				Head = Node->Next;
			}

			if (Node->Next != nullptr)
			{
				Node->Next->Prev = Node->Prev;
			}
			else
			{
				Tail = Node->Prev;
			}

			delete Node;
			--Count;
			return true;
		}

		template <typename Predicate>
		FNode* FindIf(Predicate&& Pred) noexcept
		{
			FNode* Curr = Head;
			while (Curr != nullptr)
			{
				if (Pred(Curr->Data))
				{
					return Curr;
				}
				Curr = Curr->Next;
			}
			return nullptr;
		}

		template <typename Predicate>
		bool RemoveIf(Predicate&& Pred) noexcept
		{
			FNode* Found = FindIf(Pred);
			if (Found != nullptr)
			{
				return RemoveNode(Found);
			}
			return false;
		}

		template <typename Func>
		void ForEach(Func&& Callback)
		{
			FNode* Curr = Head;
			while (Curr != nullptr)
			{
				FNode* Next = Curr->Next;
				Callback(Curr->Data);
				Curr = Next;
			}
		}

		template <typename Func>
		void ForEach(Func&& Callback) const
		{
			const FNode* Curr = Head;
			while (Curr != nullptr)
			{
				const FNode* Next = Curr->Next;
				Callback(Curr->Data);
				Curr = Next;
			}
		}

		template <typename Func>
		void ReverseForEach(Func&& Callback)
		{
			FNode* Curr = Tail;
			while (Curr != nullptr)
			{
				FNode* Prev = Curr->Prev;
				Callback(Curr->Data);
				Curr = Prev;
			}
		}

		void Clear() noexcept
		{
			FNode* Curr = Head;
			while (Curr != nullptr)
			{
				FNode* Next = Curr->Next;
				delete Curr;
				Curr = Next;
			}
			Head = nullptr;
			Tail = nullptr;
			Count = 0;
		}

		bool IsEmpty() const noexcept { return Count == 0; }
		size_t Size() const noexcept { return Count; }
		FNode* GetHead() const noexcept { return Head; }
		FNode* GetTail() const noexcept { return Tail; }

	private:
		FNode* Head;
		FNode* Tail;
		size_t Count;
	};
}
