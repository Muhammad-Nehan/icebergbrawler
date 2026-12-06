#pragma once

#include <cstdint>

namespace IceBrawlerNet
{
	/**
	 * Monotonic UDP sequence-number validator.
	 * Detects duplicate or stale out-of-order datagrams (Seq <= LastAcceptedSeq) and counts
	 * sequence gaps caused by dropped UDP packets without blocking real-time updates.
	 */
	class FUdpSequenceTracker
	{
	public:
		enum class ESequenceStatus : uint8_t
		{
			Accepted = 0,
			DuplicateOrOutOfOrder = 1
		};

		ESequenceStatus Evaluate(uint32_t SequenceNumber, uint32_t& OutDroppedCount) noexcept
		{
			OutDroppedCount = 0;
			if (SequenceNumber <= LastAcceptedSeq)
			{
				return ESequenceStatus::DuplicateOrOutOfOrder;
			}
			if (LastAcceptedSeq > 0 && SequenceNumber > LastAcceptedSeq + 1)
			{
				OutDroppedCount = SequenceNumber - LastAcceptedSeq - 1;
			}
			LastAcceptedSeq = SequenceNumber;
			return ESequenceStatus::Accepted;
		}

		uint32_t GetLastAcceptedSequence() const noexcept
		{
			return LastAcceptedSeq;
		}

		void Reset() noexcept
		{
			LastAcceptedSeq = 0;
		}

	private:
		uint32_t LastAcceptedSeq = 0;
	};
}
