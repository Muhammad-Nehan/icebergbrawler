#pragma once

#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

namespace IceBrawlerDSA
{
	/**
	 * Custom dynamic array (resizable contiguous buffer, zero STL dependency).
	 *
	 * Complexity:
	 * - PushBack: Amortized O(1), Worst O(n) on capacity doubling (exponential growth factor 2x).
	 * - PopBack / operator[]: O(1).
	 * - InsertAt / RemoveAt / RemovePrefix / Find: O(n).
	 * - Space: O(n).
	 */
	template <typename T>
	class TCustomDynamicArray
	{
	public:
		TCustomDynamicArray() noexcept
			: Data(nullptr), Count(0), CapacityValue(0)
		{
		}

		explicit TCustomDynamicArray(size_t InitialCapacity)
			: Data(nullptr), Count(0), CapacityValue(0)
		{
			Reserve(InitialCapacity);
		}

		TCustomDynamicArray(const TCustomDynamicArray& Other)
			: Data(nullptr), Count(0), CapacityValue(0)
		{
			Reserve(Other.Count);
			for (size_t i = 0; i < Other.Count; ++i)
			{
				new (Data + i) T(Other.Data[i]);
			}
			Count = Other.Count;
		}

		TCustomDynamicArray(TCustomDynamicArray&& Other) noexcept
			: Data(Other.Data), Count(Other.Count), CapacityValue(Other.CapacityValue)
		{
			Other.Data = nullptr;
			Other.Count = 0;
			Other.CapacityValue = 0;
		}

		TCustomDynamicArray& operator=(const TCustomDynamicArray& Other)
		{
			if (this == &Other)
			{
				return *this;
			}
			Clear();
			Reserve(Other.Count);
			for (size_t i = 0; i < Other.Count; ++i)
			{
				new (Data + i) T(Other.Data[i]);
			}
			Count = Other.Count;
			return *this;
		}

		TCustomDynamicArray& operator=(TCustomDynamicArray&& Other) noexcept
		{
			if (this == &Other)
			{
				return *this;
			}
			DestroyAllAndFree();
			Data = Other.Data;
			Count = Other.Count;
			CapacityValue = Other.CapacityValue;
			Other.Data = nullptr;
			Other.Count = 0;
			Other.CapacityValue = 0;
			return *this;
		}

		~TCustomDynamicArray()
		{
			DestroyAllAndFree();
		}

		void Reserve(size_t NewCapacity)
		{
			if (NewCapacity <= CapacityValue)
			{
				return;
			}
			T* NewBlock = static_cast<T*>(::operator new(NewCapacity * sizeof(T)));
			for (size_t i = 0; i < Count; ++i)
			{
				new (NewBlock + i) T(static_cast<T&&>(Data[i]));
				Data[i].~T();
			}
			::operator delete(Data);
			Data = NewBlock;
			CapacityValue = NewCapacity;
		}

		void PushBack(const T& Value)
		{
			EnsureCapacityForOneMore();
			new (Data + Count) T(Value);
			++Count;
		}

		void PushBack(T&& Value)
		{
			EnsureCapacityForOneMore();
			new (Data + Count) T(static_cast<T&&>(Value));
			++Count;
		}

		bool PopBack()
		{
			if (Count == 0)
			{
				return false;
			}
			--Count;
			Data[Count].~T();
			return true;
		}

		bool InsertAt(size_t Index, const T& Value)
		{
			if (Index > Count)
			{
				return false;
			}
			EnsureCapacityForOneMore();
			for (size_t i = Count; i > Index; --i)
			{
				new (Data + i) T(static_cast<T&&>(Data[i - 1]));
				Data[i - 1].~T();
			}
			new (Data + Index) T(Value);
			++Count;
			return true;
		}

		bool RemoveAt(size_t Index)
		{
			if (Index >= Count)
			{
				return false;
			}
			Data[Index].~T();
			for (size_t i = Index; i + 1 < Count; ++i)
			{
				new (Data + i) T(static_cast<T&&>(Data[i + 1]));
				Data[i + 1].~T();
			}
			--Count;
			return true;
		}

		/** Single-pass O(n) prefix removal used by TCP stream framing to shift unread tail bytes once. */
		void RemovePrefix(size_t RemoveCount) noexcept
		{
			if (RemoveCount == 0)
			{
				return;
			}
			if (RemoveCount >= Count)
			{
				Clear();
				return;
			}
			const size_t Remaining = Count - RemoveCount;
			for (size_t i = 0; i < Remaining; ++i)
			{
				Data[i] = static_cast<T&&>(Data[RemoveCount + i]);
			}
			for (size_t i = Remaining; i < Count; ++i)
			{
				Data[i].~T();
			}
			Count = Remaining;
		}

		int64_t Find(const T& Target) const
		{
			for (size_t i = 0; i < Count; ++i)
			{
				if (Data[i] == Target)
				{
					return static_cast<int64_t>(i);
				}
			}
			return -1;
		}

		void Clear() noexcept
		{
			for (size_t i = 0; i < Count; ++i)
			{
				Data[i].~T();
			}
			Count = 0;
		}

		T& operator[](size_t Index) noexcept { return Data[Index]; }
		const T& operator[](size_t Index) const noexcept { return Data[Index]; }

		size_t Size() const noexcept { return Count; }
		size_t Capacity() const noexcept { return CapacityValue; }
		bool IsEmpty() const noexcept { return Count == 0; }
		T* RawData() noexcept { return Data; }
		const T* RawData() const noexcept { return Data; }

	private:
		void EnsureCapacityForOneMore()
		{
			if (Count >= CapacityValue)
			{
				const size_t NextCap = (CapacityValue == 0) ? 8 : (CapacityValue * 2);
				Reserve(NextCap);
			}
		}

		void DestroyAllAndFree() noexcept
		{
			Clear();
			::operator delete(Data);
			Data = nullptr;
			CapacityValue = 0;
		}

		T* Data;
		size_t Count;
		size_t CapacityValue;
	};
}
