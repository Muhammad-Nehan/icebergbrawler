#pragma once

#include "../Packets/NetTypes.h"
#include "../../DSA/DataStructures/CircularQueue/CustomCircularQueue.h"
#include <cstddef>
#include <cstdint>

namespace IceBrawlerNet
{
	/**
	 * Sliding-window latency (RTT) tracker backed by a 16-sample Circular Queue.
	 */
	class FLatencyTracker
	{
	public:
		static constexpr size_t WINDOW_SIZE = 16;

		float RecordSample(float SampleMs) noexcept
		{
			Samples.OverwriteEnqueue(SampleMs);
			float Sum = 0.0f;
			const size_t Count = Samples.Size();
			for (size_t i = 0; i < Count; ++i)
			{
				const float* Val = Samples.At(i);
				if (Val != nullptr)
				{
					Sum += *Val;
				}
			}
			CachedAverageMs = (Count > 0) ? (Sum / static_cast<float>(Count)) : 0.0f;
			return CachedAverageMs;
		}

		float GetAverageMs() const noexcept
		{
			return CachedAverageMs;
		}

		size_t GetSampleCount() const noexcept
		{
			return Samples.Size();
		}

		void Reset() noexcept
		{
			Samples.Clear();
			CachedAverageMs = 0.0f;
		}

	private:
		IceBrawlerDSA::TCustomCircularQueue<float, WINDOW_SIZE> Samples;
		float CachedAverageMs = 0.0f;
	};

	/**
	 * Aggregated packet/byte counters, loss/out-of-order tracking, and sliding-window RTT monitor.
	 */
	class FNetworkMonitor
	{
	public:
		void RecordSent(size_t Bytes) noexcept
		{
			Stats.PacketsSent++;
			Stats.BytesSent += static_cast<uint64_t>(Bytes);
		}

		void RecordReceivedBytes(size_t Bytes) noexcept
		{
			Stats.BytesReceived += static_cast<uint64_t>(Bytes);
		}

		void RecordReceivedPacket() noexcept
		{
			Stats.PacketsReceived++;
		}

		void RecordDropped(uint64_t Count) noexcept
		{
			Stats.DroppedPackets += Count;
		}

		void RecordOutOfOrder() noexcept
		{
			Stats.OutOfOrderPackets++;
		}

		void RecordInvalidPacket() noexcept
		{
			Stats.InvalidPackets++;
		}

		void RecordRttSample(float SampleMs) noexcept
		{
			Stats.AverageLatencyMs = LatencyTracker.RecordSample(SampleMs);
		}

		const FNetworkStats& GetStats() const noexcept
		{
			return Stats;
		}

		FNetworkStats& MutableStats() noexcept
		{
			return Stats;
		}

		void Reset() noexcept
		{
			Stats = FNetworkStats{};
			LatencyTracker.Reset();
		}

	private:
		FNetworkStats Stats{};
		FLatencyTracker LatencyTracker;
	};
}
