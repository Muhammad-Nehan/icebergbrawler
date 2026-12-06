#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>

namespace IceBrawlerDSA
{
	/** SplitMix64 bit-mixer hash functor for integer keys to prevent clustering in power-of-2 tables. */
	template <typename K>
	struct TDefaultHasher
	{
		size_t operator()(const K& Key) const noexcept
		{
			uint64_t X = static_cast<uint64_t>(Key);
			X = (X ^ (X >> 30)) * 0xbf58476d1ce4e5b9ULL;
			X = (X ^ (X >> 27)) * 0x94d049bb133111ebULL;
			X = X ^ (X >> 31);
			return static_cast<size_t>(X);
		}
	};

	/**
	 * Custom open-addressing Hash Map with linear probing and tombstone deletion.
	 * Automatic table doubling/rehashing triggers above a 70% (Occupied + Tombstone) load factor.
	 *
	 * Complexity:
	 * - Insert / Find / Contains / Remove: Average O(1), Worst O(n) on full-table probe or rehash.
	 * - ForEach / Clear: O(capacity).
	 * - Space: O(n).
	 */
	template <typename K, typename V, typename Hasher = TDefaultHasher<K>>
	class TCustomHashMap
	{
	private:
		enum class ESlotState : uint8_t
		{
			Empty = 0,
			Occupied = 1,
			Tombstone = 2
		};

		struct FSlot
		{
			K Key{};
			V Value{};
			ESlotState State = ESlotState::Empty;
		};

	public:
		explicit TCustomHashMap(size_t InitialCapacity = 16)
			: Slots(nullptr), CapacityValue(0), ActiveCount(0), TombstoneCount(0)
		{
			Rehash(NormalizeCapacity(InitialCapacity));
		}

		~TCustomHashMap()
		{
			delete[] Slots;
			Slots = nullptr;
		}

		TCustomHashMap(const TCustomHashMap& Other)
			: Slots(nullptr), CapacityValue(0), ActiveCount(0), TombstoneCount(0)
		{
			CopyFrom(Other);
		}

		TCustomHashMap& operator=(const TCustomHashMap& Other)
		{
			if (this != &Other)
			{
				delete[] Slots;
				Slots = nullptr;
				CapacityValue = 0;
				ActiveCount = 0;
				TombstoneCount = 0;
				CopyFrom(Other);
			}
			return *this;
		}

		bool Insert(const K& Key, const V& Value)
		{
			if ((ActiveCount + TombstoneCount + 1) * 10 >= CapacityValue * 7)
			{
				Rehash(CapacityValue * 2);
			}

			const size_t Mask = CapacityValue - 1;
			size_t Index = HashFn(Key) & Mask;
			size_t FirstTombstone = CapacityValue;

			for (size_t Probe = 0; Probe < CapacityValue; ++Probe)
			{
				FSlot& Slot = Slots[Index];
				if (Slot.State == ESlotState::Empty)
				{
					const size_t TargetIndex = (FirstTombstone != CapacityValue) ? FirstTombstone : Index;
					if (Slots[TargetIndex].State == ESlotState::Tombstone)
					{
						--TombstoneCount;
					}
					Slots[TargetIndex].Key = Key;
					Slots[TargetIndex].Value = Value;
					Slots[TargetIndex].State = ESlotState::Occupied;
					++ActiveCount;
					return true;
				}
				if (Slot.State == ESlotState::Tombstone)
				{
					if (FirstTombstone == CapacityValue)
					{
						FirstTombstone = Index;
					}
				}
				else if (Slot.Key == Key)
				{
					Slot.Value = Value;
					return false; // Updated existing key
				}
				Index = (Index + 1) & Mask;
			}
			return false;
		}

		V* Find(const K& Key) noexcept
		{
			if (CapacityValue == 0)
			{
				return nullptr;
			}
			const size_t Mask = CapacityValue - 1;
			size_t Index = HashFn(Key) & Mask;

			for (size_t Probe = 0; Probe < CapacityValue; ++Probe)
			{
				FSlot& Slot = Slots[Index];
				if (Slot.State == ESlotState::Empty)
				{
					return nullptr;
				}
				if (Slot.State == ESlotState::Occupied && Slot.Key == Key)
				{
					return &Slot.Value;
				}
				Index = (Index + 1) & Mask;
			}
			return nullptr;
		}

		const V* Find(const K& Key) const noexcept
		{
			return const_cast<TCustomHashMap*>(this)->Find(Key);
		}

		bool Contains(const K& Key) const noexcept
		{
			return Find(Key) != nullptr;
		}

		bool Remove(const K& Key) noexcept
		{
			if (CapacityValue == 0)
			{
				return false;
			}
			const size_t Mask = CapacityValue - 1;
			size_t Index = HashFn(Key) & Mask;

			for (size_t Probe = 0; Probe < CapacityValue; ++Probe)
			{
				FSlot& Slot = Slots[Index];
				if (Slot.State == ESlotState::Empty)
				{
					return false;
				}
				if (Slot.State == ESlotState::Occupied && Slot.Key == Key)
				{
					Slot.State = ESlotState::Tombstone;
					--ActiveCount;
					++TombstoneCount;
					return true;
				}
				Index = (Index + 1) & Mask;
			}
			return false;
		}

		void Clear() noexcept
		{
			for (size_t i = 0; i < CapacityValue; ++i)
			{
				Slots[i].State = ESlotState::Empty;
			}
			ActiveCount = 0;
			TombstoneCount = 0;
		}

		template <typename Func>
		void ForEach(Func&& Callback)
		{
			for (size_t i = 0; i < CapacityValue; ++i)
			{
				if (Slots[i].State == ESlotState::Occupied)
				{
					Callback(Slots[i].Key, Slots[i].Value);
				}
			}
		}

		template <typename Func>
		void ForEach(Func&& Callback) const
		{
			for (size_t i = 0; i < CapacityValue; ++i)
			{
				if (Slots[i].State == ESlotState::Occupied)
				{
					Callback(Slots[i].Key, Slots[i].Value);
				}
			}
		}

		size_t Size() const noexcept { return ActiveCount; }
		size_t Capacity() const noexcept { return CapacityValue; }
		bool IsEmpty() const noexcept { return ActiveCount == 0; }

	private:
		static size_t NormalizeCapacity(size_t Cap) noexcept
		{
			size_t Power = 16;
			while (Power < Cap)
			{
				Power *= 2;
			}
			return Power;
		}

		void Rehash(size_t NewCapacity)
		{
			FSlot* OldSlots = Slots;
			const size_t OldCapacity = CapacityValue;

			Slots = new FSlot[NewCapacity];
			CapacityValue = NewCapacity;
			ActiveCount = 0;
			TombstoneCount = 0;

			for (size_t i = 0; i < OldCapacity; ++i)
			{
				if (OldSlots[i].State == ESlotState::Occupied)
				{
					Insert(OldSlots[i].Key, OldSlots[i].Value);
				}
			}
			delete[] OldSlots;
		}

		void CopyFrom(const TCustomHashMap& Other)
		{
			Slots = new FSlot[Other.CapacityValue];
			CapacityValue = Other.CapacityValue;
			ActiveCount = Other.ActiveCount;
			TombstoneCount = Other.TombstoneCount;
			for (size_t i = 0; i < CapacityValue; ++i)
			{
				Slots[i] = Other.Slots[i];
			}
		}

		FSlot* Slots;
		size_t CapacityValue;
		size_t ActiveCount;
		size_t TombstoneCount;
		Hasher HashFn;
	};
}
