#include "../../Source/CN/Serialization/PacketSerializer.h"
#include "../../Source/CN/TCP/TcpStreamFramer.h"
#include "../../Source/CN/UDP/UdpSequenceTracker.h"
#include "../../Source/CN/MatchManagement/MatchRouter.h"
#include "../../Source/CN/Monitoring/NetworkMonitor.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace IceBrawlerNet;

int main()
{
	FClientInputPayload In{};
	In.MoveForward = 1.0f;
	In.MoveRight = -0.5f;
	In.ControlYawDeg = 135.25f;
	In.Buttons = BTN_Sprint | BTN_Jump;

	IceBrawlerDSA::TCustomDynamicArray<uint8_t> Bytes;
	assert(FPacketSerializer::SerializeStruct(EMessageType::UdpClientInput, 42, 7, 123456, In, Bytes));
	assert(Bytes.Size() == sizeof(FPacketHeader) + sizeof(FClientInputPayload));

	FPacketHeader Header{};
	FClientInputPayload Out{};
	assert(FPacketDeserializer::ExtractPayload(Bytes.RawData(), Bytes.Size(), Header, Out));
	assert(Header.PlayerId == 42);
	assert(Header.SequenceNumber == 7);
	assert(Header.TimestampMs == 123456);
	assert(Out.MoveForward == 1.0f);
	assert(Out.MoveRight == -0.5f);
	assert(Out.Buttons == (BTN_Sprint | BTN_Jump));

	// Corrupt magic check
	Bytes[0] = 0x00;
	assert(!FPacketDeserializer::ValidateHeader(Bytes.RawData(), Bytes.Size(), Header));

	// World snapshot stamina & exhausted state round-trip
	FWorldSnapshotPayload SnapIn{};
	SnapIn.ServerTick = 123;
	SnapIn.MatchId = 3;
	SnapIn.MatchPhase = static_cast<uint8_t>(EMatchPhase::Playing);
	SnapIn.PlayerCount = 1;
	SnapIn.Players[0].PlayerId = 42;
	SnapIn.Players[0].Health = 88;
	SnapIn.Players[0].Stamina = 14;
	SnapIn.Players[0].IsExhausted = 1;

	IceBrawlerDSA::TCustomDynamicArray<uint8_t> SnapBytes;
	assert(FPacketSerializer::SerializeStruct(EMessageType::UdpWorldSnapshot, 0, 99, 654321, SnapIn, SnapBytes));
	FPacketHeader SnapHdr{};
	FWorldSnapshotPayload SnapOut{};
	assert(FPacketDeserializer::ExtractPayload(SnapBytes.RawData(), SnapBytes.Size(), SnapHdr, SnapOut));
	assert(SnapOut.MatchId == 3);
	assert(SnapOut.Players[0].Health == 88);
	assert(SnapOut.Players[0].Stamina == 14);
	assert(SnapOut.Players[0].IsExhausted == 1);

	FLobbyStatePayload LobbyIn{};
	LobbyIn.MatchId = 5;
	LobbyIn.MatchPhase = static_cast<uint8_t>(EMatchPhase::Matchmaking);
	LobbyIn.PlayerCount = 2;
	IceBrawlerDSA::TCustomDynamicArray<uint8_t> LobbyBytes;
	assert(FPacketSerializer::SerializeStruct(EMessageType::TcpMatchmakingState, 0, 1, 100, LobbyIn, LobbyBytes));
	FPacketHeader LobbyHdr{};
	FLobbyStatePayload LobbyOut{};
	assert(FPacketDeserializer::ExtractPayload(LobbyBytes.RawData(), LobbyBytes.Size(), LobbyHdr, LobbyOut));
	assert(LobbyOut.MatchId == 5);
	assert(LobbyOut.PlayerCount == 2);

	// TcpStreamFramer: partial reads + coalesced frames + invalid magic recovery
	{
		FTcpStreamFramer Framer;
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> Pkt1, Pkt2;
		assert(FPacketSerializer::SerializeStruct(EMessageType::UdpWorldSnapshot, 7, 1, 10, SnapIn, Pkt1));
		assert(FPacketSerializer::SerializeStruct(EMessageType::TcpLobbyState, 8, 2, 20, LobbyIn, Pkt2));

		std::vector<uint8_t> Coalesced;
		Coalesced.insert(Coalesced.end(), Pkt1.RawData(), Pkt1.RawData() + Pkt1.Size());
		Coalesced.insert(Coalesced.end(), Pkt2.RawData(), Pkt2.RawData() + Pkt2.Size());

		// Feed partial chunk, then rest in 5-byte chunks
		FPacketHeader Hdr{};
		IceBrawlerDSA::TCustomDynamicArray<uint8_t> OutPay;
		std::vector<IceBrawlerDSA::TCustomDynamicArray<uint8_t>> PoppedPayloads;
		std::vector<FPacketHeader> PoppedHeaders;
		for (size_t Offset = 0; Offset < Coalesced.size(); Offset += 5)
		{
			const size_t Chunk = (Offset + 5 <= Coalesced.size()) ? 5 : (Coalesced.size() - Offset);
			Framer.AppendBytes(Coalesced.data() + Offset, Chunk);
			while (true)
			{
				const auto Res = Framer.TryPopPacket(Hdr, OutPay);
				assert(Res != FTcpStreamFramer::EFramePopResult::InvalidStream);
				if (Res == FTcpStreamFramer::EFramePopResult::PacketReady)
				{
					PoppedHeaders.push_back(Hdr);
					PoppedPayloads.push_back(OutPay);
				}
				else
				{
					break;
				}
			}
		}
		assert(PoppedHeaders.size() == 2);
		assert(PoppedHeaders[0].PlayerId == 7 && PoppedPayloads[0].Size() == sizeof(FWorldSnapshotPayload));
		assert(PoppedHeaders[1].PlayerId == 8 && PoppedPayloads[1].Size() == sizeof(FLobbyStatePayload));
		assert(Framer.BufferedBytes() == 0);

		uint8_t Garbage[sizeof(FPacketHeader)]{};
		Garbage[0] = 0xDE;
		Garbage[1] = 0xAD;
		Framer.AppendBytes(Garbage, sizeof(Garbage));
		assert(Framer.TryPopPacket(Hdr, OutPay) == FTcpStreamFramer::EFramePopResult::InvalidStream);
		assert(Framer.BufferedBytes() == 0);
	}

	// FUdpSequenceTracker: monotonic acceptance, duplicate/OOO rejection, gap counting
	{
		FUdpSequenceTracker Tracker;
		uint32_t Dropped = 0;
		assert(Tracker.Evaluate(10, Dropped) == FUdpSequenceTracker::ESequenceStatus::Accepted && Dropped == 0);
		assert(Tracker.Evaluate(10, Dropped) == FUdpSequenceTracker::ESequenceStatus::DuplicateOrOutOfOrder);
		assert(Tracker.Evaluate(8, Dropped) == FUdpSequenceTracker::ESequenceStatus::DuplicateOrOutOfOrder);
		assert(Tracker.Evaluate(14, Dropped) == FUdpSequenceTracker::ESequenceStatus::Accepted && Dropped == 3);
		assert(Tracker.GetLastAcceptedSequence() == 14);
	}

	// TMatchRouter: O(1) MatchId lookup & unregister
	{
		int DummyA = 111;
		int DummyB = 222;
		TMatchRouter<int> Router;
		assert(Router.RegisterMatch(1, &DummyA));
		assert(Router.RegisterMatch(2, &DummyB));
		assert(Router.FindMatch(1) == &DummyA);
		assert(Router.FindMatch(2) == &DummyB);
		assert(Router.FindMatch(99) == nullptr);
		assert(Router.UnregisterMatch(1));
		assert(Router.FindMatch(1) == nullptr);
		assert(Router.GetActiveCount() == 1);
	}

	// FLatencyTracker & FNetworkMonitor
	{
		FNetworkMonitor Mon;
		Mon.RecordSent(100);
		Mon.RecordReceivedBytes(200);
		Mon.RecordReceivedPacket();
		Mon.RecordDropped(2);
		Mon.RecordOutOfOrder();
		Mon.RecordRttSample(10.0f);
		Mon.RecordRttSample(20.0f);
		assert(Mon.GetStats().PacketsSent == 1 && Mon.GetStats().BytesSent == 100);
		assert(Mon.GetStats().DroppedPackets == 2 && Mon.GetStats().OutOfOrderPackets == 1);
		assert(std::fabs(Mon.GetStats().AverageLatencyMs - 15.0f) < 0.01f);
	}

	std::printf("All Shared Net serialization tests PASSED!\n");
	return 0;
}
