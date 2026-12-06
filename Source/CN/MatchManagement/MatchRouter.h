#pragma once

#include "../Packets/NetTypes.h"
#include "../../DSA/DataStructures/HashTable/CustomHashMap.h"
#include <cstdint>

namespace IceBrawlerNet
{
	/** Lightweight snapshot of a single match slot displayed by the server monitor. */
	struct FMatchSlotSummary
	{
		bool IsActive = false;
		uint32_t MatchId = 0;
		EMatchPhase Phase = EMatchPhase::Matchmaking;
		uint8_t CurrentRound = 1;
		int PlayerCount = 0;
		float RemainingSec = 0.0f;
		bool IsSoloPractice = false;
	};

	/**
	 * Match ID packet router mapping MatchId -> Match simulation instance in O(1) average time.
	 * Uses IceBrawlerDSA::TCustomHashMap to ensure zero cross-match interference across concurrent lobbies.
	 */
	template <typename TMatch>
	class TMatchRouter
	{
	public:
		bool RegisterMatch(uint32_t MatchId, TMatch* MatchPtr)
		{
			if (MatchId == 0 || MatchPtr == nullptr)
			{
				return false;
			}
			return MatchMap.Insert(MatchId, MatchPtr);
		}

		bool UnregisterMatch(uint32_t MatchId) noexcept
		{
			if (MatchId == 0)
			{
				return false;
			}
			return MatchMap.Remove(MatchId);
		}

		TMatch* FindMatch(uint32_t MatchId) const noexcept
		{
			if (MatchId == 0)
			{
				return nullptr;
			}
			TMatch* const* Found = MatchMap.Find(MatchId);
			return (Found != nullptr) ? *Found : nullptr;
		}

		size_t GetActiveCount() const noexcept
		{
			return MatchMap.Size();
		}

		void Clear() noexcept
		{
			MatchMap.Clear();
		}

	private:
		IceBrawlerDSA::TCustomHashMap<uint32_t, TMatch*> MatchMap;
	};
}
